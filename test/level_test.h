#pragma once
#include <cstdio>
#include <string>
#include "level.h"
#include "guide_lights.h"
#include "test_out.h"

/// Hold each made-up position for a second and check what the level makes of it.
inline void test_level() {
  struct Case { const char *name; float x, y, z; bool flat; int rotation; float off, right, up; };
  // Gravity vector points away from the ground: upright = +Y, right edge up = +X, on its back = +Z.
  auto s = [](float d) { return 9.81f * std::sin(d / 57.29578f); };
  auto c = [](float d) { return 9.81f * std::cos(d / 57.29578f); };
  const Case cases[] = {
      {"upright", 0, 9.81f, 0, false, 0, 0, 0, 0},
      {"upright, right side 10 up", s(10), c(10), 0, false, 0, 10, 0, 0},
      {"upright, left side 10 up", s(-10), c(10), 0, false, 0, 10, 0, 0},
      {"upright 10, leaning back 30", s(10) * .866f, c(10) * .866f, s(30), false, 0, 10, 0, 0},
      {"50 round, not turned yet", s(50), c(50), 0, false, 0, 50, 0, 0},
      {"right edge up", 9.81f, 0, 0, false, 90, 0, 0, 0},
      {"right edge up +5", s(95), c(95), 0, false, 90, 5, 0, 0},
      {"upside down", 0, -9.81f, 0, false, 180, 0, 0, 0},
      {"upside down +7", s(187), c(187), 0, false, 180, 7, 0, 0},
      {"left edge up", -9.81f, 0, 0, false, 270, 0, 0, 0},
      {"left edge up -3", s(267), c(267), 0, false, 270, 3, 0, 0},
      {"upright again", 0, 9.81f, 0, false, 0, 0, 0, 0},
      {"on its back", 0, 0, 9.81f, true, 0, 0, 0, 0},
      {"on its back, right side 8 up", s(8), 0, c(8), true, 0, 8, 8, 0},
      {"on its back, top 6 up", 0, s(6), c(6), true, 0, 6, 0, 6},
      {"face down", 0, 0, -9.81f, true, 0, 0, 0, 0},
      {"face down, right side 4 up", s(4), 0, -c(4), true, 0, 4, 4, 0},
      {"right edge up", 9.81f, 0, 0, false, 90, 0, 0, 0},
      {"on its back, turned 90, right edge 5 up", s(5), 0, c(5), true, 90, 5, 0, 5},
  };
  Level l;
  uint32_t now = 1000;
  int bad = 0;
  for (const auto &t : cases) {
    for (int i = 0; i < 100; i++) l.update(t.x, t.y, t.z, now += 20, false);
    const bool ok = l.flat == t.flat && l.rotation == t.rotation && std::fabs(l.off - t.off) < 0.1f &&
                    l.level == (t.off < 0.5f) &&
                    (!t.flat || (std::fabs(l.right - t.right) < 0.1f && std::fabs(l.up - t.up) < 0.1f));
    bad += !ok;
    test_printf("TEST %s: %s flat=%d rot=%d off=%.2f roll=%.2f right=%.2f up=%.2f\n", ok ? "ok  " : "FAIL", t.name, l.flat,
           l.rotation, l.off, l.roll, l.right, l.up);
  }
  auto check = [&](bool ok, const char *name) { bad += !ok; test_printf("TEST %s: %s\n", ok ? "ok  " : "FAIL", name); };
  auto hold = [&](float d, int ms) { for (; ms > 0; ms -= 20) l.update(s(d), c(d), 0, now += 20, false); };
  hold(0, 2000);
  hold(65, 5000); check(l.rotation == 0, "does not turn at 65 degrees, however long");
  hold(88, 700); hold(30, 500); hold(88, 700); check(l.rotation == 0, "does not turn when only swung past");
  hold(88, 600); check(l.rotation == 90, "turns once held on the next edge");
  hold(25, 5000); check(l.rotation == 90, "does not turn back at 25 degrees");
  hold(0, 1500); check(l.rotation == 0, "turns back once upright again");
  l.locked = true;
  hold(90, 5000); check(l.rotation == 0 && std::fabs(l.off - 90) < 0.5f, "locked: stays, and measures from its own edge");
  l.locked = false;
  hold(90, 1500); check(l.rotation == 90, "unlocked: turns again");
  hold(0, 1500);
  // When each LED is brightest: a light running clockwise reaches them in clockwise order.
  auto runs = [&](int first, bool clockwise) {
    int before = -1;
    for (int k = 0; k < 5; k++) {
      const int place = clockwise ? k : 4 - k, led = first + (GuideLights::CLOCKWISE ? place : 4 - place);
      int best = 0;
      for (int t = 0; t < 200; t++)  // one round
        if (GuideLights::brightness(l, led, t / 200.0f) > GuideLights::brightness(l, led, best / 200.0f)) best = t;
      if (best <= before) return false;
      before = best;
    }
    return true;
  };
  hold(10, 2000); check(runs(0, true) && runs(5, true), "right side high: runs down the right, up the left");
  hold(-10, 2000); check(runs(0, false) && runs(5, false), "left side high: runs down the left, up the right");
  hold(0, 1000); check(GuideLights::brightness(l, 0, 0) == 1 && GuideLights::brightness(l, 7, 0.4f) == 1, "level: steady");
  auto lie = [&](float x, float y, float z) { for (int i = 0; i < 100; i++) l.update(x, y, z, now += 20, false); };
  auto pulses = [&](int led) { return GuideLights::brightness(l, led, 0.5f) - GuideLights::brightness(l, led, 0); };
  lie(s(8), 0, c(8)); check(pulses(2) > 0.5f && pulses(7) == 0, "flat, right side high: the right pulses");
  lie(s(-8), 0, -c(8)); check(pulses(7) > 0.5f && pulses(2) == 0, "face down, left side high: the left pulses");
  hold(90, 2000); lie(s(8), 0, c(8)); check(l.rotation == 90 && pulses(2) > 0.5f && pulses(7) == 0, "the same with the screen turned");
  hold(0, 2000);
  // Close to level, with the angle wobbling: even steps forward, about 1.6 s a round.
  GuideLights lights;
  Level wobbly = l;
  float least = 1, most = 0, total = 0;
  lights.update(wobbly, 500000);
  for (int i = 1; i <= 200; i++) {
    wobbly.off = 2 + 0.04f * s(i * 77);  // 0.4 degrees either way
    const float before = lights.phase;
    lights.update(wobbly, 500000 + i * 30);
    float moved = lights.phase - before;
    if (moved < -0.5f) moved += 1;
    least = std::min(least, moved); most = std::max(most, moved); total += moved;
  }
  check(least > 0.017f && most < 0.021f && total > 3.5f && total < 4.0f, "blue lights glide, and slowly");
  Level fresh;
  fresh.update(s(80), c(80), 0, 5, false); check(fresh.rotation == 90, "starts the right way up at once");
  hold(5, 1000); check(l.guidance() == -1, "silent at 5 degrees");
  hold(2.8f, 1000); const int slow = l.guidance();
  hold(1, 1000); const int fast = l.guidance();
  check(slow > 550 && fast < 300 && fast > 90, "beeps speed up from 2.8 to 1 degree");
  hold(0, 1000); check(l.guidance() == 0, "solid when level");
  hold(0, 60000); check(l.guidance() == 0, "still solid after a minute");
  hold(2, 60000); check(l.guidance() > 0, "still beeping after a minute at 2 degrees");
  hold(3, 1000);
  check(l.set_zero(), "set zero at 3"); hold(3, 200); check(l.off < 0.05f && l.level, "3 degrees now counts as level");
  hold(0, 1000); check(std::fabs(l.off - 3) < 0.1f, "0 degrees now reads 3");
  l.clear_zero(); hold(0, 200); check(l.off < 0.05f, "zero cleared");
  hold(20, 1000); check(!l.set_zero(), "refuses zero at 20 degrees");
  auto reads = [&](float d, const char *want) {
    hold(d, 1500);
    char text[16];
    l.off_text.print(text, sizeof(text), "");
    if (std::string(text) != want) test_printf("TEST reads %s, wanted %s\n", text, want);
    return std::string(text) == want;
  };
  check(reads(12.3f, "12") && reads(12.6f, "12") && reads(13.2f, "13") && reads(12.8f, "13"), "whole degrees far from level");
  check(reads(2, "2") && reads(1.2f, "1") && reads(0.6f, "1") && reads(0.4f, "0"), "whole degrees near level");
  check(reads(0.8f, "0") && l.level && reads(1, "1") && !l.level, "0 for as long as it says level");
  hold(20, 1000); const int s0 = l.step; hold(9, 1000); const int s1 = l.step; hold(2, 1000); const int s2 = l.step;
  hold(0, 1000); check(s0 == 0 && s1 == 1 && s2 == 2 && l.step == 3, "colours: red, orange, blue, green");
  hold(2.9f, 1000); hold(3.1f, 1000); const int near = l.step; hold(3.5f, 1000);
  check(near == 2 && l.step == 1, "colour does not flicker at 3 degrees");
  int changes = 0;
  std::string last;
  for (int i = 0; i < 500; i++) {
    const float wobble = 0.1f * std::sin(i * 1.7f);
    l.update(s(7.5f + wobble), c(7.5f + wobble), 0, now += 20, false);
    char text[16];
    l.off_text.print(text, sizeof(text), "");
    changes += i > 50 && last != text;
    last = text;
  }
  check(changes == 0, "steady while wobbling around 7.5 degrees");
  test_printf("TEST RESULT: %d failed\n", bad);
}
