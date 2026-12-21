#pragma once
#include <stdint.h>
#include <string.h>

// One-way panel link. Only complete light snapshots cross the UART; no clocks
// or race decisions come back from the display.
class PanelMirror {
 public:
  enum Mode : uint8_t { Off, Race, Lamps };

  void start(Mode mode) {
    wanted = mode;
    opening = mode != Off;
  }

  template<class Port>
  void service(Port& port, uint32_t now, const uint8_t* lights) {
    if (!opening && current==Off) return;
    if (!opening && wanted==current && !first && now-lastSent<50 &&
        !memcmp(previous,lights,4)) return;
    // Leave the latest state pending instead of waiting for transmit space.
    if (port.availableForWrite()<22) return;
    if (opening) {
      if (++session==0) ++session;
      sequence=0;
      current=wanted;
      send(port,current==Lamps ? 'B':'S',nullptr);
      opening=false;
      first=true;
    } else if (wanted==Off) {
      ++sequence;
      send(port,'X',nullptr);
      current=Off;
    } else {
      ++sequence;
      send(port,current==Lamps ? 'T':'D',lights);
      memcpy(previous,lights,4);
      lastSent=now;
      first=false;
    }
  }

 private:
  Mode current=Off, wanted=Off;
  bool opening=false, first=false;
  uint16_t session=0, sequence=0;
  uint32_t lastSent=0;
  uint8_t previous[4]={};

  template<class Port>
  void send(Port& port, char op, const uint8_t* lights) {
    const char hex[]="0123456789ABCDEF";
    uint8_t frame[22]={'!','1',static_cast<uint8_t>(op)};
    for (unsigned i=0; i<8; ++i) {
      const uint8_t b=i==0 ? session>>8 : i==1 ? session :
                      i==2 ? sequence>>8 : i==3 ? sequence : lights ? lights[i-4] : 0;
      frame[3+i*2]=hex[b>>4];
      frame[4+i*2]=hex[b&15];
    }
    uint8_t crc=0;
    for (unsigned i=0; i<19; ++i) {
      crc^=frame[i];
      for (int bit=0; bit<8; ++bit)
        crc=static_cast<uint8_t>((crc<<1)^((crc&128) ? 7 : 0));
    }
    frame[19]=hex[crc>>4];
    frame[20]=hex[crc&15];
    frame[21]='\n';
    port.write(frame,sizeof(frame));
  }
};
