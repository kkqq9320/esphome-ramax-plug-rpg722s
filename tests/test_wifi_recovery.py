"""Exercise the board's button automations with ESPHome's debounced event timing."""

import heapq
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path
from string import Template

import yaml
from esphome import config_validation as cv
from esphome.config_helpers import merge_config

ROOT = Path(__file__).resolve().parents[1]
BOARD = yaml.load((ROOT / "packages/rpg-722s.yaml").read_text("utf-8"), Loader=yaml.BaseLoader)
BUTTON = next(item for item in BOARD["binary_sensor"] if item["id"] == "local_button")
SCRIPTS = {item["id"]: item["then"] for item in BOARD["script"]}


def milliseconds(value):
    return cv.positive_time_period_milliseconds(value).total_milliseconds


class Button:
    def __init__(self, locked=False, **substitutions):
        self.now = 0
        self.started = 0
        self.locked = locked
        self.substitutions = BOARD["substitutions"] | substitutions
        self.queue = []
        self.events = []

    def run(self, actions, owner=""):
        for i, action in enumerate(actions):
            key, arg = next(iter(action.items()))
            if key == "delay":
                delay = milliseconds(Template(arg).substitute(self.substitutions))
                heapq.heappush(self.queue, (self.now + delay, owner, actions[i + 1 :]))
                return
            if key == "script.execute":
                self.run(SCRIPTS[arg], arg)
            elif key == "script.stop":
                self.queue = [event for event in self.queue if event[1] != arg]
                heapq.heapify(self.queue)
            elif key == "lambda" and arg in (BUTTON["on_press"][0]["lambda"], BUTTON["on_release"][1]["lambda"]):
                pass  # Protection timing is exercised by the compiled board-wiring tests.
            elif key == "lambda" and arg == BUTTON["on_click"]["then"][0]["lambda"]:
                if not self.locked:
                    self.events.append((self.now, "relay"))
            elif key == "lambda" and arg == "ramax::recovery.on_button_hold();":
                self.events.append((self.now, "wifi"))
            else:
                raise AssertionError(action)

    def advance(self, to):
        while self.queue and self.queue[0][0] <= to:
            self.now, owner, actions = heapq.heappop(self.queue)
            self.run(actions, owner)
        self.now = to

    def press(self):
        self.started = self.now
        self.run(BUTTON.get("on_press", []))

    def release(self):
        self.run(BUTTON.get("on_release", []))
        click = BUTTON["on_click"]
        if milliseconds(click["min_length"]) <= self.now - self.started <= milliseconds(click["max_length"]):
            self.run(click["then"])


class RecoveryTests(unittest.TestCase):
    def test_reconnect_blink_diagnostic_defaults(self):
        switches = {item["id"]: item for item in BOARD["switch"]}
        self.assertIn("wifi_reconnect_blink", switches)
        option = switches["wifi_reconnect_blink"]
        self.assertEqual(option["entity_category"], "diagnostic")
        self.assertEqual(option["disabled_by_default"], "true")
        self.assertEqual(option["initial_state"], "false")
        self.assertEqual(option["restore_state"], {"storage": "flash"})

    def test_boot_priorities_after_package_merge(self):
        device = yaml.load((ROOT / "rpg-722s.yaml").read_text("utf-8"), Loader=yaml.BaseLoader)
        hooks = merge_config(BOARD["esphome"], device["esphome"])["on_boot"]
        hooks = hooks if isinstance(hooks, list) else [hooks]
        for marker, expected in (("add_handler(&ramax::recovery)", 600),
                                 ("id(outlet_memory)", 600), ("remember_station()", 200)):
            with self.subTest(marker=marker):
                priorities = [int(hook["priority"]) for hook in hooks
                              if any(marker in action.get("lambda", "") for action in hook["then"])]
                self.assertEqual(priorities, [expected])

    def test_recovery_handler_and_indicators(self):
        compiler = shutil.which("cl") or shutil.which("c++")
        if not compiler:
            self.skipTest("Run in a C++17 compiler environment for the HTTP, AP and LED checks")
        with tempfile.TemporaryDirectory() as directory:
            build = Path(directory)
            for name in ("protection_runtime.h", "DNSServer.h", "ESP8266WiFi.h", "esphome/components/web_server_base/web_server_base.h",
                         "esphome/components/wifi/wifi_component.h", "esphome/core/helpers.h"):
                header = build / name
                header.parent.mkdir(parents=True, exist_ok=True)
                header.touch()
            (build / "indicator.inc").write_text(SCRIPTS["update_indicator"][0]["lambda"], encoding="utf-8")
            shutil.copyfile(ROOT / "packages/protection_controls.h", build / "protection_controls.h")
            source = str(ROOT / "tests/wifi_recovery_host.cpp")
            exe = build / "check.exe"
            if Path(compiler).stem.lower() == "cl":
                args = ["/nologo", "/EHsc", "/std:c++17", "/utf-8", "/I.", "/Fecheck.exe", source]
            else:
                args = ["-std=c++17", "-I.", source, "-o", str(exe)]
            subprocess.run([compiler, *args], cwd=build, check=True)
            subprocess.run([str(exe)], cwd=build, check=True)

    def test_input_boundaries(self):
        hold = milliseconds(BOARD["substitutions"]["wifi_recovery_hold_time"])
        for locked in (False, True):
            for duration in (39, 40, 100, 800, 801, hold - 1, hold, hold + 1, 3 * hold):
                with self.subTest(locked=locked, duration=duration):
                    button = Button(locked)
                    button.press()
                    button.advance(duration)
                    expected = [(hold, "wifi")] if duration >= hold else []
                    self.assertEqual(button.events, expected)
                    button.release()
                    button.advance(duration + hold)
                    if not locked and 40 <= duration <= 800:
                        expected = [(duration, "relay")]
                    self.assertEqual(button.events, expected)

    def test_next_press_starts_fresh(self):
        button = Button(wifi_recovery_hold_time="3s")
        button.press()
        button.advance(2999)
        button.release()
        for start in (4000, 14000):
            button.advance(start)
            button.press()
            before = len(button.events)
            button.advance(start + 2999)
            self.assertEqual(len(button.events), before)
            button.advance(start + 9000)
            button.release()
        button.advance(24000)
        button.press()
        button.advance(24100)
        button.release()
        self.assertEqual(button.events, [(7000, "wifi"), (17000, "wifi"), (24100, "relay")])


if __name__ == "__main__":
    unittest.main()
