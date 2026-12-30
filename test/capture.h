#pragma once
#include "esphome/core/log.h"
#include "esphome/core/helpers.h"
#include "esphome/core/application.h"
#include "lvgl.h"
#include "esp_heap_caps.h"
#include <cstdio>
#include "test_out.h"

/// Print the active screen as base64 RGB565 between markers, for dev/capture.py.
inline void dump_screen() {
  const uint32_t w = lv_obj_get_width(lv_screen_active()), h = lv_obj_get_height(lv_screen_active()), stride = w * 2, size = stride * h;
  auto *mem = static_cast<uint8_t *>(heap_caps_aligned_alloc(64, size + 64, MALLOC_CAP_SPIRAM));
  if (mem == nullptr) {
    test_printf("SHOT_FAIL alloc\n");
    return;
  }
  lv_draw_buf_t buf;
  lv_draw_buf_init(&buf, w, h, LV_COLOR_FORMAT_RGB565, stride, mem, size + 64);
  if (lv_snapshot_take_to_draw_buf(lv_screen_active(), LV_COLOR_FORMAT_RGB565, &buf) != LV_RESULT_OK) {
    test_printf("SHOT_FAIL snapshot\n");
    heap_caps_free(mem);
    return;
  }
  test_printf("\nSHOT_BEGIN %u %u %u\n", (unsigned) buf.header.w, (unsigned) buf.header.h, (unsigned) buf.header.stride);
  for (uint32_t y = 0; y < buf.header.h; y++) {
    test_printf("SHOT:%s\n", esphome::base64_encode(buf.data + y * buf.header.stride, w * 2).c_str());
    esphome::App.feed_wdt();
  }
  test_printf("SHOT_END\n");
  heap_caps_free(mem);
}
