// mqtt_manager.h - bot-to-bot link over MQTT (Phase 3, items 2-4 of the
// feature list). Once paired, two robots stay linked by default - across
// reboots, with no re-pairing - until Settings > Reset robot is used
// (settings_store.h's resetAll() clears the pairing). The broker host,
// port, username and password live only in NVS (set over BLE, see
// BLE_CHAR_BROKER), never compiled in, same rule as Wi-Fi credentials.
//
// Runs in its own FreeRTOS task, like ota_manager.h: the TLS handshake and
// the MQTT client's own polling never touch the main loop() thread.
//
// Pairing: entering a peer's bot ID + bot password (shown on its own OLED
// and webpage - see settings_menu.h / BLE_CHAR_BOT_PASSWORD) publishes one
// message to that peer's inbox topic, encrypted with a key derived from
// the PEER's OWN password - the only secret the peer itself already has.
// The peer decrypts it with that same password, learns the sender's ID
// *and* the sender's own password (carried inside the encrypted payload),
// and stores both. That one, one-directional action is enough to pair both
// robots: whichever side the user entered the details on now also holds
// what it needs to answer back, because the first message carries it.
//
// Every message - the pairing message and every later event - is therefore
// encrypted the same way: "addressed to X" means "encrypted with X's own
// password", so only X (or whoever X already shared it with over this
// same scheme) can read it.
#pragma once
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <mbedtls/md.h>
#include <mbedtls/gcm.h>
#include "config.h"
#include "settings_store.h"
#include "wifi_manager.h"
#include "ota_manager.h"  // reuses GITHUB_PAGES_ROOT_CA - see connectBroker()

class MqttManager {
 public:
  void begin(SettingsStore& settings, WifiManager& wifi) {
    settings_ = &settings;
    wifi_ = &wifi;
    instance_ = this;
    client_.setClient(secureClient_);
    client_.setBufferSize(2560);  // a full-screen drawing event is ~1900 bytes once encrypted
    xTaskCreatePinnedToCore(&MqttManager::taskEntry, "mqtt", 8192, this, 1, nullptr, 0);
  }

  // ---- Read from the main loop/BLE. Plain flag/value reads only. ----
  bool isConnected() const { return connected_; }
  bool isPeerOnline() const { return peerOnline_; }

  // Called from BLE when the user enters a peer's ID + bot password.
  // Pairs immediately on this side; the peer learns of it the moment it is
  // next online (see the class comment above).
  void requestPair(uint32_t peerId, const String& peerPassword) {
    portENTER_CRITICAL(&mux_);
    pairRequestId_ = peerId;
    pairRequestKey_ = peerPassword;
    pairRequestPending_ = true;
    portEXIT_CRITICAL(&mux_);
  }

  // Queues a short event for the paired peer (e.g. "touch", "mood:happy").
  // Silently dropped if not paired or not connected: events are not
  // critical, and the robot never waits for the other one (project rule).
  void sendEvent(const String& data) {
    portENTER_CRITICAL(&mux_);
    outboxEvent_ = data;
    outboxPending_ = true;
    portEXIT_CRITICAL(&mux_);
  }

  // Non-blocking: call once per main loop() pass. Returns "" when nothing
  // new has arrived from the peer since the last call.
  String takeInboundEvent() {
    portENTER_CRITICAL(&mux_);
    String e = inboundEvent_;
    inboundEvent_ = "";
    portEXIT_CRITICAL(&mux_);
    return e;
  }

 private:
  static void taskEntry(void* arg) { static_cast<MqttManager*>(arg)->run(); }

  void run() {
    for (;;) {
      if (!wifi_->isConnected() || !settings_->hasBroker()) {
        connected_ = false;
        delay(500);
        continue;
      }
      if (!client_.connected()) {
        connectBroker();
        if (!client_.connected()) {
          delay(MQTT_RECONNECT_MS);
          continue;
        }
      }
      client_.loop();
      handlePairRequest();
      handleOutboxEvent();
      presenceHeartbeat();
      delay(20);
    }
  }

  void connectBroker() {
    // Checked 2026-12-30: the CloudAMQP broker's chain (Let's Encrypt YR1, Root YR
    // cross-signed) validates against ISRG Root X1, so this CA is the right one.
    // Certificate dates are checked, so wait until the clock is set (NTP).
    if (time(nullptr) < 1767225600) {  // before 2026-01-01: the clock is not set yet
      delay(1000);
      return;
    }
    secureClient_.setCACert(GITHUB_PAGES_ROOT_CA);
    client_.setServer(settings_->brokerHost().c_str(), settings_->brokerPort());
    client_.setCallback(&MqttManager::onMessageStatic);

    char clientId[24];
    snprintf(clientId, sizeof(clientId), "emobot%lu", (unsigned long)settings_->robotId());
    Serial.printf("[MQTT] Connecting to %s as %s\n", settings_->brokerHost().c_str(), clientId);
    // Connect the TLS socket ourselves to the broker's IPv4 address (the certificate is still
    // checked against the host name). Letting the library resolve it can pick an IPv6 address
    // that phone hotspots black-hole, which stalls for 20 s and aborts.
    {
      IPAddress brokerIp;
      if (WiFi.hostByName(settings_->brokerHost().c_str(), brokerIp)) {
        secureClient_.stop();
        secureClient_.connect(brokerIp, settings_->brokerPort(), settings_->brokerHost().c_str(),
                              GITHUB_PAGES_ROOT_CA, nullptr, nullptr);
      }
    }
    // Last will: if this robot vanishes (power off, Wi-Fi lost), the broker tells the partner at once.
    client_.setKeepAlive(10);
    String willTopic, willBody;
    const bool hasWill = settings_->hasPairedBot();
    if (hasWill) {
      willTopic = "emosync/" + String(settings_->pairedBotId()) + "/in";
      willBody = buildOuter(settings_->pairedBotKey(), "{\"type\":\"event\",\"data\":\"bye\"}");
    }
    const bool ok = hasWill
        ? client_.connect(clientId, settings_->brokerUser().c_str(), settings_->brokerPass().c_str(),
                          willTopic.c_str(), 1, false, willBody.c_str())
        : client_.connect(clientId, settings_->brokerUser().c_str(), settings_->brokerPass().c_str());
    if (ok) {
      lastPresenceSent_ = 0;  // say hello to the partner right away
      connected_ = true;
      const String inbox = inboxTopic();
      client_.subscribe(inbox.c_str(), 1);
      Serial.printf("[MQTT] Connected, subscribed to %s\n", inbox.c_str());
    } else {
      connected_ = false;
      char tlsError[100] = "";
      secureClient_.lastError(tlsError, sizeof(tlsError));
      {
        IPAddress ip;
        const bool dns = WiFi.hostByName(settings_->brokerHost().c_str(), ip);
        WiFiClient probe;
        const bool tcp = dns && probe.connect(ip, settings_->brokerPort(), 5000);
        Serial.printf("[MQTT] probe: dns %s (%s), plain TCP %s\n", dns ? "ok" : "FAILED",
                      dns ? ip.toString().c_str() : "-", tcp ? "ok" : "FAILED");
        probe.stop();
      }
      const time_t nowT = time(nullptr);
      struct tm utc;
      gmtime_r(&nowT, &utc);
      Serial.printf("[MQTT] Connect failed, rc=%d, tls: %s, clock %04d-%02d-%02d %02d:%02d UTC\n",
                    client_.state(), tlsError, utc.tm_year + 1900, utc.tm_mon + 1, utc.tm_mday,
                    utc.tm_hour, utc.tm_min);
    }
  }

  String inboxTopic() const { return "emosync/" + String(settings_->robotId()) + "/in"; }

  void handlePairRequest() {
    if (!pairRequestPending_) return;
    uint32_t peerId;
    String peerKey;
    portENTER_CRITICAL(&mux_);
    peerId = pairRequestId_;
    peerKey = pairRequestKey_;
    pairRequestPending_ = false;
    portEXIT_CRITICAL(&mux_);

    settings_->setPairedBot(peerId, peerKey);
    // Retained, so a peer that is offline now still receives it when it next connects.
    publishEncrypted(peerId, peerKey, "{\"type\":\"pair\",\"key\":\"" + jsonEscape(settings_->password()) + "\"}", true);
    Serial.printf("[MQTT] Pair request sent to %lu\n", (unsigned long)peerId);
  }

  void handleOutboxEvent() {
    if (!outboxPending_) return;
    String data;
    portENTER_CRITICAL(&mux_);
    data = outboxEvent_;
    outboxPending_ = false;
    portEXIT_CRITICAL(&mux_);
    if (!settings_->hasPairedBot()) return;
    publishEncrypted(settings_->pairedBotId(), settings_->pairedBotKey(),
                      "{\"type\":\"event\",\"data\":\"" + jsonEscape(data) + "\"}");
  }

  void presenceHeartbeat() {
    if (!settings_->hasPairedBot()) return;
    const uint32_t now = millis();
    if (now - lastPresenceSent_ >= MQTT_PRESENCE_MS) {
      lastPresenceSent_ = now;
      publishEncrypted(settings_->pairedBotId(), settings_->pairedBotKey(),
                        "{\"type\":\"event\",\"data\":\"ping\"}");
    }
    if (lastPeerSeen_ != 0 && now - lastPeerSeen_ > MQTT_PRESENCE_MS * 2) peerOnline_ = false;
  }

  String buildOuter(const String& peerPasswordKey, const String& innerJson) {
    uint8_t key[32];
    sha256Of(peerPasswordKey, key);
    const String ct = gcmEncryptBase64(key, innerJson);
    return "{\"from\":" + String(settings_->robotId()) + ",\"ct\":\"" + ct + "\"}";
  }

  void publishEncrypted(uint32_t peerId, const String& peerPasswordKey, const String& innerJson,
                        bool retained = false) {
    const String outer = buildOuter(peerPasswordKey, innerJson);
    const String topic = "emosync/" + String(peerId) + "/in";
    client_.publish(topic.c_str(), outer.c_str(), retained);
  }

  // PubSubClient callbacks must be a plain function pointer; route through
  // the one instance that exists (one MQTT link per robot).
  static void onMessageStatic(char* topic, uint8_t* payload, unsigned int len) {
    if (instance_) instance_->onMessage(payload, len);
  }

  void onMessage(uint8_t* payload, unsigned int len) {
    String body;
    body.reserve(len);
    for (unsigned int i = 0; i < len; i++) body += char(payload[i]);

    const uint32_t from = extractUint(body, "from");
    const String ct = extractField(body, "ct");
    if (!from || !ct.length()) return;

    uint8_t key[32];
    sha256Of(settings_->password(), key);  // addressed to us: decrypt with OUR password
    const String inner = gcmDecryptBase64(key, ct);
    if (!inner.length()) {
      Serial.println("[MQTT] Dropped a message: decrypt failed");
      return;
    }

    const String type = extractField(inner, "type");
    if (type == "pair") {
      const String peerKey = extractField(inner, "key");
      settings_->setPairedBot(from, peerKey);
      lastPeerSeen_ = millis();
      peerOnline_ = true;
      Serial.printf("[MQTT] Paired with %lu\n", (unsigned long)from);
      client_.publish(inboxTopic().c_str(), (const uint8_t*)"", 0, true);  // clear the retained request
    } else if (type == "event" && settings_->hasPairedBot() && from == settings_->pairedBotId()) {
      const String data = extractField(inner, "data");
      if (data == "bye") {  // the partner's last will: it just went away
        peerOnline_ = false;
        lastPeerSeen_ = 0;
        Serial.println("[MQTT] Partner went offline");
        return;
      }
      lastPeerSeen_ = millis();
      peerOnline_ = true;
      if (data != "ping") {
        portENTER_CRITICAL(&mux_);
        inboundEvent_ = data;
        portEXIT_CRITICAL(&mux_);
      }
    }
  }

  // ---------- Small JSON helpers (same hand-rolled style as ota_manager.h) ----------
  static String extractField(const String& json, const char* key) {
    const String needle = String("\"") + key + "\"";
    const int k = json.indexOf(needle);
    if (k < 0) return "";
    const int colon = json.indexOf(':', k);
    const int q1 = json.indexOf('"', colon + 1);
    const int q2 = json.indexOf('"', q1 + 1);
    if (colon < 0 || q1 < 0 || q2 < 0) return "";
    return json.substring(q1 + 1, q2);
  }

  static uint32_t extractUint(const String& json, const char* key) {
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

  // ---------- Crypto: AES-256-GCM, key = SHA-256(password string) ----------
  static void sha256Of(const String& s, uint8_t out[32]) {
    mbedtls_md_context_t ctx;
    mbedtls_md_init(&ctx);
    mbedtls_md_setup(&ctx, mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), 0);
    mbedtls_md_starts(&ctx);
    mbedtls_md_update(&ctx, (const uint8_t*)s.c_str(), s.length());
    mbedtls_md_finish(&ctx, out);
    mbedtls_md_free(&ctx);
  }

  // Wire format: base64(nonce[12] || ciphertext || tag[16]).
  static String gcmEncryptBase64(const uint8_t key[32], const String& plaintext) {
    uint8_t nonce[12];
    for (int i = 0; i < 12; i++) nonce[i] = uint8_t(esp_random() & 0xFF);
    const size_t len = plaintext.length();
    uint8_t* packed = new uint8_t[12 + len + 16];
    memcpy(packed, nonce, 12);

    mbedtls_gcm_context gcm;
    mbedtls_gcm_init(&gcm);
    mbedtls_gcm_setkey(&gcm, MBEDTLS_CIPHER_ID_AES, key, 256);
    mbedtls_gcm_crypt_and_tag(&gcm, MBEDTLS_GCM_ENCRYPT, len, nonce, sizeof(nonce), nullptr, 0,
                              (const uint8_t*)plaintext.c_str(), packed + 12, 16, packed + 12 + len);
    mbedtls_gcm_free(&gcm);

    const String out = base64Encode(packed, 12 + len + 16);
    delete[] packed;
    return out;
  }

  // Returns "" (never valid JSON) if the authentication tag doesn't match.
  static String gcmDecryptBase64(const uint8_t key[32], const String& b64) {
    size_t packedLen = 0;
    uint8_t* packed = base64Decode(b64, packedLen);
    if (!packed || packedLen < 28) {
      delete[] packed;
      return "";
    }
    const size_t ctLen = packedLen - 28;
    uint8_t* plain = new uint8_t[ctLen + 1];

    mbedtls_gcm_context gcm;
    mbedtls_gcm_init(&gcm);
    mbedtls_gcm_setkey(&gcm, MBEDTLS_CIPHER_ID_AES, key, 256);
    const int rc = mbedtls_gcm_auth_decrypt(&gcm, ctLen, packed, 12, nullptr, 0, packed + 12 + ctLen, 16,
                                             packed + 12, plain);
    mbedtls_gcm_free(&gcm);
    delete[] packed;

    if (rc != 0) {
      delete[] plain;
      return "";
    }
    plain[ctLen] = 0;
    const String out = String((char*)plain);
    delete[] plain;
    return out;
  }

  static String base64Encode(const uint8_t* data, size_t len) {
    static const char* tbl = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    String out;
    out.reserve((len + 2) / 3 * 4);
    size_t i = 0;
    while (i + 3 <= len) {
      const uint32_t n = (uint32_t(data[i]) << 16) | (uint32_t(data[i + 1]) << 8) | data[i + 2];
      out += tbl[(n >> 18) & 63];
      out += tbl[(n >> 12) & 63];
      out += tbl[(n >> 6) & 63];
      out += tbl[n & 63];
      i += 3;
    }
    const size_t rem = len - i;
    if (rem == 1) {
      const uint32_t n = uint32_t(data[i]) << 16;
      out += tbl[(n >> 18) & 63];
      out += tbl[(n >> 12) & 63];
      out += "==";
    } else if (rem == 2) {
      const uint32_t n = (uint32_t(data[i]) << 16) | (uint32_t(data[i + 1]) << 8);
      out += tbl[(n >> 18) & 63];
      out += tbl[(n >> 12) & 63];
      out += tbl[(n >> 6) & 63];
      out += "=";
    }
    return out;
  }

  // Caller owns the returned buffer (delete[] it). Ignores characters
  // outside the base64 alphabet instead of failing, so stray whitespace
  // from a JSON string never breaks decoding.
  static uint8_t* base64Decode(const String& in, size_t& outLen) {
    size_t n = in.length();
    while (n > 0 && in[n - 1] == '=') n--;
    uint8_t* out = new uint8_t[(n * 3) / 4 + 3];
    size_t oi = 0;
    int buf = 0, bits = 0;
    for (size_t i = 0; i < n; i++) {
      const int v = base64Value(in[i]);
      if (v < 0) continue;
      buf = (buf << 6) | v;
      bits += 6;
      if (bits >= 8) {
        bits -= 8;
        out[oi++] = uint8_t((buf >> bits) & 0xFF);
      }
    }
    outLen = oi;
    return out;
  }

  static int base64Value(char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
  }

  static inline MqttManager* instance_ = nullptr;

  SettingsStore* settings_ = nullptr;
  WifiManager* wifi_ = nullptr;
  WiFiClientSecure secureClient_;
  PubSubClient client_;

  volatile bool connected_ = false;
  volatile bool peerOnline_ = false;
  uint32_t lastPeerSeen_ = 0;
  uint32_t lastPresenceSent_ = 0;

  portMUX_TYPE mux_ = portMUX_INITIALIZER_UNLOCKED;
  uint32_t pairRequestId_ = 0;
  String pairRequestKey_;
  volatile bool pairRequestPending_ = false;
  String outboxEvent_;
  volatile bool outboxPending_ = false;
  String inboundEvent_;
};
