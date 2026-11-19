#ifndef DISK_H
#define DISK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define DISK_POINTER_BYTES UINT64_C(4)
#define DISK_NO_BLOCK UINT32_MAX

typedef enum {
    ALLOCATION_CONTIGUOUS = 1,
    ALLOCATION_LINKED,
    ALLOCATION_INDEXED
} Allocation;

typedef uint32_t BlockIndex;

typedef enum {
    BLOCK_FREE,
    BLOCK_DATA,
    BLOCK_INDEX
} BlockKind;

typedef enum {
    DISK_OK,
    DISK_NO_SPACE,
    DISK_FRAGMENTED,
    DISK_INVALID,
    DISK_NO_MEMORY
} DiskResult;

typedef struct Disk Disk;

typedef struct {
    uint64_t id;
    uint64_t size_bytes;
    BlockIndex first_block;
    uint32_t data_blocks;
    uint32_t index_blocks;
} DiskFile;

typedef struct {
    uint64_t data_blocks;
    uint64_t index_blocks;
} DiskRequirements;

typedef struct {
    uint64_t owner;
    BlockKind kind;
    BlockIndex next_block;
} DiskBlockInfo;

typedef struct {
    uint32_t logical_block;
    BlockIndex physical_block;
    uint64_t offset;
    uint32_t accesses;
} DiskAccess;

typedef struct {
    uint32_t total_blocks;
    uint32_t used_blocks;
    uint32_t free_blocks;
    uint32_t data_blocks;
    uint32_t index_blocks;
    uint32_t free_runs;
    uint32_t largest_free_run;
    uint64_t payload_bytes;
    uint64_t pointer_bytes;
    uint64_t data_padding_bytes;
    /* Fraction of free blocks outside the largest free run, or zero if full. */
    double external_fragmentation;
} DiskStats;

const char *allocation_name(Allocation method);
uint64_t disk_payload_per_block(Allocation method, uint64_t block_bytes);
uint64_t disk_index_capacity(uint64_t block_bytes);
bool disk_requirements(Allocation method, uint64_t block_bytes,
                       uint64_t file_bytes, DiskRequirements *requirements);

Disk *disk_create(uint32_t block_count, uint64_t block_bytes, Allocation method);
void disk_destroy(Disk *disk);
DiskResult disk_add_file(Disk *disk, uint64_t size_bytes, DiskFile *file);
bool disk_remove_file(Disk *disk, size_t file_index, DiskFile *removed);
size_t disk_file_count(const Disk *disk);
/* The returned address may be invalidated by adding or removing a file. */
const DiskFile *disk_file_at(const Disk *disk, size_t file_index);
bool disk_resolve(const Disk *disk, size_t file_index, uint64_t position,
                  DiskAccess *access);
bool disk_get_block(const Disk *disk, BlockIndex index, DiskBlockInfo *info);
bool disk_index_entry(const Disk *disk, BlockIndex index, uint64_t slot,
                      BlockIndex *data_block);
DiskStats disk_stats(const Disk *disk);
bool disk_check_invariants(const Disk *disk);

#endif
