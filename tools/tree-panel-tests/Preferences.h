#pragma once
#include <cassert>
#include <cstring>

struct Preferences {
  inline static bool due=false, writable=true;
  inline static unsigned writes=0;
  bool begin(const char* name, bool) { return !strcmp(name,"drag-tree"); }
  bool getBool(const char* key, bool fallback) {
    return !strcmp(key,"due") ? due : fallback;
  }
  unsigned putBool(const char* key, bool value) {
    assert(!strcmp(key,"due"));
    if (!writable) return 0;
    ++writes;
    due=value;
    return 1;
  }
  void end() {}
};
