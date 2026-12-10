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
            return "INVALID";
    }
}

static const char *fault_name(thermostat_fault_t fault)
{
    switch (fault) {
        case THERMOSTAT_FAULT_NONE:
            return "NONE";
        case THERMOSTAT_FAULT_SENSOR_INVALID:
            return "SENSOR_INVALID";
        case THERMOSTAT_FAULT_CONFIG_INVALID:
            return "CONFIG_INVALID";
        case THERMOSTAT_FAULT_MODE_INVALID:
            return "MODE_INVALID";
        default:
            return "UNKNOWN";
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

static bool parse_steps(const char *text, unsigned int *steps)
{
    char *end = NULL;

    if (text == NULL || steps == NULL) {
        return false;
    }

    errno = 0;
    long parsed = strtol(text, &end, 10);

    if (text == end ||
        errno == ERANGE ||
        parsed < 1 ||
        parsed > (long)SIMULATOR_MAX_TICK_STEPS) {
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

/*
 * Emite exactamente una instantánea JSON por línea.
 * stdout queda reservado exclusivamente para el protocolo JSONL.
 */
/*
 * Emite exactamente una instantánea JSON por línea.
 * stdout queda reservado exclusivamente para el protocolo JSONL.
 */
static void emit_snapshot(const simulator_t *simulator)
{
    const thermostat_config_t *config =
        simulator_get_config(simulator);

    const thermostat_input_t *input =
        simulator_get_input(simulator);

    const thermostat_output_t *output =
        simulator_get_output(simulator);

    const thermostat_environment_sample_t *environment =
        simulator_get_environment(simulator);

    if (config == NULL ||
        input == NULL ||
        output == NULL ||
        environment == NULL) {
        fprintf(stderr, "No se pudo obtener el estado del simulador.\n");
        return;
    }

    const bool communication_available =
        simulator_is_communication_available(simulator);

    printf("{\"schemaVersion\":2,\"temperatureC\":");

    if (environment->temperature_valid &&
        isfinite(environment->temperature_c)) {
        printf("%.3f", environment->temperature_c);
    } else {
        printf("null");
    }

    printf(
        ",\"temperatureValid\":%s"
        ",\"relativeHumidityPercent\":",
        environment->temperature_valid ? "true" : "false"
    );

    if (environment->humidity_valid &&
        isfinite(environment->relative_humidity_percent)) {
        printf("%.3f", environment->relative_humidity_percent);
    } else {
        printf("null");
    }

    printf(
        ",\"humidityValid\":%s"
        ",\"communicationAvailable\":%s"
        ",\"sensorValid\":%s"
        ",\"targetTemperatureC\":%.3f"
        ",\"mode\":\"%s\""
        ",\"relayOn\":%s"
        ",\"actuatorFault\":%s"
        ",\"fault\":\"%s\""
        ",\"ratedPowerWatts\":%.3f"
        ",\"instantaneousPowerWatts\":%.3f"
        ",\"energyConsumedKwh\":%.9f"
        "}\n",
        environment->humidity_valid ? "true" : "false",
        communication_available ? "true" : "false",
        input->sensor_valid ? "true" : "false",
        config->target_temperature_c,
        mode_name(input->mode),
        simulator_get_relay_state(simulator) ? "true" : "false",
        simulator_has_actuator_fault(simulator) ? "true" : "false",
        fault_name(output->fault),
        simulator->rated_power_watts,
        simulator->instantaneous_power_watts,
        simulator->energy_consumed_kwh
    );

    fflush(stdout);
}

static void print_help(void)
{
    fprintf(stderr, "\nComandos disponibles:\n");
    fprintf(stderr, "  status          Estado actual\n");
    fprintf(stderr, "  temp <valor>    Cambiar temperatura\n");
    fprintf(stderr, "  humidity <valor> Cambiar humedad relativa (0-100)\n");
    fprintf(stderr, "  temperature-valid ok|fault Validez de temperatura\n");
    fprintf(stderr, "  humidity-valid ok|fault Validez de humedad\n");
    fprintf(stderr, "  target <valor>  Cambiar temperatura objetivo\n");
    fprintf(stderr, "  rated <watts>   Configurar potencia nominal simulada\n");
    fprintf(stderr, "  advance <seg>   Avanzar reloj energetico\n");
    fprintf(stderr, "  energy set <kWh> Restaurar energia acumulada\n");
    fprintf(stderr, "  command <uuid> <tipo> <valor> Ejecutar comando remoto\n");
    fprintf(stderr, "  mode auto       Modo automatico\n");
    fprintf(stderr, "  mode manual     Modo manual\n");
    fprintf(stderr, "  relay on        Encender rele\n");
    fprintf(stderr, "  relay off       Apagar rele\n");
    fprintf(stderr, "  sensor ok       Recuperar sensor\n");
    fprintf(stderr, "  sensor fault    Simular falla de sensor\n");
    fprintf(stderr, "  tick [pasos]    Avanzar simulacion\n");
    fprintf(stderr, "  help            Mostrar ayuda\n");
    fprintf(stderr, "  quit            Finalizar simulador\n\n");
}

static bool is_valid_uuid(const char *value)
{
    if (value == NULL || strlen(value) != 36U) {
        return false;
    }

    for (size_t index = 0U; index < 36U; index++) {
        if (index == 8U || index == 13U ||
            index == 18U || index == 23U) {
            if (value[index] != '-') {
                return false;
            }
        } else if (!isxdigit((unsigned char)value[index])) {
            return false;
        }
    }

    return true;
}

static void emit_command_result(
    const char *command_id,
    const char *status,
    const char *capability_code,
    const char *reported_value_json,
    const char *error_code
)
{
    printf(
        "{\"eventType\":\"command-result\","
        "\"commandId\":\"%s\","
        "\"status\":\"%s\","
        "\"capabilityCode\":",
        command_id,
        status
    );

    if (capability_code != NULL) {
        printf("\"%s\"", capability_code);
    } else {
        printf("null");
    }

    printf(
        ",\"reportedValue\":%s,\"errorCode\":",
        reported_value_json != NULL
            ? reported_value_json
            : "null"
    );

    if (error_code != NULL) {
        printf("\"%s\"", error_code);
    } else {
        printf("null");
    }

    printf("}\n");
    fflush(stdout);
}

static void process_device_command(
    simulator_t *simulator,
    const char *command_id,
    const char *command_type,
    const char *value
)
{
    if (!is_valid_uuid(command_id)) {
        fprintf(stderr, "Identificador UUID de comando invalido.\n");
        return;
    }

    const char *capability_code = NULL;
    const char *error_code = NULL;
    bool applied = false;
    char reported_value[48] = "null";

    if (strcmp(command_type, "SET_TARGET_TEMPERATURE") == 0) {
        capability_code = "TARGET_TEMPERATURE";

        float target_temperature = 0.0f;

        if (
            parse_float(value, &target_temperature) &&
            simulator_set_target_temperature(
                simulator,
                target_temperature
            )
        ) {
            applied = true;
        } else {
            error_code = "INVALID_VALUE";
        }

        const thermostat_config_t *config =
            simulator_get_config(simulator);

        if (config != NULL) {
            (void)snprintf(
                reported_value,
                sizeof(reported_value),
                "%.3f",
                config->target_temperature_c
            );
        }
    } else if (
        strcmp(command_type, "SET_THERMOSTAT_MODE") == 0
    ) {
        capability_code = "THERMOSTAT_MODE";

        if (strcmp(value, "AUTO") == 0) {
            applied = simulator_set_mode(
                simulator,
                THERMOSTAT_MODE_AUTO
            );
        } else if (strcmp(value, "MANUAL") == 0) {
            applied = simulator_set_mode(
                simulator,
                THERMOSTAT_MODE_MANUAL
            );
        } else {
            error_code = "INVALID_VALUE";
        }

        if (!applied && error_code == NULL) {
            error_code = "CONTROL_REJECTED";
        }

        const thermostat_input_t *input =
            simulator_get_input(simulator);

        if (input != NULL) {
            (void)snprintf(
                reported_value,
                sizeof(reported_value),
                "\"%s\"",
                input->mode == THERMOSTAT_MODE_AUTO
                    ? "AUTO"
                    : "MANUAL"
            );
        }
    } else if (strcmp(command_type, "SET_RELAY") == 0) {
        capability_code = "RELAY_OUTPUT";

        bool relay_on = false;
        bool value_valid = false;

        if (strcmp(value, "true") == 0) {
            relay_on = true;
            value_valid = true;
        } else if (strcmp(value, "false") == 0) {
            relay_on = false;
            value_valid = true;
        }

        const thermostat_input_t *input =
            simulator_get_input(simulator);

        if (!value_valid) {
            error_code = "INVALID_VALUE";
        } else if (
            input == NULL ||
            input->mode != THERMOSTAT_MODE_MANUAL
        ) {
            error_code = "MODE_REQUIRED";
        } else if (relay_on && !input->sensor_valid) {
            error_code = "SENSOR_INTERLOCK";
        } else {
            applied = simulator_set_manual_relay(
                simulator,
                relay_on
            );

            if (!applied) {
                error_code = "CONTROL_REJECTED";
            }
        }

        const thermostat_output_t *output =
            simulator_get_output(simulator);

        if (output != NULL) {
            (void)snprintf(
                reported_value,
                sizeof(reported_value),
                "%s",
                output->relay_on ? "true" : "false"
            );
        }
    } else {
        error_code = "UNSUPPORTED_COMMAND";
    }

    emit_command_result(
        command_id,
        applied ? "ACKNOWLEDGED" : "FAILED",
        capability_code,
        reported_value,
        error_code
    );

    // Después del resultado se emite el estado completo actualizado.
    emit_snapshot(simulator);
}

static bool process_command(
    simulator_t *simulator,
    char *line
)
{
    char *command = strtok(line, " \t\r\n");
    char *argument = strtok(NULL, " \t\r\n");
    char *extra = strtok(NULL, " \t\r\n");
    char *unexpected = strtok(NULL, " \t\r\n");
    char *remaining = strtok(NULL, " \t\r\n");

    if (command == NULL) {
        return true;
    }

    if (strcmp(command, "command") == 0) {
        if (
            argument == NULL ||
            extra == NULL ||
            unexpected == NULL ||
            remaining != NULL
        ) {
            fprintf(
                stderr,
                "Uso: command <uuid> <tipo> <valor>\\n"
            );
            return true;
        }

        process_device_command(
            simulator,
            argument,
            extra,
            unexpected
        );

        return true;
    }

    if (strcmp(command, "quit") == 0) {
        if (argument != NULL) {
            fprintf(stderr, "Uso: quit\n");
            return true;
        }

        return false;
    }

    if (strcmp(command, "help") == 0) {
        if (argument != NULL) {
            fprintf(stderr, "Uso: help\n");
        } else {
            print_help();
        }

        return true;
    }

    if (strcmp(command, "status") == 0) {
        if (argument != NULL) {
            fprintf(stderr, "Uso: status\n");
        } else {
            emit_snapshot(simulator);
        }

        return true;
    }

    if (strcmp(command, "temp") == 0) {
        float temperature;

        if (argument == NULL ||
            extra != NULL ||
            !parse_float(argument, &temperature) ||
            !simulator_set_temperature(simulator, temperature)) {
            fprintf(stderr, "Uso: temp <valor entre -40 y 125>\n");
            return true;
        }

        emit_snapshot(simulator);
        return true;
    }

    if (strcmp(command, "target") == 0) {
        float target_temperature;

        if (argument == NULL ||
            extra != NULL ||
            !parse_float(argument, &target_temperature) ||
            !simulator_set_target_temperature(
                simulator,
                target_temperature
            )) {
            fprintf(
                stderr,
                "Temperatura objetivo invalida para la configuracion actual.\n"
            );
            return true;
        }

        emit_snapshot(simulator);
        return true;
    }

    if (strcmp(command, "rated") == 0) {
        float rated_power;

        if (argument == NULL ||
            extra != NULL ||
            !parse_float(argument, &rated_power) ||
            !simulator_set_rated_power(simulator, rated_power)) {
            fprintf(
                stderr,
                "Potencia nominal invalida. Debe ser mayor que 0 y hasta 20000 W.\n"
            );
            return true;
        }

        emit_snapshot(simulator);
        return true;
    }

    if (strcmp(command, "advance") == 0) {
        double elapsed_seconds;

        if (argument == NULL ||
            extra != NULL ||
            !parse_double(argument, &elapsed_seconds) ||
            !simulator_advance_energy(simulator, elapsed_seconds)) {
            fprintf(
                stderr,
                "Tiempo energetico invalido. Debe ser positivo y finito.\n"
            );
            return true;
        }

        emit_snapshot(simulator);
        return true;
    }

    if (strcmp(command, "energy") == 0) {
        double energy_kwh;

        if (argument == NULL ||
            extra == NULL ||
            unexpected != NULL ||
            strcmp(argument, "set") != 0 ||
            !parse_double(extra, &energy_kwh) ||
            !simulator_restore_energy(simulator, energy_kwh)) {
            fprintf(
                stderr,
                "Uso: energy set <kWh> (valor finito mayor o igual a cero)\n"
            );
            return true;
        }

        emit_snapshot(simulator);
        return true;
    }

    if (strcmp(command, "mode") == 0) {
        if (argument == NULL || extra != NULL) {
            fprintf(stderr, "Uso: mode auto|manual\n");
            return true;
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
            fprintf(stderr, "Modo desconocido o invalido.\n");
            return true;
        }

        emit_snapshot(simulator);
        return true;
    }

    if (strcmp(command, "relay") == 0) {
        if (argument == NULL ||
            extra != NULL ||
            (strcmp(argument, "on") != 0 &&
             strcmp(argument, "off") != 0)) {
            fprintf(stderr, "Uso: relay on|off\n");
            return true;
        }

        const thermostat_input_t *input =
            simulator_get_input(simulator);

        if (input->mode != THERMOSTAT_MODE_MANUAL) {
            fprintf(
                stderr,
                "El rele solo se puede controlar en modo MANUAL.\n"
            );
            return true;
        }

        if (!simulator_set_manual_relay(
            simulator,
            strcmp(argument, "on") == 0
        )) {
            fprintf(stderr, "No se pudo modificar el rele.\n");
            return true;
        }

        emit_snapshot(simulator);
        return true;
    }

    if (strcmp(command, "humidity") == 0) {
        float humidity;

        if (argument == NULL ||
            extra != NULL ||
            !parse_float(argument, &humidity) ||
            !simulator_set_humidity(simulator, humidity)) {
            fprintf(
                stderr,
                "Uso: humidity <valor entre 0 y 100>\n"
            );
            return true;
        }

        emit_snapshot(simulator);
        return true;
    }

    if (strcmp(command, "temperature-valid") == 0) {
        if (argument == NULL || extra != NULL) {
            fprintf(
                stderr,
                "Uso: temperature-valid ok|fault\n"
            );
            return true;
        }

        bool valid;

        if (strcmp(argument, "ok") == 0) {
            valid = true;
        } else if (strcmp(argument, "fault") == 0) {
            valid = false;
        } else {
            fprintf(stderr, "Validez de temperatura desconocida.\n");
            return true;
        }

        if (!simulator_set_temperature_valid(simulator, valid)) {
            fprintf(stderr, "No se pudo actualizar la temperatura.\n");
            return true;
        }

        emit_snapshot(simulator);
        return true;
    }

    if (strcmp(command, "humidity-valid") == 0) {
        if (argument == NULL || extra != NULL) {
            fprintf(
                stderr,
                "Uso: humidity-valid ok|fault\n"
            );
            return true;
        }

        bool valid;

        if (strcmp(argument, "ok") == 0) {
            valid = true;
        } else if (strcmp(argument, "fault") == 0) {
            valid = false;
        } else {
            fprintf(stderr, "Validez de humedad desconocida.\n");
            return true;
        }

        if (!simulator_set_humidity_valid(simulator, valid)) {
            fprintf(stderr, "No se pudo actualizar la humedad.\n");
            return true;
        }

        emit_snapshot(simulator);
        return true;
    }

    if (strcmp(command, "sensor") == 0) {
        if (argument == NULL || extra != NULL) {
            fprintf(stderr, "Uso: sensor ok|fault\n");
            return true;
        }

        bool valid;

        if (strcmp(argument, "ok") == 0) {
            valid = true;
        } else if (strcmp(argument, "fault") == 0) {
            valid = false;
        } else {
            fprintf(stderr, "Estado de sensor desconocido.\n");
            return true;
        }

        if (!simulator_set_sensor_valid(simulator, valid)) {
            fprintf(stderr, "No se pudo actualizar el sensor.\n");
            return true;
        }

        emit_snapshot(simulator);
        return true;
    }

    if (strcmp(command, "tick") == 0) {
        unsigned int steps = 1U;

        if (extra != NULL ||
            (argument != NULL && !parse_steps(argument, &steps))) {
            fprintf(
                stderr,
                "Uso: tick [pasos entre 1 y %u]\n",
                SIMULATOR_MAX_TICK_STEPS
            );
            return true;
        }

        if (!simulator_tick(simulator, steps)) {
            fprintf(stderr, "No se pudo avanzar la simulacion.\n");
            return true;
        }

        emit_snapshot(simulator);
        return true;
    }

    fprintf(stderr, "Comando desconocido. Usa help.\n");
    return true;
}

int jsonl_console_run(simulator_t *simulator)
{
    char line[INPUT_BUFFER_SIZE];

    if (simulator == NULL) {
        return EXIT_FAILURE;
    }

    emit_snapshot(simulator);

    bool running = true;

    while (running && fgets(line, sizeof(line), stdin) != NULL) {
        if (strchr(line, '\n') == NULL && !feof(stdin)) {
            int character;

            while ((character = getchar()) != '\n' &&
                   character != EOF) {
                /* Descartar entrada demasiado larga. */
            }

            fprintf(stderr, "Entrada demasiado larga.\n");
            continue;
        }

        running = process_command(simulator, line);
    }

    return EXIT_SUCCESS;
}
