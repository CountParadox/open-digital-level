#pragma once
// Level maths, without any screen or sound. Angles in degrees, gravity in m/s² as the motion chip reports it:
// seen from the front, X points right, Y up and Z out of the screen, and the vector points away from the ground.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>

/// A calm number for the screen, in whole degrees. It only changes once the angle has clearly moved, so it does
/// not flicker between two values.
class Readout {
 public:
  void update(float value) {
    if (std::fabs(value - this->shown_) > 0.65f)
      this->shown_ = std::lround(value);
  }
  void print(char *out, size_t size, const char *unit) const {
    snprintf(out, size, "%d%s", this->shown_, unit);
  }

 protected:
  int shown_{-100};
};

class Level {
 public:
  bool flat{false};       // lying on its back or face down; otherwise standing on an edge
  bool face_down{false};
  int rotation{0};        // which way up the screen should be: 0, 90, 180 or 270
  bool locked{false};     // keep the rotation as it is, and measure from that edge only
  float roll{0};          // on edge: where true "up" is, clockwise from the top of the screen
  float right{0}, up{0};  // lying flat: how far the right and top sides of the screen are raised
  float off{0};           // how far from level, never negative
  bool level{false};
  int step{0};            // colour step: 0 far off (red), 1 closer (orange), 2 within beeping range (blue), 3 level (green)
  Readout off_text, right_text, up_text;  // the same angles, for showing as numbers

  /// Corrections from "Set zero": one per edge, then two for lying on its back and two for face down.
  float zero[8]{};

  /// Take a new reading. shaking: the vibration motor is disturbing the sensor.
  void update(float ax, float ay, float az, uint32_t now, bool shaking) {
    if (std::isnan(ax) || std::isnan(ay) || std::isnan(az))
      return;
    if (!this->started_) {
      this->x_ = ax; this->y_ = ay; this->z_ = az;
    }
    // Follow big movements quickly, but smooth out noise when nearly still.
    const float change = std::sqrt(sq(ax - this->x_) + sq(ay - this->y_) + sq(az - this->z_));
    const float follow = shaking ? 0.08f : 0.12f + 0.5f * std::min(change / 1.5f, 1.0f);
    this->x_ += (ax - this->x_) * follow;
    this->y_ += (ay - this->y_) * follow;
    this->z_ += (az - this->z_) * follow;
    const float g = std::sqrt(sq(this->x_) + sq(this->y_) + sq(this->z_));
    if (g < 2.0f)
      return;  // falling: no usable direction

    // Different limits each way, so it does not flicker between the two levels.
    const float facing = std::fabs(this->z_) / g;
    if (this->flat ? facing < 0.64f : facing > 0.77f)
      this->flat = !this->flat;
    this->face_down = this->z_ < 0;

    this->measure_(now);
    this->right_text.update(std::fabs(this->right));
    this->up_text.update(std::fabs(this->up));
    const float a = this->flat ? this->right : this->roll, b = this->flat ? this->up : 0;
    if (!this->started_) {
      this->started_ = true;
      this->still_a_ = a; this->still_b_ = b;
      this->level = this->off < ENTER;
      this->update_step_();
      return;
    }
    if (std::hypot(a - this->still_a_, b - this->still_b_) > 0.7f) {
      this->still_a_ = a; this->still_b_ = b;
      this->moved_at_ = now;
      this->moved_ = true;
    }
    if (!this->level && this->off < ENTER) {
      this->level = true;
    } else if (this->level && this->off > (shaking ? 1.3f : LEAVE)) {
      this->level = false;
    }
    this->update_step_();
  }

  /// Moved in the last few seconds.
  bool moving(uint32_t now) const { return this->moved_ && now - this->moved_at_ < 4000; }

  /// What to signal: -1 nothing, 0 solid (level), otherwise milliseconds between beeps.
  int guidance() const {
    if (this->level)
      return 0;
    if (this->off > RANGE)
      return -1;
    return 100 + (int) (600 * std::max(this->off - ENTER, 0.0f) / (RANGE - ENTER));
  }

  /// Make the current position count as level. False if it is too far off to be a sensor error.
  bool set_zero() {
    if (this->off > 10.0f + ENTER)
      return false;
    if (this->flat) {
      const int i = this->face_down ? 6 : 4;
      this->zero[i] = this->raw_x_;
      this->zero[i + 1] = this->raw_y_;
    } else {
      this->zero[this->rotation / 90] = this->raw_roll_;
    }
    return true;
  }
  void clear_zero() { std::fill(this->zero, this->zero + 8, 0.0f); }
  bool has_zero() const {
    return std::any_of(this->zero, this->zero + 8, [](float z) { return z != 0; });
  }

 protected:
  static constexpr float ENTER = 0.5f, LEAVE = 0.9f, RANGE = 3.0f, CLOSER = 10.0f;  // beeps start within RANGE
  static constexpr float DEG = 57.29578f;
  static constexpr float TURN = 70.0f;       // how far to tilt before the screen turns
  static constexpr uint32_t TURN_MS = 1000;  // and for how long
  static float sq(float v) { return v * v; }
  static float wrap(float a) { return a - 360.0f * std::round(a / 360.0f); }

  void update_step_() {
    // A little extra room on the way out, so the colour does not flicker at a limit.
    const float room = 0.3f;
    this->step = this->level ? 3 : this->off <= RANGE + (this->step >= 2 ? room : 0) ? 2
                 : this->off <= CLOSER + (this->step >= 1 ? room : 0) ? 1 : 0;
    this->off_text.update(this->level ? 0 : this->off);  // never "1" while it says level
  }

  void measure_(uint32_t now) {
    if (this->flat) {
      this->turning_ = false;
      const float z = std::fabs(this->z_);
      this->raw_x_ = std::atan2(this->x_, z) * DEG;
      this->raw_y_ = std::atan2(this->y_, z) * DEG;
      const int i = this->face_down ? 6 : 4;
      const float x = this->raw_x_ - this->zero[i], y = this->raw_y_ - this->zero[i + 1];
      switch (this->rotation) {
        case 90: this->right = -y; this->up = x; break;
        case 180: this->right = -x; this->up = -y; break;
        case 270: this->right = y; this->up = -x; break;
        default: this->right = x; this->up = y;
      }
      this->off = std::atan(std::hypot(std::tan(x / DEG), std::tan(y / DEG))) * DEG;
      return;
    }
    const float angle = std::atan2(this->x_, this->y_) * DEG;
    this->raw_roll_ = wrap(angle - this->rotation);
    // Turn the screen only when it is clearly held on another edge for a moment, not while it is being tilted or
    // handled. Only the very first reading picks the nearest edge at once.
    const bool turn = !this->locked && std::fabs(this->raw_roll_) > (this->started_ ? TURN : 45.0f);
    if (turn && !this->turning_)
      this->turning_at_ = now;
    this->turning_ = turn;
    if (turn && (!this->started_ || now - this->turning_at_ >= TURN_MS)) {
      this->turning_ = false;
      this->rotation = ((int) std::lround(angle / 90.0f) * 90 + 360) % 360;
      this->raw_roll_ = wrap(angle - this->rotation);
    }
    this->roll = this->raw_roll_ - this->zero[this->rotation / 90];
    this->off = std::fabs(this->roll);
  }

  bool started_{false}, moved_{false};
  float x_{0}, y_{0}, z_{0};
  float raw_roll_{0}, raw_x_{0}, raw_y_{0};
  float still_a_{0}, still_b_{0};
  uint32_t moved_at_{0}, turning_at_{0};
  bool turning_{false};
};

inline Level the_level;
