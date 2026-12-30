// Runs the real src/main.cpp against a pretend board: sleep, wake, power loss, serial commands.
#include "Arduino.h"
#include "SPI.h"
#include "Wire.h"
#include "esp_sleep.h"
#include "soc/usb_serial_jtag_struct.h"
Board board; FakeSerial Serial; FakeSPI SPI; FakeWire Wire; Frames USB_SERIAL_JTAG; esp_sleep_wakeup_cause_t wakeCause; uint64_t wakeTimer;
#include "../src/main.cpp"
#include <new>
static int fails = 0;
#define CHECK(c) do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

// Normal memory is lost when the chip sleeps; the RTC copy, the clock and flash are not.
static uint64_t start(esp_sleep_wakeup_cause_t why) {
  wakeCause = why; wakeTimer = 0; board.boot = (uint32_t)board.ms; board.oled = false; board.blinks = 0;
  game.~Game(); new (&game) Game(); screenOn = swallow = radioUp = false; lastInput = lastFrame = lastBat = lastBlink = 0;
  try { setup(); } catch (Slept& s) { return s.timerUs; }
  return 0;
}
static bool spin(int ms, uint64_t* timer = nullptr) {        // false once it has gone to sleep
  try { for (int64_t end = board.ms + ms; board.ms < end;) loop(); } catch (Slept& s) { if (timer) *timer = s.timerUs; return false; }
  return true;
}
static void press(int ms) { board.button = true; spin(ms); board.button = false; spin(150); }

int main() {
  uint64_t t = 0; board.ms = 5000;
  memset((void*)&rtcSave, 0xA5, sizeof rtcSave); rtcSeen = 123456789;       // power-on garbage
  start(ESP_SLEEP_WAKEUP_UNDEFINED); CHECK(board.oled && game.screen == SC_TITLE);
  spin(600); press(80); CHECK(game.screen == SC_CLOCK); for (int i = 0; i < 4; i++) press(600); CHECK(game.screen == SC_HOME);
  CHECK(board.contrast == 0x9F);
  game.s.stage = ST_CHILD; game.s.species = SP_QUIBBLE; game.s.hunger = game.s.mood = 4; game.s.clockMin = 600; game.s.wins = 7;
  uint32_t age = game.s.ageMin; int64_t from = board.ms;
  CHECK(!spin(40000, &t)); CHECK(!board.oled); CHECK(t == 300000000ull);     // dark after 30 s, checks every 5 minutes
  int naps = 0;
  for (; naps < 24; naps++) { board.ms += t / 1000; t = start(ESP_SLEEP_WAKEUP_TIMER); CHECK(t); CHECK(!board.oled); if (!t) break; }
  board.ms += 1000; board.button = true; CHECK(!start(ESP_SLEEP_WAKEUP_EXT0)); board.button = false;
  int real = (int)((board.ms - from) / 60000), aged = (int)(game.s.ageMin - age);
  printf("two hours asleep: %d real minutes, pet aged %d, clock %02d:%02d\n", real, aged, game.s.clockMin / 60, game.s.clockMin % 60);
  CHECK(abs(real - aged) <= 1); CHECK(game.screen == SC_HOME); CHECK(board.oled); CHECK(game.s.clockMin == 600 + aged);  // no asking for the time
  CHECK(game.s.wins == 7 && game.album.coats[SP_QUIBBLE]);
  game.s.hunger = 0; game.s.hungerT = 0; spin(500); game.goHome();
  try { deepSleep(); } catch (Slept& s) { t = s.timerUs; } CHECK(t == 30000000ull);   // calling: looks in twice a minute
  board.ms += 30000; start(ESP_SLEEP_WAKEUP_TIMER); CHECK(board.blinks == 2);
  for (int i = 1; i <= 60; i++) { Peer p = {(uint32_t)i, 0, SP_NIB, 5, -50, 0, 0, 7}; game.remember(p, 0); }
  // unplugged battery: RTC memory and clock are gone, flash is not
  for (int i = 0; i < 30; i++) game.s.snacks = 4;
  game.earn(TR_BOSS); game.record(SP_CRAGTAIL, CT_FROST); game.s.hunger = 3; game.dirty = true; try { deepSleep(); } catch (Slept&) {}
  memset((void*)&rtcSave, 0x5A, sizeof rtcSave); board.ms = 900;
  start(ESP_SLEEP_WAKEUP_UNDEFINED); CHECK(game.screen == SC_CLOCK); CHECK(game.s.wins == 7 && game.s.species == SP_QUIBBLE);
  CHECK((game.prof.trophies >> TR_BOSS & 1) && game.album.coats[SP_CRAGTAIL]); CHECK(game.friendN == 60 && game.friends[0].id == 60);
  // backup and restore over USB, which also keeps it awake
  board.usb = true; for (int i = 0; i < 4; i++) press(600); CHECK(game.screen == SC_HOME); 
#ifndef HELTEC_V3                                     // a V3 cannot see the computer, so it sleeps as usual
  CHECK(spin(70000)); CHECK(!board.oled);
#endif
 
  board.out.clear(); board.in = "backup\r\n"; spin(100); std::string code = board.out.substr(0, board.out.find('\n')); CHECK(code.rfind("PBK-", 0) == 0);
  game.s.wins = 99; game.friendN = 0; board.in = "restore " + code.substr(0, 200) + "\n"; spin(100); CHECK(game.s.wins == 99);
  board.in = "restore " + code + "\n"; spin(100); CHECK(game.s.wins == 7 && game.friendN == 60); CHECK(board.out.find("Restored.") != std::string::npos);
  board.in = std::string(5000, 'x') + "\nhello\n"; spin(100); CHECK(board.out.find("Commands:") != std::string::npos);
  game.prof.bright = 2; press(80); spin(200); CHECK(board.oled && board.contrast == 0x10);
  CHECK(board.radioStarts == 0); game.openMeet(); spin(500); CHECK(board.radioStarts == 1 && radioUp); game.goHome(); spin(100); CHECK(!radioUp);
  // MeshCore: tuned to its channel, hears messages with the screen dark, and never transmits
  board.ms += 6 * 3600000; spin(1500);                // loop() keeps its own clock, which a real power loss would have reset
  board.usb = false; board.sent = 0; game.s.loot = game.s.meshN = game.s.meshRest = 0; game.s.toys = 0; game.s.asleep = 0; game.s.clockMin = 600; game.s.hunger = game.s.mood = 4; game.s.sick = game.s.mess = 0;
  auto side = [](bool t) { for (int i = 0; i < 400 && game.tastic != t; i++) spin(100); CHECK(game.tastic == t); };
  auto mesh = [&](uint8_t id, uint8_t head) { side(false); board.air.assign(40, id); board.air[0] = head; board.air[1] = 0; if (board.heard) board.heard(); };
  game.openMeet(); spin(200); waiting = true; game.goHome(); game.startListen(); spin(300); CHECK(radioUp && radioMesh && !waiting); int before = board.sent;
  CHECK(board.mhz > 910.52f && board.mhz < 910.53f && board.khz == 62.5f && board.sf == 7 && board.sync == 0x12);
  mesh(1, 4 << 2 | 1); spin(100); CHECK(!game.heardN); CHECK(spin(40000)); CHECK(!board.oled && game.meshOn() && radioUp);   // dark, still awake
  mesh(2, 5 << 2 | 1); spin(100); CHECK(game.heardN == 1 && game.s.meshN == 1 && game.s.loot); board.blinks = 0; spin(31000); CHECK(board.blinks >= 2 && !board.oled);
  // Meshtastic, in its turn
  side(true); CHECK(board.mhz == 906.875f && board.khz == 250 && board.sf == 11 && board.sync == 0x2B); int64_t turn = board.ms; int n0 = game.heardN;
  board.air.assign(30, 9); board.heard(); spin(100); CHECK(game.heardN == n0 + 1); board.air[12] = 77; board.heard(); spin(100); CHECK(game.heardN == n0 + 1);   // the same packet from a relay
  side(false); CHECK(board.ms - turn > 14000 && board.ms - turn < 16500 && board.sf == 7); game.heardN = n0;
  press(80); CHECK(board.oled && game.meshOn()); spin(12000); CHECK(!game.s.loot && game.screen == SC_LISTEN);
  for (int i = 0; i < 40; i++) { mesh(3 + i, (i % 2 ? 2 : 5) << 2 | 1); spin(500); } CHECK(game.s.meshN == 1 && game.heardN == 41); CHECK(board.sent == before);
  bool awake = true; int m = 0; for (; m < 200 && awake; m++) awake = spin(60000); printf("mesh listening stops after %d minutes, %d packets sent\n", m, board.sent - before); CHECK(!awake && m > 110 && m < 130 && !radioUp && board.sent == before);
  start(ESP_SLEEP_WAKEUP_EXT0); game.startListen(); spin(200); game.goHome(); spin(100); CHECK(!radioUp); game.openMeet(); spin(4000); CHECK(board.mhz == 917.0f && board.sync == 0x6D && board.sent > before);
#ifdef HELTEC_V3
  CHECK(board.femWrites == 0 && board.dbm == 14);     // those pins do other jobs on a V3
#else
  CHECK(board.femWrites && board.dbm == 5);
#endif
  printf("board: %s\n", fails ? "FAILED" : "ok"); return fails != 0;
}
