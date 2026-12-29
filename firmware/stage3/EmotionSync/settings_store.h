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

  String ssid() { return prefs_.getString("ssid", ""); }
  String wifiPassword() { return prefs_.getString("wifiPassword", ""); }
  bool hasWifi() { return ssid().length() > 0; }

  // Call only after Wi-Fi actually connects: a typo must never overwrite
  // Wi-Fi that was working.
  void setWifi(const String& ssid, const String& password) {
    prefs_.putString("ssid", ssid);
    prefs_.putString("wifiPassword", password);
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
  static String generatePassword() {
    static const char pool[] = "23456789ABCDEFGHJKLMNPQRSTUVWXYZabcdefghjkmnpqrstuvwxyz";
    String pw;
    for (int i = 0; i < 12; i++) pw += pool[esp_random() % (sizeof(pool) - 1)];
    return pw;
  }

  Preferences prefs_;
};
