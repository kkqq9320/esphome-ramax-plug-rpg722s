#include "../packages/outlet_protection.h"
#include <cassert>
#include <string>
#define id(x) x
using ramax::protection;
uint32_t clock_ms = 0, button_press_ms;
bool ignore_protection_click;
uint32_t millis() { return clock_ms; }
void delayMicroseconds(unsigned us) { assert(us == 40000); }
struct Coil {
  unsigned count = 0;
  void turn_on() { ++count; }
  void turn_off() {}
} set_output, reset_output;
auto *set_coil = &set_output, *reset_coil = &reset_output;
struct {
  void execute(bool target_on, bool force) {
#include "pulse.inc"
  }
} pulse_outlet;
struct { bool state = false; } child_lock;
struct {
  bool previous = true;
  bool load(bool *out) { *out = previous; return true; }
} outlet_memory;
struct OutletRelay {
  bool state = false, known = false;
  bool has_state() const { return known; }
  void publish_state(bool value) { known = true; state = value; }
  void turn_on();
  void turn_off();
  void toggle() { if (state) turn_off(); else turn_on(); }
} outlet_relay;
void OutletRelay::turn_on() {
#include "on.inc"
}
void OutletRelay::turn_off() {
#include "off.inc"
}
struct { void execute() {} } update_indicator, report_protection;
namespace ramax {
struct {
  bool writable = true;
  uint32_t delay_ms = 0;
  bool save(const ProtectionRecord &) { clock_ms += delay_ms; return writable; }
  void save_trip() {}
} protection_store;
}
struct {
  void execute() {
#include "unlock.inc"
  }
} unlock_protection;
struct {
  void execute() {
#include "trip.inc"
  }
} trip_protection;
struct {
  std::string option = "On";
  std::string current_option() const { return option; }
} power_on_behavior;
constexpr int REASON_DEFAULT_RST = 0;
struct {
  int reason = 1;
  auto getResetInfoPtr() { return this; }
} ESP;
void boot() {
#include "boot.inc"
}
void adopt(bool was_on) {
#include "adopt.inc"
}
void temperature(float x) {
#include "temperature.inc"
}
void power(float x) {
#include "power.inc"
}
void down() {
#include "press.inc"
}
void release() {
#include "release.inc"
}
void click() {
#include "click.inc"
}
void press_for(uint32_t duration) {
  down(); clock_ms += duration; release();
  if (duration >= 40 && duration <= 800) click();
}
int main() {
  ramax::ProtectionRecord r{};
  r.thermal_enabled = r.power_enabled = 1;
  r.temperature = 50;
  r.watts = 100;
  r.seconds = 5;
  for (bool previous : {false, true}) {
    protection.start(r, millis());
    outlet_memory.previous = previous;
    boot();
    assert(outlet_relay.state == previous && !set_coil->count && !reset_coil->count);
    outlet_relay.turn_on(); temperature(35);
    assert(!set_coil->count && !reset_coil->count);
  }
  press_for(100); press_for(100); press_for(100);
  assert(reset_coil->count == 2 && set_coil->count == 1 && !outlet_relay.state);
  child_lock.state = true;
  press_for(100); assert(set_coil->count == 1);
  temperature(50);
  assert(reset_coil->count == 3 && protection.record.locks && !outlet_relay.state);
  outlet_relay.known = false; adopt(true); outlet_relay.turn_on();
  assert(!outlet_relay.known && !outlet_relay.state);
  temperature(45);
  ramax::protection_store.writable = false;
  for (unsigned i = 0; i < 3; ++i) press_for(100);
  assert(protection.record.locks && !protection.confirming(millis()));
  ramax::protection_store.writable = true;
  ramax::protection_store.delay_ms = 1300;
  for (unsigned i = 0; i < 3; ++i) press_for(100);
  assert(!protection.record.locks && protection.confirming(millis()));
  child_lock.state = false;
  press_for(100); outlet_relay.turn_on();
  clock_ms += 1050; press_for(100);
  assert(set_coil->count == 1 && reset_coil->count == 3);
  press_for(100);
  assert(set_coil->count == 2 && outlet_relay.state);
  ESP.reason = REASON_DEFAULT_RST;
  protection.start(r, millis()); boot();
  assert(protection.pending_boot_on);
  outlet_relay.turn_off(); temperature(30);
  assert(!outlet_relay.state && set_coil->count == 2);
  protection.start(r, millis()); boot(); temperature(30);
  assert(outlet_relay.state && set_coil->count == 3);
  power(101); clock_ms += 5000; power(101);
  assert(!outlet_relay.state && protection.record.locks == ramax::OVER_POWER);
  unsigned off = reset_coil->count;
  auto persisted = protection.record;
  protection.start(persisted, millis()); boot(); temperature(30);
  assert(!outlet_relay.state && reset_coil->count == off + 1 && set_coil->count == 3);
  protection.start(r, millis()); protection.storage_fault = true; boot(); outlet_relay.turn_on();
  assert(!outlet_relay.state && reset_coil->count == off + 2 && set_coil->count == 3);

  for (bool previous : {false, true}) {
    protection.start(r, millis());
    power_on_behavior.option = "Restore";
    outlet_memory.previous = previous;
    boot();
    assert(outlet_relay.state == previous && !protection.pending_boot_on);
    assert(reset_coil->count == off + 2 && set_coil->count == 3);
  }
  temperature(30); outlet_relay.turn_on();
  assert(set_coil->count == 4);
  protection.start(r, millis());
  power_on_behavior.option = "Off";
  boot(); temperature(30);
  assert(!outlet_relay.state && !protection.pending_boot_on);
  assert(reset_coil->count == off + 3 && set_coil->count == 4);
  temperature(50);
  assert(protection.record.locks);
  const auto pulses_before_unlock = set_coil->count + reset_coil->count;
  unlock_protection.execute();
  assert(protection.record.locks && !outlet_relay.state);
  temperature(45);
  ramax::protection_store.writable = false;
  unlock_protection.execute(); assert(protection.record.locks);
  ramax::protection_store.writable = true;
  unlock_protection.execute();
  assert(!protection.record.locks && !outlet_relay.state && protection.confirming(millis()));
  assert(set_coil->count + reset_coil->count == pulses_before_unlock);
}
