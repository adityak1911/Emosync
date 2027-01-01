// overlays.h - full-screen pictures (love codes, "together") and a caption bar,
// drawn instead of / on top of the face for a few seconds. Pure drawing and
// timers: it never touches the network or the touch sensor.
#pragma once
#include <Adafruit_GFX.h>
#include <math.h>
#include "config.h"

enum class FullOverlay : uint8_t { None, Heart, Miss, Kiss, Hug, Together, Birthday, Anniversary, Drawing, Laddoo };

class Overlays {
 public:
  void showFull(FullOverlay kind, uint32_t ms) {
    full_ = kind;
    fullStart_ = millis();
    fullUntil_ = fullStart_ + ms;
  }
  // A 64x32 one-bit picture from the partner (8 bytes per row, top row first, MSB = left pixel),
  // shown at double size.
  void setDrawing(const uint8_t* bits, bool fullRes = false) {
    fullRes_ = fullRes;
    memcpy(drawing_, bits, fullRes ? 1024 : 256);
  }
  void setLabel(const char* text) { strlcpy(label_, text, sizeof(label_)); }
  void showCaption(const char* text, uint32_t ms) {
    strlcpy(caption_, text, sizeof(caption_));
    captionUntil_ = millis() + ms;
  }
  void clearAll() {
    full_ = FullOverlay::None;
    captionUntil_ = 0;
  }

  bool fullActive() const { return full_ != FullOverlay::None && int32_t(millis() - fullUntil_) < 0; }
  bool captionActive() const { return captionUntil_ != 0 && int32_t(millis() - captionUntil_) < 0; }

  void drawFull(Adafruit_GFX& c) const {
    c.fillScreen(SH110X_BLACK);
    c.setTextWrap(false);
    c.setTextColor(SH110X_WHITE);
    const float t = float(millis() - fullStart_) / 1000.0f;
    switch (full_) {
      case FullOverlay::Laddoo: {  // a round boondi laddoo: golden ball made of tiny beads, on a plate
        const int cx = 64, cy = 30, R = 22;
        c.drawCircle(cx, cy, R, SH110X_WHITE);
        for (int row = 0; row < 11; row++) {
          const int y = cy - R + 3 + row * 4;
          const int off = (row & 1) ? 2 : 0;
          for (int x = cx - R + 2 + off; x <= cx + R - 2; x += 5) {
            const int dx = x - cx, dy = y - cy;
            if (dx * dx + dy * dy <= (R - 3) * (R - 3)) c.drawCircle(x, y, 2, SH110X_WHITE);
          }
        }
        c.drawFastHLine(cx - 34, cy + R + 4, 68, SH110X_WHITE);  // plate
        c.drawFastHLine(cx - 26, cy + R + 6, 52, SH110X_WHITE);
        if (fmodf(t, 0.8f) < 0.4f) {  // twinkle
          c.drawFastHLine(98, 12, 7, SH110X_WHITE);
          c.drawFastVLine(101, 9, 7, SH110X_WHITE);
        } else {
          c.drawFastHLine(24, 16, 5, SH110X_WHITE);
          c.drawFastVLine(26, 14, 5, SH110X_WHITE);
        }
        break;
      }
      case FullOverlay::Drawing:
        if (fullRes_) {
          for (int y = 0; y < 64; y++) {
            for (int x = 0; x < 128; x++) {
              if (drawing_[y * 16 + (x >> 3)] & (0x80 >> (x & 7))) c.drawPixel(x, y, SH110X_WHITE);
            }
          }
          break;
        }
        for (int y = 0; y < 32; y++) {
          for (int x = 0; x < 64; x++) {
            if (drawing_[y * 8 + (x >> 3)] & (0x80 >> (x & 7))) c.fillRect(x * 2, y * 2, 2, 2, SH110X_WHITE);
          }
        }
        break;
      case FullOverlay::Heart:
        heart(c, 64, 26, int(14 + 2.5f * sinf(t * 9.0f)));
        break;
      case FullOverlay::Miss:
        centered(c, "Miss you", 18, 2);
        heart(c, 64, 46, int(6 + 1.5f * sinf(t * 9.0f)));
        break;
      case FullOverlay::Kiss:
        c.fillRoundRect(42, 8, 44, 24, 10, SH110X_WHITE);
        c.drawFastHLine(44, 20, 40, SH110X_BLACK);
        c.drawFastHLine(44, 21, 40, SH110X_BLACK);
        centered(c, "Kiss!", 40, 2);
        break;
      case FullOverlay::Hug:
        c.drawCircle(44, 22, 11, SH110X_WHITE);
        c.drawCircle(84, 22, 11, SH110X_WHITE);
        c.fillCircle(40, 20, 1, SH110X_WHITE);
        c.fillCircle(48, 20, 1, SH110X_WHITE);
        c.fillCircle(80, 20, 1, SH110X_WHITE);
        c.fillCircle(88, 20, 1, SH110X_WHITE);
        c.drawFastHLine(40, 26, 8, SH110X_WHITE);
        c.drawFastHLine(80, 26, 8, SH110X_WHITE);
        heart(c, 64, 20, int(5 + 1.5f * sinf(t * 9.0f)));
        centered(c, "Hug!", 42, 2);
        break;
      case FullOverlay::Together:
        for (uint8_t i = 0; i < 6; i++) {
          const float phase = fmodf(t / 1.8f + i * 0.17f, 1.0f);
          const int x = 14 + i * 20 + int(4 * sinf(phase * 12.0f + i));
          heart(c, x, 50 - int(phase * 48), 4);
        }
        heart(c, 64, 22, int(10 + 2 * sinf(t * 8.0f)));
        centered(c, "Together!", 54, 1);
        break;
      case FullOverlay::Birthday:
        for (uint8_t i = 0; i < 18; i++) {  // falling confetti
          const float phase = fmodf(t / 2.2f + i * 0.057f, 1.0f);
          const int x = (i * 37 + 11) % OLED_WIDTH;
          const int y = int(phase * OLED_HEIGHT);
          if (i % 3 == 0) c.fillRect(x, y, 3, 3, SH110X_WHITE);
          else c.drawPixel(x, y, SH110X_WHITE);
        }
        centered(c, "Happy", 8, 2);
        centered(c, "Birthday!", 26, 2);
        if (label_[0]) centered(c, label_, 48, 1);
        break;
      case FullOverlay::Anniversary:
        for (uint8_t i = 0; i < 5; i++) {
          const float phase = fmodf(t / 2.0f + i * 0.2f, 1.0f);
          heart(c, 10 + i * 27, 62 - int(phase * 60), 4);
        }
        centered(c, "Happy", 10, 2);
        centered(c, "Anniversary!", 30, 1);
        if (label_[0]) centered(c, label_, 44, 1);
        break;
      default:
        break;
    }
  }

  void drawCaption(Adafruit_GFX& c) const {
    c.setTextWrap(false);
    c.setTextSize(1);
    c.fillRect(0, OLED_HEIGHT - 12, OLED_WIDTH, 12, SH110X_BLACK);
    c.setTextColor(SH110X_WHITE);
    centered(c, caption_, OLED_HEIGHT - 10, 1);
  }

 private:
  static void centered(Adafruit_GFX& c, const char* s, int y, uint8_t size) {
    int16_t x1, y1;
    uint16_t w, h;
    c.setTextSize(size);
    c.getTextBounds(s, 0, 0, &x1, &y1, &w, &h);
    c.setCursor((OLED_WIDTH - int(w)) / 2, y);
    c.print(s);
  }

  // A heart of half-width r: two round lobes and a point.
  static void heart(Adafruit_GFX& c, int cx, int cy, int r) {
    if (r < 2) r = 2;
    const int rad = (r + 1) / 2;
    c.fillCircle(cx - rad, cy - rad / 2, rad, SH110X_WHITE);
    c.fillCircle(cx + rad, cy - rad / 2, rad, SH110X_WHITE);
    c.fillTriangle(cx - r, cy - rad / 4, cx + r, cy - rad / 4, cx, cy + r + rad / 2, SH110X_WHITE);
  }

  FullOverlay full_ = FullOverlay::None;
  uint32_t fullStart_ = 0;
  uint32_t fullUntil_ = 0;
  uint8_t drawing_[1024] = {};
  bool fullRes_ = false;
  char label_[20] = "";
  char caption_[24] = "";
  uint32_t captionUntil_ = 0;
};
