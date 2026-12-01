#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <map>
#include <string>
#include <utility>
struct Str : std::string {
  using std::string::string;
  bool isEmpty() const { return empty(); }
};
static uint32_t ticks;
unsigned millis() { return ticks; }
static int saved, scans, attempts;
static bool soft_ok = true, dns_running = false;
struct Radio {
  int mode = 1, status_value = 3;
  Str network = "old", attempted_ssid, attempted_psk, hotspot, hotspot_password;
  bool softAP(const char *name, const char *key) {
    hotspot = name;
    hotspot_password = key;
    if (soft_ok)
      mode |= 2;
    return soft_ok;
  }
  void enableAP(bool on) {
    if (on)
      mode |= 2;
    else
      mode &= ~2;
  }
  int getMode() { return mode; }
  int softAPIP() { return 4; }
  bool disconnect(bool a, bool b) {
    assert(!a && !b);
    status_value = 0;
    return true;
  }
  void begin(const char *s, const char *p) {
    attempts++;
    attempted_ssid = s;
    attempted_psk = p;
    status_value = 0;
  }
  int localIP() { return status_value == 3 ? 9 : 0; }
  int status() { return status_value; }
  bool isConnected() const { return status_value == 3; }
  Str SSID() { return network; }
} WiFi;
constexpr int WIFI_AP = 2, WL_CONNECTED = 3, HTTP_GET = 0, HTTP_POST = 1;
enum class DNSReplyCode { NoError };
struct DNSServer {
  void setErrorReplyCode(DNSReplyCode) {}
  bool start(int port, const char *, int ip) {
    assert(port == 53 && ip == 4);
    return dns_running = true;
  }
  void processNextRequest() {}
  void stop() { dns_running = false; }
};
struct AsyncWebServerRequest {
  struct Param {
    Str content;
    const Str &value() const { return content; }
  };
  struct Client {
    int ip = 4;
    int localIP() { return ip; }
  } connection;
  std::map<std::string, Param> params;
  std::string path = "/", response, hostname = "192.168.4.1";
  int verb = HTTP_GET, code = 0;
  int method() { return verb; }
  Client *client() { return &connection; }
  std::string url() { return path; }
  std::string host() { return hostname; }
  void redirect(const char *s) { code = 302; response = s; }
  const Param *getParam(const char *k, bool body) {
    assert(body);
    return params.count(k) ? &params.at(k) : nullptr;
  }
  void send(int n, const char *, const char *s) {
    code = n;
    response = s;
  }
  struct Response {
    void addHeader(const char *, const char *) {}
  } reply;
  Response *beginResponse(int status, const char *type, const char *body) {
    send(status, type, body); return &reply;
  }
  void send(Response *) {}
  void send(int n) { code = n; }
};
struct AsyncWebHandler {
  virtual bool isRequestHandlerTrivial() const { return true; }
  virtual bool canHandle(AsyncWebServerRequest *) const = 0;
  virtual void handleRequest(AsyncWebServerRequest *) = 0;
};
namespace esphome {
uint8_t station_mac[6] = {0x02, 0x08, 0x0a, 0xbc, 0xde, 0x01};
void get_mac_address_raw(uint8_t *mac) { std::memcpy(mac, station_mac, sizeof(station_mac)); }
struct Application {
  Str get_name() { return "plug"; }
} App;
namespace wifi {
struct WiFiAP {
  Str name, pass;
  Str get_ssid() const { return name; }
  Str get_password() const { return pass; }
  void set_ssid(const std::string &s) { name.assign(s); }
  void set_password(const std::string &s) { pass.assign(s); }
};
struct Driver {
  bool connected = true, sta = true, ap_active = false, loop_enabled = true;
  unsigned ap_timeout = 90000;
  WiFiAP ap{}, target{"old", "storedkey"};
  WiFiAP get_sta() const { return target; }
  bool has_sta() { return sta; }
  bool is_connected() { return connected; }
  bool is_ap_active() { return ap_active; }
  WiFiAP get_ap() { return ap; }
  void set_ap(const WiFiAP &value) { ap = value; }
  void clear_sta() { sta = false; }
  void disable_loop() { loop_enabled = false; }
  void enable_loop() { loop_enabled = true; }
  void set_ap_timeout(unsigned n) { ap_timeout = n; }
  void set_sta(WiFiAP a) {
    target = a;
    sta = true;
  }
  void start_scanning() {
    connected = false;
    scans++;
  }
  void start_connecting(const WiFiAP &a) { WiFi.begin(a.name.c_str(), a.pass.c_str()); }
  void save_wifi_sta(const char *s, const char *p) {
    assert(!strcmp(s, "new") && !strcmp(p, "correctkey"));
    saved++;
  }
} driver, *global_wifi_component = &driver;
} // namespace wifi
} // namespace esphome
#define F(x) x
#define ESP_LOGW(...)                                                                                  \
  do {                                                                                                 \
  } while (0)
// ESPHome and the Arduino radio are replaced above. Compile the real handler.
#include "../web/wifi_recovery.h"
#include "../packages/outlet_protection.h"
namespace ramax {
struct {
  bool writable = true;
  unsigned writes = 0;
  bool save(const ProtectionRecord &) { ++writes; return writable; }
} protection_store;
}
#include "../web/protection_settings.h"
struct Entity {
  bool state = false, known = true;
  bool has_state() { return known; }
  void turn_off() { state = false; }
  void set_state(bool s) { state = s; }
} red_led, blue_led, indicator_enabled, wifi_reconnect_blink, outlet_relay;
#define id(x) x
void indicate() {
#include "indicator.inc"
}

void check_leds(bool show, bool reconnect_blink, bool expect_blink) {
  const auto previous_ticks = ticks;
  indicator_enabled.state = show;
  wifi_reconnect_blink.state = reconnect_blink;
  for (bool known : {false, true}) {
    outlet_relay.known = known;
    for (bool on : {false, true}) {
      outlet_relay.state = on;
      for (ticks = 0; ticks < 2000; ticks += 100) {
        indicate();
        const bool lit = show && (expect_blink ? (ticks / 500) % 2 == 0 : known);
        assert(red_led.state == (lit && known && !on));
        assert(blue_led.state == (lit && (!known || on)));
      }
    }
  }
  outlet_relay.known = true;
  ticks = previous_ticks;
}

void check_protection_settings() {
  using namespace ramax;
  ProtectionSettings settings;
  AsyncWebServerRequest req;
  req.path = "/protection/settings";
  req.verb = HTTP_POST;
  req.params = {{"group", {"temperature"}}, {"enabled", {"1"}}, {"limit", {"50"}}};
  protection.start({}, 0);
  settings.handleRequest(&req);
  assert(req.code == 403);
  req.connection.ip = WiFi.localIP();
  req.params["limit"].content = "83";
  settings.handleRequest(&req);
  assert(req.code == 400 && !settings.service());
  req.params["limit"].content = "50";
  settings.handleRequest(&req);
  assert(req.code == 202 && !protection.record.thermal_enabled);
  settings.handleRequest(&req);
  assert(req.code == 409 && settings.service());
  assert(protection.record.temperature == 50 && protection.record.thermal_enabled);
  settings.handleRequest(&req);
  assert(settings.service() && protection_store.writes == 1);
  assert(protection.on_temperature(50, 1));
  req.params["enabled"].content = "0";
  req.params["limit"].content = "";
  settings.handleRequest(&req);
  assert(settings.service() && !protection.record.thermal_enabled);
  assert(protection.record.locks && protection.record.temperature == 0 && protection.record.release_limit == 50);
  req.params = {{"group", {"power"}}, {"enabled", {"1"}}, {"limit", {"100"}}, {"seconds", {"6"}}};
  settings.handleRequest(&req);
  assert(req.code == 400 && !settings.service());
  req.params["seconds"].content = "15";
  protection_store.writable = false;
  settings.handleRequest(&req);
  assert(settings.service() && !protection.record.power_enabled);
  req.verb = HTTP_GET;
  settings.handleRequest(&req);
  assert(req.code == 200 && req.response.find("\"ok\":0") != std::string::npos);
  protection.start({}, 0);
  protection_store.writable = true;
  assert(!set_protection_value(Setting::POWER_ENABLED, 1));
  assert(set_protection_value(Setting::SECONDS, 15) && protection.record.watts == 0);
  assert(set_protection_value(Setting::WATTS, 220) && set_protection_value(Setting::POWER_ENABLED, 1));
  assert(!set_protection_value(Setting::WATTS, 0) && !set_protection_value(Setting::SECONDS, 6));
  assert(!set_protection_value(Setting::TEMPERATURE, NAN) && !set_protection_value(Setting::TEMPERATURE, 300));
  assert(set_protection_value(Setting::TEMPERATURE, 40) && set_protection_value(Setting::THERMAL_ENABLED, 1));
  assert(protection.on_temperature(40, 1000) && !protection.may_unlock(1000));
  assert(set_protection_value(Setting::THERMAL_ENABLED, 0) && !protection.may_unlock(1100));
  protection.on_temperature(35, 1500);
  assert(protection.may_unlock(1500) && !protection.may_unlock(13500));
  req.path = "/button/Unlock Protection/press"; req.verb = HTTP_POST;
  assert(settings.canHandle(&req));
  settings.handleRequest(&req);
  assert(req.code == 403 && protection.record.locks);
  protection.start({}, 0);
}

int main() {
  check_protection_settings();
  auto &r = ramax::recovery;
  auto &w = esphome::wifi::driver;
  r.configure_ap();
  assert(w.ap.name == "RAMAX-RPG-722S-BCDE01" && w.ap.pass == "RAMAX_BCDE01");
  esphome::station_mac[3] = 0;
  esphome::station_mac[5] = 2;
  r.configure_ap();
  assert(w.ap.name == "RAMAX-RPG-722S-00DE02" && w.ap.pass == "RAMAX_00DE02");
  r.remember_station();
  w.target = {};  // The native scanner can clear its selection when the router is absent.
  AsyncWebServerRequest req;
  for (bool show : {false, true}) {
    w.connected = true;
    check_leds(show, false, false);
    check_leds(show, true, false);
    w.connected = false;
    check_leds(show, false, false);
    check_leds(show, true, true);
  }
  w.connected = true;
  assert(!r.should_blink(false) && !r.canHandle(&req));
  soft_ok = false;
  r.on_button_hold();
  assert(!r.should_blink(false) && w.loop_enabled);
  soft_ok = true;
  r.on_button_hold();
  r.service();
  assert(r.should_blink(false) && !w.loop_enabled && dns_running);
  assert(WiFi.hotspot == w.ap.name && WiFi.hotspot_password == w.ap.pass);

  for (auto probe : {"/hotspot-detect.html", "/generate_204", "/connecttest.txt", "/"}) {
    req.path = probe;
    req.hostname = "probe.example";
    assert(r.canHandle(&req));
    r.handleRequest(&req);
    assert(req.code == 302 && req.response == "http://192.168.4.1/");
  }
  req.hostname = "192.168.4.1";
  req.path = "/";
  r.handleRequest(&req);
  assert(req.code == 200 && req.response.find("method=post") != std::string::npos);
  for (auto path : {"/switch/Plug/turn_off", "/select/power_on_behavior/set", "/update"}) {
    req.verb = HTTP_POST;
    req.path = path;
    assert(r.canHandle(&req));
    r.handleRequest(&req);
    assert(req.code == 404);
  }
  req.connection.ip = 9;
  assert(r.canHandle(&req));
  r.handleRequest(&req);
  assert(req.code == 403);
  req.connection.ip = 4;
  req.path = "/wifi";
  r.handleRequest(&req);
  assert(req.code == 400 && !r.isRequestHandlerTrivial());

  for (bool show : {false, true}) {
    check_leds(show, false, true);
    check_leds(show, true, true);
  }

  ticks = 179000;
  req.path = "/editing";
  r.handleRequest(&req);
  r.service();
  assert(req.code == 204);
  ticks = 358999;
  r.service();
  assert(attempts == 0);
  ticks = 359000;
  r.service();
  assert(attempts == 1 && WiFi.attempted_ssid == "old" && WiFi.attempted_psk == "storedkey");
  assert(!w.loop_enabled && dns_running);
  for (ticks = 360000; ticks < 2500000; ticks += 1000)
    r.service();
  r.service();
  assert(attempts == 1 && scans == 0 && !w.loop_enabled && dns_running && saved == 0);

  req.path = "/wifi";
  req.params["ssid"] = {"new"};
  req.params["psk"] = {"wrong"};
  r.handleRequest(&req);
  r.service();
  assert(req.code == 200 && attempts == 2 && WiFi.attempted_ssid == "new");
  ticks += 300000;
  r.service();
  assert(saved == 0 && attempts == 2 && !w.loop_enabled);
  req.params["psk"] = {"correctkey"};
  r.handleRequest(&req);
  r.service();
  assert(attempts == 3 && WiFi.attempted_psk == "correctkey");
  // An input notification sent before Connect can finish after the form POST.
  req.path = "/editing";
  r.handleRequest(&req);
  r.service();
  req.path = "/wifi";
  WiFi.status_value = WL_CONNECTED;
  WiFi.network = "old";
  r.service();
  assert(saved == 0);
  WiFi.network = "new";
  r.service();
  assert(saved == 1 && w.loop_enabled);
  w.connected = true;
  WiFi.mode = 1;
  r.service();
  assert(!r.should_blink(false) && !r.canHandle(&req) && !dns_running && w.ap_timeout == 90000);
  check_leds(true, true, false);

  // Automatic fallback starts the same timer, and the newly saved credentials win.
  w.connected = false;
  w.ap_active = true;
  WiFi.mode = 3;
  r.service();
  assert(!w.loop_enabled && dns_running);
  check_leds(false, true, true);
  check_leds(true, false, true);
  ticks += 180000;
  r.service();
  assert(attempts == 4 && WiFi.attempted_ssid == "new" && WiFi.attempted_psk == "correctkey");
  ticks += 46000;
  r.service();
  assert(attempts == 4 && saved == 1 && dns_running && !w.loop_enabled);
  ticks += 133999;
  r.service();
  assert(attempts == 4);
  ++ticks;
  r.service();
  assert(attempts == 5 && WiFi.attempted_ssid == "new" && WiFi.attempted_psk == "correctkey");

  // Typing interrupts a saved attempt and gives the form a fresh three minutes.
  ticks += 1000;
  req.path = "/editing";
  r.handleRequest(&req);
  r.service();
  ticks += 179999;
  r.service();
  assert(attempts == 5 && saved == 1 && dns_running);
  ++ticks;
  r.service();
  assert(attempts == 6 && WiFi.attempted_psk == "correctkey");
  WiFi.status_value = WL_CONNECTED;
  WiFi.network = "new";
  r.service();
  assert(saved == 1 && w.loop_enabled);
  w.connected = true;
  w.ap_active = false;
  WiFi.mode = 1;
  r.service();
  assert(!r.should_blink(false) && !dns_running && w.ap_timeout == 90000);

  // A submitted bad password before the first deadline must not replace the saved one.
  const int after_recovery = attempts;
  r.on_button_hold();
  req.path = "/wifi";
  req.params["psk"] = {"bad-again"};
  r.handleRequest(&req);
  r.service();
  assert(attempts == after_recovery + 1);
  ticks += 180000;
  r.service();
  assert(attempts == after_recovery + 2 && WiFi.attempted_psk == "correctkey" && saved == 1);

  // A separate long press returns to the saved network, even during a pending submission.
  req.params["ssid"] = {"unsaved"};
  r.handleRequest(&req);
  r.on_button_hold();
  r.service();
  assert(attempts == after_recovery + 3 && WiFi.attempted_ssid == "new" && WiFi.attempted_psk == "correctkey");
  check_leds(true, false, true);
  req.path = "/editing";
  r.handleRequest(&req);
  r.service();
  WiFi.status_value = WL_CONNECTED;
  WiFi.network = "new";
  r.service();
  assert(w.loop_enabled && saved == 1);
  WiFi.mode = 1;  // ESPHome closes the AP after association.
  r.service();
  assert(!r.should_blink(false) && !dns_running && !r.canHandle(&req));

  // With the router absent, a manual exit from automatic fallback leaves setup reachable.
  WiFi.mode = 3;
  w.connected = false;
  w.ap_active = true;
  r.service();
  r.on_button_hold();
  assert(attempts == after_recovery + 4);
  ticks += 46000;
  r.service();
  assert(r.should_blink(false) && r.canHandle(&req) && dns_running && !w.loop_enabled);
  assert(attempts == after_recovery + 4 && saved == 1);
  r.on_button_hold();
  assert(attempts == after_recovery + 5 && WiFi.attempted_psk == "correctkey");
  std::cout << "PASS: captive redirects, isolated AP routes, saved-network retries, direct submission and LEDs\n";
}
