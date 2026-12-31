// face_animation.h - the animated face, drawn entirely by code (no images).
//
// Every expression is a set of numbers (a FacePose). Changing expression means
// sliding from one set to the next, so any expression blends into any other.
// Blinking, eye movement and small body motion are added on top.
#pragma once
#include <Adafruit_GFX.h>
#include <math.h>
#include "config.h"
#include "emotion_types.h"

struct FacePose {
  float eyeW, eyeH, eyeRound;  // eye size and corner radius, pixels
  float lidInner, lidOuter;    // upper lid cover near the nose / outside, 0..1 of eyeH
  float cheek;                 // lower lid pushed up into an arch, 0..1 of eyeH
  float tilt;                  // right eye larger and left eye smaller, 0..1
  float heart;                 // 0 = normal eyes, 1 = heart eyes
  float browLen, browTilt;     // length (0 = hidden); tilt > 0 angry, < 0 worried
  float mouthW, mouthCurve;    // half width; > 0 smile, < 0 frown
  float mouthOpen, mouthWave;  // opening and wobble, pixels
};

class FaceAnimation {
 public:
  struct Step {
    Emotion emotion;
    uint32_t durationMs;
  };

  void begin() {
    const uint32_t now = millis();
    pose_ = from_ = to_ = poseFor(Emotion::Neutral);
    transitionStart_ = lastUpdate_ = now;
    nextBlink_ = now + randomBetween(FACE_BLINK_MIN_MS, FACE_BLINK_MAX_MS);
    nextGaze_ = now + randomBetween(FACE_GAZE_MIN_MS, FACE_GAZE_MAX_MS);
    scheduleSpontaneous(now);
  }

  // The lasting expression. It returns after any short reaction has finished.
  void setExpression(Emotion emotion) {
    base_ = emotion;
    stepCount_ = 0;
    show(emotion);
    scheduleSpontaneous(millis());
  }

  // Plays up to MAX_STEPS short expressions, then returns to the lasting one.
  // A new reaction replaces the one that is playing.
  void playReaction(const Step* steps, uint8_t count) {
    if (count == 0) return;
    stepCount_ = count > MAX_STEPS ? MAX_STEPS : count;
    for (uint8_t i = 0; i < stepCount_; i++) steps_[i] = steps[i];
    stepIndex_ = 0;
    stepStart_ = millis();
    show(steps_[0].emotion);
    scheduleSpontaneous(stepStart_);
  }

  void setDance(bool on) { dance_ = on; }

  void blinkEyes() {
    if (blinking_) return;
    blinking_ = true;
    blinkStart_ = millis();
  }

  // Overrides the spontaneous gaze to look toward (x, y) for holdMs, so the
  // face can glance toward the touch sensor when it is touched.
  void glanceToward(float x, float y, uint32_t holdMs) {
    gazeTargetX_ = x;
    gazeTargetY_ = y;
    nextGaze_ = millis() + holdMs;
  }

  // Advances everything that moves. Call on every loop() pass; never waits.
  void updateFaceAnimation() {
    const uint32_t now = millis();
    updateReaction(now);
    updateSpontaneous(now);
    updateTransition(now);
    updateBlink(now);
    updateEyeMovement(now);
    lastUpdate_ = now;
  }

  void draw(Adafruit_GFX& gfx) {
    const uint32_t now = millis();
    float bodyX = 0, bodyY = 0;
    bodyMotion(now, bodyX, bodyY);
    drawEyes(gfx, bodyX, bodyY);
    drawMouth(gfx, bodyX, bodyY);
    drawExtras(gfx, now);
  }

  Emotion shownExpression() const { return shown_; }
  Emotion lastingExpression() const { return base_; }
  bool isReacting() const { return stepCount_ > 0; }
  bool isBlinking() const { return blinking_; }

 private:
  static constexpr uint8_t MAX_STEPS = 4;
  static constexpr uint16_t PIXEL_ON = 1;  // same value as SH110X_WHITE
  static constexpr float LEFT_EYE_X = 40, RIGHT_EYE_X = 88, EYE_Y = 27, MOUTH_Y = 53;

  // ---------- Expressions ----------
  static FacePose poseFor(Emotion emotion) {
    static const FacePose poses[EMOTION_COUNT] = {
        // eyeW eyeH round lidIn lidOut cheek tilt heart browL browT mouthW curve open wave
        {24, 30, 10, 0.00f, 0.00f, 0.00f, 0, 0,  0,  0,  9,  4,  0, 0},      // neutral
        {30, 24, 13, 0.00f, 0.00f, 0.66f, 0, 0,  0,  0, 14,  8,  0, 0},      // happy
        {24, 26, 10, 0.05f, 0.50f, 0.00f, 0, 0,  0,  0, 10, -6,  0, 0},      // sad
        {28, 26,  8, 0.52f, 0.05f, 0.00f, 0, 0, 24,  5, 11, -4,  0, 0},      // angry
        {28, 34, 14, 0.00f, 0.00f, 0.00f, 0, 0,  0,  0,  6,  0,  9, 0},      // surprised
        {30, 32, 13, 0.00f, 0.00f, 0.22f, 0, 0,  0,  0, 15,  5,  9, 0},      // excited
        {28, 26,  9, 0.62f, 0.62f, 0.00f, 0, 0,  0,  0,  5,  2,  0, 0},      // sleepy
        {24, 28, 11, 0.00f, 0.00f, 0.00f, 1, 0,  0,  0,  6,  2,  0, 0},      // curious
        {22, 26, 10, 0.00f, 0.18f, 0.00f, 0, 0, 18, -5, 12, -1,  0, 2.0f},   // worried
        {28, 28, 13, 0.00f, 0.00f, 0.00f, 0, 1,  0,  0, 12,  7,  0, 0},      // love
        {30, 16,  8, 0.00f, 0.00f, 0.95f, 0, 0,  0,  0, 13,  8,  0, 0},      // cuddle: eyes shut in contentment
    };
    const uint8_t index = uint8_t(emotion);
    return poses[index < EMOTION_COUNT ? index : 0];
  }

  void show(Emotion emotion) {
    if (emotion == shown_) return;
    shown_ = emotion;
    from_ = pose_;  // starts from what is on screen now, even mid-change
    to_ = poseFor(emotion);
    transitionStart_ = millis();
  }

  static float mix(float a, float b, float t) { return a + (b - a) * t; }

  void updateTransition(uint32_t now) {
    float t = float(now - transitionStart_) / FACE_TRANSITION_MS;
    if (t >= 1.0f) {
      pose_ = to_;
      transitionStart_ = now - FACE_TRANSITION_MS;  // stays finished
      return;
    }
    t = t * t * (3.0f - 2.0f * t);  // slow start, slow end
    pose_.eyeW = mix(from_.eyeW, to_.eyeW, t);
    pose_.eyeH = mix(from_.eyeH, to_.eyeH, t);
    pose_.eyeRound = mix(from_.eyeRound, to_.eyeRound, t);
    pose_.lidInner = mix(from_.lidInner, to_.lidInner, t);
    pose_.lidOuter = mix(from_.lidOuter, to_.lidOuter, t);
    pose_.cheek = mix(from_.cheek, to_.cheek, t);
    pose_.tilt = mix(from_.tilt, to_.tilt, t);
    pose_.heart = mix(from_.heart, to_.heart, t);
    pose_.browLen = mix(from_.browLen, to_.browLen, t);
    pose_.browTilt = mix(from_.browTilt, to_.browTilt, t);
    pose_.mouthW = mix(from_.mouthW, to_.mouthW, t);
    pose_.mouthCurve = mix(from_.mouthCurve, to_.mouthCurve, t);
    pose_.mouthOpen = mix(from_.mouthOpen, to_.mouthOpen, t);
    pose_.mouthWave = mix(from_.mouthWave, to_.mouthWave, t);
  }

  void updateReaction(uint32_t now) {
    if (stepCount_ == 0 || now - stepStart_ < steps_[stepIndex_].durationMs) return;
    stepIndex_++;
    stepStart_ = now;
    if (stepIndex_ < stepCount_) {
      show(steps_[stepIndex_].emotion);
    } else {
      stepCount_ = 0;
      show(base_);
    }
  }

  // ---------- Spontaneous expressions (only while calm) ----------
  void scheduleSpontaneous(uint32_t now) {
    nextSpontaneous_ = now + randomBetween(FACE_SPONTANEOUS_MIN_MS, FACE_SPONTANEOUS_MAX_MS);
  }

  void updateSpontaneous(uint32_t now) {
    if (!isDue(now, nextSpontaneous_)) return;
    if (base_ == Emotion::Neutral && stepCount_ == 0) {
      static const Emotion choices[] = {Emotion::Happy, Emotion::Curious,
                                        Emotion::Sleepy, Emotion::Surprised};
      const Step step = {choices[random(0, 4)], FACE_SPONTANEOUS_SHOW_MS};
      playReaction(&step, 1);
    } else {
      scheduleSpontaneous(now);
    }
  }

  // ---------- Blinking ----------
  void updateBlink(uint32_t now) {
    if (!blinking_) {
      if (isDue(now, nextBlink_)) blinkEyes();
      return;
    }
    // Sleepy eyes close and open more slowly.
    const float slow = shown_ == Emotion::Sleepy ? 3.0f : 1.0f;
    const float closing = 80 * slow, closed = 40 * slow, opening = 130 * slow;
    const float t = float(now - blinkStart_);
    if (t < closing) {
      openness_ = 1.0f - t / closing;
    } else if (t < closing + closed) {
      openness_ = 0;
    } else if (t < closing + closed + opening) {
      openness_ = (t - closing - closed) / opening;
    } else {
      openness_ = 1;
      blinking_ = false;
      // One blink in five is a double blink.
      nextBlink_ = now + (random(0, 5) == 0
                              ? 120
                              : randomBetween(FACE_BLINK_MIN_MS, FACE_BLINK_MAX_MS));
    }
  }

  // ---------- Eye movement ----------
  void updateEyeMovement(uint32_t now) {
    if (isDue(now, nextGaze_)) {
      nextGaze_ = now + randomBetween(FACE_GAZE_MIN_MS, FACE_GAZE_MAX_MS);
      // Two looks in five return to the viewer.
      const bool forward = random(0, 5) < 2;
      gazeTargetX_ = forward ? 0 : float(random(-9, 10));
      gazeTargetY_ = forward ? 0 : float(random(-3, 4));
    }
    // Quick start, soft stop. The step does not depend on the loop speed.
    const float follow = 1.0f - expf(-float(now - lastUpdate_) / 60.0f);
    gazeX_ += (gazeTargetX_ - gazeX_) * follow;
    gazeY_ += (gazeTargetY_ - gazeY_) * follow;
  }

  // Small whole-face motion that gives each mood its own energy.
  void bodyMotion(uint32_t now, float& x, float& y) const {
    const float settle = transitionProgress(now);
    const float t = float(now % 60000) / 1000.0f;
    if (dance_) {
      x = 7.0f * sinf(t * 5.0f);
      y = -3.0f * fabsf(sinf(t * 10.0f));
      return;
    }
    if (shown_ == Emotion::Excited) y = -2.0f * fabsf(sinf(t * 9.0f)) * settle;
    else if (shown_ == Emotion::Angry) x = 1.0f * sinf(t * 40.0f) * settle;
    else if (shown_ == Emotion::Sleepy) y = 1.5f * sinf(t * 1.5f) * settle;
    else if (shown_ == Emotion::Love) y = 1.0f * sinf(t * 5.0f) * settle;
    else if (shown_ == Emotion::Cuddle) { x = 4.0f * sinf(t * 2.2f) * settle; y = 1.0f * sinf(t * 4.4f) * settle; }
  }

  float transitionProgress(uint32_t now) const {
    return fminf(1.0f, float(now - transitionStart_) / FACE_TRANSITION_MS);
  }

  // ---------- Drawing ----------
  void drawEyes(Adafruit_GFX& gfx, float bodyX, float bodyY) const {
    const float y = EYE_Y + gazeY_ + bodyY;
    drawEye(gfx, LEFT_EYE_X + gazeX_ + bodyX, y, -1, 1.0f - 0.18f * pose_.tilt);
    drawEye(gfx, RIGHT_EYE_X + gazeX_ + bodyX, y, 1, 1.0f + 0.18f * pose_.tilt);
  }

  // side: -1 for the eye on the left of the screen, 1 for the right one.
  void drawEye(Adafruit_GFX& gfx, float cx, float cy, int side, float scale) const {
    if (pose_.heart > 0.5f) {
      const float grow = (pose_.heart - 0.5f) * 2.0f;
      drawHeart(gfx, cx, cy, pose_.eyeW * 0.5f * grow, openness_);
      return;
    }
    const float shrink = 1.0f - 2.0f * pose_.heart;  // makes room for the heart
    const float halfW = pose_.eyeW * 0.5f * scale * shrink;
    const float fullH = pose_.eyeH * scale * shrink;
    const float halfH = fullH * 0.5f * openness_;
    const float corner = fminf(pose_.eyeRound, fminf(halfW, halfH));
    if (halfW < 1) return;

    const int x0 = int(lroundf(cx - halfW)), x1 = int(lroundf(cx + halfW));
    for (int x = x0; x < x1; x++) {
      const float u = (x + 0.5f - cx) / halfW;  // -1 left edge .. 1 right edge
      const float fromEdge = halfW * (1.0f - fabsf(u));
      float round = 0;
      if (fromEdge < corner) {
        const float d = corner - fmaxf(fromEdge, 0.0f);
        round = corner - sqrtf(corner * corner - d * d);
      }
      // 0 next to the nose, 1 at the outside of the face.
      const float outward = (u * side + 1.0f) * 0.5f;
      const float lid = mix(pose_.lidInner, pose_.lidOuter, outward) * 2.0f * halfH;
      const float arch = pose_.cheek * 2.0f * halfH * (1.0f - u * u);
      const float yTop = cy - halfH + fmaxf(round, lid);
      const float yBottom = cy + halfH - fmaxf(round, arch);
      drawColumn(gfx, x, yTop, yBottom, 2);
    }

    if (pose_.browLen > 1) {
      const float half = pose_.browLen * 0.5f;
      for (int i = int(-half); i <= int(half); i++) {
        const float inward = -(i / half) * side;  // 1 next to the nose
        const float by = cy - fullH * 0.5f - 5 + inward * pose_.browTilt * 0.5f;
        drawColumn(gfx, int(lroundf(cx)) + i, by, by + 3, 3);
      }
    }
  }

  void drawMouth(Adafruit_GFX& gfx, float bodyX, float bodyY) const {
    // The mouth follows the eyes a little, which gives the face some depth.
    const float cx = 64 + gazeX_ * 0.4f + bodyX;
    const float cy = MOUTH_Y + gazeY_ * 0.4f + bodyY;
    const int half = int(lroundf(pose_.mouthW));
    for (int i = -half; i <= half; i++) {
      const float u = float(i) / (half + 0.5f);
      const float bow = 1.0f - u * u;
      const float mid = cy + pose_.mouthCurve * (bow - 0.5f) +
                        pose_.mouthWave * sinf(u * 9.42f);
      const float open = pose_.mouthOpen * sqrtf(bow);
      // A smiling mouth opens downwards, an "O" opens both ways.
      const float up = pose_.mouthCurve > 1 ? 0.25f : 0.5f;
      drawColumn(gfx, int(lroundf(cx)) + i, mid - 1 - open * up,
                 mid + 1 + open * (1.0f - up), 2);
    }
  }

  // Small signs that make a mood easy to recognise.
  void drawExtras(Adafruit_GFX& gfx, uint32_t now) const {
    if (transitionProgress(now) < 1.0f) return;
    if (dance_) {  // music notes drift up while dancing
      for (int i = 0; i < 4; i++) {
        const float t = float((now + i * 450) % 1800) / 1800.0f;
        const int x = (i % 2 ? 106 : 12) + (i >= 2 ? 6 : 0) + int(3 * sinf(t * 6.0f + i));
        const int y = 56 - int(46 * t);
        gfx.fillCircle(x, y, 2, PIXEL_ON);
        gfx.drawFastVLine(x + 2, y - 8, 8, PIXEL_ON);
        gfx.drawLine(x + 2, y - 8, x + 5, y - 5, PIXEL_ON);
      }
    } else if (shown_ == Emotion::Sleepy) {
      const float t = float(now % 2400) / 2400.0f;
      drawZ(gfx, 108 + int(6 * t), 16 - int(10 * t), 3 + int(3 * t));
    } else if (shown_ == Emotion::Sad) {
      const float t = float(now % 1800) / 1800.0f;  // tear
      const int y = 42 + int(16 * t);
      gfx.fillCircle(108, y, 2, PIXEL_ON);
      gfx.drawFastVLine(108, y - 4, 3, PIXEL_ON);
    } else if (shown_ == Emotion::Cuddle) {  // little hearts drift up from both sides
      for (int i = 0; i < 3; i++) {
        const float t = float((now + i * 700) % 2100) / 2100.0f;
        drawHeart(gfx, (i % 2 ? 108 : 18) + (i == 2 ? 4 : 0), 52 - 40 * t, 2.0f + 2.0f * t, 1.0f);
      }
    } else if (shown_ == Emotion::Worried) {
      const int y = 12 + int(6.0f * float(now % 1500) / 1500.0f);  // sweat drop
      gfx.fillCircle(114, y, 2, PIXEL_ON);
      gfx.drawFastVLine(114, y - 4, 3, PIXEL_ON);
    }
  }

  static void drawZ(Adafruit_GFX& gfx, int x, int y, int size) {
    gfx.drawFastHLine(x, y, size + 1, PIXEL_ON);
    gfx.drawLine(x + size, y, x, y + size, PIXEL_ON);
    gfx.drawFastHLine(x, y + size, size + 1, PIXEL_ON);
  }

  static void drawHeart(Adafruit_GFX& gfx, float cx, float cy, float r, float open) {
    if (r < 1) return;
    const float ry = fmaxf(r * open, 1.0f);
    for (int y = int(-ry - 1); y <= int(ry + 1); y++) {
      for (int x = int(-r - 1); x <= int(r + 1); x++) {
        const float px = 1.2f * x / r, py = 0.1f - 1.15f * y / ry;
        const float a = px * px + py * py - 1.0f;
        if (a * a * a - px * px * py * py * py <= 0) {
          gfx.drawPixel(int(lroundf(cx)) + x, int(lroundf(cy)) + y, PIXEL_ON);
        }
      }
    }
  }

  // Vertical line from yTop to yBottom, never thinner than minHeight.
  static void drawColumn(Adafruit_GFX& gfx, int x, float yTop, float yBottom, int minHeight) {
    int y0 = int(lroundf(yTop));
    int height = int(lroundf(yBottom)) - y0;
    if (height < minHeight) {
      y0 = int(lroundf((yTop + yBottom - minHeight) * 0.5f));
      height = minHeight;
    }
    gfx.drawFastVLine(x, y0, height, PIXEL_ON);
  }

  // ---------- Helpers ----------
  static uint32_t randomBetween(uint32_t low, uint32_t high) {
    return uint32_t(random(long(low), long(high) + 1));
  }
  // Still correct when millis() wraps around after 49 days.
  static bool isDue(uint32_t now, uint32_t when) { return int32_t(now - when) >= 0; }

  bool dance_ = false;
  Emotion base_ = Emotion::Neutral;
  Emotion shown_ = Emotion::Neutral;
  FacePose pose_{}, from_{}, to_{};
  uint32_t transitionStart_ = 0;
  uint32_t lastUpdate_ = 0;

  Step steps_[MAX_STEPS]{};
  uint8_t stepCount_ = 0, stepIndex_ = 0;
  uint32_t stepStart_ = 0;
  uint32_t nextSpontaneous_ = 0;

  bool blinking_ = false;
  uint32_t blinkStart_ = 0, nextBlink_ = 0;
  float openness_ = 1;

  uint32_t nextGaze_ = 0;
  float gazeX_ = 0, gazeY_ = 0, gazeTargetX_ = 0, gazeTargetY_ = 0;
};
