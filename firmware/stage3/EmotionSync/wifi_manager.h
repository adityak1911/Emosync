// wifi_manager.h - non-blocking Wi-Fi station connection and retry.
//
// Never calls delay() or WiFi.waitForConnectResult(): update() is polled
// from loop() and returns at once every time, so the face and touch never
// freeze while Wi-Fi comes up or drops.
#pragma once
#include <WiFi.h>
#include "config.h"
#include "settings_store.h"

enum class WifiState : uint8_t { Idle, Connecting, Connected, Failed };

class WifiManager {
 public:
  // Starts (or restarts) a connection attempt with new credentials. Safe to
  // call at any time, including mid-attempt.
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
    } else if (state_ == WifiState::Failed && ssid_.length() &&
               now - lastAttempt_ >= WIFI_RETRY_MS) {
      connect(ssid_, password_);
    }
  }

  WifiState state() const { return state_; }
  bool isConnected() const { return state_ == WifiState::Connected; }

 private:
  WifiState state_ = WifiState::Idle;
  String ssid_;
  String password_;
  uint32_t attemptStart_ = 0;
  uint32_t lastAttempt_ = 0;
};
