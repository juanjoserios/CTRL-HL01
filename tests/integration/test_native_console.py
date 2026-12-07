import re
import subprocess
import unittest
from pathlib import Path


PROJECT_ROOT = Path(__file__).resolve().parents[2]
SIMULATOR_BINARY = PROJECT_ROOT / "build" / "native_controller"


def run_console(input_data: str):
    if not SIMULATOR_BINARY.is_file():
        raise AssertionError(
            f"No existe el ejecutable: {SIMULATOR_BINARY}"
        )

    process = subprocess.run(
        [str(SIMULATOR_BINARY)],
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
            f"stdout:\n{process.stdout}\n"
            f"stderr:\n{process.stderr}"
        )

    states = re.findall(
        r"========== CTRL-HL01 ==========(.*?)===============================",
        process.stdout,
        re.S,
    )

    return process, states


def get_field(state: str, label: str) -> str:
    for line in state.splitlines():
        if line.strip().startswith(label):
            return line.split(":", 1)[1].strip()

    raise AssertionError(f"No se encontró el campo {label!r}")


class NativeConsoleTests(unittest.TestCase):

    def test_cooling_energy_and_safe_sensor_recovery(self):
        commands = [
            "target 20",
            "mode manual",
            "relay on",
            "rated 1500",
            "advance 1800",
            "energy set 12.5",
            "sensor fault",
            "sensor ok",
            "relay on",
            "status",
            "quit",
        ]

        _, states = run_console(
            "\n".join(commands) + "\n"
        )

        self.assertEqual(
            len(states),
            11,
            "Se esperaba el estado inicial y diez estados posteriores",
        )

        initial = states[0]

        self.assertEqual(get_field(initial, "Modo"), "AUTO")
        self.assertEqual(get_field(initial, "Rele"), "OFF")
        self.assertEqual(
            get_field(initial, "Potencia nominal"),
            "1000.00 W",
        )
        self.assertEqual(
            get_field(initial, "Energia acumulada"),
            "0.000000000 kWh",
        )

        cooling = states[1]

        self.assertEqual(get_field(cooling, "Setpoint"), "20.00 C")
        self.assertEqual(get_field(cooling, "Rele"), "ON")
        self.assertEqual(
            get_field(cooling, "Potencia instantanea"),
            "1000.00 W",
        )

        manual = states[2]

        self.assertEqual(get_field(manual, "Modo"), "MANUAL")
        self.assertEqual(get_field(manual, "Rele"), "OFF")

        manual_on = states[3]

        self.assertEqual(get_field(manual_on, "Rele"), "ON")
        self.assertEqual(
            get_field(manual_on, "Potencia instantanea"),
            "1000.00 W",
        )

        rated = states[4]

        self.assertEqual(
            get_field(rated, "Potencia nominal"),
            "1500.00 W",
        )
        self.assertEqual(
            get_field(rated, "Potencia instantanea"),
            "1500.00 W",
        )

        accumulated = states[5]

        self.assertAlmostEqual(
            float(get_field(accumulated, "Energia acumulada").split()[0]),
            0.75,
            places=8,
        )

        restored = states[6]

        self.assertAlmostEqual(
            float(get_field(restored, "Energia acumulada").split()[0]),
            12.5,
            places=8,
        )

        sensor_fault = states[7]

        self.assertEqual(get_field(sensor_fault, "Sensor"), "FALLA")
        self.assertEqual(get_field(sensor_fault, "Rele"), "OFF")
        self.assertEqual(
            get_field(sensor_fault, "Potencia instantanea"),
            "0.00 W",
        )
        self.assertEqual(
            get_field(sensor_fault, "Falla"),
            "SENSOR_INVALIDO",
        )

        sensor_recovered = states[8]

        self.assertEqual(
            get_field(sensor_recovered, "Sensor"),
            "VALIDO",
        )
        self.assertEqual(get_field(sensor_recovered, "Rele"), "OFF")
        self.assertEqual(
            get_field(sensor_recovered, "Potencia instantanea"),
            "0.00 W",
        )

        rearmed = states[9]

        self.assertEqual(get_field(rearmed, "Rele"), "ON")
        self.assertEqual(
            get_field(rearmed, "Potencia instantanea"),
            "1500.00 W",
        )

        final_state = states[10]

        self.assertAlmostEqual(
            float(get_field(final_state, "Energia acumulada").split()[0]),
            12.5,
            places=8,
        )

    def test_rejected_commands_and_parser_limits(self):
        commands = [
            "relay on",
            "target 20 extra",
            "rated nan",
            "advance nan",
            "sensor fault extra",
            "x" * 200,
            "status",
        ]

        # El último status se envía sin salto de línea para comprobar EOF.
        process, states = run_console(
            "\n".join(commands)
        )

        self.assertEqual(len(states), 2)
        self.assertEqual(states[0], states[1])

        self.assertEqual(get_field(states[1], "Modo"), "AUTO")
        self.assertEqual(get_field(states[1], "Rele"), "OFF")
        self.assertEqual(get_field(states[1], "Sensor"), "VALIDO")
        self.assertEqual(
            get_field(states[1], "Energia acumulada"),
            "0.000000000 kWh",
        )

        self.assertIn(
            "Operacion rechazada: el rele requiere modo MANUAL.",
            process.stdout,
        )
        self.assertIn(
            "Consigna invalida para la configuracion actual.",
            process.stdout,
        )
        self.assertIn(
            "Potencia invalida.",
            process.stdout,
        )
        self.assertIn(
            "Tiempo energetico invalido.",
            process.stdout,
        )
        self.assertIn(
            "Uso: sensor ok|fault",
            process.stdout,
        )
        self.assertIn(
            "Entrada demasiado larga.",
            process.stdout,
        )
        self.assertIn(
            "Simulador finalizado.",
            process.stdout,
        )

    def test_help_documents_energy_commands(self):
        process, states = run_console("help\nquit\n")

        self.assertGreaterEqual(len(states), 1)

        self.assertIn("target <valor>", process.stdout)
        self.assertIn("rated <watts>", process.stdout)
        self.assertIn("advance <seg>", process.stdout)
        self.assertIn("energy set <kWh>", process.stdout)
        self.assertIn("relay on", process.stdout)
        self.assertIn("sensor fault", process.stdout)


if __name__ == "__main__":
    unittest.main(verbosity=2)
