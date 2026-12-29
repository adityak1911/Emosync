// ble_manager.h - BLE Wi-Fi setup service, matching webpage/index.html exactly.
//
// Only advertises while in setup mode (started by a 5-second touch hold),
// so the robot is not discoverable or writable the rest of the time.
// Pairing requires a passkey, generated fresh each session and shown on the
// OLED (config.h's BLE_* UUIDs are the single source of truth; the webpage
// has its own copy that must match).
#pragma once
#include <NimBLEDevice.h>
#include "config.h"
#include "settings_store.h"
#include "wifi_manager.h"
#include "ota_manager.h"

class BleManager {
 public:
  void begin(SettingsStore& settings, WifiManager& wifi, OtaManager& ota) {
    settings_ = &settings;
    wifi_ = &wifi;
    ota_ = &ota;

    NimBLEDevice::init("");
    NimBLEDevice::setSecurityAuth(/*bonding=*/true, /*mitm=*/true, /*sc=*/true);
    NimBLEDevice::setSecurityIOCap(BLE_HS_IO_DISPLAY_ONLY);

    serverCallbacks_.owner = this;
    server_ = NimBLEDevice::createServer();
    server_->setCallbacks(&serverCallbacks_);

    NimBLEService* svc = server_->createService(BLE_SETUP_SERVICE);

    scanChar_ = svc->createCharacteristic(BLE_CHAR_SCAN_LIST, NIMBLE_PROPERTY::READ);
    ssidChar_ = svc->createCharacteristic(BLE_CHAR_SSID, NIMBLE_PROPERTY::WRITE);
    passChar_ = svc->createCharacteristic(BLE_CHAR_PASSWORD, NIMBLE_PROPERTY::WRITE);
    robotIdChar_ = svc->createCharacteristic(BLE_CHAR_ROBOT_ID, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::WRITE);
    statusChar_ = svc->createCharacteristic(BLE_CHAR_STATUS, NIMBLE_PROPERTY::NOTIFY);
    fwChar_ = svc->createCharacteristic(BLE_CHAR_FW_VERSION, NIMBLE_PROPERTY::READ);
    updateChar_ = svc->createCharacteristic(BLE_CHAR_UPDATE, NIMBLE_PROPERTY::WRITE);
    wifiInfoChar_ = svc->createCharacteristic(BLE_CHAR_WIFI_INFO, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);

    scanCb_.owner = this; scanCb_.field = Field::Scan;
    ssidCb_.owner = this; ssidCb_.field = Field::Ssid;
    passCb_.owner = this; passCb_.field = Field::Password;
    robotIdCb_.owner = this; robotIdCb_.field = Field::RobotId;
    updateCb_.owner = this; updateCb_.field = Field::Update;
    wifiInfoCb_.owner = this; wifiInfoCb_.field = Field::WifiInfo;
    scanChar_->setCallbacks(&scanCb_);
    ssidChar_->setCallbacks(&ssidCb_);
    passChar_->setCallbacks(&passCb_);
    robotIdChar_->setCallbacks(&robotIdCb_);
    updateChar_->setCallbacks(&updateCb_);
    wifiInfoChar_->setCallbacks(&wifiInfoCb_);

    fwChar_->setValue(std::string(FIRMWARE_VERSION));
    robotIdChar_->setValue(std::string(1, settings_->robotId()));

    svc->start();
  }

  // Called by a 5-second touch hold. Starts BLE advertising only; stops by
  // itself once Wi-Fi connects or BLE_SETUP_TIMEOUT_MS passes.
  void startSetupMode() {
    char name[8];
    snprintf(name, sizeof(name), "emobot%c", randomSetupChar());
    NimBLEDevice::setDeviceName(name);

    NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
    adv->addServiceUUID(BLE_SETUP_SERVICE);
    adv->start();

    inSetupMode_ = true;
    setupStarted_ = millis();
    lastStatusSent_ = "";
    lastWifiInfoSent_ = "";
    Serial.printf("[BLE] Setup mode on, advertising as %s\n", name);
  }

  void stopSetupMode() {
    if (!inSetupMode_) return;
    NimBLEDevice::getAdvertising()->stop();
    inSetupMode_ = false;
    Serial.println("[BLE] Setup mode off");
  }

  // Call on every loop() pass.
  void update() {
    if (!inSetupMode_) return;

    // Send the final "Connected" status and Wi-Fi info before stopping
    // setup mode, not after: otherwise the phone never sees them.
    String status = currentStatus();
    if (status != lastStatusSent_) {
      lastStatusSent_ = status;
      statusChar_->setValue(std::string(status.c_str()));
      statusChar_->notify();
      Serial.printf("[BLE] Status: %s\n", status.c_str());
    }

    String info = wifiInfoJson();
    if (info != lastWifiInfoSent_) {
      lastWifiInfoSent_ = info;
      wifiInfoChar_->setValue(std::string(info.c_str()));
      wifiInfoChar_->notify();
    }

    if (wifi_->isConnected() || millis() - setupStarted_ >= BLE_SETUP_TIMEOUT_MS) {
      stopSetupMode();
    }
  }

  bool isInSetupMode() const { return inSetupMode_; }
  uint32_t lastPasskey() const { return lastPasskey_; }
  String statusForDisplay() { return currentStatus(); }

 private:
  enum class Field { Scan, Ssid, Password, RobotId, Update, WifiInfo };

  String currentStatus() {
    if (ota_->isBusy() || ota_->status().startsWith("updating")) return ota_->status();
    switch (wifi_->state()) {
      case WifiState::Connecting: return "Connecting to Wi-Fi...";
      case WifiState::Connected:  return "Connected";
      case WifiState::Failed:     return "Wi-Fi failed, retry";
      default:                    return "Pairing...";
    }
  }

  // {"ssid":"saved SSID","connected":true/false,"ip":"...","robotId":"A"} -
  // everything the webpage's device-details panel needs in one read.
  String wifiInfoJson() {
    String ip = wifi_->isConnected() ? WiFi.localIP().toString() : "";
    String json = "{";
    json += "\"ssid\":\"" + jsonEscape(settings_->ssid()) + "\",";
    json += "\"connected\":" + String(wifi_->isConnected() ? "true" : "false") + ",";
    json += "\"ip\":\"" + ip + "\",";
    json += "\"robotId\":\"" + String(settings_->robotId()) + "\"";
    json += "}";
    return json;
  }

  static char randomSetupChar() {
    static const char pool[] = "23456789ABCDEFGHJKLMNPQRSTUVWXYZ";  // skips look-alikes
    return pool[random(0, sizeof(pool) - 1)];
  }

  // Dispatches every characteristic's read/write to the owning BleManager,
  // tagged by which field it is. Keeps one callback class instead of five.
  struct CharCallbacks : public NimBLECharacteristicCallbacks {
    BleManager* owner = nullptr;
    Field field;
    void onRead(NimBLECharacteristic* c, NimBLEConnInfo&) override { owner->handleRead(field, c); }
    void onWrite(NimBLECharacteristic* c, NimBLEConnInfo&) override { owner->handleWrite(field, c); }
  };

  struct ServerCallbacks : public NimBLEServerCallbacks {
    BleManager* owner = nullptr;
    uint32_t onPassKeyDisplay() override {
      uint32_t passkey = 100000 + (esp_random() % 900000);
      owner->lastPasskey_ = passkey;
      Serial.printf("[BLE] Passkey: %06lu\n", (unsigned long)passkey);
      return passkey;
    }
    void onAuthenticationComplete(NimBLEConnInfo& info) override {
      Serial.println(info.isEncrypted() ? "[BLE] Paired" : "[BLE] Pairing failed");
    }
  };

  void handleRead(Field field, NimBLECharacteristic* c) {
    switch (field) {
      case Field::Scan: {
        const int n = WiFi.scanNetworks(/*async=*/false, /*show_hidden=*/false);
        String json = "[";
        for (int i = 0; i < n; i++) {
          if (i) json += ",";
          json += "\"" + jsonEscape(WiFi.SSID(i)) + "\"";
        }
        json += "]";
        WiFi.scanDelete();
        c->setValue(std::string(json.c_str()));
        break;
      }
      case Field::WifiInfo:
        c->setValue(std::string(wifiInfoJson().c_str()));
        break;
      default: break;
    }
  }

  void handleWrite(Field field, NimBLECharacteristic* c) {
    std::string raw = c->getValue();
    String value = String(raw.c_str());
    switch (field) {
      case Field::RobotId:
        if (value.length()) settings_->setRobotId(value[0]);
        break;
      case Field::Password:
        pendingPassword_ = value;
        break;
      case Field::Ssid: {
        // Written last by the webpage: this is what actually starts the
        // connection attempt, using whatever robot ID/password came first.
        settings_->setWifi(value, pendingPassword_);
        wifi_->connect(value, pendingPassword_);
        break;
      }
      case Field::Update:
        ota_->apply(value);
        break;
      default: break;
    }
  }

  static String jsonEscape(const String& s) {
    String out;
    for (size_t i = 0; i < s.length(); i++) {
      const char c = s[i];
      if (c == '"' || c == '\\') out += '\\';
      out += c;
    }
    return out;
  }

  SettingsStore* settings_ = nullptr;
  WifiManager* wifi_ = nullptr;
  OtaManager* ota_ = nullptr;
  NimBLEServer* server_ = nullptr;
  NimBLECharacteristic* scanChar_ = nullptr;
  NimBLECharacteristic* ssidChar_ = nullptr;
  NimBLECharacteristic* passChar_ = nullptr;
  NimBLECharacteristic* robotIdChar_ = nullptr;
  NimBLECharacteristic* statusChar_ = nullptr;
  NimBLECharacteristic* fwChar_ = nullptr;
  NimBLECharacteristic* updateChar_ = nullptr;
  NimBLECharacteristic* wifiInfoChar_ = nullptr;
  CharCallbacks scanCb_, ssidCb_, passCb_, robotIdCb_, updateCb_, wifiInfoCb_;
  ServerCallbacks serverCallbacks_;
  String pendingPassword_;
  String lastStatusSent_;
  String lastWifiInfoSent_;
  bool inSetupMode_ = false;
  uint32_t setupStarted_ = 0;
  uint32_t lastPasskey_ = 0;
};
