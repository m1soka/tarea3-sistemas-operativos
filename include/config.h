#ifndef CONFIG_H
#define CONFIG_H

#include <stdbool.h>
#include <stdint.h>

#include "disk.h"

#define CONFIG_MAX_BLOCKS UINT32_C(1000000)
#define BYTES_PER_KB UINT64_C(1024)

typedef struct {
    uint64_t disk_mb;
    uint64_t block_kb;
    uint64_t min_file_kb;
    uint64_t max_file_kb;
    uint64_t block_bytes;
    uint64_t unused_bytes;
    uint64_t seed;
    uint32_t total_blocks;
    Allocation allocation;
    bool fast;
} Config;

typedef enum {
    CONFIG_OK,
    CONFIG_HELP,
    CONFIG_ERROR
} ConfigResult;

/* Lee opciones por argv y las cinco dimensiones de la simulación por stdin. */
ConfigResult config_read(int argc, char *argv[], Config *config);

#endif
