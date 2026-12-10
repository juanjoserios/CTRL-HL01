#include "simulator.h"

#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define INPUT_BUFFER_SIZE 128

static const char *mode_name(thermostat_mode_t mode)
{
    switch (mode) {
        case THERMOSTAT_MODE_AUTO:
            return "AUTO";
        case THERMOSTAT_MODE_MANUAL:
            return "MANUAL";
        default:
            return "INVALIDO";
    }
}

static const char *fault_name(thermostat_fault_t fault)
{
    switch (fault) {
        case THERMOSTAT_FAULT_NONE:
            return "NINGUNA";
        case THERMOSTAT_FAULT_SENSOR_INVALID:
            return "SENSOR_INVALIDO";
        case THERMOSTAT_FAULT_CONFIG_INVALID:
            return "CONFIGURACION_INVALIDA";
        case THERMOSTAT_FAULT_MODE_INVALID:
            return "MODO_INVALIDO";
        default:
            return "DESCONOCIDA";
    }
}

static bool parse_float(const char *text, float *value)
{
    char *end = NULL;

    if (text == NULL || value == NULL) {
        return false;
    }

    errno = 0;
    float parsed = strtof(text, &end);

    if (text == end || errno == ERANGE || !isfinite(parsed)) {
        return false;
    }

    while (isspace((unsigned char)*end)) {
        end++;
    }

    if (*end != '\0') {
        return false;
    }

    *value = parsed;
    return true;
}

static bool parse_double(const char *text, double *value)
{
    char *end = NULL;

    if (text == NULL || value == NULL) {
        return false;
    }

    errno = 0;
    double parsed = strtod(text, &end);

    if (text == end || errno == ERANGE || !isfinite(parsed)) {
        return false;
    }

    while (isspace((unsigned char)*end)) {
        end++;
    }

    if (*end != '\0') {
        return false;
    }

    *value = parsed;
    return true;
}

static bool parse_steps(const char *text, unsigned int *steps)
{
    char *end = NULL;

    if (text == NULL || steps == NULL) {
        return false;
    }

    errno = 0;
    long parsed = strtol(text, &end, 10);

    if (text == end || errno == ERANGE ||
        parsed < 1 || parsed > (long)SIMULATOR_MAX_TICK_STEPS) {
        return false;
    }

    while (isspace((unsigned char)*end)) {
        end++;
    }

    if (*end != '\0') {
        return false;
    }

    *steps = (unsigned int)parsed;
    return true;
}

static void print_status(const simulator_t *simulator)
{
    const thermostat_config_t *config =
        simulator_get_config(simulator);

    const thermostat_input_t *input =
        simulator_get_input(simulator);

    const thermostat_output_t *output =
        simulator_get_output(simulator);

    if (config == NULL || input == NULL || output == NULL) {
        printf("No se pudo consultar el estado del simulador.\n");
        return;
    }

    printf("\n========== CTRL-HL01 ==========\n");
    printf("Modo:                %s\n", mode_name(input->mode));
    printf("Sensor:              %s\n",
           input->sensor_valid ? "VALIDO" : "FALLA");
    printf("Temperatura:         %.2f C\n", input->temperature_c);
    printf("Setpoint:            %.2f C\n",
           config->target_temperature_c);
    printf("Diferencial:         %.2f C\n", config->differential_c);
    printf("Umbral de encendido: %.2f C\n",
           config->target_temperature_c + config->differential_c);
    printf("Umbral de apagado:   %.2f C\n",
           config->target_temperature_c - config->differential_c);
    printf("Rele (salida simulada): %s\n",
           simulator_get_relay_state(simulator) ? "ON" : "OFF");
    printf("Bloqueo del actuador: %s\n",
           simulator_has_actuator_fault(simulator) ? "SI" : "NO");
    printf("Potencia nominal:    %.2f W\n",
           simulator->rated_power_watts);
    printf("Potencia instantanea: %.2f W\n",
           simulator->instantaneous_power_watts);
    printf("Energia acumulada:   %.9f kWh\n",
           simulator->energy_consumed_kwh);
    printf("Falla:               %s\n", fault_name(output->fault));
    printf("===============================\n\n");
}

static void print_help(void)
{
    printf("\nComandos disponibles:\n");
    printf("  status          Mostrar estado del controlador\n");
    printf("  temp <valor>    Establecer temperatura del sensor\n");
    printf("  target <valor>  Cambiar temperatura objetivo\n");
    printf("  rated <watts>   Configurar potencia nominal\n");
    printf("  advance <seg>   Avanzar reloj energetico\n");
    printf("  energy set <kWh> Restaurar energia acumulada\n");
    printf("  mode auto       Activar modo automatico\n");
    printf("  mode manual     Activar modo manual\n");
    printf("  relay on        Encender rele (modo MANUAL)\n");
    printf("  relay off       Apagar rele (modo MANUAL)\n");
    printf("  sensor ok       Simular sensor funcionando\n");
    printf("  sensor fault    Simular falla del sensor\n");
    printf("  tick [pasos]    Avanzar simulacion termica\n");
    printf("  help            Mostrar esta ayuda\n");
    printf("  quit            Salir\n\n");
}

static void process_command(
    simulator_t *simulator,
    char *line,
    bool *running
)
{
    char *command = strtok(line, " \t\r\n");
    char *argument = strtok(NULL, " \t\r\n");
    char *extra = strtok(NULL, " \t\r\n");
    char *unexpected = strtok(NULL, " \t\r\n");
    char *remaining = strtok(NULL, " \t\r\n");

    if (command == NULL) {
        return;
    }

    if (strcmp(command, "help") == 0) {
        if (argument != NULL || extra != NULL ||
            unexpected != NULL || remaining != NULL) {
            printf("Uso: help\n");
            return;
        }

        print_help();
        return;
    }

    if (strcmp(command, "status") == 0) {
        if (argument != NULL || extra != NULL ||
            unexpected != NULL || remaining != NULL) {
            printf("Uso: status\n");
            return;
        }

        print_status(simulator);
        return;
    }

    if (strcmp(command, "quit") == 0) {
        if (argument != NULL || extra != NULL ||
            unexpected != NULL || remaining != NULL) {
            printf("Uso: quit\n");
            return;
        }

        *running = false;
        return;
    }

    if (strcmp(command, "temp") == 0) {
        float temperature;

        if (argument == NULL ||
            extra != NULL ||
            unexpected != NULL ||
            remaining != NULL ||
            !parse_float(argument, &temperature) ||
            !simulator_set_temperature(simulator, temperature)) {
            printf("Uso: temp <valor entre -40 y 125>\n");
            return;
        }

        print_status(simulator);
        return;
    }

    if (strcmp(command, "target") == 0) {
        float target_temperature;

        if (argument == NULL ||
            extra != NULL ||
            unexpected != NULL ||
            remaining != NULL ||
            !parse_float(argument, &target_temperature) ||
            !simulator_set_target_temperature(
                simulator,
                target_temperature
            )) {
            printf("Consigna invalida para la configuracion actual.\n");
            return;
        }

        print_status(simulator);
        return;
    }

    if (strcmp(command, "rated") == 0) {
        float rated_power;

        if (argument == NULL ||
            extra != NULL ||
            unexpected != NULL ||
            remaining != NULL ||
            !parse_float(argument, &rated_power) ||
            !simulator_set_rated_power(simulator, rated_power)) {
            printf("Potencia invalida. Debe ser mayor que 0 y hasta 20000 W.\n");
            return;
        }

        print_status(simulator);
        return;
    }

    if (strcmp(command, "advance") == 0) {
        double elapsed_seconds;

        if (argument == NULL ||
            extra != NULL ||
            unexpected != NULL ||
            remaining != NULL ||
            !parse_double(argument, &elapsed_seconds) ||
            !simulator_advance_energy(simulator, elapsed_seconds)) {
            printf("Tiempo energetico invalido. Debe ser positivo y finito.\n");
            return;
        }

        print_status(simulator);
        return;
    }

    if (strcmp(command, "energy") == 0) {
        double energy_kwh;

        if (argument == NULL ||
            extra == NULL ||
            unexpected != NULL ||
            remaining != NULL ||
            strcmp(argument, "set") != 0 ||
            !parse_double(extra, &energy_kwh) ||
            !simulator_restore_energy(simulator, energy_kwh)) {
            printf("Uso: energy set <kWh> (valor finito mayor o igual a cero)\n");
            return;
        }

        print_status(simulator);
        return;
    }

    if (strcmp(command, "mode") == 0) {
        if (argument == NULL || extra != NULL ||
            unexpected != NULL || remaining != NULL) {
            printf("Uso: mode auto|manual\n");
            return;
        }

        bool updated = false;

        if (strcmp(argument, "auto") == 0) {
            updated = simulator_set_mode(
                simulator,
                THERMOSTAT_MODE_AUTO
            );
        } else if (strcmp(argument, "manual") == 0) {
            updated = simulator_set_mode(
                simulator,
                THERMOSTAT_MODE_MANUAL
            );
        }

        if (!updated) {
            printf("Modo desconocido o invalido.\n");
            return;
        }

        print_status(simulator);
        return;
    }

    if (strcmp(command, "relay") == 0) {
        if (argument == NULL ||
            extra != NULL ||
            unexpected != NULL ||
            remaining != NULL ||
            (strcmp(argument, "on") != 0 &&
             strcmp(argument, "off") != 0)) {
            printf("Uso: relay on|off\n");
            return;
        }

        const thermostat_input_t *input =
            simulator_get_input(simulator);

        if (input->mode != THERMOSTAT_MODE_MANUAL) {
            printf("Operacion rechazada: el rele requiere modo MANUAL.\n");
            return;
        }

        if (!simulator_set_manual_relay(
            simulator,
            strcmp(argument, "on") == 0
        )) {
            printf("No se pudo modificar el rele.\n");
            return;
        }

        print_status(simulator);
        return;
    }

    if (strcmp(command, "sensor") == 0) {
        if (argument == NULL || extra != NULL ||
            unexpected != NULL || remaining != NULL) {
            printf("Uso: sensor ok|fault\n");
            return;
        }

        bool updated = false;

        if (strcmp(argument, "ok") == 0) {
            updated = simulator_set_sensor_valid(simulator, true);
        } else if (strcmp(argument, "fault") == 0) {
            updated = simulator_set_sensor_valid(simulator, false);
        } else {
            printf("Estado desconocido. Usa ok o fault.\n");
            return;
        }

        if (!updated) {
            printf("No se pudo actualizar el estado del sensor.\n");
            return;
        }

        print_status(simulator);
        return;
    }

    if (strcmp(command, "tick") == 0) {
        unsigned int steps = 1U;

        if (extra != NULL ||
            unexpected != NULL ||
            remaining != NULL ||
            (argument != NULL && !parse_steps(argument, &steps))) {
            printf("Uso: tick [pasos entre 1 y %u]\n",
                   SIMULATOR_MAX_TICK_STEPS);
            return;
        }

        if (!simulator_tick(simulator, steps)) {
            printf("Error: no se pudo avanzar la simulacion.\n");
            return;
        }

        print_status(simulator);
        return;
    }

    printf("Comando desconocido. Escribe help para ver las opciones.\n");
}

int console_run(simulator_t *simulator)
{
    char line[INPUT_BUFFER_SIZE];
    bool running = true;

    if (simulator == NULL) {
        return EXIT_FAILURE;
    }

    printf("\nCTRL-HL01 - Simulador nativo\n");
    printf("Thermostat Core compartido con el futuro firmware STM32.\n");
    print_help();
    print_status(simulator);

    while (running) {
        printf("CTRL-HL01> ");
        fflush(stdout);

        if (fgets(line, sizeof(line), stdin) == NULL) {
            break;
        }

        if (strchr(line, '\n') == NULL && !feof(stdin)) {
            int character;

            while ((character = getchar()) != '\n' &&
                   character != EOF) {
                /* Descartar entrada demasiado larga. */
            }

            printf("Entrada demasiado larga.\n");
            continue;
        }

        process_command(simulator, line, &running);
    }

    printf("\nSimulador finalizado.\n");
    return EXIT_SUCCESS;
}
