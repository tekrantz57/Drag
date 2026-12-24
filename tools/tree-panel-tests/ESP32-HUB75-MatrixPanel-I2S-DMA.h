#pragma once
#include <cstdint>
struct HUB75_I2S_CFG {
  enum Driver { SHIFTREG };
  enum Clock { HZ_10M, HZ_16M, HZ_20M } i2sspeed = HZ_10M;
  struct Pins { int r1,g1,b1,r2,g2,b2,a,b,c,d,e,lat,oe,clk; } gpio{};
  bool clkphase = true, double_buff = false;
  int depth = 8;
  void setPixelColorDepthBits(int bits) { depth = bits; }
  int getPixelColorDepthBits() const { return depth; }
  Driver driver = SHIFTREG;
  int chain_length;
  HUB75_I2S_CFG(int, int, int chain) : chain_length(chain) {}
};
struct MatrixPanel_I2S_DMA {
  inline static bool beginSucceeds = true;
  uint16_t pixels[32][128]{};
  int calculated_refresh_rate = 60;
  explicit MatrixPanel_I2S_DMA(HUB75_I2S_CFG) {}
  bool begin() { return beginSucceeds; }
  void setBrightness8(uint8_t) {}
  uint16_t color565(int r,int g,int b) { return static_cast<uint16_t>(((r>>3)<<11)|((g>>2)<<5)|(b>>3)); }
  void drawPixel(int x,int y,uint16_t c) { pixels[y][x]=c; }
  void clearScreen() { for (auto& row:pixels) for(auto& p:row) p=0; }
  void flipDMABuffer() {}
};
