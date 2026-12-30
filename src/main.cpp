// Heltec WiFi LoRa 32 V4 and V3 layer: OLED, PRG button, LED, battery, sleep and saves.
#include <Arduino.h>
#include <Preferences.h>
#include <RadioLib.h>
#include <SPI.h>
#include <Wire.h>
#include <driver/gpio.h>
#include <driver/rtc_io.h>
#include <esp_sleep.h>
#include <soc/usb_serial_jtag_struct.h>
#include <sys/time.h>
#include "game.h"

// Pins for the standard V4. Override with -D in platformio.ini for another variant.
#ifndef PIN_VEXT
#define PIN_VEXT 36      // low = OLED powered
#endif
#ifndef PIN_LED
#define PIN_LED 35
#endif
#ifndef PIN_BAT_CTRL
#define PIN_BAT_CTRL 37  // battery divider switch
#endif
constexpr int PIN_BTN = 0, PIN_SDA = 17, PIN_SCL = 18, PIN_OLED_RST = 21, PIN_BAT = 1;
constexpr int LORA_NSS = 8, LORA_SCK = 9, LORA_MOSI = 10, LORA_MISO = 11, LORA_RST = 12, LORA_BUSY = 13;
constexpr int LORA_DIO1 = 14;
constexpr int FEM_POWER = 7, FEM_ENABLE = 2, FEM_RX_TX = 5, FEM_PA = 46;
// Sharing the 902-928 MHz band politely (US/Canada). 917.0 is 1.5 MHz clear of every default
// Meshtastic and MeshCore channel; run tools/channel_plan.py before changing it.
constexpr float FREQ_MHZ = 917.0, WIDTH_KHZ = 500.0;
constexpr uint8_t SYNC_WORD = 0x6D;                  // not Meshtastic 0x2B, MeshCore 0x12 or LoRaWAN 0x34
#ifdef HELTEC_V3
constexpr bool HAS_FEM = false;                      // no amplifier, so the chip does the work itself
constexpr int CHIP_DBM = 14;
#else
constexpr bool HAS_FEM = true;
constexpr int CHIP_DBM = 5;                          // the amplifier may add about 11 dB on V4.3 boards
#endif
constexpr float BUSY_DBM = -85;                      // anything louder than this means wait
// MeshCore's US/Canada settings and Meshtastic's US default, LongFast. For listening only: nothing is ever sent here.
constexpr float MESH_MHZ = 910.525, MESH_KHZ = 62.5;
constexpr uint8_t MESH_SF = 7, MESH_SYNC = 0x12;
constexpr float TASTIC_MHZ = 906.875, TASTIC_KHZ = 250;
constexpr uint8_t TASTIC_SF = 11, TASTIC_SYNC = 0x2B;
constexpr uint32_t MESH_TURN_MS = 15000;             // the radio hears one at a time, so they take turns
constexpr uint8_t OLED_ADDR = 0x3C;
constexpr uint32_t CHECK_S = 300, CALL_S = 30;       // timer wake-ups: content / needs you

static Game game;
static Preferences prefs;
RTC_NOINIT_ATTR static Save rtcSave;                 // survives deep sleep and the reset button
RTC_NOINIT_ATTR static int64_t rtcSeen;              // clock time already given to the game

static uint8_t shown[1024];
static bool screenOn = false, swallow = false;
static uint32_t lastInput = 0, lastFrame = 0, lastBat = 0, lastBlink = 0;

static int64_t nowMs() { timeval t; gettimeofday(&t, nullptr); return (int64_t)t.tv_sec * 1000 + t.tv_usec / 1000; }

// ---- OLED (SSD1315, same commands as SSD1306)
static void oledCmd(const uint8_t* c, size_t n) {
  Wire.beginTransmission(OLED_ADDR); Wire.write((uint8_t)0x00); Wire.write(c, n); Wire.endTransmission();
}
static void oledPush(bool all) {
  for (int p = 0; p < 8; p++) {
    const uint8_t* row = game.fb + p * 128;
    if (!all && !memcmp(row, shown + p * 128, 128)) continue;  // only send what changed
    const uint8_t at[] = {(uint8_t)(0xB0 | p), 0x00, 0x10};
    oledCmd(at, sizeof at);
    for (int x = 0; x < 128; x += 32) {
      Wire.beginTransmission(OLED_ADDR); Wire.write((uint8_t)0x40); Wire.write(row + x, 32); Wire.endTransmission();
    }
    memcpy(shown + p * 128, row, 128);
  }
}
static void oledOn() {
  pinMode(PIN_VEXT, OUTPUT); digitalWrite(PIN_VEXT, LOW);
  gpio_hold_dis((gpio_num_t)PIN_VEXT);
  delay(50);
  pinMode(PIN_OLED_RST, OUTPUT);
  digitalWrite(PIN_OLED_RST, LOW); delay(10); digitalWrite(PIN_OLED_RST, HIGH); delay(20);
  Wire.begin(PIN_SDA, PIN_SCL, 400000);
  static const uint8_t init[] = {0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00, 0x40, 0x8D, 0x14, 0x20, 0x02,
                                 0xA1, 0xC8, 0xDA, 0x12, 0x81, 0x9F, 0xD9, 0xF1, 0xDB, 0x40, 0xA4, 0xA6};
  oledCmd(init, sizeof init);
  game.render(); oledPush(true);
  const uint8_t on = 0xAF; oledCmd(&on, 1);
  screenOn = true; lastInput = lastFrame = millis();
}
static void oledOff() {
  const uint8_t off = 0xAE; oledCmd(&off, 1);
  Wire.end();
  digitalWrite(PIN_VEXT, HIGH); screenOn = false;
}

// ---- small jobs
static void readBattery() {
  int on = HIGH;
#ifdef HELTEC_V3
  pinMode(PIN_BAT_CTRL, INPUT); delay(1); on = !digitalRead(PIN_BAT_CTRL);  // V3.2 turned this switch around; at rest it is off
#endif
  pinMode(PIN_BAT_CTRL, OUTPUT); digitalWrite(PIN_BAT_CTRL, on); delay(5);
  analogSetPinAttenuation(PIN_BAT, ADC_2_5db);
  uint32_t mv = 0;
  for (int i = 0; i < 8; i++) mv += analogReadMilliVolts(PIN_BAT);
  digitalWrite(PIN_BAT_CTRL, !on);
  int v = mv / 8 * 49 / 10;                          // 4.9 : 1 divider
  static const int curve[][2] = {{3300, 0}, {3600, 10}, {3700, 25}, {3800, 50}, {3950, 75}, {4150, 100}};
  if (v < 2800) { game.battery = -1; return; }
  if (v <= curve[0][0]) { game.battery = 0; return; }
  game.battery = 100;
  for (int i = 1; i < 6; i++) if (v < curve[i][0]) {
    game.battery = curve[i-1][1] + (v - curve[i-1][0]) * (curve[i][1] - curve[i-1][1]) / (curve[i][0] - curve[i-1][0]);
    break;
  }
  lastBat = millis();
}

// After power-up, put the radio to sleep and leave its amplifier off until it is wanted.
static void radioSleep() {
  if (HAS_FEM) { pinMode(FEM_POWER, OUTPUT); digitalWrite(FEM_POWER, LOW); pinMode(FEM_ENABLE, OUTPUT); digitalWrite(FEM_ENABLE, LOW); }
  pinMode(LORA_NSS, OUTPUT); digitalWrite(LORA_NSS, HIGH);
  gpio_hold_dis((gpio_num_t)LORA_NSS);
  pinMode(LORA_BUSY, INPUT);
  pinMode(LORA_RST, OUTPUT); digitalWrite(LORA_RST, LOW); delay(2); pinMode(LORA_RST, INPUT_PULLUP);
  uint32_t t = millis(); delay(5);
  while (digitalRead(LORA_BUSY) && millis() - t < 100) delay(1);
  SPI.begin(LORA_SCK, LORA_MISO, LORA_MOSI, -1);
  SPI.beginTransaction(SPISettings(2000000, MSBFIRST, SPI_MODE0));
  digitalWrite(LORA_NSS, LOW); SPI.transfer(0x84); SPI.transfer(0x00); digitalWrite(LORA_NSS, HIGH);
  SPI.endTransaction(); SPI.end();
  gpio_hold_en((gpio_num_t)LORA_NSS);                // a low NSS would wake it again
  if (HAS_FEM) { gpio_hold_en((gpio_num_t)FEM_POWER); gpio_hold_en((gpio_num_t)FEM_ENABLE); }
}

static SX1262 radio = new Module(LORA_NSS, LORA_DIO1, LORA_RST, LORA_BUSY);
static volatile bool radioEvent = false;
static bool radioUp = false, radioMesh = false;      // radioMesh: tuned to a mesh, receive only
static uint8_t wait[PACKET]; static bool waiting = false;  // a packet for another Pebblekin, held until the channel is clear
static void IRAM_ATTR onRadio() { radioEvent = true; }
static uint32_t turnAt = 0;

static void radioTune() {
  int e;
  if (!radioMesh) e = radio.begin(FREQ_MHZ, WIDTH_KHZ, 10, 5, SYNC_WORD, CHIP_DBM, 12, 1.8, false);
  else if (game.tastic) e = radio.begin(TASTIC_MHZ, TASTIC_KHZ, TASTIC_SF, 5, TASTIC_SYNC, -9, 16, 1.8, false);
  else e = radio.begin(MESH_MHZ, MESH_KHZ, MESH_SF, 5, MESH_SYNC, -9, 32, 1.8, false);
  if (e == RADIOLIB_ERR_NONE && radioMesh) e = radio.setRxBoostedGainMode(true);
  if (e == RADIOLIB_ERR_NONE) e = radio.setDio2AsRfSwitch(true);
  if (e == RADIOLIB_ERR_NONE) { radio.setPacketReceivedAction(onRadio); radioEvent = false; e = radio.startReceive(); }
  if (e != RADIOLIB_ERR_NONE) { game.radioOk = false; Serial.printf("radio error %d\n", e); }
  turnAt = millis();
}

static void radioStart() {
  digitalWrite(LORA_NSS, HIGH); gpio_hold_dis((gpio_num_t)LORA_NSS);
  if (HAS_FEM) {
    digitalWrite(FEM_POWER, HIGH); digitalWrite(FEM_ENABLE, HIGH);
    gpio_hold_dis((gpio_num_t)FEM_POWER); gpio_hold_dis((gpio_num_t)FEM_ENABLE);
    pinMode(FEM_POWER, OUTPUT); pinMode(FEM_ENABLE, OUTPUT);
    pinMode(FEM_RX_TX, OUTPUT); digitalWrite(FEM_RX_TX, LOW);  // V4.3: low receives, high transmits
    pinMode(FEM_PA, OUTPUT); digitalWrite(FEM_PA, LOW);        // V4.2: amplifier bypassed, plenty for this
  }
  delay(2);
  SPI.begin(LORA_SCK, LORA_MISO, LORA_MOSI, -1);
  waiting = false; radioMesh = game.meshOn();
  radioTune();
  radioUp = true;
}
static void radioStop() {
  radio.clearPacketReceivedAction(); radio.sleep(); SPI.end();
  digitalWrite(LORA_NSS, HIGH); gpio_hold_en((gpio_num_t)LORA_NSS);
  if (HAS_FEM) {
    digitalWrite(FEM_RX_TX, LOW); digitalWrite(FEM_ENABLE, LOW); digitalWrite(FEM_POWER, LOW);
    gpio_hold_en((gpio_num_t)FEM_POWER); gpio_hold_en((gpio_num_t)FEM_ENABLE);
  }
  radioUp = waiting = false;
}
// Listen first: several quick looks at the channel, so short gaps are not mistaken for silence.
static bool channelClear() {
  for (int i = 0; i < 5; i++) { if (radio.getRSSI(false) > BUSY_DBM) return false; delay(1); }
  return !radioEvent;
}

// Hearing a mesh: read, look, forget. There is no way to send from here.
static void meshWork() {
  if (!radioEvent) {
    if (millis() - turnAt > MESH_TURN_MS) { game.tastic = !game.tastic; radioTune(); }
    return;
  }
  radioEvent = false;
  static uint8_t m[256];
  size_t n = radio.getPacketLength();
  if (n && n < sizeof m && radio.readData(m, n) == RADIOLIB_ERR_NONE) { if (game.tastic) game.gotTastic(m, n); else game.gotMesh(m, n); }
  memset(m, 0, sizeof m);
  radio.startReceive();
}

static void radioWork() {
  bool want = game.radioOn() || game.meshOn();
  if (radioUp && (!want || radioMesh != game.meshOn())) radioStop();
  if (want && !radioUp) radioStart();
  if (!radioUp || !game.radioOk) return;
  if (radioMesh) { meshWork(); return; }
  uint8_t p[PACKET];
  if (radioEvent) {
    radioEvent = false;
    int n = radio.getPacketLength(), e = n == PACKET ? radio.readData(p, PACKET) : RADIOLIB_ERR_CRC_MISMATCH;
    if (e == RADIOLIB_ERR_NONE) game.gotPacket(p, n, (int)radio.getRSSI());
    radio.startReceive();
  }
  static uint32_t since = 0, nextTry = 0;
  if (game.takePacket(p)) { memcpy(wait, p, PACKET); waiting = true; since = nextTry = millis(); }
  if (waiting && millis() - since > 2000) waiting = false;  // never clear: drop it, the game will try again
  if (waiting && (int32_t)(millis() - nextTry) >= 0) {
    if (!channelClear()) { nextTry = millis() + 80 + esp_random() % 200; return; }
    waiting = false;                                 // about 0.1 s on air
    if (HAS_FEM) digitalWrite(FEM_RX_TX, HIGH);
    radio.transmit(wait, PACKET);
    if (HAS_FEM) digitalWrite(FEM_RX_TX, LOW);
    radioEvent = false; radio.startReceive();
  }
}

static void blink() {
  for (int i = 0; i < 2; i++) { digitalWrite(PIN_LED, HIGH); delay(40); digitalWrite(PIN_LED, LOW); delay(100); }
  lastBlink = millis();
}

// A connected computer sends a USB frame every millisecond. Stay awake then, so uploads work.
// A V3 cannot tell, and does not need to: its USB chip resets the board for an upload.
static bool usbHost() {
#ifdef HELTEC_V3
  return false;
#endif
  uint32_t a = USB_SERIAL_JTAG.fram_num.sof_frame_index; delay(4);
  return a != USB_SERIAL_JTAG.fram_num.sof_frame_index;
}

static void saveFlash() {
  Save o = game.store();
  prefs.begin("pebblekin", false); prefs.putBytes("save", &o, sizeof o); prefs.end();
}
static void saveAlbum() {
  Album o = game.storeAlbum();
  prefs.begin("pebblekin", false); prefs.putBytes("album", &o, sizeof o); prefs.end();
}
static void saveProfile() {
  Profile o = game.storeProfile();
  prefs.begin("pebblekin", false); prefs.putBytes("profile", &o, sizeof o); prefs.end();
}
static void saveFriends() {
  static uint8_t o[FRIEND_BYTES]; size_t n = game.storeFriends(o);
  prefs.begin("pebblekin", false); prefs.putBytes("friends", o, n); prefs.end();
}
static void saveExtras() {
  if (game.takeFriendsDirty()) saveFriends();
  if (game.takeAlbumDirty()) saveAlbum();
  if (game.takeProfileDirty()) saveProfile();
}
static void keep() {                                 // cheap copy that survives sleep
  rtcSave = game.store();
  rtcSeen = nowMs() - (int64_t)game.pending() * 1000;
}

static void deepSleep() {
  bool started = game.screen != SC_TITLE && game.screen != SC_CLOCK;
  if (started) { game.goHome(); keep(); if (game.takeDirty()) saveFlash(); }
  else rtcSave.magic = 0;                            // nothing worth resuming: ask again next time
  saveExtras();
  if (radioUp) radioStop();
  if (screenOn) oledOff();
  pinMode(PIN_VEXT, OUTPUT); digitalWrite(PIN_VEXT, HIGH);
  digitalWrite(PIN_LED, LOW);
  while (digitalRead(PIN_BTN) == LOW) delay(10);
  gpio_hold_en((gpio_num_t)PIN_VEXT); gpio_hold_en((gpio_num_t)PIN_LED);
  gpio_deep_sleep_hold_en();
  rtc_gpio_pullup_en(GPIO_NUM_0); rtc_gpio_pulldown_dis(GPIO_NUM_0);
  esp_sleep_enable_ext0_wakeup(GPIO_NUM_0, 0);
  bool alive = started && !game.s.paused && game.s.stage < ST_DORMANT;
  if (alive) esp_sleep_enable_timer_wakeup((uint64_t)(game.wantsCall() ? CALL_S : CHECK_S) * 1000000);
  esp_deep_sleep_start();
}

// ---- Backup codes over USB: type "backup", or "restore" and a code
static void printCode() { static char code[CODE_MAX]; game.exportCode(code); Serial.println(code); }
static void serialWork() {
  static char line[CODE_MAX + 16]; static size_t n = 0;
  while (Serial.available()) {
    char c = Serial.read();
    if (c != '\n' && c != '\r') { if (n < sizeof line - 1) line[n++] = c; continue; }
    line[n] = 0; size_t len = n; n = 0;
    if (!len || game.busy()) continue;
    lastInput = millis();
    bool started = game.screen != SC_TITLE && game.screen != SC_CLOCK;
    if (!strcasecmp(line, "backup")) {
      if (started) printCode(); else Serial.println("Set the clock first.");
    } else if (!strncasecmp(line, "restore ", 8)) {
      if (started) { Serial.println("Code for the pet being replaced, in case you want it back:"); printCode(); }
      if (game.importCode(line + 8)) { if (started) keep(); saveFlash(); saveExtras(); Serial.println("Restored."); }
      else Serial.println("That code is damaged or from another version. Nothing changed.");
    } else Serial.println("Commands: backup, restore CODE");
  }
}

// ---- Arduino
void setup() {
  esp_sleep_wakeup_cause_t why = esp_sleep_get_wakeup_cause();
  bool slept = why == ESP_SLEEP_WAKEUP_TIMER || why == ESP_SLEEP_WAKEUP_EXT0;
  gpio_deep_sleep_hold_dis();
  rtc_gpio_deinit(GPIO_NUM_0);
  pinMode(PIN_BTN, INPUT_PULLUP);
  pinMode(PIN_LED, OUTPUT); digitalWrite(PIN_LED, LOW); gpio_hold_dis((gpio_num_t)PIN_LED);

  Album book; prefs.begin("pebblekin", true);
  if (prefs.getBytes("album", &book, sizeof book) == sizeof book) game.loadAlbum(book);
  Profile own;
  if (prefs.getBytes("profile", &own, sizeof own) == sizeof own) game.loadProfile(own);
  static uint8_t folk[FRIEND_BYTES]; size_t folkN = prefs.getBytes("friends", folk, sizeof folk);
  if (folkN) game.loadFriends(folk, folkN);
  prefs.end();

  int64_t gone = nowMs() - rtcSeen;
  bool timeKnown = game.load(rtcSave) && gone >= 0 && gone < 400LL * 86400 * 1000;
  if (timeKnown) game.catchUp(gone / 1000);
  else {
    uint8_t f[128]; prefs.begin("pebblekin", true);
    size_t n = prefs.getBytes("save", f, sizeof f);
    bool ok = n && game.loadBytes(f, n);           // also upgrades saves from older versions
    prefs.end();
    if (ok) game.askClock(); else game.newGame(esp_random());
  }
  if (timeKnown) keep();
  if (game.takeDirty() && timeKnown) saveFlash();

  if (why == ESP_SLEEP_WAKEUP_TIMER) {               // just looking in: no screen
    if (game.wantsCall()) blink();
    deepSleep();
  }
  Serial.setRxBufferSize(CODE_MAX + 100);                     // room for a whole backup code
  Serial.begin(115200);
  if (!slept) radioSleep();
  prefs.begin("pebblekin", false);                   // a random name tag, so boards can tell each other apart
  game.myId = prefs.getUInt("id", 0);
  if (!game.myId) { game.myId = esp_random() | 1; prefs.putUInt("id", game.myId); }
  prefs.end();
  readBattery();
  game.showNews();
  oledOn();
  swallow = digitalRead(PIN_BTN) == LOW;
  if (!timeKnown) rtcSeen = nowMs();
}

void loop() {
  uint32_t now = millis();

  static bool raw = false, down = false; static uint32_t changed = 0;
  bool r = digitalRead(PIN_BTN) == LOW;
  if (r != raw) { raw = r; changed = now; }
  if (now - changed >= 15) down = raw;
  if (down) lastInput = now;
  if (!down && swallow && now - changed >= 15) swallow = false;
  if (down && !screenOn) { swallow = true; readBattery(); game.showNews(); oledOn(); }

  int64_t t = nowMs();
  static int64_t seen = 0;
  if (!seen) seen = t;
  if (t - seen >= 1000) {
    uint32_t n = (t - seen) / 1000; seen += (int64_t)n * 1000;
    if (screenOn) game.seconds(n); else game.catchUp(n);
    if (game.screen != SC_TITLE && game.screen != SC_CLOCK) keep();
  }
  if (screenOn && now - lastFrame >= 33) {
    game.frame(now - lastFrame, down && !swallow); lastFrame = now;
    game.render(); oledPush(false);
  }
  if (screenOn || radioUp || game.meshOn()) radioWork();  // mesh listening goes on in the dark
  if (!game.busy() && game.screen != SC_TITLE && game.screen != SC_CLOCK && game.takeDirty()) { keep(); saveFlash(); }
  if (!game.busy()) saveExtras();
  serialWork();
  static int light = -1;
  if (!screenOn) light = -1;
  else if (light != game.brightness()) {
    static const uint8_t LEVEL[] = {0x9F, 0xFF, 0x10};
    light = game.brightness(); const uint8_t c[] = {0x81, LEVEL[light % 3]}; oledCmd(c, 2);
  }
  if (screenOn && now - lastBat > 60000) { readBattery(); lastBat = now; }
  if (!screenOn && game.wantsCall() && now - lastBlink > CALL_S * 1000) blink();

  if (now - lastInput > game.sleepMs() && !down && !game.busy() && !game.radioOn()) {
    static uint32_t lastCheck = 0;
    if (screenOn || now - lastCheck > 2000) {
      lastCheck = now;
      if (game.meshOn() && game.radioOk) { if (screenOn) oledOff(); return; }
      if (!usbHost()) deepSleep();
      if (screenOn) { if (game.screen != SC_TITLE && game.screen != SC_CLOCK) game.goHome(); oledOff(); }
    }
  }
  delay(screenOn ? 2 : 20);
}
