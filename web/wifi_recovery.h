#pragma once

#include <cstdio>
#include <DNSServer.h>
#include <ESP8266WiFi.h>
#include "esphome/components/web_server_base/web_server_base.h"
#include "esphome/components/wifi/wifi_component.h"
#include "esphome/core/helpers.h"

namespace ramax {

// Both entry paths serve this form on the AP interface. The normal LAN web
// interface and encrypted firmware update keep their existing handlers.
class WifiRecovery final : public AsyncWebHandler {
 public:
  void configure_ap() {
    auto &wifi = *esphome::wifi::global_wifi_component;
    auto ap = wifi.get_ap();
    uint8_t mac[6]{};
    esphome::get_mac_address_raw(mac);
    char suffix[7];
    std::snprintf(suffix, sizeof(suffix), "%02X%02X%02X", mac[3], mac[4], mac[5]);
    ap.set_ssid(std::string("RAMAX-RPG-722S-") + suffix);
    ap.set_password(std::string("RAMAX_") + suffix);
    wifi.set_ap(ap);
  }

  void remember_station() {
    // The selected index can be cleared by a later unsuccessful scan.
    saved_station_ = esphome::wifi::global_wifi_component->get_sta();
  }

  void on_button_hold() {
    auto &wifi = *esphome::wifi::global_wifi_component;
    if (WiFi.getMode() & WIFI_AP) {
      if (phase_ == Phase::FINISHING || phase_ == Phase::RETURNING || saved_station_.get_ssid().empty())
        return;
      candidate_ = {};
      try_candidate_ = false;
      editing_input_ = false;
      try_station(saved_station_, Phase::RETURNING);
      return;
    }
    const auto ap = wifi.get_ap();
    if (!WiFi.softAP(ap.get_ssid().c_str(), ap.get_password().c_str())) {
      WiFi.enableAP(false);
      ESP_LOGW("recovery", "Could not start recovery AP");
      return;
    }
    enter_portal(SavedRetry::ONCE);
  }

  bool should_blink(bool blink_on_reconnect) const {
    return phase_ != Phase::NORMAL || (blink_on_reconnect && !esphome::wifi::global_wifi_component->is_connected());
  }

  bool isRequestHandlerTrivial() const override { return false; }  // Parse POST form parameters.

  bool canHandle(AsyncWebServerRequest *request) const override {
    // Own every HTTP method during the AP/STA overlap, including normal outlet routes.
    return (WiFi.getMode() & WIFI_AP) != 0;
  }

  void handleRequest(AsyncWebServerRequest *request) override {
    if (!(WiFi.getMode() & WIFI_AP) || request->client()->localIP() != WiFi.softAPIP()) {
      request->send(403);
      return;
    }
    const auto &host = request->host();
    const bool portal_host = host == "192.168.4.1" || host == "192.168.4.1:80";
    if (request->method() == HTTP_GET) {
      if (!portal_host || request->url() != "/") {
        request->redirect("http://192.168.4.1/");
        return;
      }
      request->send(200, F("text/html; charset=utf-8"), F(
        "<!doctype html><html lang=en><meta charset=utf-8>"
        "<meta name=viewport content='width=device-width, initial-scale=1'>"
        "<title>RAMAX Wi-Fi</title><h1>Wi-Fi setup</h1>"
        "<form action='/wifi' method=post><p><label>Network name (SSID)<br>"
        "<input name=ssid required maxlength=32 autocapitalize=none spellcheck=false></label></p>"
        "<p><label>Wi-Fi password<br><input name=psk type=password maxlength=64></label></p>"
        "<button>Connect</button></form><script>let timer;document.forms[0].oninput=()=>{"
        "if(!timer)timer=setTimeout(()=>{timer=0;fetch('/editing',{method:'POST'}).catch(()=>{});},400);"
        "};document.forms[0].onsubmit=()=>clearTimeout(timer);</script></html>"));
      return;
    }
    if (!portal_host || request->method() != HTTP_POST ||
        (request->url() != "/editing" && request->url() != "/wifi")) {
      request->send(404);
      return;
    }
    if (phase_ == Phase::RETURNING) {
      request->send(409, F("text/plain"), F("Returning to the saved Wi-Fi."));
      return;
    }
    if (request->url() == "/editing") {
      last_activity_ = millis();
      editing_input_ = true;
      request->send(204);
      return;
    }
    const auto *ssid = request->getParam("ssid", true);
    const auto *psk = request->getParam("psk", true);
    if (ssid == nullptr || psk == nullptr || ssid->value().isEmpty() ||
        ssid->value().length() > 32 || psk->value().length() > 64 ||
        strlen(ssid->value().c_str()) != ssid->value().length() ||
        strlen(psk->value().c_str()) != psk->value().length()) {
      request->send(400, F("text/plain"), F("Invalid Wi-Fi details."));
      return;
    }
    candidate_.set_ssid(ssid->value().c_str());
    candidate_.set_password(psk->value().c_str());
    try_candidate_ = true;
    last_activity_ = millis();
    request->send(200, F("text/plain"), F("Connecting. If the light keeps blinking, reconnect to this hotspot and try again."));
  }

  void service() {
    auto &wifi = *esphome::wifi::global_wifi_component;
    const bool ap_up = (WiFi.getMode() & WIFI_AP) != 0;
    if (phase_ == Phase::NORMAL && ap_up && wifi.is_ap_active())
      enter_portal(SavedRetry::REPEAT);
    if (editing_input_) {
      editing_input_ = false;
      if (phase_ == Phase::TRY_SAVED) {
        WiFi.disconnect(false, false);
        phase_ = Phase::EDITING;
      }
    }
    if (try_candidate_) {
      try_candidate_ = false;
      if (ap_up && phase_ != Phase::FINISHING)
        try_station(candidate_, Phase::TRY_NEW);
    }
    if (phase_ == Phase::TRY_NEW || phase_ == Phase::TRY_SAVED || phase_ == Phase::RETURNING) {
      const auto &target = phase_ == Phase::TRY_NEW ? candidate_ : saved_station_;
      if (WiFi.status() == WL_CONNECTED && WiFi.localIP() && WiFi.SSID() == target.get_ssid().c_str()) {
        if (phase_ == Phase::TRY_NEW) {
          wifi.save_wifi_sta(candidate_.get_ssid().c_str(), candidate_.get_password().c_str());
          saved_station_ = candidate_;
        }
        candidate_ = {};
        phase_ = Phase::FINISHING;
        wifi.enable_loop();  // ESPHome finishes the association and closes the AP.
      } else if (millis() - attempt_started_ >= 46000UL) {  // ESPHome's station connect timeout.
        WiFi.disconnect(false, false);
        candidate_ = {};
        phase_ = Phase::EDITING;
      }
    }
    if (phase_ == Phase::EDITING && saved_retry_ != SavedRetry::NONE && millis() - last_activity_ >= 180000UL)
      try_station(saved_station_, Phase::TRY_SAVED);
    if (phase_ == Phase::FINISHING && !ap_up) {
      phase_ = Phase::NORMAL;
      wifi.set_ap_timeout(90000);
    } else if (phase_ == Phase::FINISHING && WiFi.status() != WL_CONNECTED) {
      wifi.disable_loop();
      WiFi.disconnect(false, false);
      phase_ = Phase::EDITING;
    }
    if (ap_up && !dns_running_) {
      dns_.setErrorReplyCode(DNSReplyCode::NoError);
      dns_running_ = dns_.start(53, "*", WiFi.softAPIP());
    }
    if (dns_running_) {
      if (ap_up) {
        dns_.processNextRequest();
      } else {
        dns_.stop();
        dns_running_ = false;
      }
    }
  }

 private:
  enum class Phase { NORMAL, EDITING, TRY_NEW, TRY_SAVED, RETURNING, FINISHING };
  enum class SavedRetry { NONE, ONCE, REPEAT };
  void enter_portal(SavedRetry retry) {
    auto &wifi = *esphome::wifi::global_wifi_component;
    wifi.disable_loop();
    wifi.set_ap_timeout(0);
    WiFi.disconnect(false, false);
    phase_ = Phase::EDITING;
    saved_retry_ = saved_station_.get_ssid().empty() ? SavedRetry::NONE : retry;
    last_activity_ = millis();
  }
  void try_station(const esphome::wifi::WiFiAP &target, Phase phase) {
    WiFi.disconnect(false, false);
    esphome::wifi::global_wifi_component->start_connecting(target);
    phase_ = phase;
    attempt_started_ = millis();
    if (phase != Phase::TRY_NEW) {
      last_activity_ = attempt_started_;
      if (saved_retry_ == SavedRetry::ONCE)
        saved_retry_ = SavedRetry::NONE;
    }
  }
  esphome::wifi::WiFiAP saved_station_;
  esphome::wifi::WiFiAP candidate_;
  DNSServer dns_;
  Phase phase_{Phase::NORMAL};
  SavedRetry saved_retry_{SavedRetry::NONE};
  uint32_t last_activity_{0};
  uint32_t attempt_started_{0};
  bool dns_running_{false};
  bool try_candidate_{false};
  bool editing_input_{false};
};

inline WifiRecovery recovery;
}  // namespace ramax
