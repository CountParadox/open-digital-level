#pragma once
// The ten LEDs along the sides show which way to move. Standing on an edge, a light runs the way the level has to
// turn: down the side that is too high and up the other. Lying flat, whatever is too high pulses.
#include "level.h"

class GuideLights {
 public:
  static constexpr int COUNT = 10;
  /// LEDs 0-4 are on the right and 5-9 on the left, seen from the front.
  /// True if they are numbered clockwise: down the right side, then up the left.
  static constexpr bool CLOCKWISE = true;

  /// Call for every frame. The angle only sets how fast the lights move on from where they are, so a small wobble
  /// never makes them jump. One round takes 0.8 s far off, and nearly 1.8 s close to level.
  void update(const Level &l, uint32_t now) {
    const float period = 1800 - 1000 * std::min(l.off / 10.0f, 1.0f);
    this->phase += std::min<uint32_t>(now - this->last_, 100) / period;
    this->phase -= std::floor(this->phase);
    this->last_ = now;
  }

  float phase{0};  // how far through a round, 0 to 1

  /// Brightness of one LED, 0 to 1.
  static float brightness(const Level &l, int led, float phase) {
    if (l.level)
      return 1;
    const int place = CLOCKWISE ? led % 5 : 4 - led % 5;  // how far along its side, going clockwise
    const bool on_right = led < 5;
    if (!l.flat) {
      const float head = phase * 7.5f - 0.5f;
      const float behind = head - (l.roll > 0 ? place : 4 - place);  // right side high: turn clockwise
      return BASE + (1 - BASE) * std::max(0.0f, behind < 0 ? 1 + 2 * behind : 1 - behind / 2.5f);
    }
    // Back from the way the screen is turned to the sides of the case.
    float right = l.right, top = l.up;
    if (l.rotation == 90) { right = l.up; top = -l.right; }
    if (l.rotation == 180) { right = -l.right; top = -l.up; }
    if (l.rotation == 270) { right = -l.up; top = l.right; }
    const float along = (on_right ? 2 - place : place - 2) / 2.0f;  // 1 at the top of the case, -1 at the bottom
    const float high = ((on_right ? right : -right) + top * along) / std::max(std::fabs(right) + std::fabs(top), 0.01f);
    const float pulse = 0.5f - 0.5f * std::cos(phase * 6.2831853f);
    return BASE + (1 - BASE) * std::max(high, 0.0f) * pulse;
  }

 protected:
  uint32_t last_{0};
  static constexpr float BASE = 0.4f;  // looks much dimmer than it sounds: the eye is not linear
};
