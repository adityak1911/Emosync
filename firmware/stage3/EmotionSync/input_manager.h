// input_manager.h - debounced, non-blocking TTP223 touch input.
#pragma once
#include "config.h"

enum class TouchEvent : uint8_t {
  None,
  Pressed,     // finger landed (sent once)
  ShortTouch,  // finger lifted before TOUCH_LONG_MS
  LongTouch,   // finger still down at TOUCH_LONG_MS (sent once per touch)
  MenuHold     // finger still down at TOUCH_MENU_MS: open/close Settings
};

class InputManager {
 public:
  void begin() {
    // The pull resistor keeps the input quiet if the OUT wire comes loose.
    pinMode(PIN_TOUCH, TOUCH_ACTIVE_HIGH ? INPUT_PULLDOWN : INPUT_PULLUP);
    startedAt_ = millis();
  }

  // Call on every loop() pass. Returns at most one event per call.
  TouchEvent update() {
    const uint32_t now = millis();
    if (!ready_) {
      if (now - startedAt_ < TOUCH_STARTUP_MS) return TouchEvent::None;
      // Wait for a released sensor, so that a finger that rests on the pad
      // during power-on is not reported as a touch.
      if (readRaw()) return TouchEvent::None;
      ready_ = true;
      rawChangedAt_ = now;
    }

    const bool raw = readRaw();
    if (raw != lastRaw_) {
      lastRaw_ = raw;
      rawChangedAt_ = now;
    }

    if (raw != touched_ && now - rawChangedAt_ >= TOUCH_DEBOUNCE_MS) {
      touched_ = raw;
      if (touched_) {
        const uint32_t gap = lastReleaseAt_ ? now - lastReleaseAt_ : 0;
        const bool bridged = holdAnchor_ && gap <= TOUCH_HOLD_GRACE_MS;
        Serial.printf("[TOUCH-DBG] pressed, gap since last release %lu ms (%s)\n",
                      (unsigned long)gap, bridged ? "bridged" : "fresh hold");
        // Bridge a brief sensor dropout instead of restarting the hold
        // timer: see TOUCH_HOLD_GRACE_MS in config.h.
        if (!bridged) {
          holdAnchor_ = now;
          longSent_ = false;
          menuSent_ = false;
        }
        return TouchEvent::Pressed;
      }
      Serial.printf("[TOUCH-DBG] released, held %lu ms this segment\n",
                    (unsigned long)(now - rawChangedAt_));
      lastReleaseAt_ = now;
      return longSent_ ? TouchEvent::None : TouchEvent::ShortTouch;
    }

    if (touched_ && !longSent_ && now - holdAnchor_ >= TOUCH_LONG_MS) {
      longSent_ = true;
      return TouchEvent::LongTouch;
    }
    if (touched_ && !menuSent_ && now - holdAnchor_ >= TOUCH_MENU_MS) {
      menuSent_ = true;
      return TouchEvent::MenuHold;
    }
    return TouchEvent::None;
  }

  bool isTouched() const { return touched_; }
  bool isReady() const { return ready_; }

 private:
  static bool readRaw() {
    return digitalRead(PIN_TOUCH) == (TOUCH_ACTIVE_HIGH ? HIGH : LOW);
  }

  uint32_t startedAt_ = 0;
  uint32_t rawChangedAt_ = 0;
  uint32_t holdAnchor_ = 0;      // start of the current hold, bridged across brief dropouts
  uint32_t lastReleaseAt_ = 0;
  bool ready_ = false;
  bool lastRaw_ = false;
  bool touched_ = false;
  bool longSent_ = false;
  bool menuSent_ = false;
};
