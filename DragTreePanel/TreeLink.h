#pragma once
#include "TreeState.h"

namespace TreePanel {
// Bench protocol 1: !1 + operation + session + sequence + four masks + CRC-8.
inline uint8_t linkCrc(const char* data, unsigned length) {
  uint8_t crc = 0;
  while (length--) {
    crc ^= *data++;
    for (int bit=0; bit<8; ++bit)
      crc = static_cast<uint8_t>((crc << 1) ^ ((crc & 0x80) ? 0x07 : 0));
  }
  return crc;
}

class TreeLink {
  uint16_t session = 0, sequence = 0;
  uint32_t receivedAt = 0;
  bool active = false, lampTest = false;

  static bool newer(uint16_t next, uint16_t last) {
    const uint16_t delta = static_cast<uint16_t>(next-last);
    return delta && delta < 0x8000;
  }
 public:
  State display;
  TreeLink() { display.animations = display.outcomeText = false; }
  bool synced() const { return active; }
  void stop() { active = false; display.reset(); }
  void tick(uint32_t now) {
    if (active && now-receivedAt >= 150) stop();
  }
  bool receive(const char* frame, uint32_t now) {
    tick(now);
    if (strlen(frame)!=21 || frame[0]!='!' || frame[1]!='1') return false;
    uint8_t bytes[9] = {};
    for (unsigned i=0; i<18; ++i) {
      const char c = frame[3+i];
      if (!((c>='0' && c<='9') || (c>='A' && c<='F'))) return false;
      bytes[i/2] = (bytes[i/2]<<4) | (c<='9' ? c-'0' : c-'A'+10);
    }
    if (linkCrc(frame,19)!=bytes[8]) return false;
    const uint16_t id = (bytes[0]<<8) | bytes[1], seq = (bytes[2]<<8) | bytes[3];
    const uint8_t* lamps = bytes+4;
    const bool blank = !(lamps[0] | lamps[1] | lamps[2] | lamps[3]);
    if (frame[2]=='S' || frame[2]=='B') {
      if (!blank || !id || seq || (session && !newer(id,session))) return false;
      display.reset();
      lampTest=frame[2]=='B';
      session=id; sequence=0; active=true; receivedAt=now;
      return true;
    }
    if (!active || id!=session || !newer(seq,sequence)) return false;
    if (frame[2]=='X' && blank) { stop(); return true; }
    if (PanelCount==1 && (lamps[1] || lamps[2])) return false;
    if (lampTest) {
      if (frame[2]!='T' || ((lamps[0]|lamps[1]|lamps[2]|lamps[3])&128)) return false;
      for (unsigned i=0; i<LaneCount; ++i) {
        const uint8_t mask=lamps[PanelCount==1 ? i*3 : i];
        if (mask!=display.lane[i].testLights) display.dirty=true;
        display.lane[i].testLights=mask;
      }
      sequence=seq; receivedAt=now;
      return true;
    }
    if (frame[2]!='D') return false;

    // Validate the entire snapshot before changing either side of the panel.
    Signal signals[LaneCount];
    for (unsigned i=0; i<LaneCount; ++i) {
      const uint8_t mask = lamps[PanelCount==1 ? i*3 : i];
      switch (mask & 0xfc) {
        case 0: signals[i]=Signal::Idle; break;
        case 4: signals[i]=Signal::Amber1; break;
        case 8: signals[i]=Signal::Amber2; break;
        case 16: signals[i]=Signal::Amber3; break;
        case 28: signals[i]=Signal::Pro; break;
        case 32: signals[i]=Signal::Go; break;
        case 64: signals[i]=Signal::Foul; break;
        default: return false;
      }
      if (display.lane[i].signal==Signal::Foul && signals[i]!=Signal::Foul) return false;
    }
    for (unsigned i=0; i<LaneCount; ++i) {
      const uint8_t mask = lamps[PanelCount==1 ? i*3 : i];
      Lane& lane = display.lane[i];
      const bool pre = mask&1, stage = mask&2;
      if (lane.pre!=pre || lane.stage!=stage) display.dirty=true;
      lane.pre=pre; lane.stage=stage;
      display.setSignal(i,signals[i],now);
    }
    sequence=seq; receivedAt=now;
    return true;
  }
};
}
