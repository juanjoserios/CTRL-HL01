#include "simulator.h"

#include <stdio.h>
#include <stdlib.h>

int jsonl_console_run(simulator_t *simulator);

int main(void)
{
    simulator_t simulator;

    setvbuf(stdout, NULL, _IOLBF, 0);

    if (!simulator_init(&simulator)) {
        fprintf(stderr, "Error al inicializar CTRL-HL01.\n");
        return EXIT_FAILURE;
    }

    return jsonl_console_run(&simulator);
}
