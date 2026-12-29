// settings_store.h - robot ID and Wi-Fi credentials, kept in NVS (flash).
//
// Nothing here may ever be compiled into the firmware: OTA makes the .bin
// public, so the robot ID and Wi-Fi password only ever exist in this
// device's own NVS, set over BLE from the phone.
#pragma once
#include <Preferences.h>
#include "config.h"

class SettingsStore {
 public:
  void begin() { prefs_.begin("emosync", /*readOnly=*/false); }

  char robotId() {
    String id = prefs_.getString("robotId", String(DEFAULT_ROBOT_ID));
    return id.length() ? id[0] : DEFAULT_ROBOT_ID;
  }
  void setRobotId(char id) { prefs_.putString("robotId", String(id)); }

  String ssid() { return prefs_.getString("ssid", ""); }
  String password() { return prefs_.getString("password", ""); }
  bool hasWifi() { return ssid().length() > 0; }

  void setWifi(const String& ssid, const String& password) {
    prefs_.putString("ssid", ssid);
    prefs_.putString("password", password);
  }

 private:
  Preferences prefs_;
};
