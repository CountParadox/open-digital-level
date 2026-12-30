#pragma once

#include "esphome/components/i2c/i2c.h"
#include "esphome/components/output/float_output.h"
#include "esphome/core/component.h"

namespace esphome::core2_power {

class Core2Power : public output::FloatOutput, public Component, public i2c::I2CDevice {
 public:
  void setup() override;
  void dump_config() override;
  // After the I2C bus, before the display, which needs its power rail and reset line.
  float get_setup_priority() const override { return setup_priority::IO; }

  /// Run the vibration motor for a short tap.
  void buzz(uint32_t duration_ms);
  /// Switch the vibration motor on or off until told otherwise.
  void set_vibration(bool on);
  /// Switch the 5 V boost that feeds the base (side LEDs, expansion ports).
  /// While it is on, the base's own 5 V input cannot charge the device.
  void set_base_power(bool on);
  /// Switch the speaker amplifier. Off at boot, so it neither hisses nor drains the battery while silent.
  void set_speaker_power(bool on);
  /// Dim the backlight for idling (0 = dark, 1 = normal) without changing the brightness set in Home Assistant.
  void set_idle_scale(float scale);
  /// Battery charge in percent, estimated from its voltage; NAN if there is no battery or it cannot be read.
  float battery_percent();
  /// True once after each short press of the power button. Ask often: presses in between count as one.
  bool power_button_clicked();
  bool is_charging();
  bool is_plugged_in();
  float battery_voltage();
  /// Temperature of the power chip in Celsius; reads above room temperature because the chip warms itself.
  float chip_temperature();

 protected:
  void write_state(float state) override;
  void apply_backlight_();
  /// Replace only the bits in mask, so rails we do not own keep their setting.
  bool update_bits_(uint8_t reg, uint8_t mask, uint8_t value);

  uint8_t chip_id_{0};
  bool ready_{false};
  float level_{0.0f};
  float idle_scale_{1.0f};
};

}  // namespace esphome::core2_power
