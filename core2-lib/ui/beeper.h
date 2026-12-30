#pragma once
// Beeps through the speaker from a task of its own, so drawing never makes the sound stutter.
#include <algorithm>
#include <atomic>
#include <cmath>
#include "esphome/components/audio/audio.h"
#include "esphome/components/speaker/speaker.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

class Beeper {
 public:
  void begin(esphome::speaker::Speaker *speaker) {
    this->speaker_ = speaker;
    speaker->set_audio_stream_info(esphome::audio::AudioStreamInfo(16, 1, RATE));
    if (xTaskCreate([](void *self) { static_cast<Beeper *>(self)->run_(); }, "beeper", 4096, this, 5, nullptr) != pdPASS)
      ESP_LOGE("beeper", "Could not start; there will be no sound");
  }
  /// -1 silent, 0 solid tone, otherwise milliseconds between beeps.
  void set(int period) { this->period_ = period; }
  /// 0 to 1, as part of the full swing; 0.35 is already loud on this small speaker.
  void set_volume(float volume) { this->volume_ = volume; }
  /// The amplifier is needed: sound is playing or about to.
  bool busy() const { return this->busy_; }

 protected:
  static constexpr int RATE = 16000, CHUNK = RATE / 100;

  void run_() {
    int16_t samples[CHUNK];
    float phase = 0, loudness = 0;
    int at = 0, quiet = 1000;
    while (true) {
      const int period = this->period_;
      quiet = period >= 0 ? 0 : std::min(quiet + 1, 1000);
      // Keep feeding silence for a moment after the last beep, so the sound ends without a click.
      if (quiet > 30) {
        at = 0;
        if (quiet > 80)
          this->busy_ = false;
        vTaskDelay(pdMS_TO_TICKS(10));
        continue;
      }
      this->busy_ = true;
      const int length = period * RATE / 1000, beep = std::min(length / 2, RATE * 50 / 1000);
      const float volume = this->volume_;
      const float step = 6.2831853f * (period == 0 ? 2100 : 1500) / RATE;
      for (int16_t &s : samples) {
        const bool on = period == 0 || (period > 0 && at < beep);
        loudness += ((on ? volume : 0.0f) - loudness) * 0.02f;
        phase += step;
        if (phase > 6.2831853f)
          phase -= 6.2831853f;
        s = (int16_t) (std::sin(phase) * loudness * 32767);
        if (++at >= length)
          at = 0;
      }
      const auto *data = reinterpret_cast<const uint8_t *>(samples);
      size_t sent = 0;
      for (int tries = 0; sent < sizeof(samples) && tries < 20; tries++)
        sent += this->speaker_->play(data + sent, sizeof(samples) - sent, pdMS_TO_TICKS(20));
    }
  }

  esphome::speaker::Speaker *speaker_{nullptr};
  std::atomic<int> period_{-1};
  std::atomic<float> volume_{0.12f};
  std::atomic<bool> busy_{false};
};

inline Beeper the_beeper;
