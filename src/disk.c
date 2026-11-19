#include "disk.h"

#include <stdlib.h>

typedef struct {
    DiskBlockInfo info;
    BlockIndex *entries;
    uint32_t entry_count;
} Block;

typedef struct {
    DiskFile file;
    BlockIndex *index_entries;
} FileRecord;

struct Disk {
    uint32_t block_count;
    uint64_t block_bytes;
    Allocation method;
    Block *blocks;
    FileRecord *files;
    size_t file_count;
    size_t file_capacity;
    uint64_t last_id;
    uint32_t data_blocks;
    uint32_t index_blocks;
    uint64_t payload_bytes;
    BlockIndex first_free;
};

const char *allocation_name(Allocation method)
{
    switch (method) {
    case ALLOCATION_CONTIGUOUS:
        return "contigua";
    case ALLOCATION_LINKED:
        return "enlazada";
    case ALLOCATION_INDEXED:
        return "indexada";
    }
    return "desconocida";
}

uint64_t disk_payload_per_block(Allocation method, uint64_t block_bytes)
{
    switch (method) {
    case ALLOCATION_CONTIGUOUS:
    case ALLOCATION_INDEXED:
        return block_bytes;
    case ALLOCATION_LINKED:
        return block_bytes > DISK_POINTER_BYTES
                   ? block_bytes - DISK_POINTER_BYTES
                   : 0;
    }
    return 0;
}

uint64_t disk_index_capacity(uint64_t block_bytes)
{
    uint64_t pointers = block_bytes / DISK_POINTER_BYTES;
    return pointers > 0 ? pointers - 1 : 0;
}

static uint64_t ceiling_divide(uint64_t value, uint64_t divisor)
{
    return value / divisor + (value % divisor != 0);
}

bool disk_requirements(Allocation method, uint64_t block_bytes,
                       uint64_t file_bytes, DiskRequirements *requirements)
{
    uint64_t payload = disk_payload_per_block(method, block_bytes);
    if (payload == 0 || file_bytes == 0 || requirements == NULL) {
        return false;
    }

    uint64_t data_blocks = ceiling_divide(file_bytes, payload);
    uint64_t index_blocks = 0;
    if (method == ALLOCATION_INDEXED) {
        uint64_t capacity = disk_index_capacity(block_bytes);
        if (capacity == 0) {
            return false;
        }
        index_blocks = ceiling_divide(data_blocks, capacity);
    }
    *requirements = (DiskRequirements){data_blocks, index_blocks};
    return true;
}

Disk *disk_create(uint32_t block_count, uint64_t block_bytes, Allocation method)
{
    DiskRequirements minimal;
    if (block_count == 0 || block_bytes > UINT64_MAX / block_count ||
        !disk_requirements(method, block_bytes, 1, &minimal)) {
        return NULL;
    }

    Disk *disk = calloc(1, sizeof(*disk));
    if (disk == NULL) {
        return NULL;
    }
    disk->blocks = calloc(block_count, sizeof(*disk->blocks));
    if (disk->blocks == NULL) {
        free(disk);
        return NULL;
    }
    disk->block_count = block_count;
    disk->block_bytes = block_bytes;
    disk->method = method;
    return disk;
}

void disk_destroy(Disk *disk)
{
    if (disk == NULL) {
        return;
    }

    for (size_t i = 0; i < disk->file_count; ++i) {
        free(disk->files[i].index_entries);
    }
    free(disk->files);
    free(disk->blocks);
    free(disk);
}

static bool reserve_file_slot(Disk *disk)
{
    if (disk->file_count < disk->file_capacity) {
        return true;
    }

    size_t limit = SIZE_MAX / sizeof(*disk->files);
    if (disk->block_count < limit) {
        limit = disk->block_count;
    }
    if (disk->file_count == limit) {
        return false;
    }

    size_t capacity = disk->file_capacity;
    if (capacity == 0) {
        capacity = limit < 8 ? limit : 8;
    } else if (capacity > limit / 2) {
        capacity = limit;
    } else {
        capacity *= 2;
    }

    FileRecord *files = realloc(disk->files, capacity * sizeof(*files));
    if (files == NULL) {
        return false;
    }
    disk->files = files;
    disk->file_capacity = capacity;
    return true;
}

static BlockIndex find_first_fit(const Disk *disk, uint32_t needed)
{
    uint32_t run = 0;
    for (BlockIndex i = disk->first_free; i < disk->block_count; ++i) {
        if (disk->blocks[i].info.kind == BLOCK_FREE) {
            ++run;
            if (run == needed) {
                return i - (needed - 1);
            }
        } else {
            run = 0;
        }
    }
    return DISK_NO_BLOCK;
}

static BlockIndex find_next_free(const Disk *disk, BlockIndex start)
{
    for (BlockIndex i = start; i < disk->block_count; ++i) {
        if (disk->blocks[i].info.kind == BLOCK_FREE) {
            return i;
        }
    }
    return DISK_NO_BLOCK;
}

static Block make_block(uint64_t owner, BlockKind kind)
{
    return (Block){.info = {owner, kind, DISK_NO_BLOCK}};
}

/* The caller verifies total free space before any disk block is modified. */
static BlockIndex take_free_block(Disk *disk, uint64_t owner, BlockKind kind)
{
    BlockIndex index = disk->first_free;
    disk->blocks[index] = make_block(owner, kind);
    disk->first_free = find_next_free(disk, index + 1);
    return index;
}

static void allocate_contiguous(Disk *disk, DiskFile *file, BlockIndex start)
{
    file->first_block = start;
    for (uint32_t i = 0; i < file->data_blocks; ++i) {
        disk->blocks[start + i] = make_block(file->id, BLOCK_DATA);
    }
    if (start == disk->first_free) {
        disk->first_free = find_next_free(disk, start + file->data_blocks);
    }
}

static void allocate_linked(Disk *disk, DiskFile *file)
{
    BlockIndex previous = DISK_NO_BLOCK;
    for (uint32_t i = 0; i < file->data_blocks; ++i) {
        BlockIndex current = take_free_block(disk, file->id, BLOCK_DATA);
        if (previous == DISK_NO_BLOCK) {
            file->first_block = current;
        } else {
            disk->blocks[previous].info.next_block = current;
        }
        previous = current;
    }
}

static void allocate_indexed(Disk *disk, FileRecord *record)
{
    DiskFile *file = &record->file;
    uint64_t capacity = disk_index_capacity(disk->block_bytes);
    uint32_t assigned = 0;
    BlockIndex previous = DISK_NO_BLOCK;

    for (uint32_t i = 0; i < file->index_blocks; ++i) {
        BlockIndex current = take_free_block(disk, file->id, BLOCK_INDEX);
        if (previous == DISK_NO_BLOCK) {
            file->first_block = current;
        } else {
            disk->blocks[previous].info.next_block = current;
        }

        uint32_t remaining = file->data_blocks - assigned;
        uint32_t count = capacity < remaining ? (uint32_t)capacity : remaining;
        Block *index = &disk->blocks[current];
        index->entries = record->index_entries + assigned;
        index->entry_count = count;
        for (uint32_t j = 0; j < count; ++j) {
            index->entries[j] = take_free_block(disk, file->id, BLOCK_DATA);
        }
        assigned += count;
        previous = current;
    }
}

DiskResult disk_add_file(Disk *disk, uint64_t size_bytes, DiskFile *file)
{
    DiskRequirements needed;
    if (disk == NULL || disk->last_id == UINT64_MAX ||
        !disk_requirements(disk->method, disk->block_bytes, size_bytes, &needed)) {
        return DISK_INVALID;
    }

    uint32_t free_blocks = disk->block_count - disk->data_blocks - disk->index_blocks;
    if (needed.data_blocks > free_blocks ||
        needed.index_blocks > free_blocks - needed.data_blocks) {
        return DISK_NO_SPACE;
    }

    BlockIndex start = DISK_NO_BLOCK;
    if (disk->method == ALLOCATION_CONTIGUOUS) {
        start = find_first_fit(disk, (uint32_t)needed.data_blocks);
        if (start == DISK_NO_BLOCK) {
            return DISK_FRAGMENTED;
        }
    }

    if (!reserve_file_slot(disk)) {
        return DISK_NO_MEMORY;
    }

    FileRecord record = {
        .file = {
            .id = disk->last_id + 1,
            .size_bytes = size_bytes,
            .first_block = DISK_NO_BLOCK,
            .data_blocks = (uint32_t)needed.data_blocks,
            .index_blocks = (uint32_t)needed.index_blocks
        }
    };
    if (disk->method == ALLOCATION_INDEXED) {
        if (needed.data_blocks > SIZE_MAX / sizeof(*record.index_entries)) {
            return DISK_NO_MEMORY;
        }
        record.index_entries = malloc((size_t)needed.data_blocks *
                                      sizeof(*record.index_entries));
        if (record.index_entries == NULL) {
            return DISK_NO_MEMORY;
        }
    }

    switch (disk->method) {
    case ALLOCATION_CONTIGUOUS:
        allocate_contiguous(disk, &record.file, start);
        break;
    case ALLOCATION_LINKED:
        allocate_linked(disk, &record.file);
        break;
    case ALLOCATION_INDEXED:
        allocate_indexed(disk, &record);
        break;
    }

    disk->last_id = record.file.id;
    disk->data_blocks += record.file.data_blocks;
    disk->index_blocks += record.file.index_blocks;
    disk->payload_bytes += record.file.size_bytes;
    disk->files[disk->file_count++] = record;
    if (file != NULL) {
        *file = record.file;
    }
    return DISK_OK;
}

static void release_block(Disk *disk, BlockIndex index)
{
    disk->blocks[index] = (Block){0};
    if (index < disk->first_free) {
        disk->first_free = index;
    }
}

static void release_file_blocks(Disk *disk, const DiskFile *file)
{
    BlockIndex current = file->first_block;
    switch (disk->method) {
    case ALLOCATION_CONTIGUOUS:
        for (uint32_t i = 0; i < file->data_blocks; ++i) {
            release_block(disk, current + i);
        }
        break;
    case ALLOCATION_LINKED:
        for (uint32_t i = 0; i < file->data_blocks; ++i) {
            BlockIndex next = disk->blocks[current].info.next_block;
            release_block(disk, current);
            current = next;
        }
        break;
    case ALLOCATION_INDEXED:
        for (uint32_t i = 0; i < file->index_blocks; ++i) {
            const Block *index = &disk->blocks[current];
            for (uint32_t j = 0; j < index->entry_count; ++j) {
                release_block(disk, index->entries[j]);
            }
            BlockIndex next = index->info.next_block;
            release_block(disk, current);
            current = next;
        }
        break;
    }
}

bool disk_remove_file(Disk *disk, size_t file_index, DiskFile *removed)
{
    if (disk == NULL || file_index >= disk->file_count) {
        return false;
    }

    FileRecord record = disk->files[file_index];
    const DiskFile *file = &record.file;
    release_file_blocks(disk, file);
    free(record.index_entries);
    disk->data_blocks -= file->data_blocks;
    disk->index_blocks -= file->index_blocks;
    disk->payload_bytes -= file->size_bytes;
    --disk->file_count;
    if (file_index < disk->file_count) {
        disk->files[file_index] = disk->files[disk->file_count];
    }
    disk->files[disk->file_count] = (FileRecord){0};
    if (removed != NULL) {
        *removed = *file;
    }
    return true;
}

size_t disk_file_count(const Disk *disk)
{
    return disk != NULL ? disk->file_count : 0;
}

const DiskFile *disk_file_at(const Disk *disk, size_t file_index)
{
    return disk != NULL && file_index < disk->file_count
               ? &disk->files[file_index].file
               : NULL;
}

bool disk_get_block(const Disk *disk, BlockIndex index, DiskBlockInfo *info)
{
    if (disk == NULL || index >= disk->block_count || info == NULL) {
        return false;
    }
    *info = disk->blocks[index].info;
    if (info->kind == BLOCK_FREE) {
        info->next_block = DISK_NO_BLOCK;
    }
    return true;
}

bool disk_index_entry(const Disk *disk, BlockIndex index, uint64_t slot,
                      BlockIndex *data_block)
{
    if (disk == NULL || index >= disk->block_count || data_block == NULL) {
        return false;
    }
    const Block *block = &disk->blocks[index];
    if (block->info.kind != BLOCK_INDEX || slot >= block->entry_count) {
        return false;
    }
    *data_block = block->entries[slot];
    return true;
}

static bool block_belongs_to(const Disk *disk, BlockIndex index, uint64_t owner,
                             BlockKind kind)
{
    return index < disk->block_count &&
           disk->blocks[index].info.owner == owner &&
           disk->blocks[index].info.kind == kind;
}

static bool follow_chain(const Disk *disk, uint64_t owner, BlockKind kind,
                         uint64_t hops, BlockIndex *block)
{
    BlockIndex current = *block;
    for (uint64_t i = 0; i < hops; ++i) {
        if (!block_belongs_to(disk, current, owner, kind)) {
            return false;
        }
        BlockIndex next = disk->blocks[current].info.next_block;
        if (next <= current) {
            return false;
        }
        current = next;
    }
    *block = current;
    return block_belongs_to(disk, current, owner, kind);
}

bool disk_resolve(const Disk *disk, size_t file_index, uint64_t position,
                  DiskAccess *access)
{
    const DiskFile *file = disk_file_at(disk, file_index);
    if (file == NULL || access == NULL || position >= file->size_bytes) {
        return false;
    }

    uint64_t payload = disk_payload_per_block(disk->method, disk->block_bytes);
    uint64_t logical = position / payload;
    BlockIndex physical = file->first_block;
    uint64_t accesses = 1;

    switch (disk->method) {
    case ALLOCATION_CONTIGUOUS:
        physical += (BlockIndex)logical;
        break;
    case ALLOCATION_LINKED:
        if (!follow_chain(disk, file->id, BLOCK_DATA, logical, &physical)) {
            return false;
        }
        accesses += logical;
        break;
    case ALLOCATION_INDEXED: {
        uint64_t capacity = disk_index_capacity(disk->block_bytes);
        uint64_t group = logical / capacity;
        if (!follow_chain(disk, file->id, BLOCK_INDEX, group, &physical) ||
            !disk_index_entry(disk, physical, logical % capacity, &physical)) {
            return false;
        }
        accesses += group + 1;
        break;
    }
    }

    if (!block_belongs_to(disk, physical, file->id, BLOCK_DATA)) {
        return false;
    }
    *access = (DiskAccess){(uint32_t)logical, physical, position % payload,
                           (uint32_t)accesses};
    return true;
}

DiskStats disk_stats(const Disk *disk)
{
    DiskStats stats = {0};
    if (disk == NULL) {
        return stats;
    }
    stats.total_blocks = disk->block_count;
    stats.data_blocks = disk->data_blocks;
    stats.index_blocks = disk->index_blocks;
    stats.used_blocks = stats.data_blocks + stats.index_blocks;
    stats.free_blocks = stats.total_blocks - stats.used_blocks;
    stats.payload_bytes = disk->payload_bytes;
    uint64_t payload = disk_payload_per_block(disk->method, disk->block_bytes);
    stats.data_padding_bytes = disk->data_blocks * payload - stats.payload_bytes;
    if (disk->method == ALLOCATION_LINKED) {
        stats.pointer_bytes = DISK_POINTER_BYTES * disk->data_blocks;
    } else if (disk->method == ALLOCATION_INDEXED) {
        stats.pointer_bytes = DISK_POINTER_BYTES * (uint64_t)stats.used_blocks;
    }

    uint32_t run = 0;
    for (BlockIndex i = disk->first_free; i < disk->block_count; ++i) {
        if (disk->blocks[i].info.kind != BLOCK_FREE) {
            run = 0;
            continue;
        }
        if (run == 0) {
            ++stats.free_runs;
        }
        ++run;
        if (run > stats.largest_free_run) {
            stats.largest_free_run = run;
        }
    }
    if (stats.free_blocks != 0) {
        stats.external_fragmentation =
            (double)(stats.free_blocks - stats.largest_free_run) / stats.free_blocks;
    }
    return stats;
}

static bool mark_expected(const Disk *disk, unsigned char *visited, BlockIndex index,
                          uint64_t owner, BlockKind kind)
{
    if (!block_belongs_to(disk, index, owner, kind) || visited[index] != 0) {
        return false;
    }
    visited[index] = 1;
    return true;
}

static bool verify_data_chain(const Disk *disk, const DiskFile *file,
                              unsigned char *visited)
{
    BlockIndex block = file->first_block;
    for (uint32_t i = 0; i < file->data_blocks; ++i) {
        if (!mark_expected(disk, visited, block, file->id, BLOCK_DATA)) {
            return false;
        }
        BlockIndex next = disk->blocks[block].info.next_block;
        if (disk->method == ALLOCATION_CONTIGUOUS) {
            if (next != DISK_NO_BLOCK) {
                return false;
            }
            ++block;
        } else {
            if (next <= block) {
                return false;
            }
            block = next;
        }
    }
    return disk->method == ALLOCATION_CONTIGUOUS || block == DISK_NO_BLOCK;
}

static bool verify_index_chain(const Disk *disk, const FileRecord *record,
                               unsigned char *visited)
{
    if (record->index_entries == NULL) {
        return false;
    }
    const DiskFile *file = &record->file;
    uint64_t capacity = disk_index_capacity(disk->block_bytes);
    BlockIndex current = file->first_block;
    uint32_t assigned = 0;
    for (uint32_t i = 0; i < file->index_blocks; ++i) {
        if (!mark_expected(disk, visited, current, file->id, BLOCK_INDEX)) {
            return false;
        }
        const Block *index = &disk->blocks[current];
        uint32_t remaining = file->data_blocks - assigned;
        uint32_t expected = capacity < remaining ? (uint32_t)capacity : remaining;
        if (index->entry_count != expected ||
            index->entries != record->index_entries + assigned) {
            return false;
        }

        BlockIndex previous = current;
        for (uint32_t j = 0; j < index->entry_count; ++j) {
            BlockIndex data = index->entries[j];
            if (data <= previous ||
                !mark_expected(disk, visited, data, file->id, BLOCK_DATA) ||
                disk->blocks[data].info.next_block != DISK_NO_BLOCK) {
                return false;
            }
            previous = data;
        }
        if (index->info.next_block <= previous) {
            return false;
        }
        assigned += index->entry_count;
        current = index->info.next_block;
    }
    return current == DISK_NO_BLOCK && assigned == file->data_blocks;
}

static bool verify_disk(const Disk *disk, unsigned char *visited)
{
    uint64_t data = 0;
    uint64_t indexes = 0;
    uint64_t payload = 0;
    for (size_t i = 0; i < disk->file_count; ++i) {
        const FileRecord *record = &disk->files[i];
        const DiskFile *file = &record->file;
        DiskRequirements needed;
        if (file->id == 0 || file->id > disk->last_id ||
            !disk_requirements(disk->method, disk->block_bytes, file->size_bytes,
                               &needed) ||
            needed.data_blocks != file->data_blocks ||
            needed.index_blocks != file->index_blocks ||
            file->size_bytes > UINT64_MAX - payload) {
            return false;
        }

        if (disk->method == ALLOCATION_INDEXED) {
            if (!verify_index_chain(disk, record, visited)) {
                return false;
            }
        } else if (record->index_entries != NULL ||
                   !verify_data_chain(disk, file, visited)) {
            return false;
        }
        data += file->data_blocks;
        indexes += file->index_blocks;
        payload += file->size_bytes;
    }

    for (BlockIndex i = 0; i < disk->block_count; ++i) {
        const Block *block = &disk->blocks[i];
        if (block->info.kind == BLOCK_FREE) {
            if (visited[i] != 0 || block->info.owner != 0 ||
                block->entries != NULL || block->entry_count != 0) {
                return false;
            }
        } else if (visited[i] == 0 ||
                   (block->info.kind == BLOCK_DATA &&
                    (block->entries != NULL || block->entry_count != 0))) {
            return false;
        }
    }
    return data == disk->data_blocks && indexes == disk->index_blocks &&
           payload == disk->payload_bytes &&
           disk->first_free == find_next_free(disk, 0);
}

bool disk_check_invariants(const Disk *disk)
{
    if (disk == NULL) {
        return false;
    }

    unsigned char *visited = calloc(disk->block_count, sizeof(*visited));
    if (visited == NULL) {
        return false;
    }
    bool valid = verify_disk(disk, visited);
    free(visited);
    return valid;
}
