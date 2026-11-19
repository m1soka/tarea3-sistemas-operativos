#include "config.h"

#include <ctype.h>
#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define BYTES_PER_MB (BYTES_PER_KB * BYTES_PER_KB)

static bool decimal_digit(unsigned char character)
{
    return character >= '0' && character <= '9';
}

static bool parse_decimal(const char *text, uint64_t *out)
{
    const unsigned char *cursor = (const unsigned char *)text;
    uint64_t value = 0;

    while (isspace(*cursor)) {
        ++cursor;
    }
    if (!decimal_digit(*cursor)) {
        return false;
    }
    while (decimal_digit(*cursor)) {
        unsigned int digit = (unsigned int)(*cursor - '0');
        if (value > (UINT64_MAX - digit) / 10) {
            return false;
        }
        value = value * 10 + digit;
        ++cursor;
    }
    while (isspace(*cursor)) {
        ++cursor;
    }
    if (*cursor != '\0') {
        return false;
    }
    *out = value;
    return true;
}

static bool read_line(char *line, size_t capacity)
{
    size_t length = 0;
    int character;

    while ((character = getchar()) != '\n' && character != EOF) {
        if (character == '\0' || length == capacity - 1) {
            return false;
        }
        line[length++] = (char)character;
    }
    line[length] = '\0';
    return !ferror(stdin) && (character == '\n' || length != 0);
}

static bool prompt_positive(const char *prompt, uint64_t *value)
{
    char line[128];

    puts(prompt);
    fflush(stdout);
    if (!read_line(line, sizeof(line)) || !parse_decimal(line, value) || *value == 0) {
        fprintf(stderr, "Error de entrada en «%s». Ingrese un entero decimal positivo.\n",
                prompt);
        return false;
    }
    return true;
}

static void print_help(void)
{
    puts("Uso: ./simulador [--seed N] [--fast]\n"
         "Ingrese cinco enteros en líneas separadas por la entrada estándar.\n"
         "Disco en MB, bloque en KB, mecanismo (1=contigua, 2=enlazada, 3=indexada),\n"
         "tamaño mínimo de archivo en KB y tamaño máximo en KB.\n"
         "  --seed N  Semilla decimal de 64 bits para repetir la simulación.\n"
         "  --fast    Ejecuta el mismo calendario sin esperas, solo para pruebas.\n"
         "  --help    Muestra esta ayuda.");
}

static bool read_options(int argc, char *argv[], Config *config, bool *seed_given)
{
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--fast") == 0 && !config->fast) {
            config->fast = true;
        } else if (strcmp(argv[i], "--seed") == 0 && !*seed_given) {
            if (++i == argc || !parse_decimal(argv[i], &config->seed)) {
                fputs("Error de semilla. Use un entero decimal entre 0 y 18446744073709551615.\n",
                      stderr);
                return false;
            }
            *seed_given = true;
        } else {
            fprintf(stderr, "Error de opción «%s». Consulte ./simulador --help.\n", argv[i]);
            return false;
        }
    }
    return true;
}

static bool validate_dimensions(Config *config)
{
    if (config->min_file_kb > config->max_file_kb) {
        fputs("Error de rango. El mínimo debe ser menor o igual al máximo.\n", stderr);
        return false;
    }
    if (config->disk_mb > UINT64_MAX / BYTES_PER_MB ||
        config->block_kb > UINT64_MAX / BYTES_PER_KB ||
        config->max_file_kb > UINT64_MAX / BYTES_PER_KB) {
        fputs("Error de tamaño. La conversión a bytes excede el rango de 64 bits.\n", stderr);
        return false;
    }

    uint64_t disk_bytes = config->disk_mb * BYTES_PER_MB;
    config->block_bytes = config->block_kb * BYTES_PER_KB;

    uint64_t blocks = disk_bytes / config->block_bytes;
    if (blocks == 0 || (config->allocation == ALLOCATION_INDEXED && blocks == 1)) {
        fputs("Error de geometría. El disco necesita al menos un bloque completo,\n"
              "o dos bloques para asignación indexada (índice y datos).\n", stderr);
        return false;
    }
    if (blocks > CONFIG_MAX_BLOCKS) {
        fprintf(stderr, "Error de geometría. El límite de simulación es de %" PRIu32 " bloques.\n",
                CONFIG_MAX_BLOCKS);
        return false;
    }
    config->total_blocks = (uint32_t)blocks;
    config->unused_bytes = disk_bytes % config->block_bytes;
    return true;
}

ConfigResult config_read(int argc, char *argv[], Config *config)
{
    *config = (Config){0};
    if (argc == 2 && strcmp(argv[1], "--help") == 0) {
        print_help();
        return CONFIG_HELP;
    }

    bool seed_given = false;
    if (!read_options(argc, argv, config, &seed_given)) {
        return CONFIG_ERROR;
    }

    uint64_t mechanism;
    if (!prompt_positive("Tamaño del disco (MB)", &config->disk_mb) ||
        !prompt_positive("Tamaño de bloque (KB)", &config->block_kb) ||
        !prompt_positive("Mecanismo de asignación (1=contigua, 2=enlazada, 3=indexada)", &mechanism)) {
        return CONFIG_ERROR;
    }
    if (mechanism < ALLOCATION_CONTIGUOUS || mechanism > ALLOCATION_INDEXED) {
        fputs("Error de mecanismo. Seleccione 1, 2 o 3.\n", stderr);
        return CONFIG_ERROR;
    }
    config->allocation = (Allocation)mechanism;

    if (!prompt_positive("Tamaño mínimo de archivo (KB)", &config->min_file_kb) ||
        !prompt_positive("Tamaño máximo de archivo (KB)", &config->max_file_kb) ||
        !validate_dimensions(config)) {
        return CONFIG_ERROR;
    }

    if (!seed_given) {
        struct timespec now;
        if (clock_gettime(CLOCK_REALTIME, &now) != 0) {
            perror("Error al obtener la semilla del reloj");
            return CONFIG_ERROR;
        }
        config->seed = ((uint64_t)now.tv_sec << 32) ^ (uint64_t)now.tv_nsec ^ (uint64_t)getpid();
    }
    return CONFIG_OK;
}
