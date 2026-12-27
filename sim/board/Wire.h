#pragma once
#include "Arduino.h"
struct FakeWire {
  std::vector<uint8_t> b;
  void begin(int, int, int) {} void end() {} void beginTransmission(int) { b.clear(); }
  void write(uint8_t v) { b.push_back(v); } void write(const uint8_t* p, size_t n) { b.insert(b.end(), p, p + n); }
  int endTransmission() { if (b.size() == 2 && !b[0]) { if (b[1] == 0xAF) board.oled = true; if (b[1] == 0xAE) board.oled = false; } if (b.size() == 3 && !b[0] && b[1] == 0x81) board.contrast = b[2]; return 0; }
};
extern FakeWire Wire;
