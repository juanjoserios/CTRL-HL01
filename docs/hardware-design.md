# CTRL-HL01 - Hardware Design

## 1. Purpose

This document describes the planned hardware architecture, component responsibilities, electrical interfaces and safety requirements of CTRL-HL01.

It distinguishes available components from components that are selected but not yet physically validated.

## 2. Hardware inventory

### 2.1 Main controller

**STM32 Nucleo-F446RE**

Role:

- Main controller.
- Sensor acquisition.
- Thermostat execution.
- GPIO output management.
- UART communication with ESP32.
- Local fault handling.

### 2.2 Communication gateway

**ESP32-S3-DevKitC-1-N8R8**

Role:

- Wi-Fi connectivity.
- MQTT communication.
- UART interface with STM32.
- Remote command forwarding.
- Telemetry transmission.

### 2.3 Relay module

Available hardware:

- Eight-channel relay module, 5 V.
- Separate one-channel relay module, 5 V.

Initial design reserves one channel of the eight-channel module for the prototype.

The remaining channels are not part of the initial implementation.

### 2.4 Sensor

Selected sensor: SHT31.

Expected functions:

- Temperature measurement.
- Relative humidity measurement.
- I2C communication.

The sensor has not yet been physically integrated or validated.

### 2.5 Other available equipment

- Breadboard.
- Jumper wires.
- Multimeter.
- Soldering equipment.
- Available power supplies.

Power supply ratings and final wiring arrangements must be verified before connection.

## 3. Hardware architecture

```text
                 STM32 NUCLEO-F446RE
                +--------------------+
                |                    |
       I2C -----| Sensor interface   |
       GPIO ----| Relay control      |
       UART ----| Communication      |
                |                    |
                +--------------------+
                          |
                          | UART
                          |
                +--------------------+
                | ESP32-S3            |
                | Wi-Fi / MQTT        |
                +--------------------+
                          |
                       Network
                          |
                    MQTT Broker
```

## 4. Sensor interface

### SHT31

The SHT31 is planned as the environmental sensor.

Interface:

- I2C.
- SDA.
- SCL.
- Supply.
- GND.

The planned logic supply is 3.3 V.

### Preliminary STM32 pin assignment

| Function | STM32 pin | Status |
|---|---|---|
| I2C SDA | PB9 / D14 | Preliminary |
| I2C SCL | PB8 / D15 | Preliminary |
| UART TX | PA9 / D8 | Preliminary |
| UART RX | PA10 / D2 | Preliminary |
| Relay control | PB0 / A3 | Preliminary |

These assignments are design candidates, not a finalized wiring specification.

They must be checked against the Nucleo board revision, connector pinout, alternate-function mapping and firmware configuration before physical wiring.

## 5. STM32 to ESP32 communication

The planned interface is UART.

Preliminary ESP32-S3 assignment:

| Function | GPIO |
|---|---|
| UART RX | GPIO17 |
| UART TX | GPIO18 |

The UART connection requires:

- STM32 TX connected to ESP32 RX.
- ESP32 TX connected to STM32 RX.
- Compatible 3.3 V logic levels.
- Common ground.
- Defined baud rate.
- Defined message framing.
- Error detection and recovery strategy.

The final pin configuration must be validated against the specific ESP32-S3 board and firmware configuration.

USART2 is intentionally avoided in the initial design because the Nucleo board uses it for the ST-LINK virtual COM interface.

## 6. Relay interface

### Confirmed functional behavior

According to the module specifications provided for this project:

- INx = 5 V: HIGH, relay activated.
- INx = 0 V: LOW, relay deactivated.
- When activated, the relay coil is energized.
- The NO contact closes against COM when activated.

The module is treated as active-HIGH at its input.

### Electrical compatibility

The STM32 GPIO operates at 3.3 V.

The relay module uses a 5 V activation level according to its stated specifications.

Direct connection must not be assumed safe or reliable.

Before selecting the final interface, verify:

- Input circuit topology.
- Input current requirements.
- Actual HIGH recognition threshold.
- Whether the input requires a 5 V signal.
- Whether the module includes optocouplers or transistor stages.
- Whether a JD-VCC supply arrangement exists.
- Whether the module has a common ground requirement.

A 74AHCT125 level translator has been considered as a possible interface.

Its suitability must be checked against the relay module's input current and electrical requirements. It is not yet an approved final design.

### Safe default state

The relay must remain deactivated during:

- Power-up.
- STM32 reset.
- GPIO initialization.
- Firmware failure.
- Invalid sensor conditions.

A hardware-defined safe state must be designed and verified.

A suitable external biasing arrangement may be required.

## 7. Relay contacts and prototype load

The relay module is intended to switch a low-voltage DC test load.

The first physical demonstration will use a lamp or equivalent low-voltage load as a visual indicator.

The relay contact ratings published for the module do not authorize using those voltages in the prototype.

**No mains voltage will be connected on a breadboard.**

Any future mains-voltage application requires a separate electrical safety design, suitable enclosure, insulation, clearances, protection and qualified installation.

## 8. Power architecture

The final power distribution has not yet been defined.

The design must consider:

- STM32 board supply requirements.
- ESP32-S3 supply requirements.
- Sensor supply.
- Relay module supply.
- Relay coil current.
- Ground reference.
- Startup current peaks.
- Supply noise.
- Decoupling.
- Protection against incorrect polarity.

Do not assume that one available supply can power every module safely.

Measure and verify the power supply ratings before wiring.

## 9. Electrical safety requirements

1. Never apply 5 V to a 3.3 V-only GPIO.
2. Never connect relay inputs directly to MCU outputs without verifying compatibility.
3. Verify common ground requirements.
4. Verify supply voltage and current capacity.
5. Keep mains voltage away from the breadboard prototype.
6. Test the relay first without an external load.
7. Confirm the OFF state during reset and startup.
8. Verify the output state with a multimeter.
9. Disconnect power before modifying wiring.
10. Do not assume that an optocoupler guarantees complete isolation in every module configuration.

## 10. Planned hardware validation sequence

### Stage A - Power validation

- Inspect board labels.
- Identify supply ratings.
- Measure output voltages.
- Verify ground references.

### Stage B - Sensor validation

- Connect SHT31.
- Detect its I2C address.
- Read temperature.
- Read humidity.
- Validate measurements.

### Stage C - Relay validation

- Inspect input labels and module topology.
- Verify input electrical requirements.
- Determine the level adaptation circuit.
- Test the relay without load.
- Confirm ON and OFF behavior.
- Confirm safe behavior during reset.

### Stage D - UART validation

- Verify TX/RX wiring.
- Establish serial communication.
- Test bidirectional messages.
- Test malformed messages and communication loss.

### Stage E - Integrated validation

- Combine sensor, controller, relay and gateway.
- Verify local control without Wi-Fi.
- Verify behavior during gateway restart.
- Verify behavior during broker disconnection.

## 11. Current status

Available:

- STM32 Nucleo-F446RE.
- ESP32-S3-DevKitC-1-N8R8.
- Relay modules.
- Basic prototyping tools.

Selected but not yet integrated:

- SHT31.

Pending verification:

- Power supply specifications.
- Relay input circuit.
- Level adaptation.
- Final GPIO assignments.
- Physical wiring.
- Complete hardware validation.

## 12. Related documentation

- [Architecture](architecture.md)
- [Software Design](software-design.md)
- [Development Roadmap](development-roadmap.md)
- [Project README](../README.md)
