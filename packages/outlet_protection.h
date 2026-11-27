#pragma once
#include <cmath>
#include <cstdint>

namespace ramax {

enum TripReason : uint8_t { NONE = 0, OVER_TEMPERATURE = 1, TEMP_ERROR = 2, OVER_POWER = 4 };

struct ProtectionRecord {
  uint32_t version = 1;
  float last_value = 0;
  uint16_t watts = 0, seconds = 0;
  uint8_t temperature = 0, thermal_enabled = 0, power_enabled = 0;
  uint8_t locks = 0, last_reason = NONE, release_limit = 0;
  uint16_t draft_limit = 0;  // Used only by the on-flash codec.
};
static_assert(sizeof(ProtectionRecord) == 20, "Unexpected protection record layout");

inline bool valid_record(const ProtectionRecord &r) {
  const bool temp_range = r.temperature >= 1 && r.temperature <= 82;
  const bool power_range = r.watts <= 4000 && r.seconds <= 300 && r.seconds % 5 == 0 &&
                           (!r.power_enabled || (r.watts && r.seconds));
  const bool thermal_lock = (r.locks & (OVER_TEMPERATURE | TEMP_ERROR)) != 0;
  return r.version == 1 && r.thermal_enabled <= 1 && r.power_enabled <= 1 &&
         (temp_range || (!r.thermal_enabled && r.temperature == 0)) &&
         power_range &&
         (r.locks & ~(OVER_TEMPERATURE | TEMP_ERROR | OVER_POWER)) == 0 &&
         (r.last_reason == NONE || r.last_reason == OVER_TEMPERATURE || r.last_reason == TEMP_ERROR || r.last_reason == OVER_POWER) &&
         (!thermal_lock || (r.release_limit >= 1 && r.release_limit <= 82)) &&
         (!r.locks || (r.locks & r.last_reason)) && std::isfinite(r.last_value);
}

class Protection {
 public:
  ProtectionRecord record;
  bool ready = false, storage_fault = false, pending_boot_on = false;

  void start(const ProtectionRecord &saved, uint32_t now) {
    *this = Protection{};
    record = saved;
    ready = true;
    temperature_slot_ = now;
  }
  uint8_t errors() const { return errors_; }
  bool confirming(uint32_t now) const { return flashing_ && now - flash_start_ < 1200; }
  bool confirmation_red(uint32_t now) const { return ((now - flash_start_) / 200) % 2 == 0; }
  bool may_turn_on(uint32_t now) const {
    return ready && !storage_fault && !record.locks && !confirming(now) &&
           (!record.thermal_enabled || (fresh_temperature(now) && temperature_ < record.temperature));
  }
  void power_off() { pending_boot_on = false; above_ = false; }
  void cancel_clicks() { clicks_ = 0; }

  void apply(const ProtectionRecord &next, uint32_t now) {
    if (next.thermal_enabled != record.thermal_enabled || next.temperature != record.temperature) {
      temperature_slot_ = now;
      temperature_ = NAN;
      errors_ = 0;
      missed_slot_ = false;
    }
    if (next.watts != record.watts || next.seconds != record.seconds || next.power_enabled != record.power_enabled)
      above_ = false;
    record = next;
  }

  bool tick(uint32_t now) {
    if (flashing_ && !confirming(now)) flashing_ = false;
    if (!ready || !record.thermal_enabled) return false;
    const uint32_t elapsed = now - temperature_slot_;
    if (elapsed < 12000) return false;
    const uint32_t count = (elapsed - 2000) / 10000;
    temperature_slot_ += count * 10000;
    missed_slot_ = true;
    return missing_temperature(count);
  }
  bool on_temperature(float value, uint32_t now) {
    if (!ready) return false;
    const bool overdue_trip = tick(now);
    // Attribute a late callback to the nearest nominal 10-second observation.
    const bool already_counted = missed_slot_ && now - temperature_slot_ < 5000;
    missed_slot_ = false;
    temperature_slot_ = now;
    temperature_ = value;
    if (!std::isfinite(value)) {
      const bool invalid_trip = record.thermal_enabled && !already_counted && missing_temperature(1);
      return invalid_trip || overdue_trip;
    }
    last_valid_ = now;
    errors_ = 0;
    const bool hot_trip = record.thermal_enabled && value >= record.temperature && trip(OVER_TEMPERATURE, value);
    return hot_trip || overdue_trip;
  }
  bool on_power(float value, uint32_t now) {
    if (!ready || !record.power_enabled || !std::isfinite(value) || value < record.watts) {
      above_ = false;
      return false;
    }
    if (!above_ || now - last_power_ > 7000) above_since_ = now;
    above_ = true;
    last_power_ = now;
    return now - above_since_ >= uint32_t(record.seconds) * 1000 && trip(OVER_POWER, value);
  }
  bool on_short_release(uint32_t now) {
    if (!ready || storage_fault || !record.locks) return false;
    if (!clicks_ || now - first_click_ > 3000) {
      first_click_ = now;
      clicks_ = 0;
    }
    if (++clicks_ != 3) return false;
    clicks_ = 0;
    return may_unlock(now);
  }
  bool thermal_lock() const { return record.locks & (OVER_TEMPERATURE | TEMP_ERROR); }
  int unlock_temperature() const { return int(record.release_limit) - 5; }
  bool may_unlock(uint32_t now) const {
    return ready && !storage_fault && record.locks &&
           (!thermal_lock() || (fresh_temperature(now) && temperature_ <= unlock_temperature()));
  }
  void finish_unlock(uint32_t now) {
    record.locks = 0;
    record.release_limit = 0;
    flashing_ = true;
    flash_start_ = now;
    power_off();
    cancel_clicks();
  }

 private:
  bool fresh_temperature(uint32_t now) const {
    return std::isfinite(temperature_) && now - last_valid_ < 12000 && !errors_;
  }
  bool missing_temperature(uint32_t count) {
    temperature_ = NAN;
    errors_ = count >= 2 || errors_ ? 2 : 1;
    return errors_ == 2 && trip(TEMP_ERROR, 0);
  }
  bool trip(TripReason reason, float value) {
    if (record.locks & reason) return false;
    record.locks |= reason;
    if (reason != OVER_POWER) record.release_limit = record.temperature;
    record.last_reason = reason;
    record.last_value = value;
    flashing_ = false;
    power_off();
    cancel_clicks();
    return true;
  }
  uint32_t temperature_slot_ = 0, last_valid_ = 0, above_since_ = 0, last_power_ = 0;
  uint32_t first_click_ = 0, flash_start_ = 0;
  float temperature_ = NAN;
  uint8_t errors_ = 0, clicks_ = 0;
  bool missed_slot_ = false, above_ = false, flashing_ = false;
};

inline Protection protection;
}  // namespace ramax
