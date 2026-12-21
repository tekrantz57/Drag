#pragma once
#include <cstdint>
#include <string>
#define F(x) x
#define SERIAL_8N1 0
#ifdef _MSC_VER
#define strtok_r strtok_s
#endif
inline uint32_t testMillis = 0;
inline uint32_t millis() { return testMillis; }
struct FakeSerial {
  std::string output, input;
  void begin(int) {}
  void begin(int,int,int,int) {}
  void end() { input.clear(); }
  int space=127;
  int availableForWrite() { return space; }
  void write(const uint8_t* data, size_t length) {
    input.append(reinterpret_cast<const char*>(data),length);
  }
  int available() { return static_cast<int>(input.size()); }
  int read() {
    if (input.empty()) return -1;
    int value = input.front();
    input.erase(0,1);
    return value;
  }
  void println(const char* value) { output += std::string(value) + "\n"; }
};
inline FakeSerial Serial, Serial1;
