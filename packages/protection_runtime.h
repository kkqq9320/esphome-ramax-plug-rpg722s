#pragma once
#include "outlet_protection_store.h"
#include "esphome/core/preferences.h"
#include <LittleFS.h>

namespace ramax {
class ProtectionStorage {
 public:
  bool allocate_marker() {
    marker_ = esphome::global_preferences->make_preference<uint32_t>(0x52505331, true);
    marker_.load(&mark_);
    return mark_ != 0;
  }
  void load(bool mounted, uint32_t now) {
    ProtectionRecord saved{};
    if (mounted && mark_ <= INITIALIZED && load_protection(LittleFS, mark_ == INITIALIZED, saved)) {
      protection.start(saved, now);
    } else {
      protection.storage_fault = true;
    }
  }
  bool save(const ProtectionRecord &next) {
    const bool stored = write_protection(LittleFS, next, [this] {
      return mark_ != 0 || set_marker(INITIALIZED);
    });
    write_error = !stored || (mark_ != INITIALIZED && !set_marker(INITIALIZED));
    if (!write_error) pending_trip = false;
    return !write_error;
  }
  void save_trip() {
    pending_trip = !save(protection.record);
    if (pending_trip) set_marker(INCOMPLETE_TRIP);
  }
  bool write_error = false, pending_trip = false;

 private:
  static constexpr uint32_t INITIALIZED = 1, INCOMPLETE_TRIP = 2;
  bool set_marker(uint32_t value) {
    if (!marker_.save(&value) || !esphome::global_preferences->sync()) return false;
    mark_ = value;
    return true;
  }
  esphome::ESPPreferenceObject marker_;
  uint32_t mark_ = 0;
};
inline ProtectionStorage protection_store;
}  // namespace ramax
