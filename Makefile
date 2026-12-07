CC := gcc
PYTHON := python3

CPPFLAGS := \
	-Ifirmware/shared/thermostat/include \
	-Isimulation/native-controller/include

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
SIMULATOR_TEST_SOURCE := tests/unit/simulator/test_simulator.c
SIMULATOR_TEST_BINARY := $(BUILD_DIR)/test_simulator

CONSOLE_SOURCE := simulation/native-controller/src/console.c
MAIN_SOURCE := simulation/native-controller/src/main.c
SIMULATOR_BINARY := $(BUILD_DIR)/native_controller

JSONL_CONSOLE_SOURCE := simulation/native-controller/src/jsonl_console.c
JSONL_MAIN_SOURCE := simulation/native-controller/src/jsonl_main.c
JSONL_SIMULATOR_BINARY := $(BUILD_DIR)/native_controller_jsonl

.PHONY: all test test-thermostat test-simulator test-jsonl simulator simulator-jsonl clean test-console

all: test $(SIMULATOR_BINARY) $(JSONL_SIMULATOR_BINARY)

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(THERMOSTAT_TEST_BINARY): $(THERMOSTAT_SOURCE) $(THERMOSTAT_TEST_SOURCE) \
                           $(THERMOSTAT_HEADER) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) \
		$(THERMOSTAT_SOURCE) $(THERMOSTAT_TEST_SOURCE) \
		$(LDFLAGS) $(LDLIBS) -o $@

$(SIMULATOR_TEST_BINARY): $(THERMOSTAT_SOURCE) $(SIMULATOR_SOURCE) \
                          $(SIMULATOR_TEST_SOURCE) \
                          $(THERMOSTAT_HEADER) $(SIMULATOR_HEADER) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) \
		$(THERMOSTAT_SOURCE) $(SIMULATOR_SOURCE) \
		$(SIMULATOR_TEST_SOURCE) \
		$(LDFLAGS) $(LDLIBS) -o $@

$(SIMULATOR_BINARY): $(THERMOSTAT_SOURCE) $(SIMULATOR_SOURCE) \
                     $(CONSOLE_SOURCE) $(MAIN_SOURCE) \
                     $(THERMOSTAT_HEADER) $(SIMULATOR_HEADER) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) \
		$(THERMOSTAT_SOURCE) $(SIMULATOR_SOURCE) \
		$(CONSOLE_SOURCE) $(MAIN_SOURCE) \
		$(LDFLAGS) $(LDLIBS) -o $@

$(JSONL_SIMULATOR_BINARY): $(THERMOSTAT_SOURCE) $(SIMULATOR_SOURCE) \
                              $(JSONL_CONSOLE_SOURCE) $(JSONL_MAIN_SOURCE) \
                              $(THERMOSTAT_HEADER) $(SIMULATOR_HEADER) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) \
		$(THERMOSTAT_SOURCE) $(SIMULATOR_SOURCE) \
		$(JSONL_CONSOLE_SOURCE) $(JSONL_MAIN_SOURCE) \
		$(LDFLAGS) $(LDLIBS) -o $@

test-thermostat: $(THERMOSTAT_TEST_BINARY)
	./$(THERMOSTAT_TEST_BINARY)

test-simulator: $(SIMULATOR_TEST_BINARY)
	./$(SIMULATOR_TEST_BINARY)

test-jsonl: $(JSONL_SIMULATOR_BINARY) tests/integration/test_jsonl_protocol.py
	$(PYTHON) tests/integration/test_jsonl_protocol.py

test-console: $(SIMULATOR_BINARY) tests/integration/test_native_console.py
	$(PYTHON) tests/integration/test_native_console.py

test: test-thermostat test-simulator test-jsonl test-console

simulator: $(SIMULATOR_BINARY)
	./$(SIMULATOR_BINARY)

simulator-jsonl: $(JSONL_SIMULATOR_BINARY)
	./$(JSONL_SIMULATOR_BINARY)

clean:
	rm -rf $(BUILD_DIR)
