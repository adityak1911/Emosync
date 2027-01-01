// ble_manager.h - BLE setup service, matching webpage/index.html exactly.
//
// Always advertising as "emoBot<ID>" whenever no phone is connected, so a
// first-time user can find it without any gesture. Every characteristic
// that reads or writes anything private requires an encrypted, authenticated
// (passkey) link, so a stranger nearby can see the device but cannot read
// or set anything without the passkey shown on the OLED.
//
// BLE_* UUIDs in config.h are the single source of truth; the webpage has
// its own copy that must match exactly.
#pragma once
#include <NimBLEDevice.h>
#include "config.h"
#include "settings_store.h"
#include "wifi_manager.h"
#include "ota_manager.h"
#include "mqtt_manager.h"
#include "inbox.h"
#include "special_days.h"

class BleManager {
 public:
  void begin(SettingsStore& settings, WifiManager& wifi, OtaManager& ota, MqttManager& mqtt,
             SpecialDays& special) {
    special_ = &special;
    settings_ = &settings;
    wifi_ = &wifi;
    ota_ = &ota;
    mqtt_ = &mqtt;

    const String name = bleName();

    NimBLEDevice::init(name.c_str());
    NimBLEDevice::setSecurityAuth(/*bonding=*/true, /*mitm=*/true, /*sc=*/true);
    NimBLEDevice::setSecurityIOCap(BLE_HS_IO_DISPLAY_ONLY);

    serverCallbacks_.owner = this;
    server_ = NimBLEDevice::createServer();
    server_->setCallbacks(&serverCallbacks_);

    NimBLEService* svc = server_->createService(BLE_SETUP_SERVICE);

    const uint32_t roProt = NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::READ_ENC | NIMBLE_PROPERTY::READ_AUTHEN;
    const uint32_t woProt = NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_ENC | NIMBLE_PROPERTY::WRITE_AUTHEN;
    const uint32_t notifyProt = NIMBLE_PROPERTY::NOTIFY;  // status/info are not secret by themselves

    scanChar_    = svc->createCharacteristic(BLE_CHAR_SCAN_LIST, roProt | notifyProt);
    ssidChar_    = svc->createCharacteristic(BLE_CHAR_SSID, woProt);
    passChar_    = svc->createCharacteristic(BLE_CHAR_PASSWORD, woProt);
    robotIdChar_ = svc->createCharacteristic(BLE_CHAR_ROBOT_ID, NIMBLE_PROPERTY::READ);  // public: it's in the BLE name too
    statusChar_  = svc->createCharacteristic(BLE_CHAR_STATUS, notifyProt);
    fwChar_      = svc->createCharacteristic(BLE_CHAR_FW_VERSION, NIMBLE_PROPERTY::READ);
    updateChar_  = svc->createCharacteristic(BLE_CHAR_UPDATE, woProt);
    wifiInfoChar_ = svc->createCharacteristic(BLE_CHAR_WIFI_INFO, roProt | notifyProt);
    botPasswordChar_ = svc->createCharacteristic(BLE_CHAR_BOT_PASSWORD, roProt);
    brokerChar_  = svc->createCharacteristic(BLE_CHAR_BROKER, woProt);
    pairChar_    = svc->createCharacteristic(BLE_CHAR_PAIR, woProt);
    pairInfoChar_ = svc->createCharacteristic(BLE_CHAR_PAIR_INFO, roProt | notifyProt);
    messageChar_ = svc->createCharacteristic(BLE_CHAR_MESSAGE, woProt);
    specialChar_ = svc->createCharacteristic(BLE_CHAR_SPECIAL, roProt | woProt);

    scanCb_.owner = this; scanCb_.field = Field::Scan;
    ssidCb_.owner = this; ssidCb_.field = Field::Ssid;
    passCb_.owner = this; passCb_.field = Field::Password;
    updateCb_.owner = this; updateCb_.field = Field::Update;
    wifiInfoCb_.owner = this; wifiInfoCb_.field = Field::WifiInfo;
    botPasswordCb_.owner = this; botPasswordCb_.field = Field::BotPassword;
    brokerCb_.owner = this; brokerCb_.field = Field::Broker;
    pairCb_.owner = this; pairCb_.field = Field::Pair;
    pairInfoCb_.owner = this; pairInfoCb_.field = Field::PairInfo;
    messageCb_.owner = this; messageCb_.field = Field::Message;
    specialCb_.owner = this; specialCb_.field = Field::Special;
    scanChar_->setCallbacks(&scanCb_);
    ssidChar_->setCallbacks(&ssidCb_);
    passChar_->setCallbacks(&passCb_);
    updateChar_->setCallbacks(&updateCb_);
    wifiInfoChar_->setCallbacks(&wifiInfoCb_);
    botPasswordChar_->setCallbacks(&botPasswordCb_);
    brokerChar_->setCallbacks(&brokerCb_);
    pairChar_->setCallbacks(&pairCb_);
    pairInfoChar_->setCallbacks(&pairInfoCb_);
    messageChar_->setCallbacks(&messageCb_);
    specialChar_->setCallbacks(&specialCb_);

    fwChar_->setValue(std::string(FIRMWARE_VERSION) + " (build " + FIRMWARE_BUILD + ")");
    robotIdChar_->setValue(std::string(String(settings_->robotId()).c_str()));

    svc->start();

    // Advertising data only (31 bytes: just fits flags + the 128-bit service
    // UUID). The full name goes in the scan response, which has its own
    // 31-byte budget, so it is never truncated.
    NimBLEAdvertisementData advData;
    advData.addServiceUUID(BLE_SETUP_SERVICE);
    NimBLEAdvertisementData scanResponse;
    scanResponse.setName(name.c_str());
    NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
    adv->setAdvertisementData(advData);
    adv->setScanResponseData(scanResponse);

    startAdvertising();
  }

  // While a Pomodoro runs, texts, scribbles and photos from the phone are not sent on.
  void setMessagesBlocked(bool blocked) { messagesBlocked_ = blocked; }

  // Call on every loop() pass.
  void update() {
    // Finish any async Wi-Fi scan and push the result.
    if (scanPending_) {
      const int16_t n = WiFi.scanComplete();
      if (n >= 0) {
        lastScanJson_ = buildScanJson(n);
        WiFi.scanDelete();
        scanPending_ = false;
        scanChar_->setValue(std::string(lastScanJson_.c_str()));
        scanChar_->notify();
      } else if (n == WIFI_SCAN_FAILED) {
        scanPending_ = false;
        WiFi.scanDelete();
      }
    }

    // Only persist Wi-Fi credentials once they are proven to work: a typo
    // must never overwrite Wi-Fi that was already working.
    if (pendingSave_ && wifi_->isConnected()) {
      pendingSave_ = false;
      settings_->addWifi(pendingSsid_, pendingPassword_);
      Serial.println("[WIFI] Credentials saved (connection confirmed)");
    }

    if (!centralConnected_) return;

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

    String pairInfo = pairInfoJson();
    if (pairInfo != lastPairInfoSent_) {
      lastPairInfoSent_ = pairInfo;
      pairInfoChar_->setValue(std::string(pairInfo.c_str()));
      pairInfoChar_->notify();
    }
  }

  bool isCentralConnected() const { return centralConnected_; }
  // The "Bluetooth setup" screen (with the passkey) is only needed until the phone has paired;
  // after that the robot shows its face again while the phone keeps working.
  bool showSetupScreen() const { return centralConnected_ && !authenticated_; }
  uint32_t lastPasskey() const { return lastPasskey_; }
  String statusForDisplay() { return currentStatus(); }

 private:
  enum class Field { Scan, Ssid, Password, Update, WifiInfo, BotPassword, Broker, Pair, PairInfo, Message, Special };

  // "<owner name> emobot" when an owner name is saved, otherwise "emoBot<ID>".
  String bleName() {
    String owner = special_ ? special_->name() : String("");
    owner.trim();
    if (owner.length()) return owner + " emobot";
    return "emoBot" + String((unsigned long)settings_->robotId());
  }

  // Applies a changed owner name to the Bluetooth name; takes effect when advertising next starts.
  void refreshName() {
    const String name = bleName();
    NimBLEDevice::setDeviceName(name.c_str());
    NimBLEAdvertisementData scanResponse;
    scanResponse.setName(name.c_str());
    NimBLEDevice::getAdvertising()->setScanResponseData(scanResponse);
    Serial.printf("[BLE] Bluetooth name is now \"%s\"\n", name.c_str());
  }

  void startAdvertising() {
    if (!NimBLEDevice::getAdvertising()->start()) {
      Serial.println("[BLE] Advertising failed to start");
    } else {
      Serial.println("[BLE] Advertising");
    }
  }

  String currentStatus() {
    if (ota_->isBusy() || ota_->status().startsWith("updating")) return ota_->status();
    switch (wifi_->state()) {
      case WifiState::Connecting: return "Connecting to Wi-Fi...";
      case WifiState::Connected:  return "Connected";
      case WifiState::Failed:     return "Wi-Fi failed, retry";
      default:                    return "Idle";
    }
  }

  // {"ssid":"the one currently connecting/connected","connected":true/false,
  //  "ip":"...","robotId":"123456",
  //  "saved":[{"ssid":"...","password":"..."}, ...]}
  // Passwords are only ever sent over this encrypted, passkey-paired link,
  // to the page that already proved it holds the bot's own password.
  String wifiInfoJson() {
    String ip = wifi_->isConnected() ? WiFi.localIP().toString() : "";
    String json = "{";
    json += "\"ssid\":\"" + jsonEscape(wifi_->ssid()) + "\",";
    json += "\"connected\":" + String(wifi_->isConnected() ? "true" : "false") + ",";
    json += "\"ip\":\"" + ip + "\",";
    json += "\"robotId\":\"" + String(settings_->robotId()) + "\",";
    json += "\"saved\":[";
    const uint8_t count = settings_->wifiCount();
    for (uint8_t i = 0; i < count; i++) {
      if (i) json += ",";
      json += "{\"ssid\":\"" + jsonEscape(settings_->wifiSsidAt(i)) + "\",";
      json += "\"password\":\"" + jsonEscape(settings_->wifiPasswordAt(i)) + "\"}";
    }
    json += "]}";
    return json;
  }

  // {"paired":true/false,"peerId":"123456","peerOnline":true/false}
  String pairInfoJson() {
    const bool paired = settings_->hasPairedBot();
    String json = "{\"paired\":" + String(paired ? "true" : "false") + ",";
    json += "\"peerId\":\"" + String(paired ? settings_->pairedBotId() : 0) + "\",";
    json += "\"peerOnline\":" + String(mqtt_->isPeerOnline() ? "true" : "false") + ",";
    json += "\"hb\":" + String(millis() / 3000) + "}";  // changes every 3 s, so the page hears from the bot regularly
    return json;
  }

  // Dedupes by SSID, drops empty names, caps at 10 entries so the JSON
  // always stays well under the 512-byte ceiling.
  String buildScanJson(int16_t n) {
    String json = "[";
    String seen[10];
    uint8_t count = 0;
    bool first = true;
    for (int16_t i = 0; i < n && count < 10; i++) {
      String ssid = WiFi.SSID(i);
      if (!ssid.length()) continue;
      bool dup = false;
      for (uint8_t k = 0; k < count; k++) if (seen[k] == ssid) { dup = true; break; }
      if (dup) continue;
      seen[count++] = ssid;
      if (!first) json += ",";
      first = false;
      json += "\"" + jsonEscape(ssid) + "\"";
    }
    json += "]";
    return json;
  }

  // Dispatches every characteristic's read/write to the owning BleManager,
  // tagged by which field it is. Keeps one callback class instead of six.
  struct CharCallbacks : public NimBLECharacteristicCallbacks {
    BleManager* owner = nullptr;
    Field field;
    void onRead(NimBLECharacteristic* c, NimBLEConnInfo&) override { owner->handleRead(field, c); }
    void onWrite(NimBLECharacteristic* c, NimBLEConnInfo&) override { owner->handleWrite(field, c); }
  };

  struct ServerCallbacks : public NimBLEServerCallbacks {
    BleManager* owner = nullptr;
    void onConnect(NimBLEServer* server, NimBLEConnInfo& info) override {
      // Ask for a short link timeout (4 s), so a powered-off robot is noticed by the phone quickly.
      server->updateConnParams(info.getConnHandle(), 24, 48, 0, 400);
      owner->centralConnected_ = true;
      owner->authenticated_ = false;
      owner->lastStatusSent_ = "";
      owner->lastWifiInfoSent_ = "";
      Serial.println("[BLE] Phone connected");
    }
    void onDisconnect(NimBLEServer*, NimBLEConnInfo&, int) override {
      owner->centralConnected_ = false;
      owner->authenticated_ = false;
      Serial.println("[BLE] Phone disconnected");
      owner->startAdvertising();  // NimBLE does not resume this by itself
    }
    uint32_t onPassKeyDisplay() override {
      uint32_t passkey = 100000 + (esp_random() % 900000);
      owner->lastPasskey_ = passkey;
      Serial.printf("[BLE] Passkey: %06lu\n", (unsigned long)passkey);
      return passkey;
    }
    void onAuthenticationComplete(NimBLEConnInfo& info) override {
      owner->authenticated_ = info.isEncrypted();
      Serial.println(info.isEncrypted() ? "[BLE] Paired" : "[BLE] Pairing failed");
    }
  };

  // Callbacks only ever queue work or hand back an already-cached value:
  // they run on the BLE host task, and anything slow there (a Wi-Fi scan,
  // a flash write) would stall every other BLE operation along with it.
  void handleRead(Field field, NimBLECharacteristic* c) {
    switch (field) {
      case Field::Scan:
        Serial.printf("[BLE] Scan read (cached %u bytes)%s\n", lastScanJson_.length(),
                      scanPending_ ? ", scan already in progress" : "");
        if (!scanPending_) {
          scanPending_ = true;
          const bool started = WiFi.scanNetworks(/*async=*/true, /*show_hidden=*/false);
          Serial.printf("[BLE] Scan started: %s\n", started ? "ok" : "FAILED to start");
        }
        c->setValue(std::string(lastScanJson_.c_str()));
        break;
      case Field::WifiInfo:
        Serial.println("[BLE] Wi-Fi info read");
        c->setValue(std::string(wifiInfoJson().c_str()));
        break;
      case Field::BotPassword:
        Serial.println("[BLE] Bot password read");
        c->setValue(std::string(settings_->password().c_str()));
        break;
      case Field::PairInfo:
        c->setValue(std::string(pairInfoJson().c_str()));
        break;
      case Field::Special:
        c->setValue(std::string(special_->json().c_str()));
        break;
      default: break;
    }
  }

  void handleWrite(Field field, NimBLECharacteristic* c) {
    std::string raw = c->getValue();
    String value = String(raw.c_str());
    switch (field) {
      case Field::Password:
        pendingPassword_ = value;
        Serial.println("[BLE] Wi-Fi password written");
        break;
      case Field::Ssid:
        // Written last by the webpage: this is what actually starts the
        // connection attempt. Saved to NVS only once it is confirmed
        // working, in update().
        Serial.printf("[BLE] SSID written: %s\n", value.c_str());
        pendingSsid_ = value;
        pendingSave_ = true;
        wifi_->connect(pendingSsid_, pendingPassword_);
        break;
      case Field::Broker: {
        const String host = extractJsonString(value, "host");
        const uint32_t port = extractJsonUint(value, "port");
        const String user = extractJsonString(value, "user");
        const String pass = extractJsonString(value, "pass");
        if (host.length()) {
          settings_->setBroker(host, port ? uint16_t(port) : MQTT_DEFAULT_PORT, user, pass);
          Serial.printf("[BLE] Broker set: %s\n", host.c_str());
        }
        break;
      }
      case Field::Pair: {
        const uint32_t peerId = extractJsonUint(value, "id");
        const String peerPassword = extractJsonString(value, "password");
        if (peerId && peerPassword.length()) {
          mqtt_->requestPair(peerId, peerPassword);
          lastPairInfoSent_ = "";  // force update() to notify the new state right away
          Serial.printf("[BLE] Pair requested with %lu\n", (unsigned long)peerId);
        }
        break;
      }
      case Field::Message: {
        if (messagesBlocked_) {  // a Pomodoro is running: no texts, scribbles or photos
          Serial.println("[BLE] Message not sent: Pomodoro is running");
          break;
        }
        // Sent on to the partner's inbox; dropped if no partner is linked.
        // A scribble from the webpage: "draw:" + base64 of a 64x32 one-bit picture (256 bytes).
        // A full-screen 128x64 picture arrives in 4 chunks: "drawp:<i>:<n>:" + 342 base64 characters each.
        if (value.startsWith("drawp:")) {
          const int c1 = value.indexOf(':', 6), c2 = value.indexOf(':', c1 + 1);
          if (c1 < 0 || c2 < 0) break;
          const int idx = value.substring(6, c1).toInt(), parts = value.substring(c1 + 1, c2).toInt();
          if (idx == 0) drawBuf_ = "";
          if (idx == int(drawParts_) || idx == 0) { drawParts_ = idx + 1; drawBuf_ += value.substring(c2 + 1); }
          if (idx == parts - 1 && drawBuf_.length() == 1368 && settings_->hasPairedBot()) {
            mqtt_->sendEvent("draw2:" + drawBuf_);
            Serial.println("[BLE] Full-screen drawing for partner queued");
          }
          break;
        }
        if (value.startsWith("draw:")) {
          if (value.length() == 5 + 344 && settings_->hasPairedBot()) {
            mqtt_->sendEvent(value);
            Serial.println("[BLE] Drawing for partner queued");
          }
          break;
        }
        const String text = Inbox::clean(value);
        if (text.length() && settings_->hasPairedBot()) {
          mqtt_->sendEvent("msg:" + text);
          Serial.printf("[BLE] Message for partner queued (%u chars)\n", text.length());
        }
        break;
      }
      case Field::Special: {
        special_->set(parseMonthDay(extractJsonString(value, "birthday")),
                      parseMonthDay(extractJsonString(value, "anniversary")),
                      extractJsonString(value, "name"),
                      int16_t(extractJsonString(value, "tz").toInt()));
        Serial.println("[BLE] Special days saved");
        refreshName();
        break;
      }
      case Field::Update: {
        Serial.printf("[BLE] Update command written: %s\n", value.c_str());
        ota_->apply(value);
        // Push the result (accepted or refused) right away, rather than
        // waiting for update()'s normal poll, so the page isn't left
        // showing "Sent..." when the robot has already declined it.
        String status = ota_->status();
        if (status != lastStatusSent_) {
          lastStatusSent_ = status;
          statusChar_->setValue(std::string(status.c_str()));
          statusChar_->notify();
        }
        break;
      }
      default: break;
    }
  }

  // "MM-DD" to MMDD, or 0 when empty or not a date.
  static uint16_t parseMonthDay(const String& s) {
    if (s.length() != 5 || s[2] != '-') return 0;
    const int m = s.substring(0, 2).toInt(), d = s.substring(3, 5).toInt();
    return (m >= 1 && m <= 12 && d >= 1 && d <= 31) ? uint16_t(m * 100 + d) : 0;
  }

  static String extractJsonString(const String& json, const char* key) {
    const String needle = String("\"") + key + "\"";
    const int k = json.indexOf(needle);
    if (k < 0) return "";
    const int colon = json.indexOf(':', k);
    const int q1 = json.indexOf('"', colon + 1);
    const int q2 = json.indexOf('"', q1 + 1);
    if (colon < 0 || q1 < 0 || q2 < 0) return "";
    return json.substring(q1 + 1, q2);
  }

  static uint32_t extractJsonUint(const String& json, const char* key) {
    const String needle = String("\"") + key + "\":";
    const int k = json.indexOf(needle);
    if (k < 0) return 0;
    int i = k + needle.length();
    uint32_t n = 0;
    while (i < (int)json.length() && isDigit(json[i])) { n = n * 10 + (json[i] - '0'); i++; }
    return n;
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
  MqttManager* mqtt_ = nullptr;
  NimBLEServer* server_ = nullptr;
  NimBLECharacteristic* scanChar_ = nullptr;
  NimBLECharacteristic* ssidChar_ = nullptr;
  NimBLECharacteristic* passChar_ = nullptr;
  NimBLECharacteristic* robotIdChar_ = nullptr;
  NimBLECharacteristic* statusChar_ = nullptr;
  NimBLECharacteristic* fwChar_ = nullptr;
  NimBLECharacteristic* updateChar_ = nullptr;
  NimBLECharacteristic* wifiInfoChar_ = nullptr;
  NimBLECharacteristic* botPasswordChar_ = nullptr;
  NimBLECharacteristic* brokerChar_ = nullptr;
  NimBLECharacteristic* pairChar_ = nullptr;
  NimBLECharacteristic* pairInfoChar_ = nullptr;
  NimBLECharacteristic* messageChar_ = nullptr;
  NimBLECharacteristic* specialChar_ = nullptr;
  String drawBuf_;
  bool messagesBlocked_ = false;
  uint8_t drawParts_ = 0;
  SpecialDays* special_ = nullptr;
  CharCallbacks scanCb_, ssidCb_, passCb_, updateCb_, wifiInfoCb_, botPasswordCb_;
  CharCallbacks brokerCb_, pairCb_, pairInfoCb_, messageCb_, specialCb_;
  ServerCallbacks serverCallbacks_;
  String pendingSsid_;
  String pendingPassword_;
  bool pendingSave_ = false;
  String lastStatusSent_;
  String lastWifiInfoSent_;
  String lastPairInfoSent_;
  String lastScanJson_ = "[]";
  bool scanPending_ = false;
  bool centralConnected_ = false;
  bool authenticated_ = false;
  uint32_t lastPasskey_ = 0;
};
