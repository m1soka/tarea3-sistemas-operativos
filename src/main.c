#include "config.h"
#include "simulator.h"

#include <stdio.h>
#include <stdlib.h>

int main(int argc, char *argv[])
{
    Config config;
    ConfigResult result;

    /* Make each event visible immediately, including demos fed from a pipe. */
    setvbuf(stdout, NULL, _IOLBF, 0);
    result = config_read(argc, argv, &config);
    if (result == CONFIG_HELP) {
        return EXIT_SUCCESS;
    }
    if (result != CONFIG_OK) {
        return EXIT_FAILURE;
    }
    return simulator_run(&config);
}
