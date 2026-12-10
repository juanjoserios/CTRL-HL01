#include "simulator.h"

#include <math.h>
#include <stddef.h>

#define SIMULATOR_DEFAULT_DIFFERENTIAL_C 1.0f
#define SIMULATOR_DEFAULT_TEMPERATURE_C 22.0f
#define SIMULATOR_DEFAULT_HUMIDITY_PERCENT 45.0f

#define SIMULATOR_COOLING_STEP_C 0.35f
#define SIMULATOR_HEATING_STEP_C 0.15f

bool simulator_init(simulator_t *simulator)
{
    return simulator_init_with_config(
        simulator,
        SIMULATOR_DEFAULT_TARGET_TEMPERATURE_C,
        THERMOSTAT_MODE_AUTO
    );
}

bool simulator_init_with_config(
    simulator_t *simulator,
    float target_temperature_c,
    thermostat_mode_t initial_mode
)
{
    if (simulator == NULL) {
        return false;
    }

    *simulator = (simulator_t){0};

    simulated_sensor_init(
        &simulator->sensor,
        SIMULATOR_DEFAULT_TEMPERATURE_C,
        SIMULATOR_DEFAULT_HUMIDITY_PERCENT
    );

    simulated_relay_init(&simulator->relay);

    simulator->rated_power_watts =
        SIMULATOR_DEFAULT_RATED_POWER_WATTS;

    const thermostat_config_t config = {
        .target_temperature_c = target_temperature_c,
        .differential_c = SIMULATOR_DEFAULT_DIFFERENTIAL_C
    };

    const thermostat_sensor_interface_t sensor_interface = {
        .context = &simulator->sensor,
        .read_environment = simulated_sensor_read_environment
    };

    const thermostat_relay_interface_t relay_interface = {
        .context = &simulator->relay,
        .write_relay = simulated_relay_write
    };

    if (!thermostat_controller_init(
            &simulator->controller,
            &config,
            initial_mode,
            &sensor_interface,
            &relay_interface
        )) {
        return false;
    }

    return simulator_update(simulator);
}

bool simulator_update(simulator_t *simulator)
{
    if (simulator == NULL) {
        return false;
    }

    const bool updated =
        thermostat_controller_step(&simulator->controller);

    /*
     * Power follows the last accepted simulated relay state.
     * The controller decision and actuator state are distinct.
     */
    simulator->instantaneous_power_watts =
        simulator->relay.relay_on
            ? simulator->rated_power_watts
            : 0.0f;

    return updated;
}

bool simulator_set_temperature(
    simulator_t *simulator,
    float temperature_c
)
{
    if (simulator == NULL ||
        !isfinite(temperature_c) ||
        temperature_c < SIMULATOR_MIN_TEMPERATURE_C ||
        temperature_c > SIMULATOR_MAX_TEMPERATURE_C) {
        return false;
    }

    simulator->sensor.temperature_c = temperature_c;
    return simulator_update(simulator);
}

bool simulator_set_humidity(
    simulator_t *simulator,
    float relative_humidity_percent
)
{
    if (simulator == NULL ||
        !isfinite(relative_humidity_percent) ||
        relative_humidity_percent < 0.0f ||
        relative_humidity_percent > 100.0f) {
        return false;
    }

    simulator->sensor.relative_humidity_percent =
        relative_humidity_percent;

    return simulator_update(simulator);
}

bool simulator_set_measurement_validity(
    simulator_t *simulator,
    bool temperature_valid,
    bool humidity_valid
)
{
    if (simulator == NULL) {
        return false;
    }

    simulator->sensor.temperature_valid = temperature_valid;
    simulator->sensor.humidity_valid = humidity_valid;

    return simulator_update(simulator);
}

bool simulator_set_temperature_valid(
    simulator_t *simulator,
    bool temperature_valid
)
{
    if (simulator == NULL) {
        return false;
    }

    simulator->sensor.temperature_valid = temperature_valid;
    return simulator_update(simulator);
}

bool simulator_set_humidity_valid(
    simulator_t *simulator,
    bool humidity_valid
)
{
    if (simulator == NULL) {
        return false;
    }

    simulator->sensor.humidity_valid = humidity_valid;
    return simulator_update(simulator);
}

bool simulator_set_target_temperature(
    simulator_t *simulator,
    float target_temperature_c
)
{
    if (simulator == NULL || !isfinite(target_temperature_c)) {
        return false;
    }

    thermostat_config_t candidate =
        simulator->controller.config;

    candidate.target_temperature_c = target_temperature_c;

    if (!thermostat_config_is_valid(&candidate)) {
        return false;
    }

    if (!thermostat_controller_set_configuration(
            &simulator->controller,
            &candidate
        )) {
        return false;
    }

    return simulator_update(simulator);
}

bool simulator_set_rated_power(
    simulator_t *simulator,
    float rated_power_watts
)
{
    if (simulator == NULL ||
        !isfinite(rated_power_watts) ||
        rated_power_watts <= 0.0f ||
        rated_power_watts > SIMULATOR_MAX_RATED_POWER_WATTS) {
        return false;
    }

    const float previous_power = simulator->rated_power_watts;
    simulator->rated_power_watts = rated_power_watts;

    if (!simulator_update(simulator)) {
        simulator->rated_power_watts = previous_power;
        (void)simulator_update(simulator);
        return false;
    }

    return true;
}

bool simulator_advance_energy(
    simulator_t *simulator,
    double elapsed_seconds
)
{
    if (simulator == NULL ||
        !isfinite(elapsed_seconds) ||
        elapsed_seconds <= 0.0) {
        return false;
    }

    if (!simulator_update(simulator)) {
        return false;
    }

    const double energy_increment =
        ((double)simulator->instantaneous_power_watts * elapsed_seconds)
        / 3600000.0;

    const double accumulated_energy =
        simulator->energy_consumed_kwh + energy_increment;

    if (!isfinite(accumulated_energy)) {
        return false;
    }

    simulator->energy_consumed_kwh = accumulated_energy;
    return true;
}

bool simulator_restore_energy(
    simulator_t *simulator,
    double energy_kwh
)
{
    if (simulator == NULL ||
        !isfinite(energy_kwh) ||
        energy_kwh < 0.0) {
        return false;
    }

    simulator->energy_consumed_kwh = energy_kwh;
    return true;
}

bool simulator_set_mode(
    simulator_t *simulator,
    thermostat_mode_t mode
)
{
    if (simulator == NULL ||
        !thermostat_controller_set_mode(
            &simulator->controller,
            mode
        )) {
        return false;
    }

    return simulator_update(simulator);
}

bool simulator_set_manual_relay(
    simulator_t *simulator,
    bool relay_on
)
{
    if (simulator == NULL ||
        !thermostat_controller_set_manual_relay(
            &simulator->controller,
            relay_on
        )) {
        return false;
    }

    return simulator_update(simulator);
}

bool simulator_set_sensor_valid(
    simulator_t *simulator,
    bool sensor_valid
)
{
    if (simulator == NULL) {
        return false;
    }

    simulator->sensor.communication_available = sensor_valid;
    return simulator_update(simulator);
}

bool simulator_set_relay_available(
    simulator_t *simulator,
    bool relay_available
)
{
    if (simulator == NULL) {
        return false;
    }

    simulator->relay.available = relay_available;

    if (!relay_available) {
        return simulator_update(simulator);
    }

    /*
     * Restoring availability does not clear the actuator fault.
     * An explicit rearm operation is required.
     */
    return true;
}

bool simulator_rearm_actuator(simulator_t *simulator)
{
    if (simulator == NULL ||
        !thermostat_controller_rearm_actuator(
            &simulator->controller
        )) {
        return false;
    }

    simulator->instantaneous_power_watts =
        simulator->relay.relay_on
            ? simulator->rated_power_watts
            : 0.0f;

    return true;
}

bool simulator_tick(
    simulator_t *simulator,
    unsigned int steps
)
{
    if (simulator == NULL ||
        steps == 0U ||
        steps > SIMULATOR_MAX_TICK_STEPS) {
        return false;
    }

    for (unsigned int i = 0U; i < steps; i++) {
        if (!simulator_update(simulator)) {
            return false;
        }

        if (simulator->relay.relay_on) {
            simulator->sensor.temperature_c -=
                SIMULATOR_COOLING_STEP_C;
        } else {
            simulator->sensor.temperature_c +=
                SIMULATOR_HEATING_STEP_C;
        }

        if (simulator->sensor.temperature_c <
            SIMULATOR_MIN_TEMPERATURE_C) {
            simulator->sensor.temperature_c =
                SIMULATOR_MIN_TEMPERATURE_C;
        }

        if (simulator->sensor.temperature_c >
            SIMULATOR_MAX_TEMPERATURE_C) {
            simulator->sensor.temperature_c =
                SIMULATOR_MAX_TEMPERATURE_C;
        }
    }

    return simulator_update(simulator);
}

const thermostat_config_t *simulator_get_config(
    const simulator_t *simulator
)
{
    return simulator == NULL
        ? NULL
        : &simulator->controller.config;
}

const thermostat_input_t *simulator_get_input(
    const simulator_t *simulator
)
{
    return simulator == NULL
        ? NULL
        : &simulator->controller.input;
}

const thermostat_output_t *simulator_get_output(
    const simulator_t *simulator
)
{
    return simulator == NULL
        ? NULL
        : &simulator->controller.output;
}

bool simulator_get_relay_state(
    const simulator_t *simulator
)
{
    return simulator != NULL && simulator->relay.relay_on;
}

bool simulator_has_actuator_fault(
    const simulator_t *simulator
)
{
    return simulator != NULL &&
        thermostat_controller_has_actuator_fault(
            &simulator->controller
        );
}

bool simulator_is_communication_available(
    const simulator_t *simulator
)
{
    return simulator != NULL &&
        thermostat_controller_is_communication_available(
            &simulator->controller
        );
}

const thermostat_environment_sample_t *simulator_get_environment(
    const simulator_t *simulator
)
{
    if (simulator == NULL) {
        return NULL;
    }

    return thermostat_controller_get_environment(
        &simulator->controller
    );
}

thermostat_controller_status_t simulator_get_controller_status(
    const simulator_t *simulator
)
{
    if (simulator == NULL) {
        return THERMOSTAT_CONTROLLER_STATUS_INVALID_ARGUMENT;
    }

    return thermostat_controller_get_status(
        &simulator->controller
    );
}
