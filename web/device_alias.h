#pragma once
#include <ESP8266WiFi.h>
#include <LittleFS.h>
#include <string>
#include "esphome/components/web_server_base/web_server_base.h"
#include "esphome/core/helpers.h"

namespace ramax {
class DeviceAlias final : public AsyncWebHandler {
 public:
  void begin() {
    FSInfo info{};
    writable_ = LittleFS.info(info);
    if (writable_) valid_ = !LittleFS.exists(PATH) || read(PATH, alias_);
  }

  bool isRequestHandlerTrivial() const override { return false; }
  bool canHandle(AsyncWebServerRequest *request) const override { return request->url() == "/device/alias"; }

  void handleRequest(AsyncWebServerRequest *request) override {
    if (!WiFi.isConnected() || request->client()->localIP() != WiFi.localIP()) { request->send(403); return; }
    if (request->method() == HTTP_GET) { respond(request); return; }
    if (request->method() != HTTP_POST) { request->send(405); return; }
    if (!writable_) { request->send(503); return; }
    if (!pending_.expired()) { request->send(409); return; }
    const auto *field = request->getParam("alias", true);
    if (!field || field->value().length() > MAX_BYTES) { request->send(400); return; }
    const auto &value = field->value();
    if (!valid_name(value.c_str(), value.length())) { request->send(400); return; }
    pending_ = request->pause();
  }

  void service() {
    auto request = pending_.lock();
    if (!request) return;
    String value = request->getParam("alias", true)->value();
    value.trim();
    std::string next(value.c_str(), value.length());
    if ((!valid_ || next != alias_) && !save(next)) {
      request->send(500);
    } else {
      alias_ = std::move(next);
      valid_ = true;
      respond(request.get());
    }
    pending_.reset();
  }

 private:
  static constexpr const char *PATH = "/device-alias";
  static constexpr const char *STAGING = "/alias-new";
  static constexpr size_t MAX_BYTES = 96;
  AsyncWebServerRequestPtr pending_;
  std::string alias_;
  bool writable_ = false, valid_ = false;

  static bool valid_name(const char *data, size_t size) {
    const auto *bytes = reinterpret_cast<const uint8_t *>(data);
    for (size_t i = 0; i < size;) {
      const auto lead = bytes[i++];
      if (lead < 0x20 || lead == 0x7f) return false;
      if (lead < 0x80) continue;
      if (lead < 0xc2 || lead > 0xf4) return false;
      const unsigned tail = lead < 0xe0 ? 1 : lead < 0xf0 ? 2 : 3;
      if (size - i < tail) return false;
      // Exclude overlong encodings, UTF-16 surrogates, and values above U+10FFFF.
      if ((lead == 0xe0 && bytes[i] < 0xa0) || (lead == 0xed && bytes[i] > 0x9f) ||
          (lead == 0xf0 && bytes[i] < 0x90) || (lead == 0xf4 && bytes[i] > 0x8f)) return false;
      for (unsigned n = 0; n < tail; ++n) if ((bytes[i++] & 0xc0) != 0x80) return false;
    }
    return true;
  }

  static bool read(const char *path, std::string &value) {
    auto file = LittleFS.open(path, "r");
    if (!file || file.size() > MAX_BYTES) return false;
    std::string contents(file.size(), '\0');
    if (file.read(reinterpret_cast<uint8_t *>(contents.data()), contents.size()) != contents.size() ||
        !valid_name(contents.data(), contents.size())) return false;
    value = std::move(contents);
    return true;
  }

  static bool save(const std::string &value) {
    if (value.empty()) return !LittleFS.exists(PATH) || LittleFS.remove(PATH);
    auto file = LittleFS.open(STAGING, "w");
    if (!file || file.write(reinterpret_cast<const uint8_t *>(value.data()), value.size()) != value.size()) return false;
    file.close();
    std::string verified;
    return read(STAGING, verified) && verified == value && LittleFS.rename(STAGING, PATH);
  }

  void respond(AsyncWebServerRequest *request) const {
    char mac[esphome::MAC_ADDRESS_PRETTY_BUFFER_SIZE];
    auto *response = request->beginResponse(200, "text/plain; charset=utf-8", alias_.c_str());
    response->addHeader("X-Device-MAC", esphome::get_mac_address_pretty_into_buffer(mac));
    response->addHeader("X-Alias-Writable", writable_ ? "1" : "0");
    response->addHeader("Cache-Control", "no-store");
    request->send(response);
  }
};
inline DeviceAlias device_alias;
}  // namespace ramax
