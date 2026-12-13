CC := gcc
PYTHON := python3

CPPFLAGS := \
	-Ifirmware/shared/thermostat/include \
	-Isimulation/native-controller/include \
	-Ifirmware/shared/controller/include \
	-Ifirmware/shared/sensor_status_ui/include \
	-Ifirmware/shared/sht31_protocol/include

CFLAGS := -std=c11 -Wall -Wextra -Werror -Wpedantic
LDFLAGS :=
LDLIBS := -lm

BUILD_DIR := build

THERMOSTAT_SOURCE := firmware/shared/thermostat/src/thermostat.c
THERMOSTAT_HEADER := firmware/shared/thermostat/include/thermostat.h

THERMOSTAT_TEST_SOURCE := tests/unit/thermostat/test_thermostat.c
THERMOSTAT_TEST_BINARY := $(BUILD_DIR)/test_thermostat

SIMULATOR_SOURCE := simulation/native-controller/src/simulator.c
SIMULATOR_HEADER := simulation/native-controller/include/simulator.h

SIMULATED_SENSOR_SOURCE := simulation/native-controller/src/simulated_sensor.c
SIMULATED_RELAY_SOURCE := simulation/native-controller/src/simulated_relay.c
SIMULATED_HEADERS := simulation/native-controller/include/simulated_sensor.h simulation/native-controller/include/simulated_relay.h

CONTROLLER_SOURCE := firmware/shared/controller/src/thermostat_controller.c
CONTROLLER_HEADERS := firmware/shared/controller/include/thermostat_controller.h firmware/shared/controller/include/thermostat_io.h
CONTROLLER_TEST_SOURCE := tests/unit/controller/test_controller.c
CONTROLLER_TEST_BINARY := $(BUILD_DIR)/test_controller

SENSOR_STATUS_UI_SOURCE := firmware/shared/sensor_status_ui/src/sensor_status_ui.c
SENSOR_STATUS_UI_HEADER := firmware/shared/sensor_status_ui/include/sensor_status_ui.h
SENSOR_STATUS_UI_TEST_SOURCE := tests/unit/ui/test_sensor_status_ui.c
SENSOR_STATUS_UI_TEST_BINARY := $(BUILD_DIR)/test_sensor_status_ui

SHT31_PROTOCOL_SOURCE := firmware/shared/sht31_protocol/src/sht31_protocol.c
SHT31_PROTOCOL_HEADER := firmware/shared/sht31_protocol/include/sht31_protocol.h
SHT31_PROTOCOL_TEST_SOURCE := tests/unit/sht31/test_sht31_protocol.c
SHT31_PROTOCOL_TEST_BINARY := $(BUILD_DIR)/test_sht31_protocol

SHT31_I2C_DRIVER_SOURCE := firmware/esp32-controller/components/sht31_i2c/sht31_i2c.c
SHT31_I2C_DRIVER_HEADER := firmware/esp32-controller/components/sht31_i2c/include/sht31_i2c.h
SHT31_I2C_MOCK_SOURCE := tests/mocks/esp_idf/src/mock_i2c_master.c
SHT31_I2C_MOCK_HEADER := tests/mocks/esp_idf/mock_i2c_master.h
SHT31_I2C_TEST_SOURCE := tests/unit/sht31/test_sht31_i2c.c
SHT31_I2C_TEST_BINARY := $(BUILD_DIR)/test_sht31_i2c
SHT31_I2C_MOCK_CPPFLAGS := -Itests/mocks/esp_idf/include -Itests/mocks/esp_idf
SHT31_ADAPTER_SOURCE := firmware/esp32-controller/components/sht31_sensor_adapter/sht31_sensor_adapter.c
SHT31_ADAPTER_HEADER := firmware/esp32-controller/components/sht31_sensor_adapter/include/sht31_sensor_adapter.h
SHT31_ADAPTER_TEST_SOURCE := tests/unit/sht31/test_sht31_sensor_adapter.c
SHT31_ADAPTER_TEST_BINARY := $(BUILD_DIR)/test_sht31_sensor_adapter
SHT31_CONTROLLER_INTEGRATION_TEST_SOURCE := tests/unit/sht31/test_sht31_controller_integration.c
SHT31_CONTROLLER_INTEGRATION_TEST_BINARY := $(BUILD_DIR)/test_sht31_controller_integration
SIMULATOR_TEST_SOURCE := tests/unit/simulator/test_simulator.c
SIMULATOR_TEST_BINARY := $(BUILD_DIR)/test_simulator

CONSOLE_SOURCE := simulation/native-controller/src/console.c
MAIN_SOURCE := simulation/native-controller/src/main.c
SIMULATOR_BINARY := $(BUILD_DIR)/native_controller

JSONL_CONSOLE_SOURCE := simulation/native-controller/src/jsonl_console.c
JSONL_MAIN_SOURCE := simulation/native-controller/src/jsonl_main.c
JSONL_SIMULATOR_BINARY := $(BUILD_DIR)/native_controller_jsonl

.PHONY: all test test-thermostat test-simulator test-controller test-sensor-ui test-sht31-protocol test-sht31-i2c test-sht31-adapter test-sht31-controller test-jsonl simulator simulator-jsonl clean test-console

all: test $(SIMULATOR_BINARY) $(JSONL_SIMULATOR_BINARY)

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(THERMOSTAT_TEST_BINARY): $(THERMOSTAT_SOURCE) $(THERMOSTAT_TEST_SOURCE) \
                           $(THERMOSTAT_HEADER) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) \
		$(THERMOSTAT_SOURCE) $(THERMOSTAT_TEST_SOURCE) \
		$(LDFLAGS) $(LDLIBS) -o $@

$(SIMULATOR_TEST_BINARY): $(THERMOSTAT_SOURCE) $(CONTROLLER_SOURCE) $(SIMULATOR_SOURCE) $(SIMULATED_SENSOR_SOURCE) $(SIMULATED_RELAY_SOURCE) \
                          $(SIMULATOR_TEST_SOURCE) \
                          $(THERMOSTAT_HEADER) $(SIMULATOR_HEADER) $(CONTROLLER_HEADERS) $(SIMULATED_HEADERS) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) \
		$(THERMOSTAT_SOURCE) $(CONTROLLER_SOURCE) $(SIMULATOR_SOURCE) $(SIMULATED_SENSOR_SOURCE) $(SIMULATED_RELAY_SOURCE) \
		$(SIMULATOR_TEST_SOURCE) \
		$(LDFLAGS) $(LDLIBS) -o $@

$(SIMULATOR_BINARY): $(THERMOSTAT_SOURCE) $(CONTROLLER_SOURCE) $(SIMULATOR_SOURCE) $(SIMULATED_SENSOR_SOURCE) $(SIMULATED_RELAY_SOURCE) \
                     $(CONSOLE_SOURCE) $(MAIN_SOURCE) \
                     $(THERMOSTAT_HEADER) $(SIMULATOR_HEADER) $(CONTROLLER_HEADERS) $(SIMULATED_HEADERS) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) \
		$(THERMOSTAT_SOURCE) $(CONTROLLER_SOURCE) $(SIMULATOR_SOURCE) $(SIMULATED_SENSOR_SOURCE) $(SIMULATED_RELAY_SOURCE) \
		$(CONSOLE_SOURCE) $(MAIN_SOURCE) \
		$(LDFLAGS) $(LDLIBS) -o $@

$(JSONL_SIMULATOR_BINARY): $(THERMOSTAT_SOURCE) $(CONTROLLER_SOURCE) $(SIMULATOR_SOURCE) $(SIMULATED_SENSOR_SOURCE) $(SIMULATED_RELAY_SOURCE) \
                              $(JSONL_CONSOLE_SOURCE) $(JSONL_MAIN_SOURCE) \
                              $(THERMOSTAT_HEADER) $(SIMULATOR_HEADER) $(CONTROLLER_HEADERS) $(SIMULATED_HEADERS) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) \
		$(THERMOSTAT_SOURCE) $(CONTROLLER_SOURCE) $(SIMULATOR_SOURCE) $(SIMULATED_SENSOR_SOURCE) $(SIMULATED_RELAY_SOURCE) \
		$(JSONL_CONSOLE_SOURCE) $(JSONL_MAIN_SOURCE) \
		$(LDFLAGS) $(LDLIBS) -o $@

$(CONTROLLER_TEST_BINARY): $(THERMOSTAT_SOURCE) $(CONTROLLER_SOURCE) $(CONTROLLER_TEST_SOURCE) $(THERMOSTAT_HEADER) $(CONTROLLER_HEADERS) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) \
		$(THERMOSTAT_SOURCE) $(CONTROLLER_SOURCE) \
		$(CONTROLLER_TEST_SOURCE) \
		$(LDFLAGS) $(LDLIBS) -o $@

test-controller: $(CONTROLLER_TEST_BINARY)
	./$(CONTROLLER_TEST_BINARY)

$(SENSOR_STATUS_UI_TEST_BINARY): $(SENSOR_STATUS_UI_SOURCE) $(SENSOR_STATUS_UI_TEST_SOURCE) \
                                $(SENSOR_STATUS_UI_HEADER) firmware/shared/controller/include/thermostat_io.h | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) \
		$(SENSOR_STATUS_UI_SOURCE) $(SENSOR_STATUS_UI_TEST_SOURCE) \
		$(LDFLAGS) $(LDLIBS) -o $@

test-sensor-ui: $(SENSOR_STATUS_UI_TEST_BINARY)
	./$(SENSOR_STATUS_UI_TEST_BINARY)

$(SHT31_PROTOCOL_TEST_BINARY): $(SHT31_PROTOCOL_SOURCE) $(SHT31_PROTOCOL_TEST_SOURCE) \
                               $(SHT31_PROTOCOL_HEADER) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) \
		$(SHT31_PROTOCOL_SOURCE) $(SHT31_PROTOCOL_TEST_SOURCE) \
		$(LDFLAGS) $(LDLIBS) -o $@

test-sht31-protocol: $(SHT31_PROTOCOL_TEST_BINARY)
	./$(SHT31_PROTOCOL_TEST_BINARY)

$(SHT31_I2C_TEST_BINARY): $(SHT31_I2C_DRIVER_SOURCE) $(SHT31_I2C_DRIVER_HEADER) \
                           $(SHT31_PROTOCOL_SOURCE) $(SHT31_PROTOCOL_HEADER) \
                           $(SHT31_I2C_MOCK_SOURCE) $(SHT31_I2C_MOCK_HEADER) \
                           $(SHT31_I2C_TEST_SOURCE) | $(BUILD_DIR)
	$(CC) $(SHT31_I2C_MOCK_CPPFLAGS) $(CFLAGS) \
		-Ifirmware/esp32-controller/components/sht31_i2c/include \
		-Ifirmware/shared/sht31_protocol/include \
		$(SHT31_I2C_DRIVER_SOURCE) $(SHT31_PROTOCOL_SOURCE) \
		$(SHT31_I2C_MOCK_SOURCE) $(SHT31_I2C_TEST_SOURCE) \
		$(LDFLAGS) $(LDLIBS) -o $@

test-sht31-i2c: $(SHT31_I2C_TEST_BINARY)
	./$(SHT31_I2C_TEST_BINARY)

$(SHT31_ADAPTER_TEST_BINARY): $(SHT31_ADAPTER_SOURCE) $(SHT31_ADAPTER_HEADER) \
                              $(SHT31_I2C_DRIVER_SOURCE) $(SHT31_I2C_DRIVER_HEADER) \
                              $(SHT31_PROTOCOL_SOURCE) $(SHT31_PROTOCOL_HEADER) \
                              $(SHT31_I2C_MOCK_SOURCE) $(SHT31_I2C_MOCK_HEADER) \
                              $(SHT31_ADAPTER_TEST_SOURCE) \
                              firmware/shared/controller/include/thermostat_io.h | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(SHT31_I2C_MOCK_CPPFLAGS) $(CFLAGS) \
		-Ifirmware/esp32-controller/components/sht31_i2c/include \
		-Ifirmware/esp32-controller/components/sht31_sensor_adapter/include \
		$(SHT31_ADAPTER_SOURCE) $(SHT31_I2C_DRIVER_SOURCE) \
		$(SHT31_PROTOCOL_SOURCE) $(SHT31_I2C_MOCK_SOURCE) \
		$(SHT31_ADAPTER_TEST_SOURCE) \
		$(LDFLAGS) $(LDLIBS) -o $@

test-sht31-adapter: $(SHT31_ADAPTER_TEST_BINARY)
	./$(SHT31_ADAPTER_TEST_BINARY)

$(SHT31_CONTROLLER_INTEGRATION_TEST_BINARY): \
        $(THERMOSTAT_SOURCE) $(THERMOSTAT_HEADER) \
        $(CONTROLLER_SOURCE) $(CONTROLLER_HEADERS) \
        $(SHT31_ADAPTER_SOURCE) $(SHT31_ADAPTER_HEADER) \
        $(SHT31_I2C_DRIVER_SOURCE) $(SHT31_I2C_DRIVER_HEADER) \
        $(SHT31_PROTOCOL_SOURCE) $(SHT31_PROTOCOL_HEADER) \
        $(SHT31_I2C_MOCK_SOURCE) $(SHT31_I2C_MOCK_HEADER) \
        $(SHT31_CONTROLLER_INTEGRATION_TEST_SOURCE) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(SHT31_I2C_MOCK_CPPFLAGS) $(CFLAGS) \
		-Ifirmware/esp32-controller/components/sht31_i2c/include \
		-Ifirmware/esp32-controller/components/sht31_sensor_adapter/include \
		$(THERMOSTAT_SOURCE) $(CONTROLLER_SOURCE) \
		$(SHT31_ADAPTER_SOURCE) $(SHT31_I2C_DRIVER_SOURCE) \
		$(SHT31_PROTOCOL_SOURCE) $(SHT31_I2C_MOCK_SOURCE) \
		$(SHT31_CONTROLLER_INTEGRATION_TEST_SOURCE) \
		$(LDFLAGS) $(LDLIBS) -o $@

test-sht31-controller: $(SHT31_CONTROLLER_INTEGRATION_TEST_BINARY)
	./$(SHT31_CONTROLLER_INTEGRATION_TEST_BINARY)

test-thermostat: $(THERMOSTAT_TEST_BINARY)
	./$(THERMOSTAT_TEST_BINARY)

test-simulator: $(SIMULATOR_TEST_BINARY)
	./$(SIMULATOR_TEST_BINARY)

test-jsonl: $(JSONL_SIMULATOR_BINARY) tests/integration/test_jsonl_protocol.py
	$(PYTHON) tests/integration/test_jsonl_protocol.py

test-console: $(SIMULATOR_BINARY) tests/integration/test_native_console.py
	$(PYTHON) tests/integration/test_native_console.py

test: test-thermostat test-controller test-sensor-ui test-sht31-protocol test-sht31-i2c test-sht31-adapter test-sht31-controller test-simulator test-jsonl test-console

simulator: $(SIMULATOR_BINARY)
	./$(SIMULATOR_BINARY)

simulator-jsonl: $(JSONL_SIMULATOR_BINARY)
	./$(JSONL_SIMULATOR_BINARY)

clean:
	rm -rf $(BUILD_DIR)
