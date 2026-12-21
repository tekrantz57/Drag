#pragma once
#include "TreeState.h"
#include "PanelHardware.h"

namespace TreePanel {
// Compact 3x5 uppercase glyphs; four characters fit in a 16-pixel lane.
inline const char* glyph(char c) {
  switch (c) {
    case '0': return "111101101101111"; case '1': return "010110010010111";
    case '2': return "110001010100111"; case '3': return "110001010001110";
    case '4': return "101101111001001"; case '5': return "111100110001110";
    case '6': return "011100111101111"; case '7': return "111001010010010";
    case '8': return "111101111101111"; case '9': return "111101111001110";
    case 'A': return "010101111101101"; case 'D': return "110101101101110";
    case 'E': return "111100110100111"; case 'F': return "111100110100100";
    case 'G': return "011100101101011"; case 'I': return "111010010010111";
    case 'L': return "100100100100111"; case 'N': return "101111111111101";
    case 'O': return "111101101101111"; case 'P': return "110101110100100";
    case 'R': return "110101110101101"; case 'S': return "011100010001110";
    case 'T': return "111010010010010"; case 'U': return "101101101101111";
    case 'W': return "101101111111101"; case '-': return "000000111000000";
    case '.': return "000000000000010"; case ':': return "000010000010000";
    default: return "000000000000000";
  }
}
class Renderer {
 public:
  explicit Renderer(MatrixPanel_I2S_DMA& display) : display_(display) {}
  void pixel(int x, int y, uint16_t c) {
    if (x < 0 || x >= static_cast<int>(PanelCount * 32) || y < 0 || y >= 64) return;
    int px, py; physical(x, y, px, py); display_.drawPixel(px, py, c);
  }
  void rect(int x, int y, int w, int h, uint16_t c) {
    for (int yy = y; yy < y+h; ++yy) for (int xx = x; xx < x+w; ++xx) pixel(xx, yy, c);
  }
  void circle(int cx, int cy, int r, uint16_t c) {
    for (int y=-r; y<=r; ++y) for (int x=-r; x<=r; ++x)
      if (x*x+y*y <= r*r) pixel(cx+x, cy+y, c);
  }
  void text(int x, int y, const char* s, uint16_t c) {
    for (int i=0; s[i] && i<4; ++i) {
      const char* bits = glyph(s[i]);
      for (int row=0; row<5; ++row) for (int col=0; col<3; ++col)
        if (bits[row*3+col] == '1') pixel(x+i*4+col, y+row, c);
    }
  }
  void outcome(int x, const char* label, uint16_t color) {
    const int count = static_cast<int>(strlen(label));
    const int top = count == 4 ? 17 : (64 - (count * 10 + (count - 1) * 2)) / 2;
    for (int i=0; i<count; ++i) {
      const char* bits = glyph(label[i]);
      for (int row=0; row<5; ++row) for (int col=0; col<3; ++col)
        if (bits[row*3+col] == '1') rect(x+5+col*2,top+i*12+row*2,2,2,color);
    }
  }
  void draw(const State& state, int testPattern = -1, uint32_t nowMs = 0) {
    const uint16_t black = display_.color565(0,0,0), white = display_.color565(255,255,255);
    const uint16_t amber = display_.color565(255,100,0), red = display_.color565(255,0,0);
    const uint16_t green = display_.color565(0,255,0), blue = display_.color565(0,0,255);
    display_.clearScreen();
    if (testPattern >= 0) {
      if (testPattern < 3) rect(0,0,PanelCount*32,64, testPattern == 0 ? red : testPattern == 1 ? green : blue);
      else for (unsigned p=0; p<PanelCount; ++p) {
        const int x=p*32;
        if (testPattern == 3) { // asymmetric corner markers expose orientation
          rect(x,0,4,4,red); rect(x+28,0,4,4,green); rect(x,60,4,4,blue); rect(x+28,60,4,4,white);
          for (int y=0; y<64; ++y) pixel(x+15,y,white);
          char labels[] = {static_cast<char>('1'+p*2), '\0', static_cast<char>('2'+p*2), '\0'};
          text(x+2,8,labels,white); text(x+18,8,labels+2,white);
        } else { text(x,2,"GO",white); text(x+16,2,"FOUL",white); text(x,16,"WIN",white); text(x+16,16,"9.99",white); }
      }
      return;
    }
    for (unsigned i=0; i<LaneCount; ++i) {
      const Lane& lane=state.lane[i]; const int x=i*16;
      if (lane.testLights) {
        // Seven separate positions so even "all on" is unambiguous.
        for (unsigned bit=0; bit<7; ++bit)
          if (lane.testLights & (1U<<bit))
            circle(x+8,5+9*bit,4,bit<2 ? white : bit<5 ? amber : bit==5 ? green : red);
        continue;
      }
      if (lane.signal == Signal::Go || lane.signal == Signal::Foul) {
        rect(x,0,16,64,lane.signal == Signal::Go ? green : red);
        if (lane.signal == Signal::Foul && state.animations) {
          const uint32_t age = nowMs - lane.foulAtMs;
          if (age >= 500) {
            const uint16_t purple = display_.color565(96,0,128);
            for (int y=0; y<10; ++y) {
              rect(x+2+y,3+y,2,1,purple);
              rect(x+12-y,3+y,2,1,purple);
            }
          }
        }
        if (state.outcomeText) outcome(x,lane.signal == Signal::Go ? "GO" : "FOUL",black);
        if (lane.signal == Signal::Go && lane.win) {
          const int wave = state.animations ? (nowMs / 250) % 4 : 0;
          for (int col=0; col<12; ++col) {
            const int shift = ((col/3 + wave) % 4 < 2) ? 0 : 2;
            for (int row=0; row<8; ++row)
              pixel(x+2+col,3+row+shift,((col/3+row/2)%2) ? black : white);
          }
        }
      } else {
        if (state.laneNumbers) { char label[] = {static_cast<char>('1'+i), '\0'}; text(x+6,0,label,white); }
        if (lane.pre) circle(x+8,9,2,white);
        if (lane.stage) circle(x+8,14,2,white);
        const int which = lane.signal == Signal::Amber1 ? 0 : lane.signal == Signal::Amber2 ? 1 : lane.signal == Signal::Amber3 ? 2 : -1;
        if (which >= 0) circle(x+8, 24+which*15, 6, amber);
        if (lane.signal == Signal::Pro)
          for (int light=0; light<3; ++light) circle(x+8,24+light*15,6,amber);
        if (lane.signal == Signal::Idle && lane.idle[0] && !(state.timing && lane.rt[0])) text(x+1,56,lane.idle,white);
      }
      const uint16_t ink = lane.signal == Signal::Go || lane.signal == Signal::Foul ? black : white;
      const bool showAnnotations = lane.signal == Signal::Idle || lane.signal == Signal::Go || lane.signal == Signal::Foul;
      const bool largeOutcome = state.outcomeText && (lane.signal == Signal::Go || lane.signal == Signal::Foul);
      if (showAnnotations && !largeOutcome && lane.signal != Signal::Foul && lane.win) text(x+2,43,"WIN",ink);
      if (showAnnotations && !largeOutcome && state.timing && lane.rt[0]) { text(x+1,49,"RT",ink); text(x+1,55,lane.rt,ink); }
      if (showAnnotations && !largeOutcome && state.timing && lane.et[0]) { text(x+1,17,"ET",ink); text(x+1,23,lane.et,ink); }
    }
  }
 private: MatrixPanel_I2S_DMA& display_;
};
}
