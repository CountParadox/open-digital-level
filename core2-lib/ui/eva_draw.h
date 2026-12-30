#pragma once
// Drawing pieces for the Evangelion theme. The look follows Evangelion UI (https://ff.bio/ui/evangelion, MIT);
// everything here is drawn from scratch for this small screen.
#include <cmath>
#include "lvgl.h"

namespace eva {

static constexpr uint32_t ORANGE = 0xF58A1F, RED = 0xFF2A1A, BLUE = 0x3FA9FF, GREEN = 0x52F2B0, CREAM = 0xFFF1DC, MUTED = 0x9A8F84;

inline bool visible(lv_layer_t *layer, int x1, int y1, int x2, int y2) {
  const lv_area_t &c = layer->_clip_area;
  return x2 >= c.x1 && x1 <= c.x2 && y2 >= c.y1 && y1 <= c.y2;
}

inline void line(lv_layer_t *layer, float x1, float y1, float x2, float y2, int width, uint32_t color) {
  if (!visible(layer, std::fmin(x1, x2) - width, std::fmin(y1, y2) - width, std::fmax(x1, x2) + width,
               std::fmax(y1, y2) + width))
    return;
  lv_draw_line_dsc_t d;
  lv_draw_line_dsc_init(&d);
  d.p1.x = x1; d.p1.y = y1; d.p2.x = x2; d.p2.y = y2;
  d.width = width;
  d.color = lv_color_hex(color);
  lv_draw_line(layer, &d);
}

/// fill or border below 0 leaves that part out.
inline void box(lv_layer_t *layer, int x1, int y1, int x2, int y2, int32_t fill, int32_t border, int width = 1) {
  if (!visible(layer, x1, y1, x2, y2))
    return;
  lv_draw_rect_dsc_t d;
  lv_draw_rect_dsc_init(&d);
  d.bg_opa = fill < 0 ? LV_OPA_TRANSP : LV_OPA_COVER;
  d.bg_color = lv_color_hex(fill < 0 ? 0 : fill);
  d.border_opa = border < 0 ? LV_OPA_TRANSP : LV_OPA_COVER;
  d.border_width = border < 0 ? 0 : width;
  d.border_color = lv_color_hex(border < 0 ? 0 : border);
  const lv_area_t a{x1, y1, x2, y2};
  lv_draw_rect(layer, &d, &a);
}

inline void text(lv_layer_t *layer, const char *value, const lv_font_t *font, int x1, int y, int x2, lv_text_align_t align,
                 uint32_t color) {
  const int height = lv_font_get_line_height(font);
  if (!visible(layer, x1, y, x2, y + height))
    return;
  lv_draw_label_dsc_t d;
  lv_draw_label_dsc_init(&d);
  d.text = value;
  d.text_local = 1;  // drawn later, so let LVGL keep its own copy
  d.font = font;
  d.color = lv_color_hex(color);
  d.align = align;
  d.letter_space = 1;
  const lv_area_t a{x1, y, x2, y + height};
  lv_draw_label(layer, &d, &a);
}

inline int text_width(const char *value, const lv_font_t *font) {
  int w = 0;
  for (; *value; value++)
    w += lv_font_get_glyph_width(font, *value, 0) + 1;
  return w;
}

/// Hexagon with a corner at the top.
inline void hexagon(lv_layer_t *layer, float x, float y, float r, int32_t fill, int32_t border, int width = 1) {
  if (!visible(layer, x - r - 2, y - r - 2, x + r + 2, y + r + 2))
    return;
  const float half = r * 0.866f;
  if (fill >= 0) {
    box(layer, lroundf(x - half), lroundf(y - r / 2), lroundf(x + half), lroundf(y + r / 2), fill, -1);
    lv_draw_triangle_dsc_t t;
    lv_draw_triangle_dsc_init(&t);
    t.color = lv_color_hex(fill);
    t.opa = LV_OPA_COVER;
    for (int side : {-1, 1}) {
      t.p[0].x = x - half; t.p[0].y = y + side * (r / 2 - 1);  // overlaps the box, so no seam shows
      t.p[1].x = x; t.p[1].y = y + side * r;
      t.p[2].x = x + half; t.p[2].y = y + side * (r / 2 - 1);
      lv_draw_triangle(layer, &t);
    }
  }
  if (border >= 0) {
    const float px[] = {x, x + half, x + half, x, x - half, x - half};
    const float py[] = {y - r, y - r / 2, y + r / 2, y + r, y + r / 2, y - r / 2};
    for (int i = 0; i < 6; i++)
      line(layer, px[i], py[i], px[(i + 1) % 6], py[(i + 1) % 6], width, border);
  }
}

/// Black and coloured warning stripes.
inline void hazard(lv_layer_t *layer, int x1, int y1, int x2, int y2, uint32_t color) {
  if (!visible(layer, x1, y1, x2, y2))
    return;
  const int h = y2 - y1;
  for (int x = x1; x + h + 6 <= x2; x += 14)
    line(layer, x + 3, y2, x + 3 + h, y1, 6, color);
}

/// Width of a seven-segment number like "12.3".
inline int digits_width(const char *value, int height) {
  int w = 0;
  for (; *value; value++)
    w += *value == '.' ? height / 5 : height * 7 / 10;
  return w;
}

/// Slanted seven-segment digits with the unlit segments faintly visible. A space is an unlit digit.
inline void digits(lv_layer_t *layer, const char *value, int x, int y, int height, uint32_t color, uint32_t ghost) {
  static const uint8_t SEGMENTS[] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
  const int step = height * 7 / 10, thick = std::max(height / 8, 3);
  const float w = height * 0.5f, h = height - thick, gap = thick * 0.62f;
  auto slant = [&](float dy) { return (height - dy) * 0.09f; };
  for (; *value; value++) {
    if (*value == '.') {
      box(layer, x, y + height - thick, x + thick, y + height, color, -1);
      x += height / 5;
      continue;
    }
    const uint8_t lit = *value >= '0' && *value <= '9' ? SEGMENTS[*value - '0'] : 0;
    // Segments a to g as {x1, y1, x2, y2} in units of digit width and half height.
    static const float S[7][4] = {{0, 0, 1, 0}, {1, 0, 1, 1}, {1, 1, 1, 2}, {0, 2, 1, 2}, {0, 1, 0, 2}, {0, 0, 0, 1}, {0, 1, 1, 1}};
    // Unlit first, so they never cover a lit neighbour.
    for (int pass = 0; pass < 2; pass++) {
      for (int i = 0; i < 7; i++) {
        if ((lit >> i & 1) != pass)
          continue;
        const bool flat = S[i][1] == S[i][3];
        const float y1 = S[i][1] * h / 2 + thick / 2.0f + (flat ? 0 : gap), y2 = S[i][3] * h / 2 + thick / 2.0f - (flat ? 0 : gap);
        const float x1 = S[i][0] * w + (flat ? gap : 0), x2 = S[i][2] * w - (flat ? gap : 0);
        line(layer, x + x1 + slant(y1), y + y1, x + x2 + slant(y2), y + y2, thick, pass ? color : ghost);
      }
    }
    x += step;
  }
}

}  // namespace eva
