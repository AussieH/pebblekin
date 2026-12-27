#pragma once
#include "Arduino.h"
#define RADIOLIB_ERR_NONE 0
#define RADIOLIB_ERR_CRC_MISMATCH -7
struct Module { Module(int, int, int, int) {} };
struct SX1262 {
  SX1262(Module*) {}
  int begin(float, float, int, int, int, int, int, float, bool) { board.radioStarts++; return 0; }
  int setDio2AsRfSwitch(bool) { return 0; } void setPacketReceivedAction(void (*)()) {} void clearPacketReceivedAction() {}
  int startReceive() { return 0; } int sleep() { return 0; } float getRSSI(bool = true) { return -110; } int getPacketLength() { return 0; }
  int readData(uint8_t*, int) { return 0; } int transmit(uint8_t*, int) { board.ms += 100; return 0; }
};
