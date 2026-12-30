#include "core2_power.h"

#include <cmath>

#include "esphome/core/hal.h"
#include "esphome/core/log.h"

namespace esphome::core2_power {

static const char *const TAG = "core2_power";

static const uint8_t REG_INPUT_STATUS = 0x00;
static const uint8_t REG_STATUS = 0x01;
static const uint8_t REG_CHIP_TEMPERATURE = 0x5E;
static const uint8_t REG_CHIP_ID = 0x03;
static const uint8_t REG_BOOST_ENABLE = 0x10;
static const uint8_t REG_POWER_ENABLE = 0x12;
static const uint8_t REG_DCDC3_VOLTAGE = 0x27;  // backlight
static const uint8_t REG_LDO23_VOLTAGE = 0x28;  // high nibble: LCD logic, low nibble: vibration
static const uint8_t REG_EVENTS_3_ENABLE = 0x42;
static const uint8_t REG_EVENTS_3 = 0x46;
static const uint8_t REG_BATTERY_VOLTAGE = 0x78;
static const uint8_t REG_ADC_ENABLE = 0x82;
static const uint8_t REG_GPIO0_FUNCTION = 0x90;  // selects whether the base supplies or receives 5 V
static const uint8_t REG_GPIO0_VOLTAGE = 0x91;
static const uint8_t REG_GPIO2_FUNCTION = 0x93;  // GPIO2 enables the speaker amplifier
static const uint8_t REG_GPIO012_LEVEL = 0x94;
static const uint8_t REG_GPIO4_FUNCTION = 0x95;
static const uint8_t REG_GPIO34_LEVEL = 0x96;

static const uint8_t CHIP_ID_AXP192 = 0x03;
static const uint8_t ENABLE_BOOST = 1 << 2;
static const uint8_t ENABLE_DCDC3 = 1 << 1;
static const uint8_t ENABLE_LDO2 = 1 << 2;
static const uint8_t ENABLE_LDO3 = 1 << 3;
static const uint8_t EVENT_SHORT_PRESS = 1 << 1;
static const uint8_t LCD_RESET_LEVEL = 1 << 1;
static const uint8_t SPEAKER_ENABLE_LEVEL = 1 << 2;

// The backlight is invisible below about 2.5 V, and 3.3 V is its safe maximum.
static const int BACKLIGHT_MIN_MV = 2500;
static const int BACKLIGHT_MAX_MV = 3300;

bool Core2Power::update_bits_(uint8_t reg, uint8_t mask, uint8_t value) {
  uint8_t current;
  if (!this->read_byte(reg, &current))
    return false;
  return this->write_byte(reg, (current & ~mask) | (value & mask));
}

void Core2Power::setup() {
  // Later Core2 revisions have an AXP2101 at the same address with a different register map,
  // where these writes could set wrong voltages. Never write to a chip we do not recognise.
  if (!this->read_byte(REG_CHIP_ID, &this->chip_id_) || this->chip_id_ != CHIP_ID_AXP192) {
    ESP_LOGE(TAG, "Expected AXP192 (id 0x03), found id 0x%02X", this->chip_id_);
    this->mark_failed();
    return;
  }

  bool ok = this->update_bits_(REG_ADC_ENABLE, 0x80, 0x80);              // measure battery voltage
  ok &= this->update_bits_(REG_LDO23_VOLTAGE, 0xFF, 0xF2);           // LCD 3.3 V, vibration 2.0 V
  ok &= this->update_bits_(REG_POWER_ENABLE, ENABLE_LDO3, 0);            // motor off
  ok &= this->update_bits_(REG_POWER_ENABLE, ENABLE_LDO2, ENABLE_LDO2);  // LCD on
  ok &= this->update_bits_(REG_GPIO4_FUNCTION, 0x8D, 0x84);              // GPIO4 drives LCD reset
  ok &= this->update_bits_(REG_GPIO34_LEVEL, LCD_RESET_LEVEL, 0);
  delay(20);
  ok &= this->update_bits_(REG_GPIO34_LEVEL, LCD_RESET_LEVEL, LCD_RESET_LEVEL);
  delay(120);
  if (!ok) {
    this->mark_failed();
    return;
  }
  this->ready_ = true;
  this->set_base_power(false);
  this->set_speaker_power(false);
  this->update_bits_(REG_GPIO2_FUNCTION, 0x07, 0x00);  // GPIO2 follows the level set above
  this->update_bits_(REG_EVENTS_3_ENABLE, EVENT_SHORT_PRESS, EVENT_SHORT_PRESS);
  this->power_button_clicked();  // forget the press that switched it on
  this->apply_backlight_();
}

bool Core2Power::power_button_clicked() {
  uint8_t events;
  // Writing the bit back clears it.
  return this->ready_ && this->read_byte(REG_EVENTS_3, &events) && (events & EVENT_SHORT_PRESS) &&
         this->write_byte(REG_EVENTS_3, EVENT_SHORT_PRESS);
}

void Core2Power::write_state(float state) {
  this->level_ = state;
  this->apply_backlight_();
}

void Core2Power::set_idle_scale(float scale) {
  this->idle_scale_ = scale;
  this->apply_backlight_();
}

float Core2Power::battery_voltage() {
  uint8_t status, raw[2];
  if (!this->ready_ || !this->read_byte(REG_STATUS, &status) || !(status & (1 << 5)) ||
      !this->read_bytes(REG_BATTERY_VOLTAGE, raw, 2))
    return NAN;
  return ((raw[0] << 4) | (raw[1] & 0x0F)) * 0.0011f;
}

float Core2Power::chip_temperature() {
  uint8_t raw[2];
  if (!this->ready_ || !this->read_bytes(REG_CHIP_TEMPERATURE, raw, 2))
    return NAN;
  return ((raw[0] << 4) | (raw[1] & 0x0F)) * 0.1f - 144.7f;
}

bool Core2Power::is_plugged_in() {
  uint8_t status;
  // Bit 7: external input present, bit 5: USB present.
  return this->ready_ && this->read_byte(REG_INPUT_STATUS, &status) && (status & 0xA0);
}

float Core2Power::battery_percent() {
  const float volts = this->battery_voltage();
  if (std::isnan(volts))
    return NAN;
  // Typical lithium discharge curve: {volts, percent}.
  static const float CURVE[][2] = {{3.30f, 0},  {3.50f, 5},  {3.68f, 15}, {3.74f, 30}, {3.80f, 50},
                                   {3.90f, 65}, {4.00f, 80}, {4.10f, 93}, {4.18f, 100}};
  if (volts <= CURVE[0][0])
    return 0.0f;
  for (size_t i = 1; i < sizeof(CURVE) / sizeof(CURVE[0]); i++) {
    if (volts < CURVE[i][0]) {
      const float t = (volts - CURVE[i - 1][0]) / (CURVE[i][0] - CURVE[i - 1][0]);
      return CURVE[i - 1][1] + t * (CURVE[i][1] - CURVE[i - 1][1]);
    }
  }
  return 100.0f;
}

bool Core2Power::is_charging() {
  uint8_t status;
  return this->ready_ && this->read_byte(REG_STATUS, &status) && (status & (1 << 6));
}

void Core2Power::apply_backlight_() {
  if (!this->ready_)
    return;
  const float state = this->level_ * this->idle_scale_;
  if (state <= 0.0f) {
    this->update_bits_(REG_POWER_ENABLE, ENABLE_DCDC3, 0);
    return;
  }
  const int mv = BACKLIGHT_MIN_MV + static_cast<int>(state * (BACKLIGHT_MAX_MV - BACKLIGHT_MIN_MV));
  this->update_bits_(REG_DCDC3_VOLTAGE, 0x7F, static_cast<uint8_t>((mv - 700) / 25));
  this->update_bits_(REG_POWER_ENABLE, ENABLE_DCDC3, ENABLE_DCDC3);
}

void Core2Power::buzz(uint32_t duration_ms) {
  if (!this->ready_)
    return;
  this->update_bits_(REG_POWER_ENABLE, ENABLE_LDO3, ENABLE_LDO3);
  this->set_timeout("buzz", duration_ms, [this]() { this->update_bits_(REG_POWER_ENABLE, ENABLE_LDO3, 0); });
}

void Core2Power::set_vibration(bool on) {
  if (this->ready_)
    this->update_bits_(REG_POWER_ENABLE, ENABLE_LDO3, on ? ENABLE_LDO3 : 0);
}

void Core2Power::set_base_power(bool on) {
  if (!this->ready_)
    return;
  // Same order as M5Stack's library, so the boost never feeds back into the 5 V input.
  if (on) {
    if (this->update_bits_(REG_GPIO0_VOLTAGE, 0xF0, 0xF0) && this->update_bits_(REG_GPIO0_FUNCTION, 0x07, 0x02))
      this->update_bits_(REG_BOOST_ENABLE, ENABLE_BOOST, ENABLE_BOOST);
  } else if (this->update_bits_(REG_BOOST_ENABLE, ENABLE_BOOST, 0)) {
    this->update_bits_(REG_GPIO0_FUNCTION, 0x07, 0x07);
  }
}

void Core2Power::set_speaker_power(bool on) {
  if (this->ready_)
    this->update_bits_(REG_GPIO012_LEVEL, SPEAKER_ENABLE_LEVEL, on ? SPEAKER_ENABLE_LEVEL : 0);
}

void Core2Power::dump_config() {
  ESP_LOGCONFIG(TAG, "Core2 power: chip id 0x%02X, %s", this->chip_id_, this->ready_ ? "ready" : "NOT READY");
  LOG_I2C_DEVICE(this);
}

}  // namespace esphome::core2_power
