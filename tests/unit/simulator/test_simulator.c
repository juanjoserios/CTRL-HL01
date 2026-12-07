#include "simulator.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static unsigned int tests_run = 0U;
static unsigned int tests_failed = 0U;

#define CHECK(condition) do { \
    tests_run++; \
    if (!(condition)) { \
        tests_failed++; \
        printf("FAIL: %s (line %d)\n", #condition, __LINE__); \
    } \
} while (0)

static void test_initialization(void)
{
    simulator_t simulator;

    CHECK(simulator_init(&simulator));
    CHECK(simulator.controller_input.mode == THERMOSTAT_MODE_AUTO);
    CHECK(simulator.controller_input.sensor_valid);
    CHECK(simulator.controller_input.temperature_c == 22.0f);
    CHECK(!simulator.controller_output.relay_on);
    CHECK(simulator.controller_output.fault == THERMOSTAT_FAULT_NONE);
}

static void test_null_initialization(void)
{
    CHECK(!simulator_init(NULL));
    CHECK(!simulator_update(NULL));
    CHECK(simulator_get_config(NULL) == NULL);
    CHECK(simulator_get_input(NULL) == NULL);
    CHECK(simulator_get_output(NULL) == NULL);
}

static void test_automatic_activation(void)
{
    simulator_t simulator;

    CHECK(simulator_init(&simulator));
    CHECK(simulator_set_temperature(&simulator, 25.0f));
    CHECK(simulator.controller_output.relay_on);
}

static void test_hysteresis_preserves_relay_state(void)
{
    simulator_t simulator;

    CHECK(simulator_init(&simulator));
    CHECK(simulator_set_temperature(&simulator, 25.0f));
    CHECK(simulator.controller_output.relay_on);

    CHECK(simulator_set_temperature(&simulator, 24.0f));
    CHECK(simulator.controller_output.relay_on);

    CHECK(simulator_set_temperature(&simulator, 23.0f));
    CHECK(!simulator.controller_output.relay_on);
}

static void test_manual_control(void)
{
    simulator_t simulator;

    CHECK(simulator_init(&simulator));
    CHECK(simulator_set_mode(&simulator, THERMOSTAT_MODE_MANUAL));
    CHECK(simulator_set_manual_relay(&simulator, true));
    CHECK(simulator.controller_output.relay_on);

    CHECK(simulator_set_manual_relay(&simulator, false));
    CHECK(!simulator.controller_output.relay_on);
}

static void test_manual_relay_requires_manual_mode(void)
{
    simulator_t simulator;

    CHECK(simulator_init(&simulator));

    const bool initial_relay_state =
        simulator.controller_output.relay_on;

    CHECK(!simulator_set_manual_relay(&simulator, true));
    CHECK(!simulator_set_manual_relay(&simulator, false));
    CHECK(simulator.controller_output.relay_on == initial_relay_state);

    CHECK(simulator_set_mode(&simulator, THERMOSTAT_MODE_MANUAL));
    CHECK(simulator_set_manual_relay(&simulator, true));
    CHECK(simulator.controller_output.relay_on);

    CHECK(simulator_set_mode(&simulator, THERMOSTAT_MODE_AUTO));

    const bool automatic_relay_state =
        simulator.controller_output.relay_on;

    CHECK(!simulator_set_manual_relay(
        &simulator,
        !automatic_relay_state
    ));
    CHECK(
        simulator.controller_output.relay_on ==
        automatic_relay_state
    );
}

static void test_sensor_fault_forces_relay_off(void)
{
    simulator_t simulator;

    CHECK(simulator_init(&simulator));
    CHECK(simulator_set_mode(&simulator, THERMOSTAT_MODE_MANUAL));
    CHECK(simulator_set_manual_relay(&simulator, true));
    CHECK(simulator.controller_output.relay_on);

    CHECK(simulator_set_sensor_valid(&simulator, false));
    CHECK(!simulator.controller_output.relay_on);
    CHECK(simulator.controller_output.fault ==
          THERMOSTAT_FAULT_SENSOR_INVALID);
}

static void test_sensor_recovery_requires_new_manual_command(void)
{
    simulator_t simulator;

    CHECK(simulator_init(&simulator));
    CHECK(simulator_set_mode(&simulator, THERMOSTAT_MODE_MANUAL));
    CHECK(simulator_set_manual_relay(&simulator, true));
    CHECK(simulator.controller_output.relay_on);

    CHECK(simulator_set_sensor_valid(&simulator, false));
    CHECK(!simulator.controller_output.relay_on);
    CHECK(!simulator.controller_input.manual_relay_on);
    CHECK(
        simulator.controller_output.fault ==
        THERMOSTAT_FAULT_SENSOR_INVALID
    );

    CHECK(simulator_set_sensor_valid(&simulator, true));
    CHECK(!simulator.controller_output.relay_on);
    CHECK(!simulator.controller_input.manual_relay_on);
    CHECK(simulator.controller_output.fault == THERMOSTAT_FAULT_NONE);

    CHECK(simulator_set_manual_relay(&simulator, true));
    CHECK(simulator.controller_output.relay_on);
}

static void test_return_to_auto(void)
{
    simulator_t simulator;

    CHECK(simulator_init(&simulator));
    CHECK(simulator_set_mode(&simulator, THERMOSTAT_MODE_MANUAL));
    CHECK(simulator_set_manual_relay(&simulator, true));
    CHECK(simulator.controller_output.relay_on);

    CHECK(simulator_set_mode(&simulator, THERMOSTAT_MODE_AUTO));
    CHECK(!simulator.controller_output.relay_on);
}

static void test_temperature_validation(void)
{
    simulator_t simulator;

    CHECK(simulator_init(&simulator));
    CHECK(!simulator_set_temperature(&simulator, NAN));
    CHECK(!simulator_set_temperature(&simulator, INFINITY));
    CHECK(!simulator_set_temperature(&simulator, -INFINITY));
    CHECK(!simulator_set_temperature(&simulator, -40.1f));
    CHECK(!simulator_set_temperature(&simulator, 125.1f));

    CHECK(simulator_set_temperature(&simulator, -40.0f));
    CHECK(simulator_set_temperature(&simulator, 125.0f));
}

static void test_target_temperature_update_changes_auto_control(void)
{
    simulator_t simulator;

    CHECK(simulator_init(&simulator));
    CHECK(simulator_set_temperature(&simulator, 26.0f));
    CHECK(simulator.controller_output.relay_on);

    CHECK(simulator_set_target_temperature(&simulator, 28.0f));
    CHECK(simulator.config.target_temperature_c == 28.0f);
    CHECK(!simulator.controller_output.relay_on);

    CHECK(simulator_set_target_temperature(&simulator, 24.0f));
    CHECK(simulator.controller_output.relay_on);
}

static void test_target_temperature_validation(void)
{
    simulator_t simulator;

    CHECK(simulator_init(&simulator));

    CHECK(!simulator_set_target_temperature(NULL, 24.0f));
    CHECK(!simulator_set_target_temperature(&simulator, NAN));
    CHECK(!simulator_set_target_temperature(&simulator, INFINITY));
    CHECK(!simulator_set_target_temperature(&simulator, -40.0f));
    CHECK(!simulator_set_target_temperature(&simulator, 125.0f));
    CHECK(!simulator_set_target_temperature(&simulator, -39.1f));
    CHECK(!simulator_set_target_temperature(&simulator, 124.1f));

    CHECK(simulator.config.target_temperature_c == 24.0f);

    CHECK(simulator_set_target_temperature(&simulator, -39.0f));
    CHECK(simulator.config.target_temperature_c == -39.0f);

    CHECK(simulator_set_target_temperature(&simulator, 124.0f));
    CHECK(simulator.config.target_temperature_c == 124.0f);
}

static void test_energy_integration(void)
{
    simulator_t simulator;

    CHECK(simulator_init(&simulator));
    CHECK(simulator_set_rated_power(&simulator, 1500.0f));
    CHECK(simulator_set_mode(&simulator, THERMOSTAT_MODE_MANUAL));
    CHECK(simulator_set_manual_relay(&simulator, true));
    CHECK(simulator.instantaneous_power_watts == 1500.0f);

    CHECK(simulator_advance_energy(&simulator, 1800.0));
    CHECK(fabs(simulator.energy_consumed_kwh - 0.75) < 0.000001);

    CHECK(simulator_set_manual_relay(&simulator, false));
    CHECK(simulator.instantaneous_power_watts == 0.0f);

    CHECK(simulator_advance_energy(&simulator, 3600.0));
    CHECK(fabs(simulator.energy_consumed_kwh - 0.75) < 0.000001);
}

static void test_energy_stops_on_sensor_fault(void)
{
    simulator_t simulator;

    CHECK(simulator_init(&simulator));
    CHECK(simulator_set_mode(&simulator, THERMOSTAT_MODE_MANUAL));
    CHECK(simulator_set_manual_relay(&simulator, true));
    CHECK(simulator_advance_energy(&simulator, 60.0));

    const double energy_before_fault = simulator.energy_consumed_kwh;

    CHECK(simulator_set_sensor_valid(&simulator, false));
    CHECK(simulator.instantaneous_power_watts == 0.0f);
    CHECK(simulator_advance_energy(&simulator, 3600.0));
    CHECK(simulator.energy_consumed_kwh == energy_before_fault);
}

static void test_rated_power_validation(void)
{
    simulator_t simulator;

    CHECK(simulator_init(&simulator));
    CHECK(simulator.rated_power_watts ==
          SIMULATOR_DEFAULT_RATED_POWER_WATTS);

    CHECK(!simulator_set_rated_power(NULL, 1000.0f));
    CHECK(!simulator_set_rated_power(&simulator, NAN));
    CHECK(!simulator_set_rated_power(&simulator, INFINITY));
    CHECK(!simulator_set_rated_power(&simulator, 0.0f));
    CHECK(!simulator_set_rated_power(&simulator, -1.0f));
    CHECK(!simulator_set_rated_power(
        &simulator,
        SIMULATOR_MAX_RATED_POWER_WATTS + 1.0f
    ));

    CHECK(simulator.rated_power_watts ==
          SIMULATOR_DEFAULT_RATED_POWER_WATTS);
    CHECK(simulator_set_rated_power(&simulator, 1500.0f));
    CHECK(simulator.rated_power_watts == 1500.0f);
}

static void test_energy_time_validation(void)
{
    simulator_t simulator;

    CHECK(simulator_init(&simulator));
    CHECK(!simulator_advance_energy(NULL, 1.0));
    CHECK(!simulator_advance_energy(&simulator, 0.0));
    CHECK(!simulator_advance_energy(&simulator, -1.0));
    CHECK(!simulator_advance_energy(&simulator, NAN));
    CHECK(!simulator_advance_energy(&simulator, INFINITY));
    CHECK(simulator.energy_consumed_kwh == 0.0);
}

static void test_energy_restore(void)
{
    simulator_t simulator;

    CHECK(simulator_init(&simulator));
    CHECK(simulator_set_mode(&simulator, THERMOSTAT_MODE_MANUAL));
    CHECK(simulator_set_manual_relay(&simulator, true));

    const float power_before_restore =
        simulator.instantaneous_power_watts;

    CHECK(simulator_restore_energy(&simulator, 12.5));
    CHECK(fabs(simulator.energy_consumed_kwh - 12.5) < 0.000001);
    CHECK(simulator.instantaneous_power_watts == power_before_restore);
    CHECK(simulator.controller_output.relay_on);

    CHECK(simulator_advance_energy(&simulator, 3600.0));
    CHECK(fabs(simulator.energy_consumed_kwh - 13.5) < 0.000001);

    CHECK(!simulator_restore_energy(NULL, 1.0));
    CHECK(!simulator_restore_energy(&simulator, -1.0));
    CHECK(!simulator_restore_energy(&simulator, NAN));
    CHECK(!simulator_restore_energy(&simulator, INFINITY));
    CHECK(fabs(simulator.energy_consumed_kwh - 13.5) < 0.000001);

    CHECK(simulator_restore_energy(&simulator, 0.0));
    CHECK(simulator.energy_consumed_kwh == 0.0);
}

static void test_mode_validation(void)
{
    simulator_t simulator;

    CHECK(simulator_init(&simulator));
    CHECK(!simulator_set_mode(&simulator, (thermostat_mode_t)99));
    CHECK(simulator_set_mode(&simulator, THERMOSTAT_MODE_AUTO));
    CHECK(simulator_set_mode(&simulator, THERMOSTAT_MODE_MANUAL));
}

static void test_tick_validation(void)
{
    simulator_t simulator;

    CHECK(simulator_init(&simulator));
    CHECK(!simulator_tick(&simulator, 0U));
    CHECK(!simulator_tick(&simulator, SIMULATOR_MAX_TICK_STEPS + 1U));
    CHECK(simulator_tick(&simulator, 1U));
}

static void test_tick_cooling(void)
{
    simulator_t simulator;

    CHECK(simulator_init(&simulator));
    CHECK(simulator_set_temperature(&simulator, 26.0f));
    CHECK(simulator.controller_output.relay_on);

    CHECK(simulator_tick(&simulator, 9U));
    CHECK(fabsf(simulator.controller_input.temperature_c - 22.85f)
          < 0.001f);
    CHECK(!simulator.controller_output.relay_on);
}

static void test_tick_heating(void)
{
    simulator_t simulator;

    CHECK(simulator_init(&simulator));
    CHECK(simulator_tick(&simulator, 1U));
    CHECK(fabsf(simulator.controller_input.temperature_c - 22.15f)
          < 0.001f);
}

static void test_tick_temperature_clamping(void)
{
    simulator_t simulator;

    CHECK(simulator_init(&simulator));
    CHECK(simulator_set_temperature(&simulator, 125.0f));
    CHECK(simulator_tick(&simulator, 1000U));
    CHECK(simulator.controller_input.temperature_c >= -40.0f);
    CHECK(simulator.controller_input.temperature_c <= 125.0f);
}

int main(void)
{
    test_initialization();
    test_null_initialization();
    test_automatic_activation();
    test_energy_integration();
    test_energy_stops_on_sensor_fault();
    test_rated_power_validation();
    test_energy_time_validation();
    test_energy_restore();
    test_target_temperature_update_changes_auto_control();
    test_target_temperature_validation();
    test_hysteresis_preserves_relay_state();
    test_manual_control();
    test_manual_relay_requires_manual_mode();
    test_sensor_fault_forces_relay_off();
    test_sensor_recovery_requires_new_manual_command();
    test_return_to_auto();
    test_temperature_validation();
    test_mode_validation();
    test_tick_validation();
    test_tick_cooling();
    test_tick_heating();
    test_tick_temperature_clamping();

    printf("\nSimulator: %u checks, %u failures\n",
           tests_run, tests_failed);

    return tests_failed == 0U ? EXIT_SUCCESS : EXIT_FAILURE;
}
