#include "simulator.h"
#include "disk.h"

#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum {
    CREATE_PERIOD = 2,
    MAINTENANCE_PERIOD = 5,
    WARMUP = 30,
    TABLE_PREVIEW = 10,
    MAP_PREVIEW = 64,
    BLOCK_PREVIEW = 12
};

typedef struct {
    const Config *config;
    Disk *disk;
    uint64_t random_state;
    uint64_t created;
    uint64_t deleted;
    uint64_t access_events;
    uint64_t block_reads;
    double peak_fragmentation;
} Simulation;

static uint64_t next_random(uint64_t *state)
{
    /* SplitMix64 uses unsigned arithmetic and deliberately wraps at 64 bits. */
    uint64_t bits = (*state += UINT64_C(0x9e3779b97f4a7c15));
    bits = (bits ^ (bits >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
    bits = (bits ^ (bits >> 27)) * UINT64_C(0x94d049bb133111eb);
    return bits ^ (bits >> 31);
}

static uint64_t random_below(Simulation *simulation, uint64_t limit)
{
    /* Discard the excess so every residue has the same probability. */
    uint64_t threshold = (UINT64_C(0) - limit) % limit;
    uint64_t sample;

    do {
        sample = next_random(&simulation->random_state);
    } while (sample < threshold);
    return sample % limit;
}

static int wait_for_event(struct timespec start, uint64_t event_seconds)
{
    /* At most one million files can coexist. Even if every deletion
       succeeds, creations outnumber them and bound the runtime. */
    struct timespec deadline = start;
    int result;

    deadline.tv_sec += (time_t)event_seconds;
    do {
        result = clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &deadline, NULL);
    } while (result == EINTR);
    return result;
}

static void show_assignment(const Simulation *simulation, const DiskFile *file)
{
    const Config *config = simulation->config;
    BlockIndex block = file->first_block;
    uint32_t shown = file->data_blocks < BLOCK_PREVIEW
                         ? file->data_blocks : BLOCK_PREVIEW;

    fputs("  Ubicacion: ", stdout);
    if (config->allocation == ALLOCATION_CONTIGUOUS) {
        printf("datos [%" PRIu32 "..%" PRIu32 "]\n", block,
               block + file->data_blocks - 1);
        return;
    }
    if (config->allocation == ALLOCATION_LINKED) {
        fputs("cadena ", stdout);
        for (uint32_t i = 0; i < shown; ++i) {
            DiskBlockInfo info;
            printf("%" PRIu32 " -> ", block);
            if (!disk_get_block(simulation->disk, block, &info)) {
                break;
            }
            block = info.next_block;
        }
        puts(shown == file->data_blocks ? "fin" : "...");
        return;
    }

    uint64_t capacity = disk_index_capacity(config->block_bytes);
    uint64_t slot = 0;
    for (uint32_t i = 0; i < shown; ++i) {
        BlockIndex data_block;
        if (slot == 0) {
            printf("%sI%" PRIu32 " -> [", i == 0 ? "" : " | ", block);
        } else {
            fputs(", ", stdout);
        }
        if (!disk_index_entry(simulation->disk, block, slot, &data_block)) {
            break;
        }
        printf("%" PRIu32, data_block);
        ++slot;
        if (slot == capacity || i + 1 == shown) {
            fputc(']', stdout);
        }
        if (slot == capacity && i + 1 < shown) {
            DiskBlockInfo info;
            if (!disk_get_block(simulation->disk, block, &info)) {
                break;
            }
            block = info.next_block;
            slot = 0;
        }
    }
    puts(shown < file->data_blocks ? " ..." : "");
}

static void show_status(Simulation *simulation)
{
    DiskStats stats = disk_stats(simulation->disk);
    size_t count = disk_file_count(simulation->disk);
    size_t shown = count < TABLE_PREVIEW ? count : TABLE_PREVIEW;
    uint32_t blocks_shown = stats.total_blocks < MAP_PREVIEW
                                ? stats.total_blocks : MAP_PREVIEW;

    if (stats.external_fragmentation > simulation->peak_fragmentation) {
        simulation->peak_fragmentation = stats.external_fragmentation;
    }
    printf("  Disco: usados=%" PRIu32 " libres=%" PRIu32
           " tramos_libres=%" PRIu32 " mayor_tramo=%" PRIu32
           " frag_ext=%.2f%%\n",
           stats.used_blocks, stats.free_blocks, stats.free_runs,
           stats.largest_free_run, 100.0 * stats.external_fragmentation);
    fputs("  Mapa (. libre, D datos, I indice): ", stdout);
    for (uint32_t i = 0; i < blocks_shown; ++i) {
        DiskBlockInfo block;
        if (disk_get_block(simulation->disk, i, &block)) {
            const char symbols[] = ".DI";
            printf("%" PRIu32 "%c%s", i, symbols[block.kind],
                   i + 1 < blocks_shown ? " " : "");
        }
    }
    puts(blocks_shown < stats.total_blocks ? " ..." : "");
    fputs("  Archivos [id:inicio/datos/indices]:", stdout);
    for (size_t i = 0; i < shown; ++i) {
        const DiskFile *file = disk_file_at(simulation->disk, i);
        printf(" %" PRIu64 ":%" PRIu32 "/%" PRIu32 "/%" PRIu32,
               file->id, file->first_block, file->data_blocks, file->index_blocks);
    }
    puts(shown < count ? " ..." : count == 0 ? " (vacio)" : "");
}

static DiskResult create_file(Simulation *simulation, uint64_t now)
{
    const Config *config = simulation->config;
    uint64_t range = config->max_file_kb - config->min_file_kb + 1;
    uint64_t size = (config->min_file_kb + random_below(simulation, range)) * BYTES_PER_KB;
    DiskFile file;
    DiskResult result = disk_add_file(simulation->disk, size, &file);

    if (result != DISK_OK) {
        DiskRequirements needed;
        DiskStats stats = disk_stats(simulation->disk);
        const char *reason = "error interno de asignacion";

        if (result == DISK_NO_SPACE) {
            reason = "espacio insuficiente";
        } else if (result == DISK_FRAGMENTED) {
            reason = "fragmentacion externa";
        } else if (result == DISK_NO_MEMORY) {
            reason = "memoria insuficiente del simulador";
        }
        printf("[t=%" PRIu64 "s] FIN motivo=%s tamano=%" PRIu64 " B",
               now, reason, size);
        if (disk_requirements(config->allocation, config->block_bytes, size, &needed)) {
            printf(" requeridos=%" PRIu64, needed.data_blocks + needed.index_blocks);
        }
        printf(" libres=%" PRIu32 " mayor_tramo=%" PRIu32 "\n",
               stats.free_blocks, stats.largest_free_run);
        return result;
    }

    ++simulation->created;
    printf("[t=%" PRIu64 "s] CREACION archivo=%" PRIu64 " tamano=%" PRIu64
           " B datos=%" PRIu32 " indices=%" PRIu32 "\n",
           now, file.id, size, file.data_blocks, file.index_blocks);
    show_assignment(simulation, &file);
    show_status(simulation);
    return DISK_OK;
}

static bool delete_file(Simulation *simulation, uint64_t now)
{
    size_t count = disk_file_count(simulation->disk);
    DiskFile removed;

    if (count == 0) {
        printf("[t=%" PRIu64 "s] ELIMINACION sin archivos\n", now);
        return true;
    }
    size_t selected = (size_t)random_below(simulation, count);
    if (!disk_remove_file(simulation->disk, selected, &removed)) {
        fputs("No se pudo liberar el archivo seleccionado.\n", stderr);
        return false;
    }
    ++simulation->deleted;
    printf("[t=%" PRIu64 "s] ELIMINACION archivo=%" PRIu64 " liberados=%" PRIu32
           " inicio=%" PRIu32 " datos=%" PRIu32 " indices=%" PRIu32 "\n",
           now, removed.id, removed.data_blocks + removed.index_blocks,
           removed.first_block, removed.data_blocks, removed.index_blocks);
    show_status(simulation);
    return true;
}

static bool access_file(Simulation *simulation, uint64_t now)
{
    size_t count = disk_file_count(simulation->disk);
    DiskAccess access;

    if (count == 0) {
        printf("[t=%" PRIu64 "s] ACCESO sin archivos\n", now);
        return true;
    }
    size_t selected = (size_t)random_below(simulation, count);
    const DiskFile *file = disk_file_at(simulation->disk, selected);
    uint64_t position = random_below(simulation, file->size_bytes);
    if (!disk_resolve(simulation->disk, selected, position, &access)) {
        fputs("No se pudo localizar la posicion del archivo seleccionado.\n", stderr);
        return false;
    }
    ++simulation->access_events;
    simulation->block_reads += access.accesses;
    printf("[t=%" PRIu64 "s] ACCESO archivo=%" PRIu64 " tamano=%" PRIu64
           " B posicion=%" PRIu64 " B logico=%" PRIu32 " fisico=%" PRIu32
           " desplazamiento=%" PRIu64 " B accesos=%" PRIu32 " mecanismo=%s\n",
           now, file->id, file->size_bytes, position, access.logical_block,
           access.physical_block, access.offset, access.accesses,
           allocation_name(simulation->config->allocation));
    return true;
}

static void show_configuration(const Config *config)
{
    printf("\nSIMULACION | %s | semilla=%" PRIu64 "\n",
           allocation_name(config->allocation), config->seed);
    printf("Disco: %" PRIu64 " MB | Bloque: %" PRIu64 " KB | Bloques: %" PRIu32
           " | Resto fuera de bloques: %" PRIu64 " B\n",
           config->disk_mb, config->block_kb, config->total_blocks, config->unused_bytes);
    printf("Rango de archivos: %" PRIu64 "..%" PRIu64 " KB\n",
           config->min_file_kb, config->max_file_kb);
    printf("Calendario: creacion cada %d s, eliminacion y acceso desde t=%d s cada %d s.\n",
           CREATE_PERIOD, WARMUP + MAINTENANCE_PERIOD, MAINTENANCE_PERIOD);
}

static void show_summary(const Simulation *simulation, uint64_t now, const char *reason)
{
    const Config *config = simulation->config;
    DiskStats stats = disk_stats(simulation->disk);
    double average = simulation->access_events == 0 ? 0.0
                        : (double)simulation->block_reads / (double)simulation->access_events;

    puts("\nESTADISTICAS FINALES");
    printf("Motivo de finalizacion: %s\nTiempo simulado: %" PRIu64 " s\n", reason, now);
    printf("Disco: %" PRIu64 " MB | Bloque: %" PRIu64 " KB | Mecanismo: %s\n",
           config->disk_mb, config->block_kb, allocation_name(config->allocation));
    printf("Bloques totales: %" PRIu32 "\nBloques ocupados: %" PRIu32
           "\nBloques libres: %" PRIu32 "\n",
           stats.total_blocks, stats.used_blocks, stats.free_blocks);
    printf("Bloques de datos: %" PRIu32 "\nBloques indice: %" PRIu32 "\n",
           stats.data_blocks, stats.index_blocks);
    printf("Utilizacion del disco: %.2f%%\n",
           100.0 * stats.used_blocks / stats.total_blocks);
    printf("Archivos creados: %" PRIu64 "\nArchivos eliminados: %" PRIu64
           "\nArchivos existentes: %zu\n",
           simulation->created, simulation->deleted, disk_file_count(simulation->disk));
    printf("Fragmentacion externa final: %.2f%% | Mayor observada: %.2f%%"
           " | Mayor tramo libre final: %" PRIu32 "\n",
           100.0 * stats.external_fragmentation,
           100.0 * simulation->peak_fragmentation, stats.largest_free_run);
    printf("Datos utiles: %" PRIu64 " B | Punteros reservados: %" PRIu64
           " B | Holgura en datos: %" PRIu64 " B | Resto fuera de bloques: %" PRIu64 " B\n",
           stats.payload_bytes, stats.pointer_bytes, stats.data_padding_bytes, config->unused_bytes);
    printf("Accesos simulados: %" PRIu64 "\nLecturas de bloques: %" PRIu64
           "\nPromedio de accesos: %.2f\n",
           simulation->access_events, simulation->block_reads, average);
}

int simulator_run(const Config *config)
{
    Simulation simulation = { .config = config, .random_state = config->seed };
    struct timespec start = {0};
    uint64_t next_create = CREATE_PERIOD;
    uint64_t next_maintenance = WARMUP + MAINTENANCE_PERIOD;
    uint64_t now;
    const char *reason = "error durante la simulacion";
    int exit_status = EXIT_FAILURE;

    simulation.disk = disk_create(config->total_blocks, config->block_bytes, config->allocation);
    if (simulation.disk == NULL) {
        fputs("No se pudo iniciar el disco simulado.\n", stderr);
        return EXIT_FAILURE;
    }
    show_configuration(config);
    if (!config->fast && clock_gettime(CLOCK_MONOTONIC, &start) != 0) {
        perror("clock_gettime");
        disk_destroy(simulation.disk);
        return EXIT_FAILURE;
    }

    for (;;) {
        now = next_create < next_maintenance ? next_create : next_maintenance;
        if (!config->fast) {
            int error = wait_for_event(start, now);
            if (error != 0) {
                fprintf(stderr, "Error de reloj: %s\n", strerror(error));
                break;
            }
        }

        bool maintenance_due = now == next_maintenance;
        if (maintenance_due && !delete_file(&simulation, now)) {
            break;
        }
        if (now == next_create) {
            DiskResult result = create_file(&simulation, now);
            if (result != DISK_OK) {
                if (result == DISK_NO_SPACE || result == DISK_FRAGMENTED) {
                    reason = result == DISK_NO_SPACE ? "espacio insuficiente" : "fragmentacion externa";
                    exit_status = EXIT_SUCCESS;
                } else if (result == DISK_NO_MEMORY) {
                    reason = "memoria insuficiente del simulador";
                }
                break;
            }
            next_create += CREATE_PERIOD;
        }
        if (maintenance_due) {
            if (!access_file(&simulation, now)) {
                break;
            }
            next_maintenance += MAINTENANCE_PERIOD;
        }
    }

    show_summary(&simulation, now, reason);
    disk_destroy(simulation.disk);
    return exit_status;
}
