// A pretend Heltec V4, just enough to run src/main.cpp on a computer.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <map>
#include <string>
#include <vector>
#define IRAM_ATTR
#define RTC_NOINIT_ATTR
enum { LOW, HIGH, INPUT, OUTPUT, INPUT_PULLUP, ADC_2_5db, MSBFIRST, SPI_MODE0 };
struct Board { int64_t ms = 0; uint32_t boot = 0; bool button = false, usb = false, oled = false; int blinks = 0, radioStarts = 0, sent = 0, sync = 0, sf = 0, dbm = 0, femWrites = 0; float mhz = 0, khz = 0; void (*heard)() = nullptr; std::vector<uint8_t> air; uint8_t contrast = 0; std::string in, out; std::map<std::string, std::vector<uint8_t>> flash; };
extern Board board;
struct Slept { uint64_t timerUs; };
inline int fakeTime(timeval* t, void*) { t->tv_sec = board.ms / 1000; t->tv_usec = board.ms % 1000 * 1000; return 0; }
#define gettimeofday fakeTime
#define strcasecmp _stricmp
#define strncasecmp _strnicmp
inline uint32_t millis() { return (uint32_t)(board.ms - board.boot); }
inline void delay(int n) { board.ms += n; }
inline void pinMode(int, int) {}
inline void digitalWrite(int pin, int v) { if (pin == 35 && v) board.blinks++; if (pin == 7 || pin == 2 || pin == 5 || pin == 46) board.femWrites++; }
inline int digitalRead(int pin) { return pin == 0 ? !board.button : 0; }
inline void analogSetPinAttenuation(int, int) {}
inline uint32_t analogReadMilliVolts(int) { return 800; }
inline uint32_t esp_random() { return rand() * 32768u + rand(); }
struct FakeSerial {
  void begin(int) {} void setRxBufferSize(int) {}
  int available() { return (int)board.in.size(); }
  int read() { char c = board.in[0]; board.in.erase(0, 1); return c; }
  void println(const char* t) { board.out += t; board.out += "\n"; }
  template <class... A> void printf(const char*, A...) {}
};
extern FakeSerial Serial;
