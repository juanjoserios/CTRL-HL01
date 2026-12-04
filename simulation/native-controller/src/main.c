#include "simulator.h"

#include <stdio.h>
#include <stdlib.h>

int console_run(simulator_t *simulator);

int main(void)
{
    simulator_t simulator;

    if (!simulator_init(&simulator)) {
        fprintf(stderr, "Error: no se pudo inicializar CTRL-HL01.\n");
        return EXIT_FAILURE;
    }

    return console_run(&simulator);
}
