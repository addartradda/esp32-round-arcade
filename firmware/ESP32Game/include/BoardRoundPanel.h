#pragma once
// Board support: ST77916 QSPI panel, power latch, backlight and brightness control.
#include <Arduino.h>
#include "driver/gpio.h"
#include "RoundPanelInit.h"

static bool backlightPWM = false;

// Power-on: latch battery power (GPIO7 high), configure power key, display power enable and amplifier off.
inline void boardPowerInit() {
  gpio_config_t latch = {
    .pin_bit_mask = 1ULL << BOARD_BAT_LATCH_PIN,
    .mode = GPIO_MODE_OUTPUT,
    .pull_up_en = GPIO_PULLUP_DISABLE,
    .pull_down_en = GPIO_PULLDOWN_DISABLE,
    .intr_type = GPIO_INTR_DISABLE,
  };
  gpio_config(&latch);
  gpio_set_level((gpio_num_t)BOARD_BAT_LATCH_PIN, 1);

  gpio_config_t key = {
    .pin_bit_mask = 1ULL << BOARD_POWER_KEY_PIN,
    .mode = GPIO_MODE_INPUT,
    .pull_up_en = GPIO_PULLUP_ENABLE,
    .pull_down_en = GPIO_PULLDOWN_DISABLE,
    .intr_type = GPIO_INTR_DISABLE,
  };
  gpio_config(&key);

  gpio_config_t pa = {
    .pin_bit_mask = 1ULL << PA,
    .mode = GPIO_MODE_OUTPUT,
    .pull_up_en = GPIO_PULLUP_DISABLE,
    .pull_down_en = GPIO_PULLDOWN_DISABLE,
    .intr_type = GPIO_INTR_DISABLE,
  };
  gpio_config(&pa);
  gpio_set_level((gpio_num_t)PA, 0);
}

// Backlight PWM on GPIO13 (8-bit, 20 kHz).
inline bool boardBrightnessInit() {
  pinMode(LCD_BL, OUTPUT);
  digitalWrite(LCD_BL, LOW);
  backlightPWM = ledcAttach(LCD_BL, 20000, 8);
  Serial.printf("[lcd] backlight PWM=%d\n", (int)backlightPWM);
  return backlightPWM;
}
inline void boardBrightness(uint8_t value) {
  if (backlightPWM) ledcWrite(LCD_BL, value);
  else digitalWrite(LCD_BL, value > 0 ? HIGH : LOW);
}

// Keep the panel scan direction fixed with MADCTL 0x60; rotation is handled by the logical canvas layer.
class RoundDisplayPanel : public Arduino_ST77916 {
public:
  RoundDisplayPanel(Arduino_DataBus *bus)
    : Arduino_ST77916(bus, LCD_RESET, 0, true, PANEL_WIDTH, PANEL_HEIGHT) {}

  void setRotation(uint8_t r) override {
    Arduino_TFT::setRotation(r);            // 更新宽高与起始偏移
    _bus->beginWrite();
    _bus->writeC8D8(ST77916_MADCTL, ST77916_MADCTL_VALUE);
    _bus->endWrite();
  }

  // Panel sleep/wake sequence.
  void sleepPanel() {
    _bus->sendCommand(ST77916_DISPOFF);
    delay(20);
    _bus->sendCommand(ST77916_SLPIN);
    delay(ST77916_SLPIN_DELAY);
  }
  void wakePanel() {
    _bus->sendCommand(ST77916_SLPOUT);
    delay(ST77916_SLPOUT_DELAY);
    _bus->sendCommand(ST77916_DISPON);
    delay(20);
  }

protected:
  void tftInit() override {
    // Enable display power (GPIO12 low for 10 ms).
    gpio_config_t pow = {
      .pin_bit_mask = 1ULL << LCD_POW_EN,
      .mode = GPIO_MODE_OUTPUT,
      .pull_up_en = GPIO_PULLUP_DISABLE,
      .pull_down_en = GPIO_PULLDOWN_DISABLE,
      .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&pow);
    gpio_set_level((gpio_num_t)LCD_POW_EN, 0);
    delay(10);

    // Hardware reset (GPIO9 low 10 ms, then high 50 ms).
    gpio_config_t rst = {
      .pin_bit_mask = 1ULL << LCD_RESET,
      .mode = GPIO_MODE_OUTPUT,
      .pull_up_en = GPIO_PULLUP_DISABLE,
      .pull_down_en = GPIO_PULLDOWN_DISABLE,
      .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&rst);
    gpio_set_level((gpio_num_t)LCD_RESET, 0);
    delay(10);
    gpio_set_level((gpio_num_t)LCD_RESET, 1);
    delay(50);

    _bus->batchOperation(round_panel_init, sizeof(round_panel_init));
    // Keep INVON from the panel init table.
    Serial.println("[lcd] ST77916 vendor init done, 360x360 QSPI");
  }
};
