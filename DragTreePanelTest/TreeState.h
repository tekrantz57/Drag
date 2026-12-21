#pragma once
#include <stdint.h>
#include <string.h>

#ifndef DRAG_TREE_PANEL_COUNT
#define DRAG_TREE_PANEL_COUNT 1
#endif
static_assert(DRAG_TREE_PANEL_COUNT == 1 || DRAG_TREE_PANEL_COUNT == 2, "Select one or two panels");

namespace TreePanel {
constexpr unsigned PanelCount = DRAG_TREE_PANEL_COUNT;
constexpr unsigned LaneCount = PanelCount * 2;
enum class Signal : uint8_t { Idle, Amber1, Amber2, Amber3, Go, Foul, Pro };
struct Lane {
  uint8_t testLights = 0;
  bool pre = false, stage = false, win = false;
  Signal signal = Signal::Idle;
  char rt[5] = {}, et[5] = {}, idle[5] = {};
  uint32_t foulAtMs = 0;
  bool foulStampDisplayed = false;
};
struct State {
  Lane lane[LaneCount];
  bool laneNumbers = false, outcomeText = true, timing = false, animations = true;
  bool dirty = true;
  bool foulLatched() const { for (const auto& item : lane) if (item.signal == Signal::Foul) return true; return false; }
  bool setSignal(unsigned n, Signal value, uint32_t nowMs = 0) {
    if (n >= LaneCount || (lane[n].signal == Signal::Foul && value != Signal::Foul)) return false;
    if (lane[n].signal != value) {
      lane[n].signal = value;
      if (value == Signal::Foul) { lane[n].foulAtMs = nowMs; lane[n].foulStampDisplayed = false; }
      dirty = true;
    }
    return true;
  }
  void clear(unsigned n) { if (n < LaneCount) { lane[n] = Lane{}; dirty = true; } }
  void reset() { for (unsigned n=0; n<LaneCount; ++n) clear(n); }
};

// Each logical 32x64 portrait panel occupies 64x32 in the horizontal chain.
inline void physical(int x, int y, int& px, int& py) { px = (x / 32) * 64 + 63 - y; py = x % 32; }
}
