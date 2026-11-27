#pragma once
#include "protection_runtime.h"
#include <cstring>

namespace ramax {
inline bool configure_protection(ProtectionRecord next) {
  if (!protection.ready || protection.storage_fault || !valid_record(next)) return false;
  if (next.thermal_enabled && (next.locks & (OVER_TEMPERATURE | TEMP_ERROR))) next.release_limit = next.temperature;
  if (std::memcmp(&next, &protection.record, sizeof(next)) == 0) return true;
  if (!protection_store.save(next)) return false;
  protection.apply(next, millis());
  return true;
}

enum class Setting { THERMAL_ENABLED, POWER_ENABLED, TEMPERATURE, WATTS, SECONDS };
inline bool set_protection_value(Setting setting, float value) {
  if (!std::isfinite(value) || value < 0 || value > 4000 || std::floor(value) != value) return false;
  auto next = protection.record;
  switch (setting) {
    case Setting::THERMAL_ENABLED:
      if (value > 1) return false;
      next.thermal_enabled = value;
      break;
    case Setting::POWER_ENABLED:
      if (value > 1) return false;
      next.power_enabled = value;
      break;
    case Setting::TEMPERATURE:
      if (value > 82) return false;
      next.temperature = value;
      break;
    case Setting::WATTS:
      next.watts = value;
      break;
    case Setting::SECONDS:
      next.seconds = value;
      break;
  }
  return configure_protection(next);
}
}  // namespace ramax
