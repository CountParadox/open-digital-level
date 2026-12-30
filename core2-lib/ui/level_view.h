#pragma once
// Draws the level: a round bubble level when lying flat, a half-circle one when standing on an edge.
#include <cmath>
#include "level.h"
#include "lvgl.h"

class LevelView {
 public:
  static constexpr uint32_t LEVEL_COLOR = 0x34D399;

  void attach(lv_obj_t *canvas) {
    this->canvas_ = canvas;
    lv_obj_add_event_cb(canvas, [](lv_event_t *e) {
      static_cast<LevelView *>(lv_event_get_user_data(e))->draw_(lv_event_get_layer(e));
    }, LV_EVENT_DRAW_MAIN, this);
  }

  bool active{true};

  uint32_t color() const { return this->color_; }

  /// Work out where the bubble goes and redraw only what changed. Returns true if the whole picture changed.
  bool update(const Level &l, bool portrait) {
    static const uint32_t COLORS[] = {0xF87171, 0xFB923C, 0x38BDF8, LEVEL_COLOR};
    const uint32_t color = COLORS[l.step];
    const bool all = !this->ready_ || l.flat != this->flat_ || portrait != this->portrait_ || color != this->color_;
    this->ready_ = true;
    this->flat_ = l.flat;
    this->portrait_ = portrait;
    this->color_ = color;
    int x, y;
    if (l.flat) {
      this->cx_ = portrait ? 120 : 104;
      this->cy_ = portrait ? 150 : 138;
      this->radius_ = portrait ? 106 : 98;
      // Finer near the middle, where it matters.
      const float reach = (this->radius_ - BUBBLE / 2 - 4) * spread(l.off);
      const float size = std::max(std::hypot(l.right, l.up), 0.001f);
      x = this->cx_ + lroundf(l.right / size * reach);
      y = this->cy_ - lroundf(l.up / size * reach);
    } else {
      this->cx_ = portrait ? 120 : 160;
      this->cy_ = portrait ? 176 : 194;
      this->radius_ = portrait ? 112 : 152;
      const float a = std::clamp(l.roll, -90.0f, 90.0f) / 57.29578f, r = this->radius_ - TRACK / 2;
      x = this->cx_ + lroundf(r * std::sin(a));
      y = this->cy_ - lroundf(r * std::cos(a));
    }
    if (all) {
      this->bx_ = x; this->by_ = y;
      lv_obj_invalidate(this->canvas_);
    } else if (x != this->bx_ || y != this->by_) {
      this->invalidate_bubble_();
      this->bx_ = x; this->by_ = y;
      this->invalidate_bubble_();
    }
    return all;
  }

 protected:
  static constexpr int BUBBLE = 32, TRACK = 38;
  static float spread(float degrees) { return 1.0f - std::exp(-degrees / 12.0f); }

  void invalidate_bubble_() {
    lv_area_t a = this->box_(this->bx_, this->by_, BUBBLE / 2 + 2);
    lv_obj_invalidate_area(this->canvas_, &a);
  }
  // The canvas fills the page, so its coordinates are screen coordinates.
  static lv_area_t box_(int x, int y, int r) { return {x - r, y - r, x + r - 1, y + r - 1}; }

  static void circle_(lv_layer_t *layer, int x, int y, int r, int fill, int border, int width) {
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.radius = LV_RADIUS_CIRCLE;
    d.bg_opa = fill < 0 ? LV_OPA_TRANSP : LV_OPA_COVER;
    d.bg_color = lv_color_hex(fill < 0 ? 0 : fill);
    d.border_width = width;
    d.border_opa = width ? LV_OPA_COVER : LV_OPA_TRANSP;
    d.border_color = lv_color_hex(border);
    lv_area_t a = box_(x, y, r);
    lv_draw_rect(layer, &d, &a);
  }
  static void line_(lv_layer_t *layer, float x1, float y1, float x2, float y2, int width, uint32_t color) {
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.p1.x = x1; d.p1.y = y1; d.p2.x = x2; d.p2.y = y2;
    d.width = width;
    d.color = lv_color_hex(color);
    lv_draw_line(layer, &d);
  }
  void spoke_(lv_layer_t *layer, float degrees, int from, int to, int width, uint32_t color) const {
    const float s = std::sin(degrees / 57.29578f), c = std::cos(degrees / 57.29578f);
    line_(layer, this->cx_ + s * from, this->cy_ - c * from, this->cx_ + s * to, this->cy_ - c * to, width, color);
  }

  void draw_(lv_layer_t *layer) {
    if (!this->ready_ || !this->active)
      return;
    const bool green = this->color_ == LEVEL_COLOR;
    const uint32_t base = green ? 0x0F3B2E : 0x18212C, mark = green ? 0x34D399 : 0x64748B, faint = green ? 0x1F6B53 : 0x2F3B4A;
    const int r = this->radius_;
    if (this->flat_) {
      circle_(layer, this->cx_, this->cy_, r, base, faint, 2);
      for (int degrees : {5, 15, 30})
        circle_(layer, this->cx_, this->cy_, lroundf((r - BUBBLE / 2 - 4) * spread(degrees)), -1, faint, 1);
      line_(layer, this->cx_ - r + 4, this->cy_, this->cx_ + r - 4, this->cy_, 1, faint);
      line_(layer, this->cx_, this->cy_ - r + 4, this->cx_, this->cy_ + r - 4, 1, faint);
      this->bubble_(layer);
      circle_(layer, this->cx_, this->cy_, BUBBLE / 2 + 5, -1, green ? 0xECFDF5 : 0xCBD5E1, 2);
      return;
    }
    lv_draw_arc_dsc_t d;
    lv_draw_arc_dsc_init(&d);
    d.center.x = this->cx_;
    d.center.y = this->cy_;
    d.radius = r;
    d.width = TRACK;
    d.start_angle = 180;
    d.end_angle = 360;
    d.rounded = 1;
    d.color = lv_color_hex(base);
    lv_draw_arc(layer, &d);
    for (int degrees = -90; degrees <= 90; degrees += 15) {
      const bool major = degrees % 45 == 0;
      this->spoke_(layer, degrees, r - TRACK - 6, r - TRACK - (major ? 17 : 12), major ? 3 : 2, mark);
    }
    this->bubble_(layer);
    const float edge = (BUBBLE / 2 + 4) * 57.29578f / (r - TRACK / 2);
    for (float side : {-edge, edge})
      this->spoke_(layer, side, r - TRACK, r, 2, green ? 0xECFDF5 : 0xCBD5E1);
  }

  void bubble_(lv_layer_t *layer) const {
    circle_(layer, this->bx_, this->by_, BUBBLE / 2, this->color_, 0, 0);
    circle_(layer, this->bx_ - 5, this->by_ - 6, 4, 0xFFFFFF, 0, 0);  // glint
  }

  lv_obj_t *canvas_{nullptr};
  bool ready_{false}, flat_{false}, portrait_{false};
  uint32_t color_{0};
  int cx_{0}, cy_{0}, radius_{0}, bx_{0}, by_{0};
};

inline LevelView the_view;
