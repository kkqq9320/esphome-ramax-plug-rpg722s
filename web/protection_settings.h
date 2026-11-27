#pragma once
#include "protection_controls.h"
#include <ESP8266WiFi.h>
#include "esphome/components/web_server_base/web_server_base.h"

namespace ramax {
class ProtectionSettings final : public AsyncWebHandler {
 public:
  bool isRequestHandlerTrivial() const override { return false; }
  bool canHandle(AsyncWebServerRequest *request) const override {
    return request->url() == "/protection/settings" || request->url() == "/button/Unlock Protection/press";
  }
  void handleRequest(AsyncWebServerRequest *request) override {
    if (request->url() != "/protection/settings" || !WiFi.isConnected() || request->client()->localIP() != WiFi.localIP()) {
      request->send(403);
      return;
    }
    if (request->method() == HTTP_GET) {
      const auto &r = protection.record;
      char body[260];
      snprintf(body, sizeof(body),
               "{\"thermal\":%u,\"temperature\":%u,\"power\":%u,\"watts\":%u,\"seconds\":%u,"
               "\"locked\":%u,\"release\":%d,\"available\":%u,\"completed\":%lu,\"ok\":%u}",
               r.thermal_enabled, r.temperature, r.power_enabled, r.watts, r.seconds,
               unsigned(r.locks || protection.storage_fault),
               protection.thermal_lock() ? protection.unlock_temperature() : -99,
               unsigned(protection.ready && !protection.storage_fault),
               static_cast<unsigned long>(completed_), unsigned(success_));
      auto *response = request->beginResponse(200, "application/json", body);
      response->addHeader("Cache-Control", "no-store");
      request->send(response);
      return;
    }
    if (request->method() != HTTP_POST) { request->send(405); return; }
    if (!protection.ready || protection.storage_fault) { request->send(503); return; }
    if (busy_) { request->send(409); return; }
    const auto *group = request->getParam("group", true);
    const int enabled = number(request, "enabled", 0, 1);
    if (!group || enabled < 0) { request->send(400); return; }
    Request update{};
    update.thermal = group->value() == "temperature";
    if (!update.thermal && group->value() != "power") { request->send(400); return; }
    update.enabled = enabled;
    const auto *limit = request->getParam("limit", true);
    const auto *seconds = request->getParam("seconds", true);
    const bool blank = (!limit || limit->value().length() == 0) &&
                       (update.thermal || !seconds || seconds->value().length() == 0);
    if (update.enabled || !blank) {
      update.limit = update.thermal ? number(request, "limit", 1, 82) : number(request, "limit", 1, 4000);
      update.seconds = update.thermal ? 0 : number(request, "seconds", 5, 300);
      if (update.limit < 0 || update.seconds < 0 || update.seconds % 5 != 0) { request->send(400); return; }
    }
    // Flash work runs in the ESPHome loop. The browser confirms the completed ticket.
    queued_ = update;
    busy_ = true;
    char receipt[40];
    snprintf(receipt, sizeof(receipt), "{\"ticket\":%lu}", static_cast<unsigned long>(++sequence_));
    request->send(202, "application/json", receipt);
  }

  bool service() {
    if (!busy_) return false;
    auto next = protection.record;
    if (queued_.thermal) {
      next.thermal_enabled = queued_.enabled;
      next.temperature = queued_.limit;
    } else {
      next.power_enabled = queued_.enabled;
      next.watts = queued_.limit;
      next.seconds = queued_.seconds;
    }
    success_ = configure_protection(next);
    completed_ = sequence_;
    busy_ = false;
    return true;
  }

 private:
  struct Request {
    bool thermal = false, enabled = false;
    int limit = 0, seconds = 0;
  } queued_;
  bool busy_ = false, success_ = false;
  uint32_t sequence_ = 0, completed_ = 0;

  static int number(AsyncWebServerRequest *request, const char *key, int low, int high) {
    const auto *field = request->getParam(key, true);
    if (!field) return -1;
    const auto &s = field->value();
    if (s.length() == 0 || s.length() > 4) return -1;
    int v = 0;
    for (unsigned i = 0; i < s.length(); ++i) {
      if (s[i] < '0' || s[i] > '9') return -1;
      v = 10 * v + (s[i] - '0');
    }
    return v >= low && v <= high ? v : -1;
  }
};
inline ProtectionSettings protection_settings;
}  // namespace ramax
