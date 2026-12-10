import json
import subprocess
import unittest
from pathlib import Path


PROJECT_ROOT = Path(__file__).resolve().parents[2]
SIMULATOR_BINARY = PROJECT_ROOT / "build" / "native_controller_jsonl"


def run_simulator(input_data: str, args=None):
    if not SIMULATOR_BINARY.is_file():
        raise AssertionError(
            f"No existe el ejecutable: {SIMULATOR_BINARY}"
        )

    process = subprocess.run(
        [str(SIMULATOR_BINARY), *(args or [])],
        cwd=PROJECT_ROOT,
        input=input_data,
        capture_output=True,
        text=True,
        timeout=10,
        check=False,
    )

    if process.returncode != 0:
        raise AssertionError(
            f"El simulador terminó con código {process.returncode}.\n"
            f"stderr:\n{process.stderr}\n"
            f"stdout:\n{process.stdout}"
        )

    events = []

    for line_number, line in enumerate(
        process.stdout.splitlines(),
        start=1,
    ):
        if not line.strip():
            continue

        try:
            event = json.loads(line)
        except json.JSONDecodeError as error:
            raise AssertionError(
                f"stdout contiene JSON inválido en línea "
                f"{line_number}: {line}"
            ) from error

        if not isinstance(event, dict):
            raise AssertionError(
                f"Evento JSON inválido en línea {line_number}."
            )

        events.append(event)

    return process, events


def get_results(events):
    return [
        event
        for event in events
        if event.get("eventType") == "command-result"
    ]


def get_snapshots(events):
    return [
        event
        for event in events
        if event.get("eventType") != "command-result"
    ]


class JsonlProtocolTests(unittest.TestCase):

    def test_startup_configuration_auto_applies_before_first_snapshot(self):
        _, events = run_simulator(
            "quit\n",
            [
                "--initial-target-temperature",
                "21",
                "--initial-mode",
                "AUTO",
            ],
        )

        snapshots = get_snapshots(events)

        self.assertEqual(len(snapshots), 1)
        self.assertEqual(snapshots[0]["temperatureC"], 22)
        self.assertEqual(snapshots[0]["targetTemperatureC"], 21)
        self.assertTrue(snapshots[0]["relayOn"])
        self.assertEqual(
            snapshots[0]["instantaneousPowerWatts"],
            1000,
        )

    def test_startup_configuration_manual_starts_relay_off(self):
        command_id = "55555555-5555-4555-8555-555555555555"

        _, events = run_simulator(
            f"command {command_id} SET_RELAY true\nquit\n",
            [
                "--initial-target-temperature",
                "21",
                "--initial-mode",
                "MANUAL",
            ],
        )

        results = get_results(events)
        snapshots = get_snapshots(events)

        self.assertEqual(len(results), 1)
        self.assertEqual(len(snapshots), 2)

        self.assertEqual(snapshots[0]["targetTemperatureC"], 21)
        self.assertFalse(snapshots[0]["relayOn"])
        self.assertEqual(
            snapshots[0]["instantaneousPowerWatts"],
            0,
        )

        self.assertEqual(results[0]["status"], "ACKNOWLEDGED")
        self.assertEqual(results[0]["reportedValue"], True)
        self.assertTrue(snapshots[1]["relayOn"])

    def test_invalid_startup_arguments_are_rejected(self):
        invalid_arguments = [
            ["--initial-target-temperature"],
            ["--initial-mode"],
            ["--initial-mode", "INVALID"],
            ["--initial-target-temperature", "nan"],
            ["--initial-target-temperature", "inf"],
            ["--initial-target-temperature", "21xyz"],
            ["--initial-target-temperature", "125"],
            [
                "--initial-target-temperature",
                "21",
                "--initial-target-temperature",
                "22",
            ],
            [
                "--initial-mode",
                "AUTO",
                "--initial-mode",
                "MANUAL",
            ],
            ["--unknown-option"],
        ]

        for arguments in invalid_arguments:
            with self.subTest(arguments=arguments):
                process = subprocess.run(
                    [str(SIMULATOR_BINARY), *arguments],
                    cwd=PROJECT_ROOT,
                    input="quit\n",
                    capture_output=True,
                    text=True,
                    timeout=10,
                    check=False,
                )

                self.assertNotEqual(process.returncode, 0)
                self.assertEqual(process.stdout, "")
                self.assertTrue(process.stderr.strip())


    def test_automatic_cooling_and_target_command(self):
        command_id = (
            "11111111-1111-4111-8111-111111111111"
        )

        _, events = run_simulator(
            f"command {command_id} "
            "SET_TARGET_TEMPERATURE 20\n"
            "quit\n"
        )

        results = get_results(events)
        snapshots = get_snapshots(events)

        self.assertEqual(len(results), 1)
        self.assertEqual(len(snapshots), 2)

        self.assertEqual(
            results[0]["commandId"],
            command_id,
        )
        self.assertEqual(
            results[0]["status"],
            "ACKNOWLEDGED",
        )
        self.assertEqual(
            results[0]["capabilityCode"],
            "TARGET_TEMPERATURE",
        )
        self.assertEqual(results[0]["reportedValue"], 20)
        self.assertIsNone(results[0]["errorCode"])

        self.assertEqual(
            snapshots[0]["temperatureC"],
            22,
        )
        self.assertFalse(snapshots[0]["relayOn"])

        self.assertEqual(
            snapshots[1]["targetTemperatureC"],
            20,
        )
        self.assertTrue(snapshots[1]["relayOn"])
        self.assertEqual(
            snapshots[1]["instantaneousPowerWatts"],
            1000,
        )

    def test_invalid_values_and_unsupported_commands(self):
        commands = [
            "command 11111111-1111-4111-8111-111111111111 "
            "SET_TARGET_TEMPERATURE nan",

            "command 22222222-2222-4222-8222-222222222222 "
            "SET_TARGET_TEMPERATURE 126",

            "command 33333333-3333-4333-8333-333333333333 "
            "SET_COOLING_MODE AUTO",
        ]

        _, events = run_simulator(
            "\n".join(commands) + "\nquit\n"
        )

        results = get_results(events)
        snapshots = get_snapshots(events)

        self.assertEqual(len(results), 3)
        self.assertEqual(len(snapshots), 4)

        for result in results[:2]:
            self.assertEqual(result["status"], "FAILED")
            self.assertEqual(
                result["errorCode"],
                "INVALID_VALUE",
            )
            self.assertEqual(
                result["capabilityCode"],
                "TARGET_TEMPERATURE",
            )
            self.assertEqual(result["reportedValue"], 24)

        unsupported = results[2]

        self.assertEqual(
            unsupported["status"],
            "FAILED",
        )
        self.assertEqual(
            unsupported["errorCode"],
            "UNSUPPORTED_COMMAND",
        )
        self.assertIsNone(unsupported["capabilityCode"])
        self.assertIsNone(unsupported["reportedValue"])

        self.assertEqual(
            snapshots[-1]["targetTemperatureC"],
            24,
        )
        self.assertFalse(snapshots[-1]["relayOn"])

    def test_manual_sensor_interlock_and_safe_rearm(self):
        commands = [
            "command 11111111-1111-4111-8111-111111111111 "
            "SET_THERMOSTAT_MODE MANUAL",

            "command 22222222-2222-4222-8222-222222222222 "
            "SET_RELAY true",

            "sensor fault",

            "command 33333333-3333-4333-8333-333333333333 "
            "SET_RELAY true",

            "sensor ok",

            "command 44444444-4444-4444-8444-444444444444 "
            "SET_RELAY true",
        ]

        _, events = run_simulator(
            "\n".join(commands) + "\nquit\n"
        )

        results = get_results(events)
        snapshots = get_snapshots(events)

        self.assertEqual(len(results), 4)
        self.assertEqual(len(snapshots), 7)

        self.assertEqual(
            [result["status"] for result in results],
            [
                "ACKNOWLEDGED",
                "ACKNOWLEDGED",
                "FAILED",
                "ACKNOWLEDGED",
            ],
        )

        self.assertEqual(
            results[2]["errorCode"],
            "SENSOR_INTERLOCK",
        )
        self.assertFalse(results[2]["reportedValue"])

        sensor_fault = snapshots[3]

        self.assertFalse(sensor_fault["sensorValid"])
        self.assertFalse(sensor_fault["relayOn"])
        self.assertEqual(
            sensor_fault["instantaneousPowerWatts"],
            0,
        )
        self.assertEqual(
            sensor_fault["fault"],
            "SENSOR_INVALID",
        )

        blocked_relay = snapshots[4]

        self.assertFalse(blocked_relay["sensorValid"])
        self.assertFalse(blocked_relay["relayOn"])

        recovered_sensor = snapshots[5]

        self.assertTrue(recovered_sensor["sensorValid"])
        self.assertFalse(recovered_sensor["relayOn"])
        self.assertEqual(
            recovered_sensor["instantaneousPowerWatts"],
            0,
        )
        self.assertEqual(recovered_sensor["fault"], "NONE")

        final_state = snapshots[6]

        self.assertTrue(final_state["relayOn"])
        self.assertEqual(
            final_state["instantaneousPowerWatts"],
            1000,
        )

    def test_environmental_snapshot_and_independent_validity(self):
        commands = [
            "humidity 62.5",
            "temperature-valid fault",
            "humidity-valid fault",
            "temperature-valid ok",
            "humidity-valid ok",
            "sensor fault",
            "sensor ok",
            "status",
        ]

        _, events = run_simulator(
            "\n".join(commands) + "\nquit\n"
        )

        results = get_results(events)
        snapshots = get_snapshots(events)

        self.assertEqual(len(results), 0)
        self.assertEqual(len(snapshots), 9)

        initial = snapshots[0]
        self.assertEqual(initial["schemaVersion"], 2)
        self.assertEqual(initial["temperatureC"], 22)
        self.assertTrue(initial["temperatureValid"])
        self.assertEqual(initial["relativeHumidityPercent"], 45)
        self.assertTrue(initial["humidityValid"])
        self.assertTrue(initial["communicationAvailable"])
        self.assertTrue(initial["sensorValid"])

        updated_humidity = snapshots[1]
        self.assertEqual(
            updated_humidity["relativeHumidityPercent"],
            62.5,
        )
        self.assertTrue(updated_humidity["humidityValid"])

        invalid_temperature = snapshots[2]
        self.assertIsNone(invalid_temperature["temperatureC"])
        self.assertFalse(invalid_temperature["temperatureValid"])
        self.assertFalse(invalid_temperature["sensorValid"])
        self.assertEqual(
            invalid_temperature["relativeHumidityPercent"],
            62.5,
        )
        self.assertTrue(invalid_temperature["humidityValid"])
        self.assertTrue(invalid_temperature["communicationAvailable"])

        invalid_both_measurements = snapshots[3]
        self.assertIsNone(invalid_both_measurements["temperatureC"])
        self.assertIsNone(
            invalid_both_measurements["relativeHumidityPercent"]
        )
        self.assertFalse(invalid_both_measurements["temperatureValid"])
        self.assertFalse(invalid_both_measurements["humidityValid"])
        self.assertTrue(
            invalid_both_measurements["communicationAvailable"]
        )

        recovered_temperature = snapshots[4]
        self.assertEqual(recovered_temperature["temperatureC"], 22)
        self.assertTrue(recovered_temperature["temperatureValid"])
        self.assertIsNone(
            recovered_temperature["relativeHumidityPercent"]
        )
        self.assertFalse(recovered_temperature["humidityValid"])
        self.assertTrue(recovered_temperature["communicationAvailable"])

        recovered_measurements = snapshots[5]
        self.assertTrue(recovered_measurements["temperatureValid"])
        self.assertTrue(recovered_measurements["humidityValid"])
        self.assertEqual(
            recovered_measurements["relativeHumidityPercent"],
            62.5,
        )
        self.assertTrue(recovered_measurements["communicationAvailable"])

        communication_failure = snapshots[6]
        self.assertFalse(communication_failure["communicationAvailable"])
        self.assertFalse(communication_failure["temperatureValid"])
        self.assertFalse(communication_failure["humidityValid"])
        self.assertFalse(communication_failure["sensorValid"])
        self.assertIsNone(communication_failure["temperatureC"])
        self.assertIsNone(
            communication_failure["relativeHumidityPercent"]
        )

        communication_recovery = snapshots[7]
        self.assertTrue(communication_recovery["communicationAvailable"])
        self.assertTrue(communication_recovery["temperatureValid"])
        self.assertTrue(communication_recovery["humidityValid"])
        self.assertTrue(communication_recovery["sensorValid"])
        self.assertEqual(communication_recovery["temperatureC"], 22)
        self.assertEqual(
            communication_recovery["relativeHumidityPercent"],
            62.5,
        )

        self.assertEqual(snapshots[8], communication_recovery)


    def test_energy_integration_and_restoration(self):
        commands = [
            "mode manual",
            "relay on",
            "rated 1500",
            "advance 1800",
            "energy set 12.5",
            "status",
            "quit",
        ]

        _, events = run_simulator(
            "\n".join(commands) + "\n"
        )

        snapshots = get_snapshots(events)

        self.assertEqual(len(snapshots), 7)

        initial = snapshots[0]
        self.assertEqual(initial["energyConsumedKwh"], 0)
        self.assertEqual(initial["ratedPowerWatts"], 1000)

        powered = snapshots[3]

        self.assertTrue(powered["relayOn"])
        self.assertEqual(
            powered["ratedPowerWatts"],
            1500,
        )
        self.assertEqual(
            powered["instantaneousPowerWatts"],
            1500,
        )

        accumulated = snapshots[4]

        self.assertAlmostEqual(
            accumulated["energyConsumedKwh"],
            0.75,
            places=8,
        )

        restored = snapshots[5]

        self.assertAlmostEqual(
            restored["energyConsumedKwh"],
            12.5,
            places=8,
        )
        self.assertEqual(
            restored["instantaneousPowerWatts"],
            1500,
        )
        self.assertTrue(restored["relayOn"])

        self.assertEqual(snapshots[6], restored)

    def test_invalid_parser_inputs_and_eof(self):
        commands = [
            "command invalid-id SET_TARGET_TEMPERATURE 20",

            "command 11111111-1111-4111-8111-111111111111 "
            "SET_TARGET_TEMPERATURE 20 extra",

            "x" * 200,

            "status",
        ]

        input_data = "\n".join(commands)

        process, events = run_simulator(input_data)

        snapshots = get_snapshots(events)
        results = get_results(events)

        self.assertEqual(len(results), 0)
        self.assertEqual(len(snapshots), 2)

        self.assertEqual(
            snapshots[0],
            snapshots[1],
        )

        self.assertEqual(
            snapshots[1]["schemaVersion"],
            2,
        )
        self.assertFalse(snapshots[1]["relayOn"])

        self.assertIn(
            "Identificador UUID de comando invalido.",
            process.stderr,
        )
        self.assertIn("Uso: command", process.stderr)
        self.assertIn(
            "Entrada demasiado larga.",
            process.stderr,
        )

        self.assertEqual(
            len(process.stdout.splitlines()),
            2,
        )


if __name__ == "__main__":
    unittest.main(verbosity=2)
