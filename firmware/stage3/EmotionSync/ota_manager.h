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
  bool apply(const String& manifestJson) {
    if (busy_) return false;
    String url = extractField(manifestJson, "url");
    String sha256 = extractField(manifestJson, "sha256");
    version_ = extractField(manifestJson, "version");
    if (url.length() == 0 || sha256.length() != 64) {
      status_ = "failed: bad manifest";
      return false;
    }
    url_ = url;
    expectedSha256_ = sha256;
    busy_ = true;
    status_ = "updating: starting";
    xTaskCreatePinnedToCore(&OtaManager::taskEntry, "ota", 8192, this, 1, nullptr, 0);
    return true;
  }

  String status() const { return status_; }
  bool isBusy() const { return busy_; }

 private:
  static void taskEntry(void* arg) {
    static_cast<OtaManager*>(arg)->run();
    vTaskDelete(nullptr);
  }

  void run() {
    WiFiClientSecure client;
    client.setInsecure();  // TODO stage 4: pin the real cert once hosting is final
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
    busy_ = false;
    delay(500);
    ESP.restart();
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
  String status_ = "idle";
  String url_;
  String expectedSha256_;
  String version_;
};
