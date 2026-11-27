#pragma once
#include "outlet_protection.h"
#include <cstring>

namespace ramax {
struct StoredProtection {
  ProtectionRecord data;
  uint32_t crc;
};
inline uint32_t protection_crc(const ProtectionRecord &record) {
  auto bytes = reinterpret_cast<const uint8_t *>(&record);
  uint32_t crc = UINT32_MAX;
  for (size_t i = 0; i < sizeof(record); ++i) {
    crc ^= bytes[i];
    for (unsigned bit = 0; bit < 8; ++bit)
      crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
  }
  return ~crc;
}

template<class FS>
bool load_protection(FS &fs, bool expected, ProtectionRecord &result) {
  auto file = fs.open("/protect-v1", "r");
  if (!file) return !expected && !fs.exists("/protect-v1");
  StoredProtection saved{};
  if (file.size() != sizeof(saved) ||
      file.read(reinterpret_cast<uint8_t *>(&saved), sizeof(saved)) != sizeof(saved) ||
      saved.crc != protection_crc(saved.data)) return false;
  if (!saved.data.watts && !saved.data.seconds && !saved.data.power_enabled && saved.data.draft_limit) {
    if (saved.data.draft_limit > 4000) saved.data.seconds = saved.data.draft_limit - 4000;
    else saved.data.watts = saved.data.draft_limit;
  }
  saved.data.draft_limit = 0;
  if (!valid_record(saved.data)) return false;
  result = saved.data;
  return true;
}

template<class FS, class Mark>
bool write_protection(FS &fs, const ProtectionRecord &data, Mark mark_initialized) {
  StoredProtection saved{data, 0};
  // Older firmware expects both power fields or neither. Preserve a single HA input in the reserved word.
  if (!data.power_enabled && ((data.watts == 0) != (data.seconds == 0))) {
    saved.data.draft_limit = data.watts ? data.watts : 4000 + data.seconds;
    saved.data.watts = saved.data.seconds = 0;
  }
  saved.crc = protection_crc(saved.data);
  auto file = fs.open("/protect-new", "w");
  if (!file || file.write(reinterpret_cast<const uint8_t *>(&saved), sizeof(saved)) != sizeof(saved)) return false;
  file.close();
  auto check = fs.open("/protect-new", "r");
  StoredProtection verified{};
  if (!check || check.size() != sizeof(saved) ||
      check.read(reinterpret_cast<uint8_t *>(&verified), sizeof(verified)) != sizeof(verified) ||
      std::memcmp(&saved, &verified, sizeof(saved)) != 0) return false;
  check.close();
  return mark_initialized() && fs.rename("/protect-new", "/protect-v1");
}
}  // namespace ramax
