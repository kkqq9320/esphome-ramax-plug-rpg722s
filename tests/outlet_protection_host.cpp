#include "../packages/outlet_protection.h"
#include <cassert>
#include <initializer_list>
#include <cmath>
#include <map>
#include <vector>
#include <string>
#include <cstring>
#include "../packages/outlet_protection_store.h"
using namespace ramax;

struct TestFS {
  std::map<std::string, std::vector<uint8_t>> files;
  bool bad_write = false, bad_rename = false;
  struct File {
    std::vector<uint8_t> *bytes;
    bool bad;
    explicit operator bool() const { return bytes != nullptr; }
    size_t size() const { return bytes->size(); }
    size_t read(uint8_t *out, size_t size) { std::memcpy(out, bytes->data(), size); return size; }
    size_t write(const uint8_t *in, size_t size) {
      if (!bad) bytes->assign(in, in + size);
      return size;
    }
    void close() {}
  };
  bool exists(const char *path) { return files.count(path) != 0; }
  File open(const char *path, const char *mode) {
    if (*mode == 'w') files[path].clear();
    return {exists(path) ? &files.at(path) : nullptr, bad_write};
  }
  bool rename(const char *from, const char *to) {
    if (bad_rename) return false;
    files[to] = files.at(from);
    files.erase(from);
    return true;
  }
};

int main() {
  Protection p;
  ProtectionRecord r{};
  r.temperature = 50;
  r.thermal_enabled = 1;
  r.watts = 100;
  r.seconds = 15;
  r.power_enabled = 1;
  p.start(r, 0);
  assert(!p.may_turn_on(0));
  assert(!p.on_temperature(35, 0) && p.may_turn_on(0));
  for (unsigned t : {5000u, 10000u, 15000u}) assert(!p.on_power(100, t));
  assert(p.on_power(100, 20000) && p.record.locks == OVER_POWER);
  assert(p.on_temperature(50, 20001) && p.record.locks == (OVER_POWER | OVER_TEMPERATURE));
  p.on_temperature(46, 20002);
  for (auto t : {20100, 20500, 20900}) assert(!p.on_short_release(t));
  p.on_temperature(45, 21000);
  assert(!p.on_short_release(21001) && !p.on_short_release(22000));
  assert(p.on_short_release(24001));
  assert(p.record.locks != 0);
  p.finish_unlock(24001);
  assert(!p.may_turn_on(25200) && p.may_turn_on(25201));
  p.start(r, 0);
  assert(!p.tick(11999) && !p.tick(12000) && p.errors() == 1);
  assert(!p.on_temperature(NAN, 12001) && p.errors() == 1);
  assert(p.on_temperature(NAN, 22001) && p.record.locks == TEMP_ERROR);
  p.start(r, 0);
  assert(p.tick(22000));
  p.start(r, 0);
  assert(!p.tick(12000));
  assert(p.on_temperature(NAN, 19999));
  p.start(r, 0);
  assert(p.on_temperature(30, 23000));
  assert(p.record.locks == TEMP_ERROR);
  p.start(r, 0);
  assert(!p.on_temperature(NAN, 10000));
  assert(!p.on_temperature(45, 20000) && p.errors() == 0);
  assert(p.on_temperature(51, 30000));
  assert(!p.on_short_release(31000) && !p.on_short_release(31500));
  p.cancel_clicks();
  assert(!p.on_short_release(32000));
  p.on_temperature(45, 32100);
  assert(!p.on_short_release(34001) && !p.on_short_release(35001));
  assert(!p.on_short_release(37002));
  for (float interrupted : {0.f, NAN}) {
    p.start(r, 0); p.on_power(100, 0); p.on_power(100, 5000);
    assert(!p.on_power(interrupted, 10000));
    assert(!p.on_power(100, 15000) && !p.on_power(100, 23000));
    assert(!p.on_power(100, 28000) && !p.on_power(100, 33000));
    assert(p.on_power(100, 38000));
  }
  p.start(r, UINT32_MAX - 2000);
  uint32_t now = UINT32_MAX - 2000;
  for (int i = 0; i != 3; ++i, now += 5000) assert(!p.on_power(100, now));
  assert(p.on_power(100, now));
  TestFS fs;
  ProtectionRecord result{};
  assert(load_protection(fs, false, result) && !load_protection(fs, true, result));
  assert(!write_protection(fs, r, [] { return false; }));
  assert(!fs.exists("/protect-v1"));
  assert(write_protection(fs, r, [] { return true; }));
  auto changed = r;
  changed.locks = changed.last_reason = OVER_POWER;
  fs.bad_write = true;
  assert(!write_protection(fs, changed, [] { return true; }));
  fs.bad_write = false;
  fs.bad_rename = true;
  assert(!write_protection(fs, changed, [] { return true; }));
  assert(load_protection(fs, true, result) && result.locks == 0);
  fs.bad_rename = false;
  assert(write_protection(fs, changed, [] { return true; }));
  assert(load_protection(fs, true, result) && result.locks == OVER_POWER);
  fs.files["/protect-v1"][4] ^= 1;
  assert(!load_protection(fs, true, result));
  for (bool watts_first : {false, true}) {
    ProtectionRecord draft{};
    draft.watts = watts_first ? 4000 : 0;
    draft.seconds = watts_first ? 0 : 300;
    assert(write_protection(fs, draft, [] { return true; }));
    StoredProtection on_disk{};
    std::memcpy(&on_disk, fs.files["/protect-v1"].data(), sizeof(on_disk));
    assert(!on_disk.data.watts && !on_disk.data.seconds && !on_disk.data.power_enabled);
    assert(load_protection(fs, true, result));
    assert(result.watts == draft.watts && result.seconds == draft.seconds && !result.draft_limit);
  }
}
