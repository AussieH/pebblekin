// Pebblekin core: rules, screens and drawing. No hardware code lives here, so the
// board, the tests and the browser simulator all run exactly the same game.
#pragma once
#include <stdint.h>
#include "art.h"

enum Stage : uint8_t { ST_EGG, ST_BABY, ST_CHILD, ST_ADULT, ST_DORMANT, ST_RETIRED };
enum Nature : uint8_t { NT_BRAVE, NT_LAZY, NT_GREEDY, NT_SHY, NATURE_COUNT };  // two bits in a radio message
enum Need : uint8_t { ND_HUNGRY, ND_SAD, ND_SICK, ND_MESS, ND_LIGHT, ND_COUNT };

// Tuning, in minutes of real time.
constexpr uint16_t HATCH_MIN = 3, BABY_MIN = 60, CHILD_MIN = 24 * 60;
constexpr uint16_t ADULT_MIN = 7 * 24 * 60, BONUS_MIN = 12 * 60;
constexpr uint16_t GRACE_MIN = 20;                    // ignoring a call this long is a mistake
constexpr uint16_t STARVE_MIN = 12 * 60, ILL_MIN = 18 * 60;
constexpr uint16_t NIGHT = 21 * 60, MORNING = 7 * 60;

constexpr uint32_t SAVE_MAGIC = 0x50424B33;           // "PBK3"
constexpr uint32_t OLD_MAGIC = 0x50424B31, OLD_MAGIC2 = 0x50424B32;  // PBK1 stopped at friends, PBK2 at eggPower
struct Save {
  uint32_t magic;
  uint32_t rng;
  uint32_t ageMin;
  uint16_t stageMin, clockMin;
  uint16_t hungerT, moodT, messT, dirtyT, starveT, illT, patT;
  uint16_t needT[ND_COUNT];
  uint8_t needMissed;                                 // bit per need already counted
  uint8_t stage, species, hunger, mood, energy, weight, strength;
  uint8_t mess, sick, asleep, lightOn, paused;
  uint8_t mistakes, treats, legacy, generation;
  uint8_t coat;                                       // was a spare zero byte, so older saves load as PLAIN
  uint16_t battles, wins;
  uint8_t news;                                       // old species + 1 if a change has not been seen yet
  uint8_t friends;                                    // greetings exchanged with other boards
  uint16_t tripMin;                                   // minutes until it is home, 0 = at home
  uint8_t nature, place, loot, trips, toys, snacks;   // toys: one bit each
  uint8_t eggHeld, eggCoat, eggNature, eggPower;      // from a friend, hatches as the next pet
  uint32_t name;                                      // six symbols of five bits, 0 = unnamed
  uint8_t month, day;
  uint8_t meshN, meshRest;                            // mesh gifts today, minutes until the next (were spare zero bytes)
  uint32_t crc;
};

// Every dinosaur and coat ever raised or beaten. Kept apart from the pet, so it outlives it.
constexpr uint32_t ALBUM_MAGIC = 0x50424131;          // "PBA1"
struct Album { uint32_t magic; uint16_t coats[48]; uint32_t crc; };
static_assert(SP_COUNT <= 48, "album is full");

// What belongs to the owner rather than the pet: trophies, prizes, friends and settings.
constexpr uint32_t PROF_MAGIC = 0x50425031;           // "PBP1"
constexpr int MAX_PALS = 10, HAT_COUNT = 8, SCENE_COUNT = 6;
struct Friend { uint32_t id, name; uint8_t wins, losses, species, coat; };
struct Profile {
  uint32_t magic, trophies;
  uint8_t hats, scenes, hat, scene;                   // owned (bits) and in use; 0 is always available
  uint8_t bright, sleepSel, streak, queueN;
  uint8_t queue[8];                                   // things to show: trophy, 0x40 + hat, 0x80 + scene
  Friend pals[MAX_PALS]; uint8_t palN;                // the latest few, as older versions kept them; see friends below
  uint8_t more, spare[2];                             // in a backup code: 1 if the full friend list follows
  uint32_t crc;
};
// Everyone it has ever met, latest first. Saved as: magic (4) count (2) zero (2) | friends | checksum (4)
constexpr uint32_t FRIEND_MAGIC = 0x50424631;         // "PBF1"
constexpr int MAX_FRIENDS = 250, FRIEND_BYTES = 12 + MAX_FRIENDS * sizeof(Friend), CODE_MAX = 4500;
enum Trophy : uint8_t { TR_HATCH, TR_WIN, TR_WINS10, TR_STREAK, TR_BOSS, TR_FRIEND, TR_FRIENDS5, TR_SHADOW, TR_POWER, TR_LIFE, TR_TRIPS, TR_TOYS, TR_DINOS, TR_GIANT, TR_EGG, TR_HOP, TR_COUNT };

enum Screen : uint8_t {
  SC_TITLE, SC_CLOCK, SC_HOME, SC_FEED, SC_STATUS, SC_SET, SC_CONFIRM,
  SC_ACT, SC_PLAY, SC_TRAIN, SC_BATTLE, SC_END, SC_RADIO, SC_MEET, SC_PICK, SC_DARE, SC_DUEL, SC_ALBUM, SC_TRIP, SC_RECALL,
  SC_BOOK, SC_FRIENDS, SC_TROPHY, SC_LOOK, SC_SCREEN, SC_BACKUP, SC_GIFT, SC_NAME, SC_LISTEN
};
enum Act : uint8_t { AC_EAT, AC_TREAT, AC_CLEAN, AC_CURE, AC_HAPPY, AC_NOTE, AC_HATCH, AC_EVOLVE, AC_MEET, AC_LOOT, AC_NEST, AC_PRIZE, AC_GIFT };

// Radio messages between two boards: 24 bytes, see Game::queue.
constexpr int PACKET = 24, ROUNDS = 6;
enum Talk : uint8_t { TK_HERE = 1, TK_HELLO, TK_WAVE, TK_DARE, TK_YES, TK_NO, TK_ROUND, TK_GIFT, TK_THANKS };
enum Dare : uint8_t { DARE_BATTLE, DARE_EGG, DARE_TEAM };
struct Peer { uint32_t id; uint32_t age; uint8_t species, power; int8_t rssi; uint8_t coat, nature; uint32_t name; };
constexpr int MAX_PEERS = 4;

// Gifts from passing MeshCore and Meshtastic traffic: at most this many a day, this many minutes apart.
constexpr uint8_t MESH_GIFTS = 8, MESH_REST = 10, MESH_LISTEN = 120;

enum Coat : uint8_t { CT_PLAIN, CT_SPOTS, CT_STRIPES, CT_BANDS, CT_SPECKLES, CT_SADDLE, CT_CHEVRONS, CT_SOCKS, CT_PATCHES, CT_SHADOW, CT_FROST, CT_BLOOM, CT_SUNNY, CT_EMBER, COAT_COUNT };  // at most 16
extern const char* const COAT_NAMES[COAT_COUNT];
bool isPet(uint8_t species);                          // a hatched pet, not an egg or a wild foe

class Game {
 public:
  uint8_t fb[1024];                                   // 128x64, SSD1306 page layout
  Save s;

  void newGame(uint32_t seed);
  bool load(const Save& in);                          // false if damaged or another version
  bool loadBytes(const uint8_t* p, uint32_t n);       // also accepts saves from before personalities
  Save store() const;                                 // copy with a fresh checksum
  bool loadAlbum(const Album& in);                    // load this before the pet
  Album storeAlbum() const;
  void clearAlbum();
  bool takeAlbumDirty() { bool d = albumDirty; albumDirty = false; return d; }
  Album album = {ALBUM_MAGIC, {}, 0};
  bool loadProfile(const Profile& in);                // load this before the pet too
  Profile storeProfile() const;
  void clearProfile();
  bool takeProfileDirty() { bool d = profDirty; profDirty = false; return d; }
  Profile prof = {PROF_MAGIC, 0, 0, 0, 0, 0, 0, 0, 0, 0, {}, {}, 0, 0, {}, 0};
  int storeFriends(uint8_t* out) const;               // needs FRIEND_BYTES, returns the size used
  bool loadFriends(const uint8_t* p, uint32_t n);     // after the profile
  bool takeFriendsDirty() { bool d = friendsDirty; friendsDirty = false; return d; }
  Friend friends[MAX_FRIENDS] = {}; uint8_t friendN = 0;
  int exportCode(char* out) const;                    // everything as text, needs CODE_MAX bytes
  bool importCode(const char* text);                  // false and no change if the code is damaged
  uint32_t sleepMs() const { return prof.sleepSel == 1 ? 60000 : prof.sleepSel == 2 ? 15000 : 30000; }
  uint8_t brightness() const { return prof.bright; }  // 0 medium, 1 high, 2 low
  void askClock();                                    // call when the time of day was lost

  void seconds(uint32_t n);                           // real time passing
  void catchUp(uint32_t n);                           // time that passed with the screen off
  uint32_t pending() const { return secAcc; }         // seconds not yet turned into a minute
  void showNews();                                    // replay a hatch or change that happened unseen
  void frame(uint32_t ms, bool buttonDown);           // debounced button, about 30 times a second
  void render();

  uint8_t needs() const;                              // bit per Need, 0 = content
  bool wantsCall() const { return !s.paused && (needs() != 0 || (s.loot && !s.asleep)); }
  bool busy() const { return (screen >= SC_ACT && screen <= SC_BATTLE) || screen == SC_DUEL; }
  void goHome();
  bool takeDirty() { bool d = dirty; dirty = false; return d; }

  // radio: the board (or simulator) carries the packets
  bool radioOn() const { return meeting; }
  bool takePacket(uint8_t* out);                      // true if there is something to send now
  void gotPacket(const uint8_t* in, int len, int rssi);
  // MeshCore and Meshtastic, receive only: while this is true radioOn() is false, so takePacket() has nothing to send
  bool meshOn() const { return listening; }
  bool gotMesh(const uint8_t* in, int len);           // MeshCore: true if it was a message not heard before
  bool gotTastic(const uint8_t* in, int len);         // Meshtastic: true if it was a packet not heard before
  bool tastic = false;                                // which of the two the radio is tuned to now
  uint32_t myId = 1;
  bool radioOk = true;

  int battery = -1;                                   // percent, -1 hides it
  Screen screen = SC_TITLE;

 private:
  // rules
  uint32_t rnd(uint32_t n);
  void minute();
  void growUp();
  void startLife();
  void note(const char* a, const char* b = nullptr);
  bool canAct(uint8_t energyCost, bool needGrown);
  // input
  void shortPress();
  void longPress();
  void press();                                       // immediate press, action screens only
  void choose();
  void pat();
  void open(Screen sc);
  // action screens
  void stepPlay(); void stepTrain(); void stepBattle();
  void startAct(Act a, uint16_t frames);
  void endAct();
  // meeting other pets
  void queue(uint8_t type, uint32_t to, uint32_t delayMs, uint16_t session = 0, uint8_t a = 0, uint8_t b = 0);
  void openMeet(); bool fit() const; void startDuel(const Peer& p, uint16_t session, bool team = false); void begin(const Peer& p, uint16_t session, uint8_t kind); bool ready(uint8_t kind) const; void sendRound(int r, uint32_t delayMs); void stepDuel(); void drawDuel();
  bool nestReady() const; void startNest(const Peer& p, uint16_t session);
  // profile
  void tell(uint8_t code); void earn(int t); void prize(); void stats(); void streak(bool won); void remember(const Peer& p, int result);
  void pickLetter(); void stepName(); bool goodSave(const Save& in) const;
  // expeditions
  void leave(int place); void comeBack(); void drawLoot();
  // album
  void record(uint8_t species, uint8_t coat); void nextPage(); void drawAlbum();
  void stepMeet(uint32_t ms);
  void befriend(const Peer& p);
  void drawMeet(); void startListen(); void meshGift(int hops); bool heardNew(uint32_t h, int hops); void drawListen(); void drawMeshGift();
  // drawing
  void px(int x, int y, int c);
  void rect(int x, int y, int w, int h, int c);
  void box(int x, int y, int w, int h);
  void icon(const Icon& i, int x, int y, int c = 1);
  void text(const char* t, int x, int y, int c = 1, int scale = 1);
  void center(const char* t, int y, int c = 1, int scale = 1);
  int num(int v, int x, int y, int c = 1, int pad = 1);
  void sprite(uint8_t id, int x, int y, int face, bool squash, bool left = false, uint8_t coat = 0);
  void me(int x, int y, int face, bool squash, bool left = false);
  void line(int x, int y, int x2, int y2);
  void hatOn(uint8_t id, int x, int y, bool squash, bool left, uint8_t hat);
  void giant(uint8_t id, int x, int y, uint8_t coat, bool hurt);
  int weather() const; void drawScene(); void drawWeather();
  void drawPrize(); void drawGift(); void drawFriends(); void drawTrophies(); void drawName(); void drawTeam();
  void bar(int x, int y, int w, int v, int max);
  void pips(const Icon& on, const Icon& off, int x, int y, int n);
  void drawHome(); void drawList(const char* title, const char* const* items, int n);
  void drawStatus(); void drawAct(); void drawPlay(); void drawTrain(); void drawBattle();
  void drawClock(int x, int y);

  void keepPals(const Profile& in);
  bool friendsDirty = false, profDirty = false, bBoss = false, bTeam = false;
  uint8_t bStyle = 0, bZone = 50, bFeint = 0;
  int8_t nmRow = -1, nmPos = 0; uint8_t nmLen = 0, nmT = 0, nmLaps = 0; uint32_t nmWord = 0;
  uint32_t giftId = 0, lastGiftId = 0; uint16_t lastGift = 0; uint8_t giftKind = 0, giftWhat = 0, gotKind = 0, gotWhat = 0;
  bool albumDirty = false, meeting = false, listening = false;
  int8_t giftHops = -1;                               // how far the waiting gift came, -1 unknown
  uint8_t listenMin = 0, heardAt = 0; uint16_t heardN = 0; uint32_t heard[16] = {};  // fingerprints only, never contents
  bool dirty = false, down = false, eaten = false, clockThenHome = true;
  uint32_t secAcc = 0, msAcc = 0, holdMs = 0, idleMs = 0, tick = 0;
  Screen pressedOn = SC_TITLE;                        // a press only counts on the screen it began on
  int8_t cursor = -1;
  uint8_t list = 0, page = 0, face = 0;
  int16_t petX = 48; int8_t petDir = 1;
  Act act = AC_NOTE; uint16_t actT = 0, actLen = 0;
  const char *msg1 = "", *msg2 = nullptr;
  uint8_t oldSpecies = 0;
  // mini-games
  int16_t gx = 0, gy = 0, gv = 0; uint8_t gRound = 0, gScore = 0, gLast = 0; uint16_t gT = 0;
  bool gHit = false;
  uint8_t bPhase = 0, bFoe = 0, bCoat = 0, bSpeed = 0; int16_t bHp = 0, bMax = 0, bFoeHp = 0, bFoeMax = 0, bPow = 0, bDmg = 0;
  bool bUsed = false; int8_t bBlock = 0;
  // meeting
  Peer peers[MAX_PEERS] = {}; uint8_t peerN = 0;
  Peer pal = {};
  uint32_t greetId = 0, greetMs = 0, beaconMs = 0, meetMs = 0, outMs = 0; uint8_t greetTries = 0;
  uint32_t dareId = 0, lastFriend = 0, quietMs = 0, sendMs = 0; uint16_t dareSession = 0, duelId = 0, refused = 0, nestDone = 0; uint8_t dareKind = 0;  // see Dare
  uint8_t mine[ROUNDS] = {}, foe[ROUNDS] = {}, mineMask = 0, foeMask = 0;   // strike quality + block quality * 4
  uint8_t out[PACKET] = {}; bool outReady = false;

  friend struct Tester;
};
