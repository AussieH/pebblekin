#pragma once
#include "Arduino.h"
struct Preferences {
  void begin(const char*, bool) {} void end() {}
  size_t putBytes(const char* k, const void* p, size_t n) { board.flash[k].assign((const uint8_t*)p, (const uint8_t*)p + n); return n; }
  size_t getBytes(const char* k, void* p, size_t max) { auto i = board.flash.find(k); if (i == board.flash.end() || i->second.size() > max) return 0; memcpy(p, i->second.data(), i->second.size()); return i->second.size(); }
  uint32_t getUInt(const char* k, uint32_t d) { uint32_t v = d; getBytes(k, &v, 4); return v; }
  void putUInt(const char* k, uint32_t v) { putBytes(k, &v, 4); }
};
