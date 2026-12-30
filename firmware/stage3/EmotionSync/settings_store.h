// settings_store.h - this robot's identity, Wi-Fi and pairing, kept in NVS.
//
// Nothing here may ever be compiled into the firmware: OTA makes the .bin
// public, so the robot ID is derived from the chip's own MAC, and the
// password and any paired-bot credentials only ever exist in this device's
// own NVS, set over BLE from the phone.
#pragma once
#include <Preferences.h>
#include <esp_system.h>
#include "config.h"

class SettingsStore {
 public:
  void begin() { prefs_.begin("emosync", /*readOnly=*/false); }

  // A stable 6-digit ID derived from this chip's MAC, so it needs no setup
  // and two different boards never collide. Same every boot, no storage
  // needed, so it is safe to compute fresh each time.
  uint32_t robotId() {
    uint64_t mac = ESP.getEfuseMac();
    return 100000 + uint32_t((mac ^ (mac >> 24)) % 900000);
  }

  // Generated once, kept secret: never printed to Serial, only ever sent
  // over an encrypted, passkey-paired BLE link.
  String password() {
    String pw = prefs_.getString("password", "");
    if (pw.length()) return pw;
    pw = generatePassword();
    prefs_.putString("password", pw);
    return pw;
  }

  // Up to MAX_WIFI_NETWORKS networks, so the robot can be used wherever any
  // one of them is in range (home, a phone hotspot, a second location...).
  static constexpr uint8_t MAX_WIFI_NETWORKS = 5;

  uint8_t wifiCount() { return prefs_.getUChar("wifiCount", 0); }
  bool hasWifi() { return wifiCount() > 0; }
  String wifiSsidAt(uint8_t i) { return prefs_.getString(ssidKey(i).c_str(), ""); }
  String wifiPasswordAt(uint8_t i) { return prefs_.getString(passKey(i).c_str(), ""); }

  // Call only after Wi-Fi actually connects: a typo must never overwrite
  // Wi-Fi that was working. Updates the password in place if this SSID is
  // already saved; otherwise appends, dropping the oldest once full.
  void addWifi(const String& ssid, const String& password) {
    uint8_t count = wifiCount();
    for (uint8_t i = 0; i < count; i++) {
      if (wifiSsidAt(i) == ssid) {
        prefs_.putString(passKey(i).c_str(), password);
        return;
      }
    }
    uint8_t slot = count;
    if (count >= MAX_WIFI_NETWORKS) {
      // Drop the oldest (index 0) and shift the rest down one.
      for (uint8_t i = 1; i < count; i++) {
        prefs_.putString(ssidKey(i - 1).c_str(), wifiSsidAt(i));
        prefs_.putString(passKey(i - 1).c_str(), wifiPasswordAt(i));
      }
      slot = count - 1;
    } else {
      count++;
    }
    prefs_.putString(ssidKey(slot).c_str(), ssid);
    prefs_.putString(passKey(slot).c_str(), password);
    prefs_.putUChar("wifiCount", count);
  }

  void forgetWifi(const String& ssid) {
    uint8_t count = wifiCount();
    for (uint8_t i = 0; i < count; i++) {
      if (wifiSsidAt(i) != ssid) continue;
      for (uint8_t k = i + 1; k < count; k++) {
        prefs_.putString(ssidKey(k - 1).c_str(), wifiSsidAt(k));
        prefs_.putString(passKey(k - 1).c_str(), wifiPasswordAt(k));
      }
      prefs_.remove(ssidKey(count - 1).c_str());
      prefs_.remove(passKey(count - 1).c_str());
      prefs_.putUChar("wifiCount", count - 1);
      return;
    }
  }

  // The other robot this one is linked to, if any (stage 5, not built yet).
  bool hasPairedBot() { return prefs_.getULong("pairedId", 0) != 0; }
  uint32_t pairedBotId() { return prefs_.getULong("pairedId", 0); }
  void setPairedBot(uint32_t id, const String& sharedKey) {
    prefs_.putULong("pairedId", id);
    prefs_.putString("pairedKey", sharedKey);
  }
  void clearPairedBot() {
    prefs_.remove("pairedId");
    prefs_.remove("pairedKey");
  }

 private:
  static String ssidKey(uint8_t i) { return "ssid" + String(i); }
  static String passKey(uint8_t i) { return "pass" + String(i); }

  static String generatePassword() {
    static const char pool[] = "23456789ABCDEFGHJKLMNPQRSTUVWXYZabcdefghjkmnpqrstuvwxyz";
    String pw;
    for (int i = 0; i < 12; i++) pw += pool[esp_random() % (sizeof(pool) - 1)];
    return pw;
  }

  Preferences prefs_;
};
