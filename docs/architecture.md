# CTRL-HL01 - Architecture

## 1. Purpose

This document describes the system architecture of CTRL-HL01, an embedded environmental controller designed to operate autonomously while exposing telemetry and remote control capabilities through an IoT gateway.

The architecture separates local control, connectivity, messaging infrastructure and application integration.

## 2. Architectural principles

The system follows these principles:

1. Local control must not depend on network availability.
2. The STM32 is the authoritative controller for physical outputs.
3. The ESP32 is a communication gateway, not a replacement for the control unit.
4. Communication failures must not compromise local control.
5. Hardware access must remain separated from application logic.
6. The same control core must be reusable in simulation and embedded firmware.
7. HomeLab remains the central application and persistence layer.
8. Commands and telemetry must have explicit contracts.

## 3. High-level architecture

```text
                  HOME LAB V2
              Frontend / Backend
                       |
                  MQTT Adapter
                       |
                MOSQUITTO BROKER
                       |
                  ESP32-S3
               Wi-Fi / MQTT Gateway
                       |
                 UART Protocol
                       |
                STM32 NUCLEO
              Local Control Unit
                 /         \
              I2C           GPIO
               |              |
             SHT31        Relay Module
```

## 4. System components

### 4.1 STM32 Controller

Target hardware: STM32 Nucleo-F446RE.

Responsibilities:

- Initialize the controller.
- Acquire environmental measurements.
- Validate sensor data.
- Execute the Thermostat Core.
- Manage AUTO and MANUAL modes.
- Control physical outputs.
- Maintain a safe state during failures.
- Report measurements and controller status.
- Operate independently of Wi-Fi and MQTT.

The STM32 is the authority for relay activation.

Remote commands must pass through validation before they can affect the physical output.

### 4.2 ESP32 Gateway

Target hardware: ESP32-S3-DevKitC-1-N8R8.

Responsibilities:

- Establish Wi-Fi connectivity.
- Communicate with the STM32 over UART.
- Publish telemetry to MQTT.
- Receive remote commands.
- Forward validated command requests to the STM32.
- Manage broker disconnections and reconnections.
- Report gateway connectivity status.

The ESP32 does not independently decide whether cooling should be activated.

If communication is lost, the STM32 continues operating with its last valid local configuration.

### 4.3 MQTT Broker

Initial infrastructure: Eclipse Mosquitto.

Responsibilities:

- Receive telemetry publications.
- Distribute messages to subscribers.
- Receive command publications.
- Support communication between the gateway and HomeLab.

MQTT is the transport mechanism. It is not the source of truth for physical actuator state.

### 4.4 HomeLab Backend

HomeLab V2 is the application integration layer.

It will:

- Consume device telemetry.
- Map incoming measurements to existing domain entities.
- Persist measurements.
- Receive remote user commands.
- Publish command requests to MQTT.
- Process device acknowledgements and reported states.
- Expose data through the existing REST API.

The integration must reuse the existing HomeLab model rather than create a parallel device-management system.

## 5. Control and communication separation

The system has two independent operational paths.

### Local control path

```text
SHT31
  |
  v
STM32 Sensor Acquisition
  |
  v
Input Validation
  |
  v
Thermostat Core
  |
  v
Output Management
  |
  v
Relay
```

This path must remain operational without network connectivity.

### Remote communication path

```text
STM32
  |
  v
UART
  |
  v
ESP32
  |
  v
Wi-Fi
  |
  v
MQTT Broker
  |
  v
HomeLab Backend
  |
  v
PostgreSQL / REST API
  |
  v
Frontend
```

The remote path provides monitoring and control requests. It must never bypass local safety validation.

## 6. Operating modes

### AUTO

The Thermostat Core determines the relay state using temperature, target temperature and differential.

### MANUAL

A manual ON or OFF request determines the desired relay state, provided the sensor is valid.

### Safety override

Invalid sensor data forces the relay OFF, regardless of the selected mode.

This rule is part of the local controller and cannot be overridden by a remote command.

## 7. Communication failure strategy

| Failure | Expected behavior |
|---|---|
| Wi-Fi unavailable | Local control continues |
| MQTT broker unavailable | Local control continues |
| HomeLab backend unavailable | Local control continues |
| UART communication lost | Local control continues |
| Invalid sensor reading | Relay OFF |
| Invalid configuration | Safe output state |
| STM32 reset | Hardware output must remain safe |
| ESP32 reset | STM32 continues local operation |

The final reset behavior must also be verified electrically, not only through software.

## 8. Command authority

A remote command is a request, not proof that an actuator changed state.

The intended sequence is:

1. HomeLab creates a command.
2. Backend publishes the request through MQTT.
3. ESP32 receives the request.
4. ESP32 forwards it through UART.
5. STM32 validates the request.
6. STM32 applies the allowed state transition.
7. STM32 reports the resulting state.
8. ESP32 publishes the acknowledgement and reported state.
9. HomeLab updates command status and device state.

The physical state reported by the STM32 is authoritative.

## 9. HomeLab integration

The planned mapping uses existing entities:

- Device.
- Capability.
- Measurement.
- Command.
- Command Event.
- Reported capability state.
- Desired capability state.

The device will expose temperature, humidity, operating mode and relay state through appropriate capabilities.

The exact capability identifiers and MQTT payload contracts will be defined during the integration stage.

## 10. Architectural boundaries

The project is divided into these responsibilities:

| Layer | Responsibility |
|---|---|
| Thermostat Core | Control decisions |
| Hardware abstraction | Physical peripherals |
| STM32 application | Local orchestration |
| ESP32 gateway | Network communication |
| MQTT infrastructure | Message transport |
| HomeLab backend | Application integration |
| PostgreSQL | Persistent data |
| Frontend | User interaction and monitoring |

## 11. Current implementation status

Implemented and tested:

- Portable Thermostat Core in C.
- Native Linux simulator.
- Console interface.
- Unit tests for the control core and simulator.

Not yet implemented:

- STM32 firmware.
- ESP32 gateway firmware.
- UART protocol.
- MQTT integration.
- Physical sensor acquisition.
- Physical relay control.
- HomeLab integration.

## 12. Related documentation

- [Hardware Design](hardware-design.md)
- [Software Design](software-design.md)
- [Development Roadmap](development-roadmap.md)
- [Project README](../README.md)
