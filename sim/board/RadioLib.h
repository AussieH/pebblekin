#pragma once
#include "Arduino.h"
#define RADIOLIB_ERR_NONE 0
#define RADIOLIB_ERR_CRC_MISMATCH -7
struct Module { Module(int, int, int, int) {} };
struct SX1262 {
  SX1262(Module*) {}
  int begin(float f, float w, int sf, int, int sync, int dbm, int, float, bool) { board.dbm = dbm; board.radioStarts++; board.mhz = f; board.khz = w; board.sf = sf; board.sync = sync; return 0; }
  int setRxBoostedGainMode(bool) { return 0; }
  int setDio2AsRfSwitch(bool) { return 0; } void setPacketReceivedAction(void (*f)()) { board.heard = f; } void clearPacketReceivedAction() { board.heard = nullptr; }
  int startReceive() { return 0; } int sleep() { return 0; } float getRSSI(bool = true) { return -110; } int getPacketLength() { return (int)board.air.size(); }
  int readData(uint8_t* p, int n) { memcpy(p, board.air.data(), n); return 0; } int transmit(uint8_t*, int) { board.ms += 100; board.sent++; return 0; }
};
