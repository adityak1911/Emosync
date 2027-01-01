// pomodoro.h - the Pomodoro focus timer and its pictures (round smiling clocks).
//
// Alone: one big clock with the time and a progress bar. Linked and both running: two clocks holding hands,
// each with its own time. If the partner quits while we carry on: the partner's clock pats ours.
// Pure state and drawing; the messages to the partner are sent by the main sketch.
#pragma once
#include <Adafruit_GFX.h>
#include <math.h>
#include "config.h"

class Pomodoro {
 public:
  bool active() const { return active_; }
  bool partnerStopped() const { return partnerStopped_; }

  // partnerToo: the partner is running the same length (it started it, or we are linked and told it to).
  void start(uint8_t minutes, bool partnerToo) {
    active_ = true;
    partnerStopped_ = false;
    total_ = uint32_t(minutes) * 60000UL;
    endAt_ = millis() + total_;
    partnerRunning_ = partnerToo;
    partnerTotal_ = total_;
    partnerEndAt_ = endAt_;
  }
  void partnerStarted(uint8_t minutes) {  // the partner started while we were already running
    partnerRunning_ = true;
    partnerStopped_ = false;
    partnerTotal_ = uint32_t(minutes) * 60000UL;
    partnerEndAt_ = millis() + partnerTotal_;
  }
  void partnerQuit() {
    if (active_ && partnerRunning_) partnerStopped_ = true;
    partnerRunning_ = false;
  }
  void stop() {
    active_ = false;
    partnerRunning_ = false;
    partnerStopped_ = false;
  }
  // Call every loop; true exactly once, when our timer runs out.
  bool update() {
    if (active_ && int32_t(millis() - endAt_) >= 0) {
      stop();
      return true;
    }
    return false;
  }

  void draw(Adafruit_GFX& c, bool linkedNow) const {
    c.setTextWrap(false);
    c.setTextColor(SH110X_WHITE);
    const bool blink = millis() % 4200 < 160;
    if (partnerStopped_) drawPat(c, blink);
    else if (partnerRunning_ && linkedNow) drawTogether(c, blink);
    else drawSolo(c, blink);
  }

 private:
  static void formatTime(int32_t leftMs, char* out) {
    if (leftMs < 0) leftMs = 0;
    const uint32_t s = (uint32_t(leftMs) + 999) / 1000;
    snprintf(out, 8, "%02u:%02u", unsigned(s / 60), unsigned(s % 60));
  }

  // A round alarm clock with two bells and a smiling face.
  static void drawClock(Adafruit_GFX& c, int cx, int cy, int r, bool blink, bool ticks, bool feet) {
    const uint16_t W = SH110X_WHITE;
    c.drawCircle(cx, cy, r, W);
    c.drawCircle(cx, cy, r - 1, W);
    const int bx = r * 7 / 10, by = r * 88 / 100, br = r > 22 ? 6 : (r > 17 ? 5 : 4);
    c.drawCircle(cx - bx, cy - by, br, W);
    c.drawCircle(cx + bx, cy - by, br, W);
    if (feet) {
      c.drawLine(cx - r * 2 / 5, cy + r, cx - r * 2 / 5 - 4, cy + r + 4, W);
      c.drawLine(cx + r * 2 / 5, cy + r, cx + r * 2 / 5 + 4, cy + r + 4, W);
    }
    if (ticks) {
      c.drawFastVLine(cx, cy - r + 2, 3, W);
      c.drawFastVLine(cx, cy + r - 4, 3, W);
      c.drawFastHLine(cx - r + 2, cy, 3, W);
      c.drawFastHLine(cx + r - 4, cy, 3, W);
    }
    const int ex = r * 32 / 100, ey = cy - r * 12 / 100;
    if (blink) {
      c.drawFastHLine(cx - ex - 2, ey, 5, W);
      c.drawFastHLine(cx + ex - 2, ey, 5, W);
    } else {
      c.fillCircle(cx - ex, ey, r > 20 ? 2 : 1, W);
      c.fillCircle(cx + ex, ey, r > 20 ? 2 : 1, W);
    }
    const int half = r * 36 / 100, depth = r * 24 / 100, sy = cy + r * 18 / 100;
    for (int i = -half; i <= half; i++) {
      const int y = sy + depth * (half * half - i * i) / (half * half);
      c.drawPixel(cx + i, y, W);
      c.drawPixel(cx + i, y + 1, W);
    }
  }

  static void drawHeart(Adafruit_GFX& c, int cx, int top) {
    c.fillCircle(cx - 2, top + 2, 2, SH110X_WHITE);
    c.fillCircle(cx + 2, top + 2, 2, SH110X_WHITE);
    c.fillTriangle(cx - 4, top + 3, cx + 4, top + 3, cx, top + 8, SH110X_WHITE);
  }

  void drawSolo(Adafruit_GFX& c, bool blink) const {
    drawClock(c, 38, 34, 25, blink, true, true);
    char t[8];
    formatTime(int32_t(endAt_ - millis()), t);
    c.setTextSize(2);
    c.setCursor(66, 20);
    c.print(t);
    c.setTextSize(1);
    c.setCursor(66, 40);
    c.print("FOCUS");
    c.drawRect(66, 52, 58, 6, SH110X_WHITE);
    const int32_t left = int32_t(endAt_ - millis());
    const int fill = total_ ? int(56L * (int32_t(total_) - left) / int32_t(total_)) : 0;
    if (fill > 0) c.fillRect(67, 53, min(fill, 56), 4, SH110X_WHITE);
  }

  void drawTogether(Adafruit_GFX& c, bool blink) const {
    drawClock(c, 25, 28, 19, blink, false, false);
    drawClock(c, 103, 28, 19, blink, false, false);
    const uint16_t W = SH110X_WHITE;
    c.drawLine(44, 31, 58, 34, W);
    c.drawLine(84, 31, 70, 34, W);
    c.drawCircle(61, 34, 3, W);
    c.drawCircle(67, 34, 3, W);
    drawHeart(c, 64, 18);
    char t[8];
    c.setTextSize(1);
    formatTime(int32_t(endAt_ - millis()), t);
    c.setCursor(25 - 15, 54);
    c.print(t);
    formatTime(int32_t(partnerEndAt_ - millis()), t);
    c.setCursor(103 - 15, 54);
    c.print(t);
  }

  // The partner quit: its clock (right) pats ours (left) on the head while our timer keeps running.
  void drawPat(Adafruit_GFX& c, bool blink) const {
    const uint16_t W = SH110X_WHITE;
    drawClock(c, 27, 34, 17, blink, false, false);
    drawClock(c, 100, 34, 17, blink, false, false);
    const int bob = (millis() / 350) % 2 ? 2 : 0;  // the patting hand moves up and down
    c.drawLine(83, 30, 74, 22, W);
    c.drawLine(74, 22, 58, 14 + bob, W);
    c.drawLine(58, 14 + bob, 38, 10 + bob, W);
    c.drawCircle(33, 9 + bob, 3, W);
    if (bob) {
      c.drawLine(24, 4, 26, 6, W);
      c.drawLine(40, 3, 39, 5, W);
    }
    drawHeart(c, 64, 42);
    char t[8];
    formatTime(int32_t(endAt_ - millis()), t);
    c.setTextSize(1);
    c.setCursor(27 - 15, 56);
    c.print(t);
    c.setCursor(100 - 21, 56);
    c.print("stopped");
  }

  bool active_ = false;
  bool partnerRunning_ = false;
  bool partnerStopped_ = false;
  uint32_t total_ = 0, endAt_ = 0, partnerTotal_ = 0, partnerEndAt_ = 0;
};
