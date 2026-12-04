# CTRL-HL01 - Software Design

## 1. Purpose

This document describes the software structure, control logic, interfaces, validation rules and testing strategy of CTRL-HL01.

The software architecture is designed to separate platform-independent control logic from hardware-specific implementation.

## 2. Software architecture

The planned software structure has four principal areas:

1. Shared control logic.
2. STM32 firmware.
3. ESP32 gateway firmware.
4. Native Linux simulation.

The shared control logic is implemented in standard C and can be compiled independently of the embedded targets.

## 3. Thermostat Core

Location:

```text
firmware/shared/thermostat/
├── include/
│   └── thermostat.h
└── src/
    └── thermostat.c
```

The Thermostat Core contains the control decision logic.

It does not directly access:

- GPIO.
- I2C.
- UART.
- Wi-Fi.
- MQTT.
- STM32 HAL.
- ESP-IDF.

This makes it reusable in the native simulator and future embedded firmware.

## 4. Domain types

### thermostat_mode_t

Operating modes:

- THERMOSTAT_MODE_AUTO.
- THERMOSTAT_MODE_MANUAL.

### thermostat_fault_t

Fault conditions:

- THERMOSTAT_FAULT_NONE.
- THERMOSTAT_FAULT_SENSOR_INVALID.
- THERMOSTAT_FAULT_CONFIG_INVALID.

### thermostat_config_t

Configuration:

- target_temperature_c.
- differential_c.

### thermostat_input_t

Input data:

- mode.
- manual_relay_on.
- sensor_valid.
- temperature_c.

### thermostat_output_t

Control result:

- relay_on.
- fault.

### thermostat_state_t

Persistent control state:

- relay_on.

## 5. Thermostat algorithm

Initial configuration:

| Parameter | Value |
|---|---:|
| Target temperature | 24 °C |
| Differential | 1 °C |
| Upper threshold | 25 °C |
| Lower threshold | 23 °C |

For cooling control:

```text
If temperature >= 25 °C:
    Relay ON

If temperature <= 23 °C:
    Relay OFF

If 23 °C < temperature < 25 °C:
    Preserve previous relay state
```

The previous state is maintained to provide hysteresis.

## 6. Validation rules

The core validates:

- Null pointers.
- Configuration parameters.
- Operating mode.
- Sensor validity.
- Finite temperature values.
- Sensor temperature range.

Accepted temperature range:

```text
-40 °C to 125 °C
```

Configuration constraints:

- Target temperature must be within the accepted range.
- Differential must be greater than zero.
- Differential must not exceed 10 °C.
- Calculated upper and lower thresholds must remain within the accepted range.

NaN and infinite values are rejected.

## 7. Fault handling

### Invalid sensor

The controller:

- Reports THERMOSTAT_FAULT_SENSOR_INVALID.
- Forces relay OFF.
- Prevents manual activation while the sensor remains invalid.

A successful processing result with a reported sensor fault is distinct from an invalid API invocation.

### Invalid configuration or API input

Invalid configuration, invalid mode, null required arguments or invalid API state cause the operation to fail.

The implementation attempts to leave the output state safe whenever a valid output structure is available.

The exact return semantics are documented in the public API and tested in the unit suite.

## 8. Native simulator

Location:

```text
simulation/native-controller/
├── include/
│   └── simulator.h
└── src/
    ├── main.c
    ├── console.c
    └── simulator.c
```

### main.c

Program entry point.

Responsible for initialization and execution of the console interface.

### console.c

Responsible for:

- Reading commands.
- Parsing arguments.
- Validating input.
- Displaying status.
- Showing help.
- Handling EOF.
- Rejecting oversized input.

### simulator.c

Responsible for:

- Simulator initialization.
- Thermal model.
- Controller execution.
- Mode changes.
- Manual relay requests.
- Sensor fault simulation.
- Temperature updates.
- State accessors.

## 9. Thermal simulation model

Default values:

| Parameter | Value |
|---|---:|
| Initial temperature | 22.0 °C |
| Target | 24.0 °C |
| Differential | 1.0 °C |
| Cooling step | 0.35 °C |
| Heating step | 0.15 °C |

For each simulation step:

- The controller evaluates the current input.
- The relay state is updated.
- The simulated temperature changes according to the relay state.
- The temperature is constrained to the supported range.

The model is intentionally simple.

It is used to validate control behavior, not to predict real room temperature or equipment performance.

## 10. Console interface

Supported commands:

| Command | Function |
|---|---|
| status | Display current state |
| temp VALUE | Change simulated temperature |
| mode auto | Select automatic mode |
| mode manual | Select manual mode |
| relay on | Request manual ON |
| relay off | Request manual OFF |
| sensor ok | Restore sensor validity |
| sensor fault | Simulate sensor failure |
| tick | Advance one simulation step |
| tick N | Advance N steps |
| help | Display help |
| quit | Exit |

The parser rejects:

- Missing parameters.
- Extra parameters.
- Unknown commands.
- Invalid numeric values.
- NaN and infinity.
- Out-of-range temperatures.
- Step counts outside 1 to 1000.
- Oversized input lines.

EOF must terminate the program cleanly.

## 11. Hardware abstraction strategy

The future STM32 firmware must not mix control decisions with direct hardware access.

The intended separation is:

```text
STM32 Application
       |
       +---- Sensor Interface
       |
       +---- Thermostat Core
       |
       +---- Relay Output Interface
       |
       +---- UART Communication Interface
```

The application will:

1. Acquire sensor data.
2. Validate acquisition status.
3. Build the Thermostat Core input.
4. Execute the core.
5. Apply the resulting output through the hardware interface.
6. Report state and faults.

The hardware interface will be implemented using the STM32 platform libraries.

The shared Thermostat Core will remain independent of those libraries.

## 12. ESP32 gateway software

The ESP32 firmware will manage:

- Wi-Fi.
- MQTT client.
- UART communication.
- Message serialization and parsing.
- Reconnection.
- Gateway diagnostics.
- Command forwarding.

It must not independently change the physical relay state.

Commands received over MQTT must be forwarded to the STM32 and acknowledged based on the controller's response.

## 13. Communication protocol

The UART protocol is not implemented yet.

Before implementation, define:

- Message framing.
- Message types.
- Protocol version.
- Sequence identifiers.
- Payload structure.
- Numeric representation.
- Error reporting.
- Timeout behavior.
- Invalid-message handling.
- Duplicate command handling.

The protocol should distinguish:

- Sensor telemetry.
- Controller state.
- Operating mode.
- Remote command requests.
- Command acknowledgements.
- Fault reports.
- Gateway diagnostics.

## 14. MQTT contract

MQTT topics and payloads are pending definition.

The final contract should distinguish:

- Device telemetry.
- Reported state.
- Command requests.
- Command results.
- Availability and diagnostics.

The contract must map to HomeLab's existing Device, Capability, Measurement, Command and Command Event model.

The backend remains responsible for application persistence and API exposure.

## 15. Testing strategy

### Unit tests

Test individual logic components independently.

Current suites:

```text
tests/unit/
├── thermostat/
│   └── test_thermostat.c
└── simulator/
    └── test_simulator.c
```

### Integration tests

Planned tests:

- Sensor interface with controller.
- Controller with relay interface.
- STM32 with ESP32 over UART.
- ESP32 with MQTT broker.
- Backend with MQTT messages.

### Acceptance tests

Planned end-to-end scenarios:

- Automatic activation.
- Automatic deactivation.
- Hysteresis behavior.
- Manual activation.
- Manual deactivation.
- Invalid sensor.
- Sensor recovery.
- Wi-Fi disconnection.
- Broker disconnection.
- Gateway restart.
- STM32 restart.
- HomeLab command acknowledgement.

## 16. Build environment

Current native environment:

- GCC 13.3.0.
- GNU Make 4.3.
- Git 2.43.0.

Compiler flags:

```text
-std=c11
-Wall
-Wextra
-Werror
-Wpedantic
```

## 17. Build commands

Run all unit tests:

```bash
make clean
make test
```

Build simulator:

```bash
make build/native_controller
```

Run simulator:

```bash
make simulator
```

Run individual suites:

```bash
make test-thermostat
make test-simulator
```

## 18. Current validation results

| Suite | Checks | Failures |
|---|---:|---:|
| Thermostat Core | 83 | 0 |
| Simulator | 78 | 0 |
| Total | 161 | 0 |

The native build and test execution have been validated with warnings treated as errors.

These results do not represent physical hardware validation.

## 19. Related documentation

- [Architecture](architecture.md)
- [Hardware Design](hardware-design.md)
- [Development Roadmap](development-roadmap.md)
- [Project README](../README.md)
