// wifi_manager.h - non-blocking Wi-Fi station connection and retry.
//
// Never calls delay() or WiFi.waitForConnectResult(): update() is polled
// from loop() and returns at once every time, so the face and touch never
// freeze while Wi-Fi comes up or drops.
//
// Cycles through every saved network (settings_store.h) in turn, so the
// robot keeps trying until one of them is actually in range, instead of
// only ever retrying the single network it was last told about.
#pragma once
#include <WiFi.h>
#include "config.h"
#include "settings_store.h"

enum class WifiState : uint8_t { Idle, Connecting, Connected, Failed };

class WifiManager {
 public:
  void begin(SettingsStore& settings) { settings_ = &settings; }

  // Tries one specific network right away (used when the phone has just
  // added or edited one over BLE). Falls back to cycling the saved list if
  // this particular attempt does not work out.
  void connect(const String& ssid, const String& password) {
    ssid_ = ssid;
    password_ = password;
    WiFi.disconnect(true, true);
    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid_.c_str(), password_.c_str());
    state_ = WifiState::Connecting;
    attemptStart_ = millis();
    Serial.printf("[WIFI] Connecting to %s\n", ssid_.c_str());
  }

  // Starts (or resumes) trying the saved networks in turn. Safe to call
  // with nothing saved yet; it then just stays Idle.
  void connectFromSaved() {
    const uint8_t count = settings_->wifiCount();
    Serial.printf("[WIFI] %u saved network(s)\n", count);
    if (!count) {
      state_ = WifiState::Idle;
      return;
    }
    tryIndex_ = 0;
    connect(settings_->wifiSsidAt(0), settings_->wifiPasswordAt(0));
  }

  // Call on every loop() pass.
  void update() {
    const uint32_t now = millis();
    if (state_ == WifiState::Connecting) {
      if (WiFi.status() == WL_CONNECTED) {
        state_ = WifiState::Connected;
        Serial.printf("[WIFI] Connected, IP %s\n", WiFi.localIP().toString().c_str());
        // TLS certificate checks (OTA) need the real time, not the 1970
        // the ESP32 boots with. configTime() is non-blocking; ota_manager
        // waits for a sane clock itself before it ever opens a connection.
        configTime(0, 0, "pool.ntp.org", "time.google.com");
      } else if (now - attemptStart_ >= WIFI_CONNECT_TIMEOUT_MS) {
        state_ = WifiState::Failed;
        lastAttempt_ = now;
        Serial.println("[WIFI] Connect timed out");
      }
    } else if (state_ == WifiState::Connected && WiFi.status() != WL_CONNECTED) {
      state_ = WifiState::Failed;
      lastAttempt_ = now;
      Serial.println("[WIFI] Lost connection");
    } else if (state_ == WifiState::Failed && now - lastAttempt_ >= WIFI_RETRY_MS) {
      const uint8_t count = settings_->wifiCount();
      if (!count) { state_ = WifiState::Idle; return; }
      tryIndex_ = (tryIndex_ + 1) % count;
      connect(settings_->wifiSsidAt(tryIndex_), settings_->wifiPasswordAt(tryIndex_));
    }
  }

  // Drops the current connection and stops retrying (used after "Forget Wi-Fi").
  void disconnectAndStop() {
    WiFi.disconnect(true, true);
    state_ = WifiState::Idle;
    ssid_ = "";
    password_ = "";
    Serial.println("[WIFI] Disconnected, saved networks forgotten");
  }

  WifiState state() const { return state_; }
  bool isConnected() const { return state_ == WifiState::Connected; }
  String ssid() const { return ssid_; }

 private:
  SettingsStore* settings_ = nullptr;
  WifiState state_ = WifiState::Idle;
  String ssid_;
  String password_;
  uint8_t tryIndex_ = 0;
  uint32_t attemptStart_ = 0;
  uint32_t lastAttempt_ = 0;
};
