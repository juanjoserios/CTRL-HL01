# CTRL-HL01 - Development Roadmap

## 1. Purpose

This document defines the development stages, deliverables, dependencies and acceptance criteria for CTRL-HL01.

The roadmap distinguishes completed native software work from future embedded implementation and physical validation.

## 2. Development methodology

Each stage follows this workflow:

1. Define scope.
2. Implement the required functionality.
3. Run automated tests.
4. Compile with strict warnings.
5. Perform functional validation.
6. Review implementation and documentation.
7. Record the result.
8. Move to the next stage.

A stage is not considered complete solely because its code compiles.

Physical integration requires physical evidence.

## 3. Stage 1 - Project structure

Status: COMPLETED.

Deliverables:

- Initial directory structure.
- Git repository initialized.
- Makefile.
- Git ignore configuration.
- Native compilation environment.

Acceptance:

- Project structure exists.
- GCC and Make are available.
- Build directories are excluded from Git.

## 4. Stage 2 - Thermostat Core

Status: IMPLEMENTED AND TESTED.

Deliverables:

- Portable C implementation.
- Public API.
- AUTO mode.
- MANUAL mode.
- Hysteresis.
- Configuration validation.
- Sensor validation.
- Fault handling.
- Unit tests.

Validation:

- 83 checks.
- 0 failures.
- Strict compiler flags.
- No compiler warnings.

Acceptance:

- Control behavior matches the defined thresholds.
- Invalid sensor data forces OFF.
- Invalid configurations are rejected.
- Core has no dependency on hardware libraries.

## 5. Stage 3 - Native simulator

Status: IMPLEMENTED AND TESTED.

Deliverables:

- Native simulator.
- Thermal model.
- Console interface.
- Command parsing.
- Input validation.
- Sensor fault simulation.
- Manual and automatic operation.
- Unit tests.

Validation:

- 78 checks.
- 0 failures.
- Functional command-line tests.
- Invalid input tests.
- Long-line handling.
- EOF handling.
- Native build.

Combined test result:

- 161 checks.
- 0 failures.

Acceptance:

- Simulator uses the shared Thermostat Core.
- State transitions are reproducible.
- Invalid commands do not corrupt simulator state.
- Build succeeds with strict compiler flags.

## 6. Stage 4 - Documentation and initial release

Status: IN PROGRESS.

Deliverables:

- Complete README.
- Architecture documentation.
- Hardware design documentation.
- Software design documentation.
- Development roadmap.
- Repository consistency review.

Validation:

- Review file references.
- Review technical statements.
- Confirm implemented versus pending status.
- Run complete test suite.
- Build native executable.
- Check whitespace and Git changes.

Acceptance:

- Documentation matches the implementation.
- No unverified hardware claim is presented as fact.
- Repository is ready for initial commit.

## 7. Stage 5 - Hardware abstraction

Status: PENDING.

Scope:

- Define hardware-independent application interfaces.
- Separate sensor acquisition from control logic.
- Separate relay output from control decisions.
- Define controller initialization.
- Define safe output initialization.
- Define fault reporting.
- Prepare shared core integration.

Acceptance:

- Thermostat Core remains portable.
- Hardware-specific code is isolated.
- Startup output behavior is defined.
- Interfaces can be tested independently.

## 8. Stage 6 - STM32 firmware

Status: PENDING.

Target: STM32 Nucleo-F446RE.

Scope:

- Configure STM32 development project.
- Configure GPIO.
- Configure I2C.
- Configure UART.
- Integrate SHT31 driver.
- Integrate Thermostat Core.
- Implement relay output.
- Implement fault handling.
- Implement watchdog strategy.
- Implement periodic control execution.

Acceptance:

- Sensor data is acquired correctly.
- Measurements are validated.
- Control logic behaves as in native tests.
- Relay follows controller output.
- Sensor failure forces OFF.
- Local control works without ESP32 or Wi-Fi.
- Startup and reset behavior are safe.

## 9. Stage 7 - ESP32 gateway

Status: PENDING.

Target: ESP32-S3-DevKitC-1-N8R8.

Scope:

- Configure ESP32 project.
- Configure Wi-Fi.
- Configure UART.
- Define communication protocol.
- Implement message parsing.
- Implement MQTT client.
- Implement reconnection.
- Implement command forwarding.
- Implement gateway diagnostics.

Acceptance:

- Bidirectional UART communication works.
- Invalid messages are rejected safely.
- Wi-Fi reconnection works.
- MQTT reconnection works.
- Gateway restart does not compromise local STM32 control.

## 10. Stage 8 - MQTT infrastructure

Status: PENDING.

Scope:

- Deploy Mosquitto.
- Define topic hierarchy.
- Define telemetry payloads.
- Define command payloads.
- Define acknowledgement payloads.
- Configure authentication.
- Validate with MQTTX.
- Document broker configuration.

Acceptance:

- Telemetry can be published and consumed.
- Commands reach the gateway.
- Acknowledgements are observable.
- Invalid payloads are rejected.
- Broker disconnection does not interrupt local control.

## 11. Stage 9 - HomeLab integration

Status: PENDING.

Scope:

- Register CTRL-HL01 as a device.
- Associate capabilities.
- Map telemetry to measurements.
- Map reported states.
- Map command requests.
- Process command events.
- Persist data in PostgreSQL.
- Expose data through the existing backend API.
- Display device information in the frontend.

Acceptance:

- Device is represented using existing HomeLab entities.
- Telemetry is persisted correctly.
- Commands have traceable lifecycle states.
- Reported state reflects controller feedback.
- Frontend displays actual device measurements.
- No duplicate device-management model is introduced.

## 12. Stage 10 - Integrated validation

Status: PENDING.

Scope:

- Sensor physical validation.
- Relay electrical validation.
- UART validation.
- MQTT validation.
- End-to-end HomeLab integration.
- Power-cycle tests.
- Network failure tests.
- Gateway restart tests.
- Controller restart tests.
- Long-running stability tests.

Acceptance:

- Local control remains autonomous.
- Sensor faults force a safe output.
- Network failures do not disable local control.
- Commands are acknowledged accurately.
- Reported states correspond to controller output.
- Recovery behavior is predictable.
- Tests are documented and reproducible.

## 13. Dependencies

```text
Stage 1
   |
   v
Stage 2
   |
   v
Stage 3
   |
   v
Stage 4
   |
   v
Stage 5
   |
   v
Stage 6
   |
   +----------+
   |          |
   v          v
Stage 7    Hardware
   |       Validation
   v          |
Stage 8       |
   |          |
   +-----+----+
         |
         v
      Stage 9
         |
         v
      Stage 10
```

Some activities may overlap, but the acceptance criteria of each dependent stage must be satisfied before considering the complete system validated.

## 14. Release and Git policy

The initial repository commit will be created after:

- Documentation review.
- Full test execution.
- Native build.
- Git whitespace checks.
- Repository status inspection.

Subsequent commits should represent coherent development stages.

No stage should be marked complete without evidence.

## 15. Current project status

| Area | Status |
|---|---|
| Project structure | Complete |
| Thermostat Core | Implemented and tested |
| Native simulator | Implemented and tested |
| Documentation | In progress |
| Hardware abstraction | Pending |
| STM32 firmware | Pending |
| ESP32 firmware | Pending |
| UART protocol | Pending |
| MQTT infrastructure | Pending |
| HomeLab integration | Pending |
| Physical validation | Pending |

## 16. Related documentation

- [Architecture](architecture.md)
- [Hardware Design](hardware-design.md)
- [Software Design](software-design.md)
- [Project README](../README.md)
