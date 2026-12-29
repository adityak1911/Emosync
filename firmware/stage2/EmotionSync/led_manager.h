// led_manager.h - non-blocking heartbeat ("lub-dub") on an ordinary LED.
#pragma once
#include <math.h>
#include "config.h"

class LedManager {
 public:
  bool begin() {
    ok_ = ledcAttach(PIN_LED, LED_PWM_HZ, LED_PWM_BITS);
    return ok_;
  }

  // Call on every loop() pass. Depends only on the clock, never on the
  // display, the touch sensor or the network.
  void update() {
    const uint32_t now = millis();
    if (!ok_ || now - lastUpdate_ < 10) return;
    lastUpdate_ = now;

    const float t = float(now % LED_BEAT_PERIOD_MS);
    const float beat = pulse(t, 150.0f, 70.0f) + 0.6f * pulse(t, 420.0f, 90.0f);
    const float level =
        LED_MIN_LEVEL + (LED_MAX_LEVEL - LED_MIN_LEVEL) * fminf(beat, 1.0f);

    // Squaring makes the fade look even to the eye.
    const uint32_t maxDuty = (1UL << LED_PWM_BITS) - 1;
    ledcWrite(PIN_LED, uint32_t(level * level * maxDuty));
  }

 private:
  // Smooth bump of height 1 centred on `centre` ms.
  static float pulse(float t, float centre, float width) {
    const float x = (t - centre) / width;
    return expf(-x * x);
  }

  bool ok_ = false;
  uint32_t lastUpdate_ = 0;
};
