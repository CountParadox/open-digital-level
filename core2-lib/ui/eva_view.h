#pragma once
// The level in the Evangelion theme.
#include <cctype>
#include <cstdio>
#include <cstring>
#include "eva_draw.h"
#include "level.h"

class EvaView {
 public:
  const lv_font_t *small{nullptr}, *plate{nullptr}, *kanji{nullptr};
  bool active{false};

  void attach(lv_obj_t *canvas) {
    this->canvas_ = canvas;
    lv_obj_add_event_cb(canvas, [](lv_event_t *e) {
      auto *self = static_cast<EvaView *>(lv_event_get_user_data(e));
      if (self->active && self->ready_)
        self->draw_(lv_event_get_layer(e));
    }, LV_EVENT_DRAW_MAIN, this);
  }

  /// Redraw only what changed. texts: also refresh the numbers, which would be unreadable at full speed.
  /// notice: a short message to show in place of the status, or null.
  void update(const Level &l, bool portrait, bool texts, const char *notice) {
    const int state = l.step;
    const bool all = !this->ready_ || !this->was_active_ || l.flat != this->flat_ || portrait != this->portrait_ || state != this->state_;
    this->ready_ = this->was_active_ = true;
    this->flat_ = l.flat;
    this->portrait_ = portrait;
    this->state_ = state;
    int x = 0, y = 0, block = 0;
    if (l.flat) {
      this->cx_ = portrait ? 120 : 104;
      this->cy_ = portrait ? 146 : 137;
      const float reach = (portrait ? 92 : 80) * (1.0f - std::exp(-l.off / 12.0f)), size = std::fmax(std::hypot(l.right, l.up), 0.001f);
      x = this->cx_ + lroundf(l.right / size * reach);
      y = this->cy_ - lroundf(l.up / size * reach);
    } else {
      this->cx_ = portrait ? 120 : 160;
      this->cy_ = portrait ? 176 : 194;
      this->radius_ = portrait ? 112 : 152;
      const float roll = std::fmax(-90.0f, std::fmin(90.0f, l.roll));
      block = lroundf(roll / STEP);
      this->needle_ = roll;
      x = this->cx_ + lroundf(std::sin(roll / DEG) * (this->radius_ - BLOCK / 2));
      y = this->cy_ - lroundf(std::cos(roll / DEG) * (this->radius_ - BLOCK / 2));
    }
    if (all) {
      lv_obj_invalidate(this->canvas_);
    } else {
      if (x != this->x_ || y != this->y_) {
        const int r = l.flat ? 46 : 26;
        this->invalidate_(this->x_ - r, this->y_ - r, this->x_ + r, this->y_ + r);
        this->invalidate_(x - r, y - r, x + r, y + r);
      }
      // The lit blocks reach from the middle to the needle.
      if (!l.flat)
        for (int i = std::min(block, this->block_); i <= std::max(block, this->block_); i++) {
          const int bx = this->cx_ + lroundf(std::sin(i * STEP / DEG) * (this->radius_ - BLOCK / 2));
          const int by = this->cy_ - lroundf(std::cos(i * STEP / DEG) * (this->radius_ - BLOCK / 2));
          this->invalidate_(bx - 24, by - 24, bx + 24, by + 24);
        }
    }
    this->x_ = x;
    this->y_ = y;
    this->block_ = block;
    if (!texts && !all)
      return;
    char number[8], side[12], front[12], status[40];
    l.off_text.print(number, sizeof(number), "");
    l.right_text.print(side, sizeof(side), "°");
    l.up_text.print(front, sizeof(front), "°");
    snprintf(status, sizeof(status), "%s", notice ? notice : state == 3 ? "LEVEL"
             : l.flat ? (state ? "DRIFT" : "TILT") : l.roll > 0 ? "RIGHT HIGH" : "LEFT HIGH");
    for (char *c = status; *c; c++) *c = std::toupper((unsigned char) *c);
    this->notice_ = notice != nullptr;
    if (strcmp(number, this->number_) || strcmp(side, this->side_) || strcmp(front, this->front_) ||
        strcmp(status, this->status_)) {
      strcpy(this->number_, number); strcpy(this->side_, side); strcpy(this->front_, front); strcpy(this->status_, status);
      if (l.flat && !portrait)
        this->invalidate_(210, 36, 319, 239);
      else if (l.flat)
        this->invalidate_(0, 256, 239, 319);
      else if (!portrait)
        this->invalidate_(74, 134, 246, 239);
      else
        this->invalidate_(0, 196, 239, 300);
    }
  }
  /// Call while another theme is showing, so everything is drawn when this one returns.
  void sleep() { this->was_active_ = false; }

 protected:
  static constexpr float DEG = 57.29578f, STEP = 6;
  static constexpr int BLOCK = 36;

  void invalidate_(int x1, int y1, int x2, int y2) {
    const lv_area_t a{x1, y1, x2, y2};
    lv_obj_invalidate_area(this->canvas_, &a);
  }

  void draw_(lv_layer_t *layer) {
    static const uint32_t COLORS[] = {eva::RED, eva::ORANGE, eva::BLUE, eva::GREEN};
    static const uint32_t GHOSTS[] = {0x260604, 0x261405, 0x061A2B, 0x07251A};
    const uint32_t color = COLORS[this->state_], ghost = GHOSTS[this->state_];
    const int width = this->portrait_ ? 240 : 320;
    eva::box(layer, 0, 32, width - 1, 33, eva::ORANGE, -1);
    if (this->flat_)
      this->draw_field_(layer, color, ghost, width);
    else
      this->draw_scale_(layer, color, ghost, width);
  }

  void number_at_(lv_layer_t *layer, int middle, int y, int height, uint32_t color, uint32_t ghost) const {
    const int degree = height / 5, w = eva::digits_width(this->number_, height) + degree;
    const int x = middle - w / 2;
    eva::digits(layer, this->number_, x, y, height, color, ghost);
    const int dx = x + w - degree + 3;
    eva::box(layer, dx, y, dx + degree, y + degree, -1, color, std::max(degree / 4, 2));
  }

  /// Filled when far off or level, outlined in between.
  void status_at_(lv_layer_t *layer, int x1, int y, int x2, uint32_t color) const {
    const bool filled = this->state_ == 0 || this->state_ == 3;
    eva::box(layer, x1, y, x2, y + 27, filled ? color : 0x080604, color, 2);
    const uint32_t ink = filled ? 0x0A0303 : color;
    const int height = lv_font_get_line_height(this->plate), kanji_height = lv_font_get_line_height(this->kanji);
    const char *extra = this->notice_ ? "" : this->state_ == 3 ? "水平" : this->state_ ? "偏差" : "傾斜";
    const int extra_width = *extra ? 42 : 0, x = (x1 + x2 - eva::text_width(this->status_, this->plate) - extra_width) / 2;
    eva::text(layer, this->status_, this->plate, x, y + 14 - height / 2, x2, LV_TEXT_ALIGN_LEFT, ink);
    if (*extra)
      eva::text(layer, extra, this->kanji, x1, y + 13 - kanji_height / 2, (x1 + x2 + eva::text_width(this->status_, this->plate) + extra_width) / 2 + 1,
                LV_TEXT_ALIGN_RIGHT, ink);
  }

  void spoke_(lv_layer_t *layer, float degrees, int from, int to, int width, uint32_t color) const {
    const float s = std::sin(degrees / DEG), c = std::cos(degrees / DEG);
    eva::line(layer, this->cx_ + s * from, this->cy_ - c * from, this->cx_ + s * to, this->cy_ - c * to, width, color);
  }

  void draw_scale_(lv_layer_t *layer, uint32_t color, uint32_t ghost, int width) const {
    const int r = this->radius_, thick = this->portrait_ ? 8 : 11;
    for (int i = -15; i <= 15; i++) {
      const bool lit = this->state_ == 3 || (i <= 0 && i >= this->block_) || (i >= 0 && i <= this->block_);
      this->spoke_(layer, i * STEP, r - BLOCK + 3, r - 3, thick, lit ? color : i == 0 ? 0x145C42 : ghost);
      this->spoke_(layer, i * STEP, r - BLOCK - 6, r - BLOCK - (i % 5 ? 9 : 14), 2, i ? 0x7A4510 : eva::GREEN);
    }
    // Needle.
    this->spoke_(layer, this->needle_, r - BLOCK - 3, r, 6, 0x000000);
    this->spoke_(layer, this->needle_, r - BLOCK - 3, r, 4, eva::CREAM);
    if (this->portrait_) {
      this->number_at_(layer, 120, 202, 52, color, ghost);
      this->status_at_(layer, 20, 268, 219, color);
      eva::hazard(layer, 4, 303, 236, 316, color);
    } else {
      this->number_at_(layer, 160, 142, 52, color, ghost);
      this->status_at_(layer, 78, 208, 241, color);
      eva::hazard(layer, 4, 214, 74, 234, color);
      eva::hazard(layer, 246, 214, 316, 234, color);
    }
  }

  void draw_field_(lv_layer_t *layer, uint32_t color, uint32_t ghost, int width) const {
    const int x1 = 4, y1 = 38, x2 = this->portrait_ ? 235 : 204, y2 = this->portrait_ ? 253 : 235;
    static const uint32_t GLOWS[] = {0x7A1008, 0x7A3E08, 0x0B4A7A, 0};
    static constexpr float R = 13, W = R * 1.732f, H = R * 1.5f;
    for (int row = -6; row <= 6; row++) {
      for (int col = -6; col <= 6; col++) {
        const float x = this->cx_ + (col + (row & 1 ? 0.5f : 0)) * W, y = this->cy_ + row * H;
        if (x - W / 2 < x1 || x + W / 2 > x2 || y - R < y1 || y + R > y2)
          continue;
        const float away = std::hypot(x - this->x_, y - this->y_);
        // Blue at the top turning teal towards the bottom, glowing around the marker.
        const int mix = (int) ((y - y1) * 100 / (y2 - y1));
        const uint32_t edge = this->state_ == 3 ? 0x1C7A58 : (0x18 << 16) | ((0x30 + mix * 60 / 100) << 8) | (0x78 - mix * 50 / 100);
        const int32_t fill = this->state_ == 3 ? (row == 0 && col == 0 ? -1 : 0x062A1D)
                             : away < 16 ? (int32_t) GLOWS[this->state_] : away < 32 ? ghost : -1;
        eva::hexagon(layer, x, y, R - 1, fill, edge);
      }
    }
    eva::box(layer, x1, y1, x2, y2, -1, eva::ORANGE, 1);
    eva::hexagon(layer, this->x_, this->y_, 13, color, eva::CREAM, 2);
    eva::hexagon(layer, this->cx_, this->cy_, 19, -1, eva::GREEN, 2);
    if (this->portrait_ && this->notice_) {  // no room for the status next to the numbers
      this->status_at_(layer, 20, 273, 219, color);
      return;
    }
    if (this->portrait_) {
      this->number_at_(layer, 62, 266, 40, color, ghost);
      this->axis_(layer, "SIDE", this->side_, 134, 262, 234);
      this->axis_(layer, "FRONT", this->front_, 134, 288, 234);
      return;
    }
    this->number_at_(layer, 264, 50, 38, color, ghost);
    eva::box(layer, 212, 104, 315, 104, 0x7A4510, -1);
    this->axis_(layer, "SIDE", this->side_, 212, 112, 314);
    this->axis_(layer, "FRONT", this->front_, 212, 138, 314);
    eva::hazard(layer, 212, 174, 316, 192, color);
    this->status_at_(layer, 212, 208, 315, color);
  }

  void axis_(lv_layer_t *layer, const char *name, const char *value, int x1, int y, int x2) const {
    eva::text(layer, name, this->small, x1, y + 2, x2, LV_TEXT_ALIGN_LEFT, eva::ORANGE);
    eva::text(layer, value, this->plate, x1, y, x2, LV_TEXT_ALIGN_RIGHT, eva::CREAM);
  }

  lv_obj_t *canvas_{nullptr};
  bool ready_{false}, was_active_{false}, flat_{false}, portrait_{false};
  int state_{0}, cx_{0}, cy_{0}, radius_{0}, x_{0}, y_{0}, block_{0};
  bool notice_{false};
  float needle_{0};
  char number_[8]{}, side_[12]{}, front_[12]{}, status_[40]{};
};

inline EvaView the_eva_view;
