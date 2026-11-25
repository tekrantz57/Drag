#pragma once
#include <cstdint>
#include <string>
#define F(x) x
#ifdef _MSC_VER
#define strtok_r strtok_s
#endif
inline uint32_t testMillis = 0;
inline uint32_t millis() { return testMillis; }
struct FakeSerial {
  std::string output;
  void begin(int) {}
  int available() { return 0; }
  int read() { return -1; }
  void println(const char* value) { output += std::string(value) + "\n"; }
};
inline FakeSerial Serial;
