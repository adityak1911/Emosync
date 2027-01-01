// ota_manager.h - downloads, verifies and installs new firmware.
//
// Runs in its own FreeRTOS task, started by apply(), so the face, touch and
// BLE/Wi-Fi connections already in progress are never blocked by the
// multi-second download.
//
// Safety: the SHA-256 of the downloaded bytes is checked before Update.end()
// is even called, so a corrupted or wrong file is rejected before anything
// is switched. Arduino-ESP32 does NOT enable the ESP-IDF bootloader's
// automatic rollback-on-crash by default, so this file also does its own,
// simpler version: otaBootCheck(), called once from setup(), counts boot
// attempts in NVS and rolls back to the previous OTA partition by hand if
// the last boot never reached a healthy state (OLED + Wi-Fi both came up).
#pragma once
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <Update.h>
#include <esp_ota_ops.h>
#include <mbedtls/sha256.h>
#include <Preferences.h>
#include "config.h"

// Root CA for GitHub Pages (Let's Encrypt), verified against
// adityak1911.github.io on 2026-12-29. ISRG Root X1 is Let's Encrypt's own
// long-lived root (valid to 2035), so it stays correct even when GitHub
// rotates the intermediate certificate that signs the leaf.
static const char GITHUB_PAGES_ROOT_CA[] PROGMEM = R"EOF(
-----BEGIN CERTIFICATE-----
MIIFazCCA1OgAwIBAgIRAIIQz7DSQONZRGPgu2OCiwAwDQYJKoZIhvcNAQELBQAw
TzELMAkGA1UEBhMCVVMxKTAnBgNVBAoTIEludGVybmV0IFNlY3VyaXR5IFJlc2Vh
cmNoIEdyb3VwMRUwEwYDVQQDEwxJU1JHIFJvb3QgWDEwHhcNMTUwNjA0MTEwNDM4
WhcNMzUwNjA0MTEwNDM4WjBPMQswCQYDVQQGEwJVUzEpMCcGA1UEChMgSW50ZXJu
ZXQgU2VjdXJpdHkgUmVzZWFyY2ggR3JvdXAxFTATBgNVBAMTDElTUkcgUm9vdCBY
MTCCAiIwDQYJKoZIhvcNAQEBBQADggIPADCCAgoCggIBAK3oJHP0FDfzm54rVygc
h77ct984kIxuPOZXoHj3dcKi/vVqbvYATyjb3miGbESTtrFj/RQSa78f0uoxmyF+
0TM8ukj13Xnfs7j/EvEhmkvBioZxaUpmZmyPfjxwv60pIgbz5MDmgK7iS4+3mX6U
A5/TR5d8mUgjU+g4rk8Kb4Mu0UlXjIB0ttov0DiNewNwIRt18jA8+o+u3dpjq+sW
T8KOEUt+zwvo/7V3LvSye0rgTBIlDHCNAymg4VMk7BPZ7hm/ELNKjD+Jo2FR3qyH
B5T0Y3HsLuJvW5iB4YlcNHlsdu87kGJ55tukmi8mxdAQ4Q7e2RCOFvu396j3x+UC
B5iPNgiV5+I3lg02dZ77DnKxHZu8A/lJBdiB3QW0KtZB6awBdpUKD9jf1b0SHzUv
KBds0pjBqAlkd25HN7rOrFleaJ1/ctaJxQZBKT5ZPt0m9STJEadao0xAH0ahmbWn
OlFuhjuefXKnEgV4We0+UXgVCwOPjdAvBbI+e0ocS3MFEvzG6uBQE3xDk3SzynTn
jh8BCNAw1FtxNrQHusEwMFxIt4I7mKZ9YIqioymCzLq9gwQbooMDQaHWBfEbwrbw
qHyGO0aoSCqI3Haadr8faqU9GY/rOPNk3sgrDQoo//fb4hVC1CLQJ13hef4Y53CI
rU7m2Ys6xt0nUW7/vGT1M0NPAgMBAAGjQjBAMA4GA1UdDwEB/wQEAwIBBjAPBgNV
HRMBAf8EBTADAQH/MB0GA1UdDgQWBBR5tFnme7bl5AFzgAiIyBpY9umbbjANBgkq
hkiG9w0BAQsFAAOCAgEAVR9YqbyyqFDQDLHYGmkgJykIrGF1XIpu+ILlaS/V9lZL
ubhzEFnTIZd+50xx+7LSYK05qAvqFyFWhfFQDlnrzuBZ6brJFe+GnY+EgPbk6ZGQ
3BebYhtF8GaV0nxvwuo77x/Py9auJ/GpsMiu/X1+mvoiBOv/2X/qkSsisRcOj/KK
NFtY2PwByVS5uCbMiogziUwthDyC3+6WVwW6LLv3xLfHTjuCvjHIInNzktHCgKQ5
ORAzI4JMPJ+GslWYHb4phowim57iaztXOoJwTdwJx4nLCgdNbOhdjsnvzqvHu7Ur
TkXWStAmzOVyyghqpZXjFaH3pO3JLF+l+/+sKAIuvtd7u+Nxe5AW0wdeRlN8NwdC
jNPElpzVmbUq4JUagEiuTDkHzsxHpFKVK7q4+63SM1N95R1NbdWhscdCb+ZAJzVc
oyi3B43njTOQ5yOf+1CceWxG1bQVs5ZufpsMljq4Ui0/1lvh+wjChP4kqKOJ2qxq
4RgqsahDYVvTH9w7jXbyLeiNdd8XM2w9U/t7y0Ff/9yi0GE44Za4rF2LN9d11TPA
mRGunUHBcnWEvgJBQl9nJEiU0Zsnvgc/ubhPgXRR4Xq37Z0j4r7g1SgEEzwxA57d
emyPxgcYxn/eR44/KJ4EBs+lVDR3veyJm+kXQ99b21/+jh5Xos1AnX5iItreGCc=
-----END CERTIFICATE-----
)EOF";

class OtaManager {
 public:
  // Call once from setup(), before anything else gets a chance to crash.
  // Call otaBootConfirmed() once the robot has proven itself healthy.
  static void otaBootCheck() {
    Preferences boot;
    boot.begin("emosync-boot", false);
    const uint8_t attempts = boot.getUChar("attempts", 0);
    if (attempts >= 3) {
      Serial.println("[OTA] Repeated failed boots, rolling back to the previous firmware");
      boot.putUChar("attempts", 0);
      boot.end();
      rollBack();
      return;  // only reached if there was nothing to roll back to
    }
    boot.putUChar("attempts", attempts + 1);
    boot.end();
  }

  static void otaBootConfirmed() {
    Preferences boot;
    boot.begin("emosync-boot", false);
    boot.putUChar("attempts", 0);
    boot.end();
  }

  // Parses {"version":"...","url":"...","sha256":"..."} and starts the
  // download+install in a background task. status() reports progress.
  // Refuses anything that is not strictly newer than what is already
  // running, so the same (or an older) manifest can never downgrade it.
  bool apply(const String& manifestJson) {
    if (busy_) return false;
    String url = extractField(manifestJson, "url");
    String sha256 = extractField(manifestJson, "sha256");
    version_ = extractField(manifestJson, "version");
    if (url.length() == 0 || sha256.length() != 64 || version_.length() == 0) {
      status_ = "failed: bad manifest";
      return false;
    }
    if (compareVersions(version_, FIRMWARE_VERSION) <= 0) {
      status_ = "already on " + String(FIRMWARE_VERSION) + " (" + version_ + " is not newer)";
      Serial.printf("[OTA] Refused: %s\n", status_.c_str());
      return false;
    }
    url_ = url;
    expectedSha256_ = sha256;
    busy_ = true;
    status_ = "updating: starting";
    xTaskCreatePinnedToCore(&OtaManager::taskEntry, "ota", 8192, this, 1, nullptr, 0);
    return true;
  }

  // Automatic update: fetches the published manifest over HTTPS in its own task and, if it names a newer
  // version, hands it to apply(). Safe to call repeatedly; does nothing while a check or install is running.
  void checkForUpdate() {
    if (busy_ || checking_) return;
    checking_ = true;
    xTaskCreatePinnedToCore(&OtaManager::checkEntry, "otacheck", 8192, this, 1, nullptr, 0);
  }

  // "uptodate", "failed" or "installing" once a check has finished, then "" until the next one.
  String takeCheckResult() {
    const String r = checkResult_;
    checkResult_ = "";
    return r;
  }

  String status() const { return status_; }
  bool isBusy() const { return busy_; }

 private:
  static void checkEntry(void* arg) {
    static_cast<OtaManager*>(arg)->runCheck();
    vTaskDelete(nullptr);
  }

  void runCheck() {
    if (time(nullptr) < 1700000000) {  // TLS needs the real time; try again at the next scheduled check
      checkResult_ = "failed";
      checking_ = false;
      return;
    }
    String manifest;
    {
      WiFiClientSecure client;
      client.setCACert(GITHUB_PAGES_ROOT_CA);
      HTTPClient http;
      http.setConnectTimeout(8000);
      http.setTimeout(8000);
      if (http.begin(client, MANIFEST_URL)) {
        if (http.GET() == HTTP_CODE_OK) manifest = http.getString();
        http.end();
      }
    }
    if (manifest.length() == 0) {
      Serial.println("[OTA] Update check: could not read the manifest");
      checkResult_ = "failed";
    } else if (compareVersions(extractField(manifest, "version"), FIRMWARE_VERSION) > 0) {
      Serial.printf("[OTA] Update check: %s is available, installing\n", extractField(manifest, "version").c_str());
      apply(manifest);
      checkResult_ = "installing";
    } else {
      Serial.println("[OTA] Update check: already up to date");
      checkResult_ = "uptodate";
    }
    checking_ = false;
  }

  static void taskEntry(void* arg) {
    static_cast<OtaManager*>(arg)->run();
    vTaskDelete(nullptr);
  }

  void run() {
    // TLS cert validation needs the real time. Wi-Fi connecting already
    // started an NTP sync; wait here (in this own task, never in loop()).
    status_ = "updating: syncing clock";
    uint32_t waited = 0;
    while (time(nullptr) < 1700000000 && waited < 15000) {
      delay(200);
      waited += 200;
    }
    if (time(nullptr) < 1700000000) {
      status_ = "failed: clock never synced, cannot verify the server";
      busy_ = false;
      return;
    }

    WiFiClientSecure client;
    client.setCACert(GITHUB_PAGES_ROOT_CA);
    HTTPClient http;
    if (!http.begin(client, url_)) {
      status_ = "failed: could not open URL";
      busy_ = false;
      return;
    }
    const int code = http.GET();
    if (code != HTTP_CODE_OK) {
      status_ = "failed: HTTP " + String(code);
      http.end();
      busy_ = false;
      return;
    }

    const int total = http.getSize();
    if (!Update.begin(total > 0 ? total : UPDATE_SIZE_UNKNOWN)) {
      status_ = "failed: not enough free space for the new image";
      http.end();
      busy_ = false;
      return;
    }

    mbedtls_sha256_context sha;
    mbedtls_sha256_init(&sha);
    mbedtls_sha256_starts(&sha, 0);

    WiFiClient* stream = http.getStreamPtr();
    uint8_t buf[1024];
    int written = 0;
    status_ = "updating: downloading";
    while (http.connected() && (total < 0 || written < total)) {
      const size_t avail = stream->available();
      if (!avail) { delay(5); continue; }
      const size_t n = stream->readBytes(buf, min(avail, sizeof(buf)));
      if (!n) break;
      mbedtls_sha256_update(&sha, buf, n);
      if (Update.write(buf, n) != n) {
        status_ = "failed: flash write error";
        mbedtls_sha256_free(&sha);
        Update.abort();
        http.end();
        busy_ = false;
        return;
      }
      written += n;
    }
    http.end();

    uint8_t digest[32];
    mbedtls_sha256_finish(&sha, digest);
    mbedtls_sha256_free(&sha);
    char hex[65];
    for (int i = 0; i < 32; i++) sprintf(hex + i * 2, "%02x", digest[i]);

    if (total > 0 && written != total) {
      status_ = "failed: download incomplete";
      Update.abort();
      busy_ = false;
      return;
    }
    if (strcasecmp(hex, expectedSha256_.c_str()) != 0) {
      status_ = "failed: checksum mismatch, rejected";
      Update.abort();
      busy_ = false;
      return;
    }
    if (!Update.end(true)) {
      status_ = "failed: " + String(Update.errorString());
      busy_ = false;
      return;
    }

    status_ = "updated to " + version_ + ", rebooting";
    delay(500);  // busy_ stays true: the screen keeps showing "updating" right up to the restart
    ESP.restart();
  }

  // Compares two "major.minor.patch" strings numerically (not as text, so
  // "3.9.0" correctly counts as older than "3.10.0"). Returns <0, 0 or >0.
  static int compareVersions(const String& a, const String& b) {
    int ai = 0, bi = 0;
    while (true) {
      int an = 0, bn = 0;
      while (ai < (int)a.length() && a[ai] != '.' && a[ai] != '-') { an = an * 10 + (a[ai] - '0'); ai++; }
      while (bi < (int)b.length() && b[bi] != '.' && b[bi] != '-') { bn = bn * 10 + (b[bi] - '0'); bi++; }
      if (an != bn) return an - bn;
      const bool aDone = ai >= (int)a.length() || a[ai] == '-';
      const bool bDone = bi >= (int)b.length() || b[bi] == '-';
      if (aDone || bDone) return aDone == bDone ? 0 : (aDone ? -1 : 1);
      ai++;  // skip the '.'
      bi++;
    }
  }

  // Falls back to the OTA app slot that is not currently running, if it
  // looks valid. There is nothing to roll back to on a very first boot.
  static void rollBack() {
    const esp_partition_t* current = esp_ota_get_running_partition();
    const esp_partition_t* other = esp_ota_get_next_update_partition(current);
    if (!other || other == current) return;
    esp_ota_img_states_t state;
    if (esp_ota_get_state_partition(other, &state) != ESP_OK) return;
    if (esp_ota_set_boot_partition(other) == ESP_OK) ESP.restart();
  }

  static String extractField(const String& json, const char* key) {
    String needle = String("\"") + key + "\"";
    int k = json.indexOf(needle);
    if (k < 0) return "";
    int colon = json.indexOf(':', k);
    int q1 = json.indexOf('"', colon + 1);
    int q2 = json.indexOf('"', q1 + 1);
    if (colon < 0 || q1 < 0 || q2 < 0) return "";
    return json.substring(q1 + 1, q2);
  }

  volatile bool busy_ = false;
  volatile bool checking_ = false;
  String checkResult_;
  String status_ = "idle";
  String url_;
  String expectedSha256_;
  String version_;
};
