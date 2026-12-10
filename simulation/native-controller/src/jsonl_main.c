#include "simulator.h"

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int jsonl_console_run(simulator_t *simulator);

static bool parse_float_argument(
    const char *text,
    float *value
)
{
    if (text == NULL || value == NULL || text[0] == '\0') {
        return false;
    }

    char *end = NULL;
    errno = 0;

    const float parsed = strtof(text, &end);

    if (errno == ERANGE ||
        end == text ||
        *end != '\0' ||
        !isfinite(parsed)) {
        return false;
    }

    *value = parsed;
    return true;
}

static bool parse_startup_arguments(
    int argc,
    char *argv[],
    float *target_temperature_c,
    thermostat_mode_t *initial_mode
)
{
    if (argv == NULL ||
        target_temperature_c == NULL ||
        initial_mode == NULL) {
        return false;
    }

    bool target_seen = false;
    bool mode_seen = false;

    for (int index = 1; index < argc; index++) {
        const char *argument = argv[index];

        if (strcmp(argument, "--initial-target-temperature") == 0) {
            if (target_seen || index + 1 >= argc) {
                return false;
            }

            if (!parse_float_argument(
                    argv[index + 1],
                    target_temperature_c
                )) {
                return false;
            }

            target_seen = true;
            index++;
            continue;
        }

        if (strcmp(argument, "--initial-mode") == 0) {
            if (mode_seen || index + 1 >= argc) {
                return false;
            }

            const char *mode_argument = argv[index + 1];

            if (strcmp(mode_argument, "AUTO") == 0) {
                *initial_mode = THERMOSTAT_MODE_AUTO;
            } else if (strcmp(mode_argument, "MANUAL") == 0) {
                *initial_mode = THERMOSTAT_MODE_MANUAL;
            } else {
                return false;
            }

            mode_seen = true;
            index++;
            continue;
        }

        return false;
    }

    return true;
}

static void print_usage(const char *program_name)
{
    fprintf(
        stderr,
        "Uso: %s "
        "[--initial-target-temperature <celsius>] "
        "[--initial-mode AUTO|MANUAL]\n",
        program_name
    );
}

int main(int argc, char *argv[])
{
    simulator_t simulator;

    float target_temperature_c =
        SIMULATOR_DEFAULT_TARGET_TEMPERATURE_C;

    thermostat_mode_t initial_mode = THERMOSTAT_MODE_AUTO;

    setvbuf(stdout, NULL, _IOLBF, 0);

    if (!parse_startup_arguments(
            argc,
            argv,
            &target_temperature_c,
            &initial_mode
        )) {
        fprintf(stderr, "Error: argumentos de inicio invalidos.\n");
        print_usage(argv[0]);
        return EXIT_FAILURE;
    }

    if (!simulator_init_with_config(
            &simulator,
            target_temperature_c,
            initial_mode
        )) {
        fprintf(stderr, "Error al inicializar CTRL-HL01.\n");
        return EXIT_FAILURE;
    }

    return jsonl_console_run(&simulator);
}
