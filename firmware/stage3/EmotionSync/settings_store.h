// settings_store.h - this robot's identity, Wi-Fi and pairing, kept in NVS.
//
// Nothing here may ever be compiled into the firmware: OTA makes the .bin
// public, so the robot ID is derived from the chip's own MAC, and the
// password and any paired-bot credentials only ever exist in this device's
// own NVS, set over BLE from the phone.
#pragma once
#if __has_include("broker_secrets.h")
#include "broker_secrets.h"
#endif
#ifndef BROKER_DEFAULT_HOST
#define BROKER_DEFAULT_HOST ""
#define BROKER_DEFAULT_PORT 8883
#define BROKER_DEFAULT_USER ""
#define BROKER_DEFAULT_PASS ""
#endif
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

  void forgetAllWifi() {
    const uint8_t count = wifiCount();
    for (uint8_t i = 0; i < count; i++) {
      prefs_.remove(ssidKey(i).c_str());
      prefs_.remove(passKey(i).c_str());
    }
    prefs_.putUChar("wifiCount", 0);
  }

  // Settings menu "Reset robot": clears Wi-Fi, the bot password (a new one
  // is generated on next read) and any paired bot. The robot ID is derived
  // from the MAC, so it is unaffected and needs no clearing.
  void resetAll() {
    for (uint8_t i = 0; i < 5; i++) prefs_.remove((String("inb") + i).c_str());
    for (const char* k : {"inbUnread", "spBday", "spAnn", "spName", "spTz", "spDoneB", "spDoneA", "spEveB", "spEveA"})
      prefs_.remove(k);
    forgetAllWifi();
    prefs_.remove("password");
    clearPairedBot();
  }

  // Plain key/value storage for the inbox and special days.
  String getText(const char* key) { return prefs_.getString(key, ""); }
  void putText(const char* key, const String& value) { prefs_.putString(key, value); }
  uint32_t getNum(const char* key, uint32_t fallback = 0) { return prefs_.getULong(key, fallback); }
  void putNum(const char* key, uint32_t value) { prefs_.putULong(key, value); }

  // The MQTT broker this robot talks to (Phase 3 bot-to-bot link). Host and
  // port are not secret by themselves; the username and password are.
  // If broker_secrets.h exists (gitignored, see broker_secrets.example.h) its values are used whenever
  // nothing was saved over Bluetooth, so the broker card is optional.
  bool hasBroker() { return brokerHost().length() > 0; }
  String brokerHost() { return prefs_.getString("mqHost", BROKER_DEFAULT_HOST); }
  uint16_t brokerPort() { return prefs_.getUShort("mqPort", BROKER_DEFAULT_HOST[0] ? BROKER_DEFAULT_PORT : MQTT_DEFAULT_PORT); }
  String brokerUser() { return prefs_.getString("mqUser", BROKER_DEFAULT_USER); }
  String brokerPass() { return prefs_.getString("mqPass", BROKER_DEFAULT_PASS); }
  void setBroker(const String& host, uint16_t port, const String& user, const String& pass) {
    prefs_.putString("mqHost", host);
    prefs_.putUShort("mqPort", port);
    prefs_.putString("mqUser", user);
    prefs_.putString("mqPass", pass);
  }

  // The other robot this one is linked to, if any. "sharedKey" is the
  // PEER's own bot password (see settings_menu/ble_manager): knowing it is
  // what lets this robot encrypt messages the peer alone can read, and the
  // peer's own copy of that same password is what lets it decrypt them -
  // no separate pairing secret needs to be agreed on both sides.
  bool hasPairedBot() { return prefs_.getULong("pairedId", 0) != 0; }
  uint32_t pairedBotId() { return prefs_.getULong("pairedId", 0); }
  String pairedBotKey() { return prefs_.getString("pairedKey", ""); }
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
