#include "disk.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(condition)                                                       \
    do {                                                                       \
        if (!(condition)) {                                                    \
            fprintf(stderr, "%s:%d: no se cumple %s\n",                         \
                    __FILE__, __LINE__, #condition);                          \
            exit(EXIT_FAILURE);                                                \
        }                                                                      \
    } while (0)

static void check_access(const Disk *disk, size_t file, uint64_t position,
                         uint32_t logical, BlockIndex physical, uint64_t offset,
                         uint32_t accesses)
{
    DiskAccess actual;
    CHECK(disk_resolve(disk, file, position, &actual));
    CHECK(actual.logical_block == logical);
    CHECK(actual.physical_block == physical);
    CHECK(actual.offset == offset);
    CHECK(actual.accesses == accesses);
}

static void claim_block(const Disk *disk, uint64_t *owners, uint32_t total,
                        BlockIndex number, uint64_t owner, BlockKind kind)
{
    DiskBlockInfo info;
    CHECK(number < total);
    CHECK(owners[number] == 0);
    CHECK(disk_get_block(disk, number, &info));
    CHECK(info.kind == kind);
    CHECK(info.owner == owner);
    owners[number] = owner;
}

static void check_map(const Disk *disk, Allocation method, uint64_t block_bytes)
{
    CHECK(disk_check_invariants(disk));
    const DiskStats stats = disk_stats(disk);
    const uint64_t payload_per_block = method == ALLOCATION_LINKED
        ? block_bytes - 4
        : block_bytes;
    uint64_t *owners = calloc(stats.total_blocks, sizeof(*owners));
    CHECK(owners != NULL);
    uint32_t data = 0;
    uint32_t indices = 0;
    uint64_t payload = 0;

    for (size_t i = 0; i < disk_file_count(disk); ++i) {
        const DiskFile *file = disk_file_at(disk, i);
        CHECK(file != NULL && file->id != 0 && file->size_bytes != 0);
        CHECK((file->size_bytes - 1) / payload_per_block + 1 == file->data_blocks);
        payload += file->size_bytes;
        for (uint32_t logical = 0; logical < file->data_blocks; ++logical) {
            DiskAccess access;
            CHECK(disk_resolve(disk, i, logical * payload_per_block, &access));
            CHECK(access.logical_block == logical && access.offset == 0);
            claim_block(disk, owners, stats.total_blocks, access.physical_block,
                        file->id, BLOCK_DATA);
            ++data;
        }

        if (method == ALLOCATION_INDEXED) {
            BlockIndex index = file->first_block;
            const uint64_t fanout = block_bytes / 4 - 1;
            for (uint32_t group = 0; group < file->index_blocks; ++group) {
                claim_block(disk, owners, stats.total_blocks, index,
                            file->id, BLOCK_INDEX);
                DiskBlockInfo info;
                CHECK(disk_get_block(disk, index, &info));
                for (uint64_t slot = 0; slot < fanout; ++slot) {
                    const uint64_t logical = group * fanout + slot;
                    if (logical == file->data_blocks) {
                        break;
                    }
                    DiskAccess access;
                    BlockIndex target;
                    CHECK(disk_index_entry(disk, index, slot, &target));
                    CHECK(disk_resolve(disk, i, logical * payload_per_block, &access));
                    CHECK(target == access.physical_block);
                }
                index = info.next_block;
                ++indices;
            }
            CHECK(index == DISK_NO_BLOCK);
        } else {
            CHECK(file->index_blocks == 0);
        }
    }
    CHECK(disk_file_at(disk, disk_file_count(disk)) == NULL);

    uint32_t free_count = 0;
    uint32_t current_run = 0;
    uint32_t run_count = 0;
    uint32_t longest_run = 0;
    for (BlockIndex block = 0; block < stats.total_blocks; ++block) {
        DiskBlockInfo info;
        CHECK(disk_get_block(disk, block, &info));
        CHECK(info.owner == owners[block]);
        if (info.kind == BLOCK_FREE) {
            CHECK(owners[block] == 0 && info.next_block == DISK_NO_BLOCK);
            if (current_run == 0) {
                ++run_count;
            }
            ++current_run;
            ++free_count;
            if (current_run > longest_run) {
                longest_run = current_run;
            }
        } else {
            CHECK(owners[block] != 0);
            current_run = 0;
        }
    }
    free(owners);
    CHECK(stats.free_blocks == free_count);
    CHECK(stats.free_runs == run_count);
    CHECK(stats.largest_free_run == longest_run);
    CHECK(stats.data_blocks == data && stats.index_blocks == indices);
    CHECK(stats.used_blocks == data + indices);
    CHECK(stats.used_blocks + stats.free_blocks == stats.total_blocks);
    CHECK(stats.payload_bytes == payload);
    CHECK(stats.data_padding_bytes == data * payload_per_block - payload);
    if (method == ALLOCATION_CONTIGUOUS) {
        CHECK(stats.pointer_bytes == 0);
    } else {
        CHECK(stats.pointer_bytes == UINT64_C(4) * (data + indices));
    }
    const double fragmentation = free_count == 0
        ? 0.0
        : (double)(free_count - longest_run) / free_count;
    const double difference = stats.external_fragmentation - fragmentation;
    CHECK(difference > -0.000001 && difference < 0.000001);
}

static void test_requirements_and_boundaries(void)
{
    DiskRequirements size;
    CHECK(disk_payload_per_block(ALLOCATION_CONTIGUOUS, 1024) == 1024);
    CHECK(disk_payload_per_block(ALLOCATION_LINKED, 1024) == 1020);
    CHECK(disk_payload_per_block(ALLOCATION_INDEXED, 1024) == 1024);
    CHECK(disk_index_capacity(16) == 3);
    CHECK(disk_index_capacity(7) == 0);
    CHECK(disk_requirements(ALLOCATION_CONTIGUOUS, 1024, UINT64_MAX, &size));
    CHECK(size.data_blocks == UINT64_MAX / 1024 + 1 && size.index_blocks == 0);
    CHECK(disk_requirements(ALLOCATION_LINKED, 1024, 1020, &size));
    CHECK(size.data_blocks == 1 && size.index_blocks == 0);
    CHECK(disk_requirements(ALLOCATION_LINKED, 1024, 1024, &size));
    CHECK(size.data_blocks == 2 && size.index_blocks == 0);
    CHECK(disk_requirements(ALLOCATION_INDEXED, 16, 48, &size));
    CHECK(size.data_blocks == 3 && size.index_blocks == 1);
    CHECK(disk_requirements(ALLOCATION_INDEXED, 16, 49, &size));
    CHECK(size.data_blocks == 4 && size.index_blocks == 2);
    CHECK(!disk_requirements(ALLOCATION_LINKED, 4, 1, &size));
    CHECK(!disk_requirements(ALLOCATION_INDEXED, 7, 1, &size));
    CHECK(!disk_requirements(ALLOCATION_CONTIGUOUS, 8, 0, &size));
    CHECK(!disk_requirements((Allocation)0, 8, 1, &size));
    CHECK(disk_create(0, 8, ALLOCATION_CONTIGUOUS) == NULL);

    Disk *disk = disk_create(1, 16, ALLOCATION_CONTIGUOUS);
    CHECK(disk != NULL);
    DiskAccess access;
    DiskFile file;
    DiskBlockInfo block;
    CHECK(!disk_remove_file(disk, 0, &file));
    CHECK(!disk_resolve(disk, 0, 0, &access));
    CHECK(!disk_get_block(disk, 1, &block));
    CHECK(disk_add_file(disk, 0, &file) == DISK_INVALID);
    CHECK(disk_add_file(disk, UINT64_MAX, &file) == DISK_NO_SPACE);
    check_map(disk, ALLOCATION_CONTIGUOUS, 16);
    CHECK(disk_add_file(disk, 16, &file) == DISK_OK);
    CHECK(file.data_blocks == 1 && file.first_block == 0);
    CHECK(disk_add_file(disk, 1, &file) == DISK_NO_SPACE);
    check_access(disk, 0, 15, 0, 0, 15, 1);
    check_map(disk, ALLOCATION_CONTIGUOUS, 16);
    disk_destroy(disk);
}

static void test_contiguous_first_fit_and_access(void)
{
    Disk *disk = disk_create(8, 8, ALLOCATION_CONTIGUOUS);
    CHECK(disk != NULL);
    DiskFile first;
    DiskFile middle;
    DiskFile last;
    CHECK(disk_add_file(disk, 8, &first) == DISK_OK);
    CHECK(first.first_block == 0 && first.data_blocks == 1);
    CHECK(disk_add_file(disk, 17, &middle) == DISK_OK);
    CHECK(middle.first_block == 1 && middle.data_blocks == 3);
    CHECK(disk_add_file(disk, 7, &last) == DISK_OK);
    CHECK(last.first_block == 4 && last.data_blocks == 1);
    check_access(disk, 1, 0, 0, 1, 0, 1);
    check_access(disk, 1, 15, 1, 2, 7, 1);
    check_access(disk, 1, 16, 2, 3, 0, 1);
    DiskAccess access;
    CHECK(!disk_resolve(disk, 1, 17, &access));
    CHECK(!disk_resolve(disk, 1, UINT64_MAX, &access));
    check_map(disk, ALLOCATION_CONTIGUOUS, 8);

    DiskFile removed;
    CHECK(disk_remove_file(disk, 1, &removed));
    CHECK(removed.id == middle.id && removed.data_blocks == 3);
    CHECK(disk_file_at(disk, 1)->id == last.id);
    DiskFile reused;
    CHECK(disk_add_file(disk, 16, &reused) == DISK_OK);
    CHECK(reused.id > last.id && reused.first_block == 1 && reused.data_blocks == 2);
    check_map(disk, ALLOCATION_CONTIGUOUS, 8);
    disk_destroy(disk);
}

static void test_contiguous_fragmentation_and_no_space(void)
{
    Disk *disk = disk_create(10, 8, ALLOCATION_CONTIGUOUS);
    CHECK(disk != NULL);
    DiskFile file;
    for (size_t i = 0; i < 5; ++i) {
        CHECK(disk_add_file(disk, 16, &file) == DISK_OK);
        CHECK(file.first_block == 2 * i);
    }
    CHECK(disk_add_file(disk, 8, &file) == DISK_NO_SPACE);
    CHECK(disk_stats(disk).external_fragmentation == 0.0);
    CHECK(disk_remove_file(disk, 1, &file) && file.first_block == 2);
    CHECK(disk_remove_file(disk, 3, &file) && file.first_block == 6);
    const DiskStats fragmented = disk_stats(disk);
    CHECK(fragmented.free_blocks == 4 && fragmented.largest_free_run == 2);
    CHECK(fragmented.free_runs == 2 && fragmented.external_fragmentation == 0.5);
    CHECK(disk_add_file(disk, 24, &file) == DISK_FRAGMENTED);
    CHECK(disk_add_file(disk, 40, &file) == DISK_NO_SPACE);
    CHECK(disk_file_count(disk) == 3);
    CHECK(disk_stats(disk).free_blocks == 4);
    check_map(disk, ALLOCATION_CONTIGUOUS, 8);
    CHECK(disk_add_file(disk, 16, &file) == DISK_OK && file.first_block == 2);
    check_map(disk, ALLOCATION_CONTIGUOUS, 8);
    disk_destroy(disk);
}

static void test_linked_chain_and_pointer_overhead(void)
{
    Disk *disk = disk_create(10, 8, ALLOCATION_LINKED);
    CHECK(disk != NULL);
    DiskFile file;
    CHECK(disk_add_file(disk, 8, &file) == DISK_OK && file.data_blocks == 2);
    CHECK(disk_add_file(disk, 4, &file) == DISK_OK && file.data_blocks == 1);
    CHECK(disk_add_file(disk, 8, &file) == DISK_OK && file.first_block == 3);
    CHECK(disk_remove_file(disk, 0, &file) && file.first_block == 0);
    CHECK(disk_add_file(disk, 13, &file) == DISK_OK && file.data_blocks == 4);

    const BlockIndex physical[] = {0, 1, 5, 6};
    for (size_t i = 0; i < sizeof(physical) / sizeof(*physical); ++i) {
        const BlockIndex next = i + 1 == sizeof(physical) / sizeof(*physical)
            ? DISK_NO_BLOCK
            : physical[i + 1];
        DiskBlockInfo block;
        CHECK(disk_get_block(disk, physical[i], &block));
        CHECK(block.next_block == next && block.owner == file.id);
        check_access(disk, 2, 4 * i, (uint32_t)i, physical[i], 0, (uint32_t)i + 1);
    }
    check_access(disk, 2, 7, 1, 1, 3, 2);
    DiskAccess access;
    CHECK(!disk_resolve(disk, 2, 13, &access));
    const DiskStats stats = disk_stats(disk);
    CHECK(stats.pointer_bytes == 28 && stats.data_padding_bytes == 3);
    CHECK(disk_add_file(disk, 13, &file) == DISK_NO_SPACE);
    check_map(disk, ALLOCATION_LINKED, 8);
    CHECK(disk_remove_file(disk, 2, &file));
    CHECK(disk_stats(disk).used_blocks == 3);
    CHECK(disk_add_file(disk, 12, &file) == DISK_OK && file.first_block == 0);
    check_map(disk, ALLOCATION_LINKED, 8);
    disk_destroy(disk);
}

static void test_indexed_chain_and_metadata(void)
{
    Disk *disk = disk_create(18, 16, ALLOCATION_INDEXED);
    CHECK(disk != NULL);
    DiskFile file;
    CHECK(disk_add_file(disk, 1, &file) == DISK_OK);
    CHECK(file.index_blocks == 1 && file.data_blocks == 1 && file.first_block == 0);
    CHECK(disk_add_file(disk, 32, &file) == DISK_OK);
    CHECK(file.index_blocks == 1 && file.data_blocks == 2 && file.first_block == 2);
    CHECK(disk_remove_file(disk, 0, &file) && file.first_block == 0);
    CHECK(disk_add_file(disk, 100, &file) == DISK_OK);
    CHECK(file.index_blocks == 3 && file.data_blocks == 7 && file.first_block == 0);

    const BlockIndex expected_data[] = {1, 5, 6, 8, 9, 10, 12};
    const BlockIndex expected_indices[] = {0, 7, 11};
    for (uint32_t i = 0; i < 7; ++i) {
        const uint32_t group = i / 3;
        BlockIndex entry;
        CHECK(disk_index_entry(disk, expected_indices[group], i % 3, &entry));
        CHECK(entry == expected_data[i]);
        check_access(disk, 1, 16 * i, i, expected_data[i], 0, group + 2);
    }
    DiskBlockInfo info;
    CHECK(disk_get_block(disk, 0, &info) && info.next_block == 7);
    CHECK(disk_get_block(disk, 7, &info) && info.next_block == 11);
    CHECK(disk_get_block(disk, 11, &info) && info.next_block == DISK_NO_BLOCK);
    check_access(disk, 1, 99, 6, 12, 3, 4);
    DiskAccess access;
    CHECK(!disk_resolve(disk, 1, 100, &access));
    BlockIndex entry;
    CHECK(!disk_index_entry(disk, 1, 0, &entry));
    CHECK(!disk_index_entry(disk, 0, 3, &entry));
    const DiskStats stats = disk_stats(disk);
    CHECK(stats.pointer_bytes == 52 && stats.data_padding_bytes == 12);
    CHECK(stats.data_blocks == 9 && stats.index_blocks == 4);
    check_map(disk, ALLOCATION_INDEXED, 16);
    CHECK(disk_remove_file(disk, 1, &file));
    CHECK(disk_stats(disk).index_blocks == 1 && disk_stats(disk).used_blocks == 3);
    CHECK(disk_add_file(disk, 1, &file) == DISK_OK && file.first_block == 0);
    check_map(disk, ALLOCATION_INDEXED, 16);
    disk_destroy(disk);

    disk = disk_create(3, 16, ALLOCATION_INDEXED);
    CHECK(disk != NULL);
    CHECK(disk_add_file(disk, 33, &file) == DISK_NO_SPACE);
    CHECK(disk_add_file(disk, 32, &file) == DISK_OK);
    CHECK(disk_add_file(disk, 1, &file) == DISK_NO_SPACE);
    check_map(disk, ALLOCATION_INDEXED, 16);
    CHECK(disk_remove_file(disk, 0, &file));
    CHECK(disk_stats(disk).free_blocks == 3);
    check_map(disk, ALLOCATION_INDEXED, 16);
    disk_destroy(disk);
}

static void test_many_allocations_and_releases(void)
{
    const Allocation methods[] = {
        ALLOCATION_CONTIGUOUS, ALLOCATION_LINKED, ALLOCATION_INDEXED
    };
    for (size_t method = 0; method < sizeof(methods) / sizeof(*methods); ++method) {
        Disk *disk = disk_create(5000, 64, methods[method]);
        CHECK(disk != NULL);
        DiskFile file;
        for (uint64_t i = 1; i <= 256; ++i) {
            CHECK(disk_add_file(disk, i, &file) == DISK_OK);
            CHECK(file.id == i);
        }
        for (size_t i = 0; i < 128; ++i) {
            CHECK(disk_remove_file(disk, i, &file));
        }
        CHECK(disk_add_file(disk, 120000, &file) == DISK_OK);
        CHECK(file.id > 256);
        CHECK(disk_file_count(disk) == 129);
        check_map(disk, methods[method], 64);
        while (disk_file_count(disk) != 0) {
            CHECK(disk_remove_file(disk, disk_file_count(disk) - 1, &file));
        }
        const DiskStats stats = disk_stats(disk);
        CHECK(stats.free_blocks == 5000 && stats.largest_free_run == 5000);
        CHECK(stats.used_blocks == 0 && stats.payload_bytes == 0);
        check_map(disk, methods[method], 64);
        disk_destroy(disk);
    }
}

int main(void)
{
    test_requirements_and_boundaries();
    test_contiguous_first_fit_and_access();
    test_contiguous_fragmentation_and_no_space();
    test_linked_chain_and_pointer_overhead();
    test_indexed_chain_and_metadata();
    test_many_allocations_and_releases();
    puts("6 grupos de pruebas de disco aprobados");
    return EXIT_SUCCESS;
}
