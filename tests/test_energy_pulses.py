"""Exercise the board's raw pulse callback, including ESPHome's synchronous reset."""

import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path
from string import Template

import yaml


class EnergyPulses(unittest.TestCase):
    def test_pulse_energy_accounting(self):
        board = yaml.load(
            (Path(__file__).resolve().parents[1] / "packages/rpg-722s.yaml").read_text("utf-8"),
            Loader=yaml.BaseLoader,
        )
        self.assertNotIn("energy_sample", [s.get("id") for s in board.get("text_sensor", [])])
        counter = next(s for s in board["sensor"] if s["platform"] == "pulse_counter")
        self.assertEqual(counter["update_interval"], "5s")
        callback = Template(counter["total"]["on_raw_value"][0]["lambda"]).substitute(board["substitutions"])
        program = r"""
#include <cassert>
#include <cmath>
#include <cstdint>
#define id(x) x
struct {
  uint64_t total = 0;
  unsigned updates = 0;
  void execute(uint64_t delta, bool report) { assert(!report); total += delta; ++updates; }
} account_energy;
void sample(float x);
struct {
  void set_total_pulses(uint32_t n) { assert(n == 0); sample(0); }
} cf_pulse_rate_raw;
void sample(float x) {
CALLBACK
}
int main() {
  sample(3);  // Includes pulses before the first rate reading.
  assert(account_energy.total == 6250ULL);
  sample(0);
  assert(account_energy.total == 6250ULL);
  sample(3);
  assert(account_energy.total == 12500ULL);
  sample(474);
  assert(account_energy.total == 1000000ULL);
  for (unsigned i = 0; i < 65536; ++i) sample(65536);
  assert(account_energy.total == 8947849533333ULL);
  assert(account_energy.updates == 65540);
}
"""
        self.compile_and_run(program.replace("CALLBACK", callback))

    def test_change_and_deadline_reports(self):
        root = Path(__file__).resolve().parents[1]
        board = yaml.load((root / "packages/rpg-722s.yaml").read_text("utf-8"), Loader=yaml.BaseLoader)
        report = next(script for script in board["script"] if script["id"] == "report_power")
        source = next(sensor for sensor in board["sensor"] if sensor.get("id") == "measured_power")
        self.assertIn({"script.execute": "report_power"}, source["on_value"])
        template = Template(report["then"][0]["lambda"])
        host = (root / "tests/power_reporting_host.cpp.in").read_text("utf-8")
        self.compile_and_run(host.replace("REPORT_LAMBDA", template.substitute(
            power_min_interval_s=5, power_update_interval_s=20, power_reportable_change_w=5,
        )))

    def test_native_energy_and_checkpoint(self):
        tests = Path(__file__).resolve().parent
        config = yaml.load((tests.parent / "packages/rpg-722s-energy.yaml").read_text("utf-8"), Loader=yaml.BaseLoader)
        storage = yaml.safe_load((tests.parent / "packages/rpg-722s-energy-storage.yaml").read_text("utf-8"))
        program = (tests / "energy_meter_host.cpp.in").read_text("utf-8")
        program = program.replace("BOOT_LAMBDA", storage["esphome"]["on_boot"][0]["then"][0]["lambda"])
        program = program.replace("SHUTDOWN_LAMBDA", storage["esphome"]["on_shutdown"][0]["then"][0]["lambda"])
        program = program.replace("SAVE_LAMBDA", storage["script"][0]["then"][0]["lambda"])
        program = program.replace("TICK_LAMBDA", config["script"][0]["then"][0]["lambda"])
        self.compile_and_run(program)

    def compile_and_run(self, program):
        compiler = shutil.which("cl") or shutil.which("c++")
        if not compiler:
            self.skipTest("Run in a C++17 compiler environment")
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory)
            source = path / "check.cpp"
            source.write_text(program, encoding="utf-8")
            executable = path / "check.exe"
            if Path(compiler).stem.lower() == "cl":
                args = ["/nologo", "/EHsc", "/std:c++17", "/utf-8", "/Fecheck.exe", source]
            else:
                args = ["-std=c++17", source, "-o", executable]
            subprocess.run([compiler, *args], cwd=path, check=True)
            subprocess.run([str(executable)], cwd=path, check=True)


if __name__ == "__main__":
    unittest.main()
