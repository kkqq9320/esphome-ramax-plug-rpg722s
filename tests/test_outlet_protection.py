"""Build the same protection rules that ship in the ESP8266 image."""
import shutil
import subprocess
import tempfile
import unittest

import yaml
from pathlib import Path


class OutletProtection(unittest.TestCase):
    def test_rules(self):
        self.build("outlet_protection_host.cpp", {})

    def test_board_wiring(self):
        root = Path(__file__).resolve().parents[1]
        def config(name):
            return yaml.load((root / name).read_text("utf-8"), Loader=yaml.BaseLoader)
        board = config("packages/rpg-722s.yaml")
        guard = config("packages/rpg-722s-protection.yaml")
        button = next(b for b in board["binary_sensor"] if b["id"] == "local_button")
        outlet = next(b for b in board["switch"] if b["id"] == "outlet_relay")
        self.assertEqual(outlet["optimistic"], "false")
        sensors = {s.get("id"): s for s in board["sensor"]}
        scripts = {s["id"]: s["then"][0]["lambda"] for s in board["script"] + guard["script"]
                   if s["id"] in ("pulse_outlet", "trip_protection", "unlock_protection")}
        includes = {
            "boot": guard["esphome"]["on_boot"][-1]["then"][0]["lambda"],
            "adopt": config("rpg-722s.yaml")["api"]["actions"][0]["then"][0]["lambda"],
            "pulse": scripts["pulse_outlet"], "trip": scripts["trip_protection"],
            "unlock": scripts["unlock_protection"],
            "on": outlet["turn_on_action"][0]["lambda"], "off": outlet["turn_off_action"][0]["lambda"],
            "press": button["on_press"][0]["lambda"], "release": button["on_release"][1]["lambda"],
            "click": button["on_click"]["then"][0]["lambda"],
            "temperature": sensors["measured_temperature"]["on_value"][0]["lambda"],
            "power": sensors["measured_power"]["on_value"][0]["lambda"],
        }
        self.build("outlet_wiring_host.cpp", includes)

    def build(self, filename, includes):
        compiler = shutil.which("cl") or shutil.which("c++")
        if not compiler:
            self.skipTest("C++17 compiler required")
        source = Path(__file__).with_name(filename).resolve()
        with tempfile.TemporaryDirectory() as folder:
            for name, body in includes.items():
                (Path(folder) / (name + ".inc")).write_text(body, encoding="utf-8")
            exe = Path(folder) / "check.exe"
            if Path(compiler).stem.lower() == "cl":
                args = ["/nologo", "/EHsc", "/std:c++17", "/utf-8", "/I" + folder, str(source), "/Fe" + str(exe)]
            else:
                args = ["-std=c++17", "-I" + folder, str(source), "-o", str(exe)]
            subprocess.run([compiler, *args], cwd=folder, check=True)
            subprocess.run([str(exe)], cwd=folder, check=True)
