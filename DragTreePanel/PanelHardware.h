#pragma once
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>

// Waveshare 01_SimpleTestShapes ESP32-S3 defaults, with the P4 SHIFTREG setting.
inline HUB75_I2S_CFG panelConfig() {
  HUB75_I2S_CFG config(64, 32, TreePanel::PanelCount);
  config.gpio = {4, 5, 6, 7, 15, 16, 18, 8, 3, 42, 9, 40, 2, 41};
  config.clkphase = false;
  config.driver = HUB75_I2S_CFG::SHIFTREG;
  config.setPixelColorDepthBits(4);
  config.i2sspeed = HUB75_I2S_CFG::HZ_16M;
  config.double_buff = true;
  return config;
}
