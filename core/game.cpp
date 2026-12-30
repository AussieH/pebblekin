#include "game.h"
#include <stddef.h>
#include <string.h>

// ---------------------------------------------------------------- helpers
static int imin(int a, int b) { return a < b ? a : b; }
static int imax(int a, int b) { return a > b ? a : b; }
static int iabs(int a) { return a < 0 ? -a : a; }
static int bits(unsigned v) { int n = 0; for (; v; v &= v - 1) n++; return n; }
static uint8_t clampU(int v, int hi) { return (uint8_t)(v < 0 ? 0 : v > hi ? hi : v); }

static uint32_t checksum(const void* v, size_t n) {
  const uint8_t* p = (const uint8_t*)v;
  uint32_t c = 0xFFFFFFFF;
  for (size_t i = 0; i < n; i++) {
    c ^= p[i];
    for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320 & (0 - (c & 1)));
  }
  return ~c;
}

uint32_t Game::rnd(uint32_t n) {
  uint32_t x = s.rng ? s.rng : 0x1234567;
  x ^= x << 13; x ^= x >> 17; x ^= x << 5;
  s.rng = x;
  return (x >> 4) % n;
}

// ---------------------------------------------------------------- family trees
const char* const COAT_NAMES[COAT_COUNT] = {"PLAIN", "SPOTTED", "STRIPED", "BANDED", "SPECKLED", "SADDLED", "CHEVRON", "SOCKS", "PATCHY", "SHADOW", "FROST", "BLOOM", "SUNNY", "EMBER"};
static const char* const NATURE_NAMES[NATURE_COUNT] = {"BRAVE", "LAZY", "GREEDY", "SHY"};
struct Family { uint8_t n, who[4]; };
static const Family BABIES = {3, {SP_NIB, SP_CHERT, SP_TUFFLE}};
static const Family CARED = {3, {SP_QUIBBLE, SP_FLINTLET, SP_SKITTER}}, ROCKY = {3, {SP_LUMPKIN, SP_GRUMBIT, SP_SLOUCH}};
static const Family CHAMPIONS = {3, {SP_PRISMAW, SP_GARNOX, SP_OPALISK}}, GENTLE = {3, {SP_MICANECK, SP_WILLOWBACK, SP_FELDSPIRE}};
static const Family STRONG = {3, {SP_BASALHORN, SP_SHALERAM, SP_GNEISSAW}}, HEAVY = {3, {SP_BOULDOZE, SP_LOAMBELLY, SP_TARNBACK}};
static const Family SCRUFFY = {3, {SP_SLATEBACK, SP_RUBBLEFIN, SP_CROOKNECK}};
static const uint8_t WILD[] = {SP_DUSTCLAW, SP_STALAGDON, SP_CINDERSAIL, SP_GRITWING, SP_SILTSNAP, SP_CRAGTAIL};
bool isPet(uint8_t id) {
  if (id == SP_EGG || id >= SP_COUNT) return false;
  for (uint8_t w : WILD) if (w == id) return false;
  return true;
}

// Special eggs turn up around these dates: midwinter, early spring, high summer, late autumn.
static uint8_t festival(int m, int d) {
  if ((m == 12 && d >= 20) || (m == 1 && d <= 5)) return CT_FROST;
  if (m == 4 && d <= 14) return CT_BLOOM;
  if (m == 7 && d <= 14) return CT_SUNNY;
  if ((m == 10 && d >= 24) || (m == 11 && d <= 3)) return CT_EMBER;
  return 0;
}
static int monthDays(int m) { return m == 2 ? 28 : m == 4 || m == 6 || m == 9 || m == 11 ? 30 : 31; }

// ---------------------------------------------------------------- life and saves
void Game::newGame(uint32_t seed) {
  memset(&s, 0, sizeof s);
  s.magic = SAVE_MAGIC; s.rng = seed ? seed : 1; s.clockMin = 12 * 60; s.month = 3; s.day = 1;
  startLife();
  screen = SC_TITLE; dirty = true;
}

void Game::startLife() {
  Save k = s;                                         // what survives into the next generation
  memset(&s, 0, sizeof s);
  s.magic = SAVE_MAGIC; s.rng = k.rng; s.clockMin = k.clockMin; s.month = k.month; s.day = k.day;
  s.legacy = k.legacy; s.generation = clampU(k.generation + 1, 99);
  s.stage = ST_EGG; s.species = SP_EGG;
  s.hunger = 2; s.mood = 2; s.energy = 100; s.weight = 5; s.lightOn = 1;
  s.strength = s.legacy;
  s.coat = rnd(20) ? rnd(CT_SHADOW) : CT_SHADOW;      // shadow is the rare one
  if (festival(s.month, s.day) && rnd(2)) s.coat = festival(s.month, s.day);
  s.nature = rnd(NATURE_COUNT);
  s.toys = k.toys; s.snacks = k.snacks; s.trips = k.trips;
  if (k.eggHeld) { s.coat = k.eggCoat; s.nature = k.eggNature; s.strength = clampU(s.legacy + k.eggPower, 30); earn(TR_EGG); }
  dirty = true;
}

bool Game::goodSave(const Save& in) const {
  if (in.magic != SAVE_MAGIC || in.crc != checksum(&in, offsetof(Save, crc))) return false;
  if (in.stage > ST_RETIRED || in.species >= SP_COUNT || in.coat >= COAT_COUNT || in.nature >= NATURE_COUNT || in.eggCoat >= COAT_COUNT || in.eggNature >= NATURE_COUNT) return false;
  if (in.month < 1 || in.month > 12 || in.day < 1 || in.day > monthDays(in.month) || in.clockMin > 1439) return false;
  return true;
}

bool Game::load(const Save& in) {
  if (!goodSave(in)) return false;
  s = in; goHome(); dirty = false;
  if (isPet(s.species)) record(s.species, s.coat);
  return true;
}

bool Game::loadBytes(const uint8_t* p, uint32_t n) {
  Save in; memset(&in, 0, sizeof in);
  if (n == sizeof in) { memcpy(&in, p, n); return load(in); }
  uint32_t crc, magic, OLD;                           // older saves stop sooner, then a checksum
  if (n == offsetof(Save, tripMin) + 4) { OLD = offsetof(Save, tripMin); magic = OLD_MAGIC; }
  else if (n == offsetof(Save, name) + 4) { OLD = offsetof(Save, name); magic = OLD_MAGIC2; }
  else return false;
  memcpy(&in, p, OLD); memcpy(&crc, p + OLD, 4);
  if (in.magic != magic || crc != checksum(p, OLD)) return false;
  if (magic == OLD_MAGIC) in.nature = in.rng % NATURE_COUNT;
  in.magic = SAVE_MAGIC; in.month = 3; in.day = 1; in.crc = checksum(&in, offsetof(Save, crc));
  if (!load(in)) return false;
  askClock();                                         // it has never been told the date
  dirty = true;
  return true;
}

Save Game::store() const { Save o = s; o.crc = checksum(&o, offsetof(Save, crc)); return o; }

void Game::askClock() { page = 0; clockThenHome = true; screen = SC_CLOCK; }

uint8_t Game::needs() const {
  if (s.stage < ST_BABY || s.stage > ST_ADULT || s.tripMin) return 0;
  uint8_t n = 0;
  if (s.sick) n |= 1 << ND_SICK;
  if (s.asleep) { if (s.lightOn) n |= 1 << ND_LIGHT; return n; }
  if (!s.hunger) n |= 1 << ND_HUNGRY;
  if (!s.mood) n |= 1 << ND_SAD;
  if (s.mess >= 3) n |= 1 << ND_MESS;
  return n;
}

void Game::seconds(uint32_t n) {
  if (screen == SC_TITLE || screen == SC_CLOCK) return;  // time starts once the clock is set
  secAcc += n;
  while (secAcc >= 60) {
    if (busy()) { if (secAcc > 600) secAcc = 600; return; }  // finish the mini-game first
    secAcc -= 60; minute();
  }
}

void Game::catchUp(uint32_t n) {
  if (screen == SC_TITLE || screen == SC_CLOCK) return;
  bool on = listening;                                // listening carries on with the screen off
  goHome(); listening = on;
  secAcc += n;
  while (secAcc >= 60) { secAcc -= 60; minute(); if (busy()) { on = listening; goHome(); listening = on; } }
  if (listening) open(SC_LISTEN);
}

void Game::showNews() {
  if (!s.news || s.stage < ST_BABY || s.stage > ST_ADULT) return;
  oldSpecies = (s.news - 1) % SP_COUNT;
  startAct(s.stage == ST_BABY ? AC_HATCH : AC_EVOLVE, 110);
}

void Game::minute() {
  s.clockMin = (s.clockMin + 1) % 1440;
  if (!s.clockMin && ++s.day > monthDays(s.month)) { s.day = 1; s.month = s.month % 12 + 1; }
  if (!s.clockMin) s.meshN = 0;
  if (s.meshRest) s.meshRest--;
  if (listening && (listenMin <= 1 || s.meshN >= MESH_GIFTS)) { listening = false; if (screen == SC_LISTEN) goHome(); }
  else if (listening) listenMin--;
  if (s.paused || s.stage >= ST_DORMANT) return;
  s.stageMin++;
  if (s.stage == ST_EGG) { if (s.stageMin >= HATCH_MIN) growUp(); return; }
  s.ageMin++;
  if (s.patT) s.patT--;
  if (s.ageMin % 10 == 0) stats();
  if (s.clockMin % 60 == 0 && s.mess && prof.scene != 5 && weather() == 1) { s.mess--; dirty = true; }  // rain washes the ground
  if (s.clockMin == 12 * 60) s.treats = 0;
  if (s.tripMin) { if (--s.tripMin == 0) comeBack(); return; }  // it looks after itself out there

  bool night = s.clockMin >= NIGHT || s.clockMin < MORNING;
  if (s.stage >= ST_CHILD && night && !s.asleep) { s.asleep = 1; s.lightOn = 1; dirty = true; }
  if (s.asleep && !night) {
    s.energy = imax(s.energy, s.lightOn ? 60 : 100);  // the light spoils a good night's sleep
    s.asleep = 0; s.lightOn = 1; dirty = true;
  }

  // calls for attention, and the mistakes made by ignoring them
  uint8_t n = needs();
  for (int i = 0; i < ND_COUNT; i++) {
    if (!(n >> i & 1)) { s.needT[i] = 0; s.needMissed &= ~(1 << i); continue; }
    if (s.needT[i] < 60000) s.needT[i]++;
    if (s.needT[i] >= GRACE_MIN && !(s.needMissed >> i & 1)) {
      s.needMissed |= 1 << i; s.mistakes = clampU(s.mistakes + 1, 99); dirty = true;
    }
  }
  s.illT = s.sick ? s.illT + 1 : 0;
  if (s.illT >= ILL_MIN) { s.stage = ST_DORMANT; goHome(); dirty = true; return; }

  if (s.asleep) { if (s.ageMin % 3 == 0) s.energy = clampU(s.energy + 1, 100); return; }
  if (s.ageMin % (s.nature == NT_LAZY ? 4 : 5) == 0) s.energy = clampU(s.energy + 1, 100);

  static const uint16_t HUNGER[] = {15, 50, 70}, MOOD[] = {20, 55, 75}, MESSY[] = {25, 150, 200};
  int g = s.stage - ST_BABY;
  int hungry = HUNGER[g] * (s.nature == NT_GREEDY ? 3 : 4) / 4, moody = MOOD[g] * (s.nature == NT_BRAVE ? 4 : s.nature == NT_SHY ? 6 : 5) / 5;
  if (++s.hungerT >= hungry) { s.hungerT = 0; if (s.hunger) s.hunger--; else if (s.weight > 1) s.weight--; dirty = true; }
  if (++s.moodT >= moody) { s.moodT = 0; if (s.mood) s.mood--; dirty = true; }
  if (++s.messT >= MESSY[g]) { s.messT = 0; if (s.mess < 4) s.mess++; dirty = true; }
  s.dirtyT = s.mess >= 3 ? s.dirtyT + 1 : 0;
  if (s.dirtyT >= 60 && !s.sick) { s.sick = 1 + rnd(2); s.dirtyT = 0; dirty = true; }
  s.starveT = s.hunger ? 0 : s.starveT + 1;
  if (s.starveT >= STARVE_MIN) { s.stage = ST_DORMANT; goHome(); dirty = true; return; }
  growUp();
}

void Game::growUp() {
  const Family* next;
  if (s.stage == ST_EGG) next = &BABIES;
  else if (s.stage == ST_BABY) {
    if (s.stageMin < BABY_MIN) return;
    next = s.mistakes <= 1 ? &CARED : &ROCKY;
  } else if (s.stage == ST_CHILD) {
    if (s.stageMin < CHILD_MIN) return;
    if (s.mistakes <= 3 && s.strength >= 40 && s.wins >= 5) next = &CHAMPIONS;
    else if (s.mistakes <= 3) next = &GENTLE;
    else if (s.strength >= 30) next = &STRONG;
    else if (s.weight >= 25) next = &HEAVY;
    else next = &SCRUFFY;
  } else {
    int life = ADULT_MIN + BONUS_MIN * imax(0, 6 - s.mistakes);
    if (s.stageMin < life) return;
    s.stage = ST_RETIRED; s.legacy = clampU(s.strength / 5, 20); earn(TR_LIFE); goHome(); dirty = true;
    return;
  }
  oldSpecies = s.species; s.news = oldSpecies + 1; s.species = next->who[rnd(next->n)]; record(s.species, s.coat);
  s.stage++; s.stageMin = 0;
  if (s.stage == ST_BABY) earn(TR_HATCH);
  if (s.stage == ST_ADULT && s.coat == CT_SHADOW) earn(TR_SHADOW);
  s.weight = imax(s.weight, s.stage * 5);
  if (s.stage == ST_CHILD) s.mistakes = 0;            // babies are forgiven
  s.hunger = imax(s.hunger, 2); s.mood = imax(s.mood, 2);
  dirty = true;
  startAct(s.stage == ST_BABY ? AC_HATCH : AC_EVOLVE, 110);
}

// ---------------------------------------------------------------- navigation
static const char* const FEED_ITEMS[] = {"GRAVEL", "SUGAR GEM", "SNACK", "BACK"};
static const char* const SET_ITEMS[] = {"SET CLOCK", "PAUSE", "NEW EGG", "NAME YOUR PET", "DRESS UP", "SCREEN", "BACKUP CODE", "BACK"};
static const char* const RADIO_ITEMS[] = {"LOOK FOR PETS", "MESH GIFTS", "BACK"};
static const char* const PICK_ITEMS[] = {"SAY HELLO", "BATTLE", "MAKE AN EGG", "GIVE A GIFT", "FIGHT A GIANT", "BACK"};
static const char* const BOOK_ITEMS[] = {"DINO ALBUM", "FRIENDS", "TROPHIES", "BACK"};
static const char* const LOOK_ITEMS[] = {"HAT", "PLACE", "BACK"};
static const char* const SCREEN_ITEMS[] = {"LIGHT", "SLEEP", "BACK"};
static const char* const GIFT_ITEMS[] = {"A SNACK", "MY HAT STYLE", "MY PLACE", "BACK"};
static const char* const DARE_ITEMS[] = {"ACCEPT", "NOT NOW"};
static const char* const CONFIRM_ITEMS[] = {"NO, KEEP IT", "YES, START OVER"};
static const char* const MENU_NAMES[] = {"FEED", "PLAY", "TRAIN", "BATTLE", "CLEAN", "LIGHT", "HEAL", "STATUS", "BOOK", "MEET", "EXPLORE", "SETTINGS"};
static const Icon* const MENU_ICONS[] = {&IC_FEED, &IC_PLAY, &IC_TRAIN, &IC_BATTLE, &IC_CLEAN, &IC_LIGHT, &IC_MED, &IC_STATUS, &IC_ALBUM, &IC_MEET, &IC_TRIP, &IC_SET};
constexpr int MENU_N = 12;

void Game::goHome() {
  screen = s.stage >= ST_DORMANT ? SC_END : SC_HOME;
  cursor = -1; idleMs = 0; meeting = listening = false;
}
void Game::open(Screen sc) { screen = sc; list = 0; page = 0; idleMs = 0; }

void Game::startAct(Act a, uint16_t frames) { act = a; actT = 0; actLen = frames; screen = SC_ACT; }
void Game::note(const char* a, const char* b) { msg1 = a; msg2 = b; startAct(AC_NOTE, 50); }

void Game::endAct() {
  if (act == AC_HATCH || act == AC_EVOLVE) { s.news = 0; dirty = true; }
  if (act == AC_LOOT) { s.loot = 0; dirty = true; }
  if (act == AC_PRIZE && prof.queueN) { prof.queueN--; memmove(prof.queue, prof.queue + 1, 7); profDirty = true; }
  stats();
  if (act == AC_EAT || act == AC_TREAT || act == AC_CLEAN || act == AC_CURE) startAct(AC_HAPPY, 25);
  else if (meeting) openMeet();
  else if (listening) open(SC_LISTEN);
  else goHome();
}

bool Game::canAct(uint8_t cost, bool grown) {
  if (s.stage == ST_EGG) { note("STILL AN EGG", "HOLD TO WARM IT"); return false; }
  if (s.tripMin) { note("OUT EXPLORING"); return false; }
  if (s.asleep) { note("SHH...", "IT IS ASLEEP"); return false; }
  if (grown && s.stage < ST_CHILD) { note("TOO YOUNG"); return false; }
  if (cost && s.sick) { note("FEELING ILL", "HEAL IT FIRST"); return false; }
  if (s.energy < cost) { note("TOO TIRED", "LET IT REST"); return false; }
  return true;
}

void Game::pat() {
  if (s.stage == ST_EGG) {                          // holding an egg warms it
    s.stageMin++; dirty = true;
    if (s.stageMin >= HATCH_MIN) growUp(); else startAct(AC_HAPPY, 15);
    return;
  }
  if (s.tripMin) { note("OUT EXPLORING"); return; }
  if (s.asleep) { note("ZZZ..."); return; }
  if (!s.patT) { s.mood = clampU(s.mood + 1, 4); s.patT = 30; dirty = true; }
  startAct(AC_HAPPY, 30);
}

void Game::choose() {                                 // hold on a home menu icon
  switch (cursor) {
    case 0: if (canAct(0, false)) open(SC_FEED); break;
    case 1: if (canAct(8, false)) { open(SC_PLAY); gx = 150; gy = 0; gv = 0; gRound = gScore = 0; gHit = false; gT = 0; } break;
    case 2: if (canAct(12, false)) { open(SC_TRAIN); gRound = gScore = gLast = 0; gT = 0; gx = 0; gv = 4; } break;
    case 3:
      if (canAct(15, true)) {
        open(SC_BATTLE);
        int grown = s.stage == ST_ADULT;
        bFoe = WILD[rnd(sizeof WILD)]; bCoat = rnd(COAT_COUNT); bPhase = 0; gT = 0;
        bPow = s.strength * 6 / 10 + rnd(15) + grown * 8 + imin(s.wins / 3, 15);  // foes get tougher as you win
        bMax = bHp = 20 + s.strength / 3 + grown * 10 + (s.nature == NT_LAZY ? 6 : 0);
        bFoeMax = bFoeHp = 20 + bPow * 3 / 4;
        bBoss = s.battles % 6 == 5;                   // every sixth battle is a boss
        if (bBoss) bFoeMax = bFoeHp = bFoeHp * 3 / 2;
        bStyle = bBoss ? 1 + rnd(3) : s.wins < 3 ? 0 : rnd(4);
        bZone = 50;
      }
      break;
    case 4:
      if (!s.mess) { note("ALL CLEAN"); break; }
      s.mess = 0; s.messT = 0; s.dirtyT = 0; dirty = true; startAct(AC_CLEAN, 35); break;
    case 5:
      if (s.tripMin) { note("OUT EXPLORING"); break; }
      if (!s.asleep) { note("NOT BEDTIME YET", "SLEEPS AT 21:00"); break; }
      s.lightOn = !s.lightOn; dirty = true; goHome(); break;
    case 6:
      if (!s.sick) { note("FEELING FINE"); break; }
      s.sick--; dirty = true;
      if (s.sick) note("A BIT BETTER", "ONE MORE DOSE"); else startAct(AC_CURE, 35);
      break;
    case 7: if (s.stage == ST_EGG) note("A WARM EGG", "ALMOST READY"); else open(SC_STATUS); break;
    case 8: open(SC_BOOK); break;
    case 9: if (canAct(0, false)) open(SC_RADIO); break;
    case 10: if (s.tripMin) open(SC_RECALL); else if (canAct(25, true)) open(SC_TRIP); break;
    case 11: open(SC_SET); break;
  }
}

void Game::shortPress() {
  switch (screen) {
    case SC_CLOCK:
      if (page == 0) s.clockMin = (s.clockMin + 60) % 1440;
      else if (page == 1) s.clockMin = s.clockMin / 60 * 60 + (s.clockMin % 60 / 5 * 5 + 5) % 60;
      else if (page == 2) { s.month = s.month % 12 + 1; s.day = imin(s.day, monthDays(s.month)); }
      else s.day = s.day % monthDays(s.month) + 1;
      break;
    case SC_HOME:
      if (s.paused) break;
      if (++cursor >= MENU_N) cursor = 0;
      break;
    case SC_PICK: list = (list + 1) % 6; break;
    case SC_LOOK: case SC_SCREEN: case SC_RADIO: list = (list + 1) % 3; break;
    case SC_FRIENDS: if (friendN) page = (page + 1) % friendN; break;
    case SC_TROPHY: page = (page + 1) % 4; break;
    case SC_NAME: pickLetter(); break;
    case SC_BACKUP: goHome(); break;
    case SC_FEED: case SC_TRIP: case SC_BOOK: case SC_GIFT: list = (list + 1) % 4; break;
    case SC_ALBUM: nextPage(); break;
    case SC_SET: list = (list + 1) % 8; break;
    case SC_CONFIRM: case SC_DARE: case SC_RECALL: list = (list + 1) % 2; break;
    case SC_MEET: if (!greetId && !dareId && !giftId) list = (list + 1) % (peerN + 1); break;
    case SC_STATUS: page = (page + 1) % 4; break;
    default: break;
  }
}

void Game::longPress() {
  switch (screen) {
    case SC_CLOCK:
      if (page < 3) page++;
      else { secAcc = 0; dirty = true; goHome(); }
      break;
    case SC_HOME:
      if (s.paused) { s.paused = 0; dirty = true; }
      else if (cursor < 0) pat();
      else choose();
      break;
    case SC_FEED:
      if (list == 0) {
        if (s.hunger >= 4) { note("NOT HUNGRY"); break; }
        if (s.nature == NT_GREEDY) s.mood = clampU(s.mood + 1, 4);  // dinner is the best part of the day
        s.hunger++; s.hungerT = 0; s.weight = clampU(s.weight + 1, 99); dirty = true; startAct(AC_EAT, 45);
      } else if (list == 1) {
        s.mood = clampU(s.mood + 1, 4); s.weight = clampU(s.weight + 2, 99); dirty = true;
        if (++s.treats > 5 && !s.sick) s.sick = 1;    // too much sugar in one day
        if (s.treats > 200) s.treats = 200;
        startAct(AC_TREAT, 45);
      } else if (list == 2) {
        if (!s.snacks) { note("NO SNACKS", "EXPLORE TO FIND SOME"); break; }
        if (s.hunger >= 4 && s.mood >= 4) { note("NOT HUNGRY"); break; }
        s.snacks--; s.hunger = clampU(s.hunger + 1, 4); s.mood = clampU(s.mood + 1, 4); s.hungerT = 0; dirty = true; startAct(AC_EAT, 45);
      } else goHome();
      break;
    case SC_TRIP: if (list < 3) leave(list); else goHome(); break;
    case SC_RECALL:
      if (list && s.tripMin) { s.tripMin = 0; s.energy = clampU(s.energy - 5, 100); dirty = true; }
      goHome();
      break;
    case SC_SET:
      if (list == 0) askClock();
      else if (list == 1) { s.paused = 1; dirty = true; goHome(); }
      else if (list == 2) open(SC_CONFIRM);
      else if (list == 3) { open(SC_NAME); nmRow = -1; nmPos = 0; nmLen = 0; nmWord = 0; nmT = 0; nmLaps = 0; }
      else if (list == 4) open(SC_LOOK);
      else if (list == 5) open(SC_SCREEN);
      else if (list == 6) open(SC_BACKUP);
      else goHome();
      break;
    case SC_CONFIRM:
      if (list == 1) { s.legacy = 0; s.generation = 0; startLife(); }
      goHome();
      break;
    case SC_STATUS: case SC_ALBUM: case SC_FRIENDS: case SC_TROPHY: case SC_BACKUP: case SC_LISTEN: goHome(); break;
    case SC_BOOK: if (list == 0) open(SC_ALBUM); else if (list == 1) open(SC_FRIENDS); else if (list == 2) open(SC_TROPHY); else goHome(); break;
    case SC_NAME: if (nmLen) { s.name = nmWord; dirty = true; } goHome(); break;
    case SC_LOOK:                                     // step through what you own
      if (list == 0) do prof.hat = (prof.hat + 1) % HAT_COUNT; while (prof.hat && !(prof.hats >> prof.hat & 1));
      else if (list == 1) do prof.scene = (prof.scene + 1) % SCENE_COUNT; while (prof.scene && !(prof.scenes >> prof.scene & 1));
      else { goHome(); break; }
      profDirty = true; break;
    case SC_SCREEN:
      if (list == 0) prof.bright = (prof.bright + 1) % 3;
      else if (list == 1) prof.sleepSel = (prof.sleepSel + 1) % 3;
      else { goHome(); break; }
      profDirty = true; break;
    case SC_GIFT: {
      int k = list;
      if (k == 3) { openMeet(); break; }
      if (k == 0 && !s.snacks) { note("NO SNACKS", "EXPLORE TO FIND SOME"); break; }
      if (k == 1 && !prof.hat) { note("WEAR A HAT FIRST"); break; }
      if (k == 2 && !prof.scene) { note("CHOOSE A PLACE FIRST"); break; }
      openMeet(); greetTries = 0; greetMs = 0; giftId = pal.id; dareSession = 1 + rnd(65535);
      giftKind = k; giftWhat = k == 1 ? prof.hat : k == 2 ? prof.scene : 0;
      break;
    }
    case SC_RADIO:
      if (list == 1) { startListen(); break; }
      if (list) { goHome(); break; }
      radioOk = true; peerN = 0; outReady = false; duelId = 0; refused = 0; nestDone = 0; mineMask = 0; lastFriend = 0; openMeet();
      break;
    case SC_MEET:
      if (dareId) { dareId = 0; break; }              // changed your mind
      if (greetId || giftId) break;
      if (list >= peerN) goHome();
      else { pal = peers[list]; open(SC_PICK); }
      break;
    case SC_PICK: {
      int pick = list;
      if (pick == 3) { open(SC_GIFT); break; }
      if ((pick == 1 || pick == 4) && !fit()) { note(s.stage < ST_CHILD ? "TOO YOUNG" : "NOT FIT TO FIGHT", s.stage < ST_CHILD ? nullptr : "REST OR HEAL IT"); break; }
      if (pick == 2 && !nestReady()) { note(s.eggHeld ? "ONE EGG AT A TIME" : s.stage < ST_ADULT ? "ADULTS ONLY" : "TOO TIRED", s.eggHeld ? "IT HATCHES NEXT" : nullptr); break; }
      openMeet(); greetTries = 0; greetMs = 0;
      if (pick == 0) greetId = pal.id;
      if (pick == 1 || pick == 2 || pick == 4) { dareKind = pick == 4 ? DARE_TEAM : pick - 1; dareId = pal.id; dareSession = 1 + rnd(65535); }
      break;
    }
    case SC_DARE:
      if (list == 0) { Peer p = pal; uint16_t id = duelId; uint8_t kind = dareKind; begin(p, id, kind); queue(TK_YES, p.id, 0, id, kind); }
      else { refused = duelId; Peer p = pal; openMeet(); queue(TK_NO, p.id, 0, refused); }
      break;
    case SC_END: startLife(); goHome(); break;
    default: break;
  }
}

void Game::press() {
  int wide = s.nature == NT_SHY ? 3 : 0;              // shy ones are good at ducking
  if (screen == SC_TITLE) { if (tick > 10) askClock(); }
  else if (screen == SC_PLAY) { if (gT > 20 && gy == 0 && gRound < 8) gv = 20; }
  else if (screen == SC_TRAIN) {
    if (gRound < 3 && gT > 20 && !gLast) {
      int off = iabs(gx - 50);
      gLast = off <= 6 ? 4 : off <= 16 ? 3 : off <= 30 ? 2 : 1;
      gScore += gLast - 1; gT = 100;
    }
  } else if (screen == SC_DUEL && !bUsed) {
    if (bPhase == 1 && gT > 6) {
      int off = iabs(gx - 50);
      gLast = off <= 6 ? 3 : off <= 18 ? 2 : off <= 34 ? 1 : 0;
      bUsed = true; bPhase = 2; gT = 0;
    } else if (bPhase == 3) {
      int off = iabs(gx - 40);
      bUsed = true; bBlock = off <= 5 + wide ? 2 : off <= 12 + wide ? 1 : 0;
    }
  } else if (screen == SC_BATTLE && !bUsed) {
    if (bPhase == 1 && gT > 6) {
      int off = iabs(gx - bZone);
      bUsed = true;
      int q = off <= 6 ? 3 : off <= 18 ? 2 : off <= 34 ? 1 : 0;
      bDmg = q ? (4 + s.strength / 10) * (q + 1) / 2 + (s.nature == NT_BRAVE ? 2 : 0) : 0;
      gLast = q; bPhase = 2; gT = 0;
    } else if (bPhase == 3) {
      bUsed = true;
      int off = iabs(gx - 40);
      bBlock = off <= 5 + wide ? 2 : off <= 12 + wide ? 1 : 0;
    }
  }
}

// ---------------------------------------------------------------- frames
void Game::frame(uint32_t ms, bool b) {
  bool instant = screen == SC_TITLE || screen == SC_PLAY || screen == SC_TRAIN || screen == SC_BATTLE || screen == SC_DUEL;
  if (b && !down) {
    holdMs = 0; eaten = instant; idleMs = 0; pressedOn = screen;
    if (instant) press();
    if (screen == SC_ACT) { eaten = true; if (act == AC_NOTE && actT > 8) actT = actLen; }
  }
  if (screen != pressedOn) eaten = true;
  if (b) {
    holdMs += ms;
    if (!eaten && holdMs >= 450) { eaten = true; longPress(); }
  } else if (down && !eaten) shortPress();
  down = b;
  idleMs += ms;
  if (idleMs > 8000 && screen == SC_HOME) cursor = -1;
  if (idleMs > 60000 && screen == SC_NAME) goHome();
  if (idleMs > 20000 && ((screen >= SC_BOOK && screen < SC_BACKUP) || screen == SC_FEED || screen == SC_STATUS || screen == SC_SET || screen == SC_CONFIRM || screen == SC_RADIO || screen == SC_ALBUM || screen == SC_TRIP || screen == SC_RECALL)) goHome();

  if (radioOn()) stepMeet(ms);
  bool idle = screen == SC_HOME || screen == SC_LISTEN;
  if (idle && s.loot && !s.paused && !s.asleep && !b && tick > 5) startAct(AC_LOOT, 150);
  else if (idle && prof.queueN && !s.paused && !b && cursor < 0 && idleMs > 600) startAct(AC_PRIZE, 75);

  msAcc = imin(msAcc + ms, 200);
  while (msAcc >= 33) {
    msAcc -= 33; tick++;
    if (screen == SC_ACT) { if (++actT >= actLen) endAct(); }
    else if (screen == SC_PLAY) stepPlay();
    else if (screen == SC_TRAIN) stepTrain();
    else if (screen == SC_BATTLE) stepBattle();
    else if (screen == SC_DUEL) stepDuel();
    else if (screen == SC_NAME) stepName();
    else if (screen == SC_HOME && s.stage != ST_EGG && !s.asleep && !s.sick && !s.paused && !s.tripMin && tick % 14 == 0) {
      static const uint8_t TURN[] = {9, 6, 5, 4}, MOVE[] = {90, 25, 65, 45}, STEP[] = {5, 2, 3, 3};  // brave strides, lazy lounges
      if (rnd(TURN[s.nature]) == 0) petDir = -petDir;
      if ((int)rnd(100) < MOVE[s.nature]) petX += petDir * STEP[s.nature];
      if (petX < 6) { petX = 6; petDir = 1; }
      if (petX > 76) { petX = 76; petDir = -1; }
    }
  }
}

// Hop: jump eight rolling rocks
void Game::stepPlay() {
  gT++;
  if (gRound >= 8) {
    if (gT < 45) return;
    s.energy = clampU(s.energy - 8, 100); if (s.weight > 1) s.weight--;
    s.mood = clampU(s.mood + (gScore >= 7 ? 3 : gScore >= 4 ? 2 : 1) + (s.toys ? 1 : 0) + (weather() == 2 ? 1 : 0), 4); s.moodT = 0;  // snow is the best thing to play in
    if (gScore == 8) earn(TR_HOP);
    dirty = true;
    startAct(AC_HAPPY, 30); return;
  }
  if (gy > 0 || gv > 0) { gy += gv; gv -= 3; if (gy <= 0) { gy = 0; gv = 0; } }
  if (gT < 20) return;
  gx -= 3 + gRound / 3;
  if (gx < 34 && gx > 12 && gy < 18) gHit = true;     // gy is in quarter pixels
  if (gx < -8) {
    if (!gHit) gScore++;
    gHit = false; gx = 128 + rnd(40);
    if (++gRound >= 8) gT = 0;
  }
}

// Train: stop the marker in the middle, three times
void Game::stepTrain() {
  gT++;
  if (gRound >= 3) {
    if (gT < 45) return;
    s.strength = clampU(s.strength + gScore / 2, 99);
    s.energy = clampU(s.energy - 12, 100); if (s.weight > 1) s.weight--;
    dirty = true; startAct(AC_HAPPY, 25); return;
  }
  if (gLast) { if (gT >= 118) { gRound++; gLast = 0; gT = gRound < 3 ? 14 : 0; gx = 0; gv = 4 + gRound; } return; }
  if (gT >= 100) gT = 21;
  gx += gv;
  if (gx >= 100) { gx = 100; gv = -gv; }
  if (gx <= 0) { gx = 0; gv = -gv; }
}

// Battle: 0 intro, 1 aim, 2 strike, 3 incoming, 4 hurt, 5 won, 6 lost
void Game::stepBattle() {
  gT++;
  switch (bPhase) {
    case 0: if (gT >= 45) { bPhase = 1; gT = 0; gx = 0; gv = 5; bUsed = false; } break;
    case 1:
      gx += gv;
      if (gx >= 100) { gx = 100; gv = -gv; }
      if (gx <= 0) { gx = 0; gv = -gv; }
      if (gT > 180) { bDmg = 0; gLast = 0; bPhase = 2; gT = 0; }
      break;
    case 2:
      if (gT == 12) bFoeHp = imax(0, bFoeHp - bDmg);
      if (gT >= 30) {
        gT = 0; bUsed = false; bBlock = 0;
        if (bFoeHp <= 0) { bPhase = 5; break; }
        bPhase = 3; gT = 0; gx = 100 + rnd(30); bFeint = 0;
        bSpeed = bStyle == 1 ? 6 + rnd(3) : bStyle == 2 ? 4 : bStyle == 3 ? 2 : 3 + rnd(3);
      }
      break;
    case 3:
      if (bStyle == 2 && bFeint < 14 && gx <= 66) { gx += 2; bFeint++; }  // sneaky: hangs back, then darts in
      else gx -= bStyle == 2 && bFeint ? 7 : bStyle == 3 ? bSpeed + gT / 10 : bSpeed;
      if (gx <= 32) {
        int d = 5 + bPow / 7 + rnd(3) + (bBoss ? 3 : 0);
        bDmg = bBlock == 2 ? 0 : bBlock == 1 ? (d + 1) / 2 : d;
        bHp = imax(0, bHp - bDmg); bPhase = 4; gT = 0;
      }
      break;
    case 4:
      if (gT >= 26) { gT = 0; bUsed = false; if (bHp <= 0) bPhase = 6; else { bPhase = 1; gx = 0; gv = 5 + rnd(3); bZone = s.wins < 5 ? 50 : 25 + rnd(51); } }
      break;
    default:
      if (gT < 60) break;
      s.battles++; s.energy = clampU(s.energy - 15, 100); dirty = true;
      if (bPhase == 5) {
        record(bFoe, bCoat);                          // a wild one for the album
        s.wins++; s.mood = clampU(s.mood + 1, 4); s.strength = clampU(s.strength + 1, 99);
        streak(true);
        if (bBoss) { s.strength = clampU(s.strength + 2, 99); earn(TR_BOSS); prize(); }
        startAct(AC_HAPPY, 30);
      } else {
        streak(false);
        s.mood = clampU(s.mood - 1, 4);
        if (!s.sick && rnd(5) == 0) s.sick = 1;
        goHome();
      }
  }
}

// ---------------------------------------------------------------- profile: trophies, prizes, friends, settings
static const char* const HAT_NAMES[HAT_COUNT] = {"NONE", "LEAF CAP", "FLOWER", "CROWN", "PARTY CONE", "SHELL HELM", "BIG BOW", "TOP HAT"};
static const Icon* const HAT_ICONS[HAT_COUNT] = {nullptr, &IC_HAT1, &IC_HAT2, &IC_HAT3, &IC_HAT4, &IC_HAT5, &IC_HAT6, &IC_HAT7};
static const char* const SCENE_NAMES[SCENE_COUNT] = {"PLAINS", "FOREST", "BEACH", "VOLCANO", "NIGHT SKY", "CAVE"};
static const char* const TROPHY_NAMES[TR_COUNT] = {"FIRST HATCHLING", "FIRST WIN", "TEN WINS", "10 WINS IN A ROW", "BOSS BEATEN", "FIRST FRIEND", "FIVE FRIENDS", "SHADOW GROWN UP",
  "POWER 90", "A LONG, GOOD LIFE", "TEN TRIPS", "EVERY TOY", "12 DINOS RAISED", "GIANT BEATEN", "A SHARED EGG", "PERFECT HOP"};

void Game::clearProfile() { memset(&prof, 0, sizeof prof); prof.magic = PROF_MAGIC; friendN = 0; friendsDirty = true; }
static bool goodProfile(const Profile& in) {
  if (in.magic != PROF_MAGIC || in.crc != checksum(&in, offsetof(Profile, crc))) return false;
  if (in.hat >= HAT_COUNT || in.scene >= SCENE_COUNT || in.bright > 2 || in.sleepSel > 2 || in.queueN > 8 || in.palN > MAX_PALS) return false;
  for (int i = 0; i < in.palN; i++) if (!isPet(in.pals[i].species) || in.pals[i].coat >= COAT_COUNT) return false;
  return true;
}
bool Game::loadProfile(const Profile& in) {
  if (!goodProfile(in)) return false;
  prof = in; prof.more = 0;
  if (!friendN && in.palN) keepPals(in);              // saved before there was a full list
  return true;
}
Profile Game::storeProfile() const {
  Profile o = prof; o.palN = imin(friendN, MAX_PALS);
  memset(o.pals, 0, sizeof o.pals); memcpy(o.pals, friends, o.palN * sizeof(Friend));
  o.crc = checksum(&o, offsetof(Profile, crc)); return o;
}
void Game::keepPals(const Profile& in) { friendN = in.palN; memcpy(friends, in.pals, friendN * sizeof(Friend)); friendsDirty = true; }

static_assert(sizeof(Friend) == 12 && MAX_FRIENDS < 256, "friends are saved as they are");
int Game::storeFriends(uint8_t* o) const {
  uint32_t m = FRIEND_MAGIC; int n = 8 + friendN * (int)sizeof(Friend);
  memcpy(o, &m, 4); o[4] = friendN; o[5] = o[6] = o[7] = 0; memcpy(o + 8, friends, n - 8);
  uint32_t c = checksum(o, n); memcpy(o + n, &c, 4);
  return n + 4;
}
static bool goodFriends(const uint8_t* p, uint32_t n) {
  if (n < 12 || n > (uint32_t)FRIEND_BYTES || n != 12 + p[4] * sizeof(Friend)) return false;
  uint32_t m, c; memcpy(&m, p, 4); memcpy(&c, p + n - 4, 4);
  if (m != FRIEND_MAGIC || c != checksum(p, n - 4)) return false;
  for (int i = 0; i < p[4]; i++) { Friend f; memcpy(&f, p + 8 + i * sizeof f, sizeof f); if (!isPet(f.species) || f.coat >= COAT_COUNT) return false; }
  return true;
}
bool Game::loadFriends(const uint8_t* p, uint32_t n) {
  if (!goodFriends(p, n)) return false;
  friendN = p[4]; memcpy(friends, p + 8, friendN * sizeof(Friend)); friendsDirty = false;
  return true;
}

void Game::tell(uint8_t code) { if (prof.queueN < 8) prof.queue[prof.queueN++] = code; profDirty = true; }
void Game::earn(int t) {
  if (prof.trophies >> t & 1) return;
  prof.trophies |= 1u << t; tell(t);
  if (bits(prof.trophies) % 3 == 0) prize();
}
void Game::prize() {                                  // a hat or scene you do not have yet
  uint8_t left[HAT_COUNT + SCENE_COUNT]; int n = 0;
  for (int i = 1; i < HAT_COUNT; i++) if (!(prof.hats >> i & 1)) left[n++] = 0x40 | i;
  for (int i = 1; i < SCENE_COUNT; i++) if (!(prof.scenes >> i & 1)) left[n++] = 0x80 | i;
  if (!n) { s.snacks = clampU(s.snacks + 2, 9); dirty = true; return; }
  uint8_t c = left[rnd(n)];
  if (c & 0x40) prof.hats |= 1 << (c & 15); else prof.scenes |= 1 << (c & 15);
  tell(c);
}
void Game::stats() {
  if (s.stage < ST_BABY) return;
  if (s.wins >= 10) earn(TR_WINS10);
  if (s.strength >= 90) earn(TR_POWER);
  if (s.trips >= 10) earn(TR_TRIPS);
  if (s.toys == 255) earn(TR_TOYS);
  if (friendN >= 5) earn(TR_FRIENDS5);
}
void Game::streak(bool won) {
  prof.streak = won ? clampU(prof.streak + 1, 250) : 0; profDirty = true;
  if (won) earn(TR_WIN);
  if (prof.streak >= 10) earn(TR_STREAK);
}

// Remembers who you have met, most recent first. result: 1 you won, -1 they did
void Game::remember(const Peer& p, int result) {
  Friend f = {p.id, p.name, 0, 0, p.species, p.coat};
  int i = 0;
  while (i < friendN && friends[i].id != p.id) i++;
  if (i < friendN) { f.wins = friends[i].wins; f.losses = friends[i].losses; }
  else if (friendN < MAX_FRIENDS) friendN++;
  else i = MAX_FRIENDS - 1;                           // even this list has an end: forget the one met longest ago
  for (; i > 0; i--) friends[i] = friends[i - 1];
  if (result > 0) f.wins = clampU(f.wins + 1, 255);
  if (result < 0) f.losses = clampU(f.losses + 1, 255);
  friends[0] = f; profDirty = friendsDirty = true;
  earn(TR_FRIEND);
}

// Names are up to six symbols, five bits each: 1-26 letters, then - ! ?
static const char* nameText(uint32_t n, uint8_t species) {
  static char b[7]; int i = 0;
  for (; i < 6 && (n & 31); i++, n >>= 5) { int c = n & 31; b[i] = c <= 26 ? 'A' + c - 1 : c == 27 ? '-' : c == 28 ? '!' : '?'; }
  b[i] = 0;
  return i ? b : SPRITES[species].name;
}
void Game::pickLetter() {
  if (nmRow < 0) { nmRow = nmPos; nmPos = 0; nmT = 0; return; }
  int c = nmRow * 6 + nmPos + 1; nmRow = -1; nmPos = 0; nmT = 0;
  if (c == 30) { if (nmLen) { nmLen--; nmWord &= ~(31u << (5 * nmLen)); } }
  else if (nmLen < 6) nmWord |= (uint32_t)c << (5 * nmLen++);
}
void Game::stepName() {                               // the highlight moves by itself: press to pick
  if (down || ++nmT < 16) return;
  nmT = 0;
  if (nmRow < 0) nmPos = (nmPos + 1) % 5;
  else if (++nmPos >= 6) { nmPos = 0; if (++nmLaps >= 2) { nmRow = -1; } return; }
  if (nmRow < 0) nmLaps = 0;
}

// ---------------------------------------------------------------- backup codes
static const char B64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
constexpr int BLOB = sizeof(Save) + sizeof(Album) + sizeof(Profile);
static_assert(4 + (BLOB + FRIEND_BYTES + 2) / 3 * 4 + 1 <= CODE_MAX, "backup code does not fit");
int Game::exportCode(char* o) const {
  static uint8_t b[BLOB + FRIEND_BYTES + 2]; memset(b, 0, sizeof b);
  Save a = store(); Album c = storeAlbum(); Profile d = storeProfile(); int len = BLOB;
  if (friendN > MAX_PALS) { d.more = 1; d.crc = checksum(&d, offsetof(Profile, crc)); len += storeFriends(b + BLOB); }
  memcpy(b, &a, sizeof a); memcpy(b + sizeof a, &c, sizeof c); memcpy(b + sizeof a + sizeof c, &d, sizeof d);
  memcpy(o, "PBK-", 4); int n = 4;
  for (int i = 0; i < len; i += 3) {
    uint32_t v = b[i] << 16 | b[i + 1] << 8 | b[i + 2];
    for (int k = 18; k >= 0; k -= 6) o[n++] = B64[v >> k & 63];
  }
  o[n] = 0;
  return n;
}
bool Game::importCode(const char* t) {                // checks everything before changing anything
  static_assert(sizeof(Save) % 4 == 0 && sizeof(Album) % 4 == 0, "");
  while (*t == ' ') t++;
  if (strncmp(t, "PBK-", 4)) return false;
  static uint8_t b[BLOB + FRIEND_BYTES + 6]; int n = 0, k = 0; uint32_t v = 0;
  for (t += 4; *t && *t != ' ' && *t != '\r' && *t != '\n'; t++) {
    const char* at = strchr(B64, *t);
    if (!at || n >= BLOB + FRIEND_BYTES + 2) return false;
    v = v << 6 | (uint32_t)(at - B64);
    if (++k == 4) { b[n++] = v >> 16; b[n++] = v >> 8; b[n++] = v; k = 0; v = 0; }
  }
  if (k || n < BLOB) return false;
  Save a; Album c; Profile d;
  memcpy(&a, b, sizeof a); memcpy(&c, b + sizeof a, sizeof c); memcpy(&d, b + sizeof a + sizeof c, sizeof d);
  if (!goodSave(a) || c.magic != ALBUM_MAGIC || c.crc != checksum(&c, offsetof(Album, crc)) || !goodProfile(d)) return false;
  int size = d.more ? 12 + b[BLOB + 4] * (int)sizeof(Friend) : 0;
  if (n < BLOB + size || n > BLOB + size + 2 || (size && !goodFriends(b + BLOB, size))) return false;
  loadProfile(d);
  if (size) loadFriends(b + BLOB, size); else keepPals(d);
  bool running = screen != SC_TITLE && screen != SC_CLOCK;
  uint16_t clk = s.clockMin; uint8_t mo = s.month, da = s.day;
  loadAlbum(c); load(a);
  if (running) { s.clockMin = clk; s.month = mo; s.day = da; } else askClock();
  dirty = albumDirty = profDirty = friendsDirty = true; secAcc = 0;
  return true;
}

// ---------------------------------------------------------------- meeting other pets
// Packet: 'P' 'K' version, type + coat * 16 | from (4) | to (4) | species + nature * 64, power | session (2) a b | name (4) | checksum (2)
static uint16_t packetSum(const uint8_t* p) {
  uint16_t a = 0x5A, b = 0xC3;
  for (int i = 0; i < PACKET - 2; i++) { a = (a + p[i]) % 255; b = (b + a) % 255; }
  return b << 8 | a;
}
static void put32(uint8_t* p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = v >> (8 * i); }
static uint32_t get32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

void Game::queue(uint8_t type, uint32_t to, uint32_t delayMs, uint16_t session, uint8_t a, uint8_t b) {
  out[0] = 'P'; out[1] = 'K'; out[2] = 5; out[3] = type | s.coat << 4;
  put32(out + 4, myId); put32(out + 8, to);
  out[12] = s.species | s.nature << 6; out[13] = s.strength;
  out[14] = session & 255; out[15] = session >> 8; out[16] = a; out[17] = b;
  put32(out + 18, s.name);
  uint16_t c = packetSum(out); out[22] = c & 255; out[23] = c >> 8;
  outMs = delayMs; outReady = true;
}

bool Game::takePacket(uint8_t* o) {
  if (!radioOn() || !outReady || outMs) return false;
  memcpy(o, out, PACKET); outReady = false;
  return true;
}

void Game::openMeet() {
  open(SC_MEET); meeting = true; listening = false; greetId = dareId = giftId = 0; meetMs = 0; beaconMs = 0;
}

void Game::befriend(const Peer& p) {
  pal = p; greetId = dareId = 0;
  if (p.id != lastFriend) s.friends = clampU(s.friends + 1, 255);
  lastFriend = p.id; giftId = 0; remember(p, 0);
  s.mood = clampU(s.mood + 2, 4); s.moodT = 0; dirty = true;
  startAct(AC_MEET, 130);
}

bool Game::fit() const { return !s.tripMin && s.stage >= ST_CHILD && s.stage <= ST_ADULT && !s.asleep && !s.sick && s.energy >= 15; }

bool Game::ready(uint8_t kind) const { return kind == DARE_EGG ? nestReady() : fit(); }
void Game::begin(const Peer& p, uint16_t session, uint8_t kind) {
  if (kind == DARE_EGG) startNest(p, session); else startDuel(p, session, kind == DARE_TEAM);
}

void Game::startDuel(const Peer& p, uint16_t session, bool team) {
  giftId = 0; bTeam = team;
  pal = p; duelId = session; dareId = greetId = 0;
  open(SC_DUEL); bPhase = 0; gT = 0; gRound = 0; mineMask = foeMask = 0; quietMs = 0; sendMs = 0;
  bFoe = p.species; bCoat = p.coat;
  bMax = bHp = 30 + s.strength / 4 + (s.nature == NT_LAZY ? 6 : 0);
  bFoeMax = bFoeHp = 30 + p.power / 4 + (p.nature == NT_LAZY ? 6 : 0);
  if (team) {                                         // both boards work out the same giant and one shared health bar
    int sum = s.strength + p.power, lazy = (s.nature == NT_LAZY) + (p.nature == NT_LAZY);
    bFoe = WILD[session % sizeof WILD]; bCoat = (session >> 5) % COAT_COUNT;
    bFoeMax = bFoeHp = 56 + sum * 11 / 20; bMax = bHp = 40 + sum / 4 + lazy * 6;
  }
}

void Game::sendRound(int r, uint32_t delayMs) {      // bit 4 says "I already have yours"
  queue(TK_ROUND, pal.id, delayMs, duelId, r, mine[r] | (foeMask >> r & 1) << 4);
}

void Game::gotPacket(const uint8_t* p, int len, int rssi) {
  if (!radioOn() || len != PACKET || p[0] != 'P' || p[1] != 'K' || p[2] != 5) return;
  if (packetSum(p) != (p[22] | p[23] << 8)) return;
  Peer q = {get32(p + 4), 0, (uint8_t)(p[12] & 63), p[13], (int8_t)(rssi < -127 ? -127 : rssi > 0 ? 0 : rssi), (uint8_t)(p[3] >> 4), (uint8_t)(p[12] >> 6), get32(p + 18) & 0x3FFFFFFF};
  uint8_t type = p[3] & 15;
  uint16_t session = p[14] | p[15] << 8;
  if (q.id == myId || !isPet(q.species) || q.coat >= COAT_COUNT || q.power > 99) return;
  bool forMe = get32(p + 8) == myId, looking = screen == SC_MEET || screen == SC_PICK;

  if (looking) {                                      // keep the list of who is around
    int i = 0;
    while (i < peerN && peers[i].id != q.id) i++;
    if (i < MAX_PEERS) {
      if (i == peerN) { if (screen == SC_MEET && list == peerN && peerN) list++; peerN++; }
      peers[i] = q;
    }
  }
  if (!forMe) return;

  if (type == TK_HELLO) {
    if (looking || (screen == SC_ACT && act == AC_MEET && q.id == pal.id)) queue(TK_WAVE, q.id, 60 + rnd(120));
    if (looking) befriend(q);
  } else if (type == TK_WAVE) {
    if (screen == SC_MEET && q.id == greetId) befriend(q);
  } else if (type == TK_DARE) {
    uint8_t kind = p[16];
    if (kind > DARE_TEAM) return;
    if (session == nestDone && q.id == pal.id) { queue(TK_YES, q.id, 60 + rnd(120), session, 1); return; }  // they missed our yes
    if (screen == SC_DUEL) { if (q.id == pal.id && session == duelId) queue(TK_YES, q.id, 60 + rnd(120), duelId, bTeam ? DARE_TEAM : DARE_BATTLE); return; }
    if (screen == SC_DARE && q.id == pal.id) { duelId = session; dareKind = kind; quietMs = 0; return; }
    if (screen != SC_MEET || greetId || giftId) return;
    if (dareId == q.id && kind != dareKind) queue(TK_NO, q.id, 60 + rnd(120), session);
    else if (dareId == q.id) {                        // both asked at once: the lower name tag decides
      uint16_t id = myId < q.id ? dareSession : session;
      begin(q, id, kind);
      queue(TK_YES, q.id, 60 + rnd(120), id, kind);
    } else if (dareId) return;
    else if (!ready(kind) || session == refused) queue(TK_NO, q.id, 60 + rnd(120), session);
    else { pal = q; duelId = session; dareKind = kind; open(SC_DARE); quietMs = 0; }
  } else if (type == TK_YES) {
    if (screen == SC_MEET && dareId == q.id && p[16] == dareKind) begin(q, session, dareKind);
  } else if (type == TK_NO) {
    if (screen == SC_MEET && dareId == q.id && session == dareSession) { dareId = 0; note("MAYBE LATER", "NOT READY NOW"); }
  } else if (type == TK_GIFT) {
    int k = p[16], w = p[17];
    if (session == lastGift && q.id == lastGiftId) { queue(TK_THANKS, q.id, 60 + rnd(120), session); return; }  // already have it
    if (!looking || dareId || k > 2 || (k == 1 && (w < 1 || w >= HAT_COUNT)) || (k == 2 && (w < 1 || w >= SCENE_COUNT))) return;
    lastGift = session; lastGiftId = q.id; pal = q; gotKind = k; gotWhat = w; giftId = greetId = 0;
    if (k == 0) s.snacks = clampU(s.snacks + 1, 9);
    else { if (k == 1) prof.hats |= 1 << w; else prof.scenes |= 1 << w; }
    s.mood = clampU(s.mood + 1, 4); dirty = true; remember(q, 0);
    queue(TK_THANKS, q.id, 60 + rnd(120), session);
    startAct(AC_GIFT, 110);
  } else if (type == TK_THANKS) {
    if (screen == SC_MEET && giftId == q.id && session == dareSession) {
      if (giftKind == 0 && s.snacks) s.snacks--;
      giftId = 0; dirty = true; remember(q, 0); note("GIFT DELIVERED", "THEY LOVED IT");
    }
  } else if (type == TK_ROUND) {
    if (screen == SC_MEET && dareId == q.id && dareKind != DARE_EGG) begin(q, session, dareKind);  // their YES was lost, but they have begun
    int r = p[16];
    if (q.id != pal.id || session != duelId || r >= ROUNDS) return;
    if (screen == SC_DUEL && bPhase < 7) { quietMs = 0; foe[r] = p[17] & 15; foeMask |= 1 << r; }
    if (!(p[17] >> 4 & 1) && (mineMask >> r & 1)) sendRound(r, 60 + rnd(120));  // they still need mine
  }
}

void Game::stepMeet(uint32_t ms) {
  outMs = outMs > ms ? outMs - ms : 0;
  if (screen == SC_DUEL) {
    if (bPhase >= 7) return;
    quietMs += ms; sendMs = sendMs > ms ? sendMs - ms : 0;
    if (quietMs > 25000) { duelId = 0; mineMask = 0; note("LOST SIGNAL", "NOBODY WINS"); return; }
    if (bPhase == 4 && !sendMs && !outReady) { sendRound(gRound, 0); sendMs = 900 + rnd(600); }
    return;
  }
  if (screen == SC_DARE) {
    quietMs += ms;
    if (quietMs > 8000) { openMeet(); return; }       // they stopped asking
  } else if (screen != SC_MEET && screen != SC_PICK && screen != SC_GIFT) return;
  meetMs += ms;
  if (meetMs > 180000) { goHome(); return; }          // the radio is hungry, so do not leave it on
  for (int i = 0; i < peerN;) {
    peers[i].age += ms;
    if (peers[i].age < 12000 || peers[i].id == greetId || peers[i].id == dareId || peers[i].id == giftId) { i++; continue; }
    for (int k = i; k + 1 < peerN; k++) peers[k] = peers[k + 1];
    peerN--; if (screen == SC_MEET && list > i) list--;
  }
  beaconMs = beaconMs > ms ? beaconMs - ms : 0;
  greetMs = greetMs > ms ? greetMs - ms : 0;
  if (outReady) return;
  if (greetId || dareId || giftId) {
    if (greetMs) return;
    if (greetTries++ >= (dareId ? 18 : 6)) { greetId = dareId = giftId = 0; note("NO ANSWER", "TRY AGAIN"); return; }
    if (greetId) queue(TK_HELLO, greetId, rnd(150));
    else if (giftId) queue(TK_GIFT, giftId, rnd(150), dareSession, giftKind, giftWhat);
    else queue(TK_DARE, dareId, rnd(150), dareSession, dareKind);
    greetMs = 900 + rnd(500);
  } else if (!beaconMs) { queue(TK_HERE, 0, 0); beaconMs = 1500 + rnd(1500); }
}

// Battle between boards. Each round both players strike and block, the boards swap
// results, and both work out the same outcome from the same numbers.
// Phases: 0 intro, 1 aim, 2 shown, 3 block, 4 waiting, 5 my blow lands, 6 theirs, 7 result
static int blow(int power, uint8_t nature, uint8_t striker, uint8_t blocker) {
  int q = striker & 3, b = blocker >> 2 & 3;
  int d = q ? (4 + power / 12) * (q + 1) / 2 + (nature == NT_BRAVE ? 2 : 0) : 0;
  return b == 2 ? d / 4 : b == 1 ? (d + 1) / 2 : d;
}
void Game::stepDuel() {
  gT++;
  switch (bPhase) {
    case 0: if (gT >= 60) { bPhase = 1; gT = 0; gx = 0; gv = 5; bUsed = false; } break;
    case 1:
      gx += gv;
      if (gx >= 100) { gx = 100; gv = -gv; }
      if (gx <= 0) { gx = 0; gv = -gv; }
      if (gT > 150) { gLast = 0; bPhase = 2; gT = 0; }
      break;
    case 2: if (gT >= 22) { bPhase = 3; gT = 0; bUsed = false; bBlock = 0; gx = 110 + rnd(40); bSpeed = 3 + rnd(3); } break;
    case 3:
      gx -= bSpeed;
      if (gx <= 32) { mine[gRound] = gLast | bBlock << 2; mineMask |= 1 << gRound; bPhase = 4; gT = 0; sendMs = 0; }
      break;
    case 4:
      if (!(foeMask >> gRound & 1)) break;
      if (bTeam) bDmg = blow(s.strength, s.nature, mine[gRound] & 3, 0) + blow(pal.power, pal.nature, foe[gRound] & 3, 0);
      else bDmg = blow(s.strength, s.nature, mine[gRound], foe[gRound]);
      bFoeHp -= bDmg; bPhase = 5; gT = 0;
      break;
    case 5:
      if (gT < 32) break;
      if (bTeam && bFoeHp <= 0) { bPhase = 6; gT = 32; bDmg = 0; break; }  // down before it could strike back
      if (bTeam) {
        int half = (14 + (s.strength + pal.power) / 20 + (duelId + gRound * 7) % 5) / 2;
        auto cut = [&](uint8_t v) { int b = v >> 2 & 3; return b == 2 ? half / 4 : b == 1 ? (half + 1) / 2 : half; };
        bDmg = cut(mine[gRound]) + cut(foe[gRound]);
      } else bDmg = blow(pal.power, pal.nature, foe[gRound], mine[gRound]);
      bHp -= bDmg; bPhase = 6; gT = 0;
      break;
    case 6:
      if (gT < 32) break;
      gT = 0;
      if (bHp > 0 && bFoeHp > 0 && gRound + 1 < ROUNDS) { gRound++; bPhase = 1; gx = 0; gv = 5 + gRound / 2; bUsed = false; break; }
      bPhase = 7;
      if (bTeam) {
        s.energy = clampU(s.energy - 15, 100); dirty = true; remember(pal, 0);
        if (bFoeHp <= 0) { record(bFoe, bCoat); s.mood = 4; s.strength = clampU(s.strength + 2, 99); earn(TR_GIANT); prize(); }
        break;
      }
      remember(pal, bHp > bFoeHp ? 1 : bHp < bFoeHp ? -1 : 0);
      if (bHp != bFoeHp) streak(bHp > bFoeHp);
      s.battles++; s.energy = clampU(s.energy - 15, 100);
      if (bHp > bFoeHp) { s.wins++; s.strength = clampU(s.strength + 1, 99); s.mood = clampU(s.mood + 1, 4); }
      else if (bHp < bFoeHp && s.mood > 1) s.mood--;
      dirty = true;
      break;
    case 7: if (gT >= 110) openMeet(); break;
  }
}

// ---------------------------------------------------------------- expeditions
static const char* const TRIP_ITEMS[] = {"CREEK      30 MIN", "FERN WOOD   1 HR", "VOLCANO     2 HR", "BACK"};
static const char* const RECALL_ITEMS[] = {"LET IT EXPLORE", "CALL IT HOME"};
static const char* const TOY_NAMES[8] = {"A FINE STICK", "A ROUND STONE", "A SPIRAL SHELL", "A LEAF KITE", "A LOG DRUM", "A CRYSTAL", "A REED WHISTLE", "A BARK HAT"};
static const Icon* const TOY_ICONS[8] = {&IC_TOY0, &IC_TOY1, &IC_TOY2, &IC_TOY3, &IC_TOY4, &IC_TOY5, &IC_TOY6, &IC_TOY7};
static const char* const STORIES[12][2] = {
  {"IT CHASED A BEETLE", "THE BEETLE WON"}, {"IT NAPPED ON A ROCK", "THE ROCK WAS WARM"}, {"IT FOUND AN ECHO", "THEY ARGUED"},
  {"IT FELL IN A PUDDLE", "TWICE, ON PURPOSE"}, {"IT MET A SNAIL", "THEY RACED. A TIE"}, {"IT CLIMBED A HILL", "AND ROLLED BACK DOWN"},
  {"IT SAW A SHOOTING STAR", "OR A LOST FIREFLY"}, {"IT FOLLOWED FOOTPRINTS", "THEY WERE ITS OWN"}, {"IT ROARED AT THUNDER", "THUNDER ROARED BACK"},
  {"IT DUG A BIG HOLE", "THEN FORGOT WHY"}, {"IT WORE A FERN", "VERY FANCY"}, {"IT GUARDED A LOG", "THE LOG IS SAFE"}};

void Game::leave(int place) {
  static const uint8_t MINS[] = {30, 60, 120};
  int m = MINS[place] + (s.nature == NT_LAZY ? MINS[place] / 4 : 0);  // lazy ones dawdle
  if (s.clockMin < MORNING || s.clockMin + m >= NIGHT) { note("TOO LATE TODAY", "HOME BEFORE 21:00"); return; }
  if (!s.hunger) { note("TOO HUNGRY", "FEED IT FIRST"); return; }
  s.tripMin = m; s.place = place; dirty = true; goHome();
}

// Loot is kind * 16 + detail: 1 snacks, 2 toy, 3 story, 4 power
void Game::comeBack() {
  s.energy = clampU(s.energy - 20, 100); s.hunger = clampU(s.hunger - 1, 4); s.mood = clampU(s.mood + 1, 4);
  s.trips = clampU(s.trips + 1, 255); dirty = true;
  int r = rnd(100) + s.place * 8 + (s.nature == NT_BRAVE ? 8 : 0) - (s.nature == NT_GREEDY ? 20 : 0);
  int kind = r < 35 ? 1 : r < 65 ? 2 : r < 88 ? 3 : 4, what = 0;
  if (kind == 2 && s.toys == 255) kind = 1;           // nothing left to find
  if (kind == 1) { what = 1 + s.place; s.snacks = clampU(s.snacks + what, 9); }
  else if (kind == 2) { what = rnd(8); while (s.toys >> what & 1) what = (what + 1) % 8; s.toys |= 1 << what; }
  else if (kind == 3) { what = rnd(12); s.mood = clampU(s.mood + 1, 4); }
  else { what = 1 + s.place; s.strength = clampU(s.strength + what, 99); }
  s.loot = kind << 4 | what;
}

void Game::drawLoot() {
  int kind = s.loot >> 4, what = s.loot & 15;
  if (kind >= 5) { drawMeshGift(); return; }
  center("IT CAME BACK!", 0);
  int x = imin(actT * 2, 48);
  if (kind == 3 && actT > 30) {
    me(48, 9, 2, tick / 6 % 2); center(STORIES[what % 12][0], 46); center(STORIES[what % 12][1], 56);
    return;
  }
  rect(0, 45, 128, 1, 1); me(x, 13, 2, actT < 24 ? actT / 4 % 2 : tick / 10 % 2);
  if (actT < 30) return;
  if (kind == 1) { for (int i = 0; i < what; i++) icon(IC_SNACK, 90 + i * 10, 36); center("FOUND SNACKS!", 52); }
  else if (kind == 2) { icon(*TOY_ICONS[what & 7], 94, 34); center(TOY_NAMES[what & 7], 52); }
  else { icon(IC_BOLT, 94, 30); center("IT FEELS STRONGER!", 52); }
}

// ---------------------------------------------------------------- gifts from the mesh
// Listens to MeshCore and Meshtastic in turn and never answers. Messages are encrypted and stay that way:
// only the part that travels in the clear is looked at, and it becomes a fingerprint to spot repeats.
void Game::startListen() {
  if (s.meshN >= MESH_GIFTS) { note("ALL GIFTS FOUND", "TRY TOMORROW"); return; }
  open(SC_LISTEN); radioOk = true; meeting = false; listening = true; outReady = false;
  listenMin = MESH_LISTEN; heardN = 0; tastic = false;
}

bool Game::gotMesh(const uint8_t* p, int len) {
  if (!listening || len < 2 || p[0] >> 6) return false;  // only the packet version known today
  int route = p[0] & 3, type = p[0] >> 2 & 15, at = route == 0 || route == 3 ? 5 : 1;
  if (type != 2 && type != 5) return false;           // direct and channel messages, not adverts or acks
  if (at >= len) return false;
  int size = (p[at] >> 6) + 1, path = (p[at] & 63) * size;
  at += 1 + path;
  if (size == 4 || path > 64 || len - at < (type == 2 ? 20 : 19)) return false;  // too short to hold a message
  uint32_t h = 2166136261u ^ type;                    // the path is left out: it grows at every repeater
  for (int i = at; i < len; i++) h = (h ^ p[i]) * 16777619u;
  return heardNew(h, route < 2 ? p[at - 1 - path] & 63 : -1);  // flooded: one entry per repeater so far. Direct: the way ahead, so no telling
}

// Every packet starts with to (4) from (4) id (4) flags channel next relay. What kind it is stays encrypted, so all count.
bool Game::gotTastic(const uint8_t* p, int len) {
  if (!listening || len <= 16 || !get32(p + 4) || !get32(p + 8)) return false;
  uint32_t h = 2166136261u;                           // sender and id stay the same at every relay
  for (int i = 4; i < 12; i++) h = (h ^ p[i]) * 16777619u;
  int start = p[12] >> 5, left = p[12] & 7;           // hops allowed at the start, and still left
  return heardNew(h, start && start >= left ? start - left : -1);
}

bool Game::heardNew(uint32_t h, int hops) {
  if (!h) h = 1;
  for (uint32_t k : heard) if (k == h) return false;
  heard[heardAt] = h; heardAt = (heardAt + 1) % 16;
  if (heardN < 999) heardN++;
  if (!s.meshRest && !s.loot && s.meshN < MESH_GIFTS) meshGift(hops);
  return true;
}

// Uses the loot slot, so the light blinks until it is opened: 5 snack, 6 toy, 7 cheer, 8 parcel
// The farther it came, the better: each hop, up to 6, moves odds from snacks and cheers to toys and parcels.
void Game::meshGift(int hops) {
  int far = hops < 0 ? 0 : imin(hops, 6), r = rnd(100), what = 0;
  int snack = 50 - 6 * far, toy = snack + 20 + 4 * far, cheer = toy + 22 - 2 * far;
  int kind = r < snack ? 5 : r < toy ? 6 : r < cheer ? 7 : 8;
  giftHops = hops;
  if (kind == 6 && s.toys == 255) kind = 5;
  if (kind == 5) s.snacks = clampU(s.snacks + 1, 9);
  else if (kind == 6) { what = rnd(8); while (s.toys >> what & 1) what = (what + 1) % 8; s.toys |= 1 << what; }
  else if (kind == 7) { s.mood = clampU(s.mood + 1, 4); s.moodT = 0; }
  else prize();
  s.loot = kind << 4 | what; s.meshN++; s.meshRest = MESH_REST; dirty = true;
}

void Game::drawMeshGift() {
  int kind = s.loot >> 4, what = s.loot & 15, t = actT, y = imin(t * 2 - 12, 35);
  if (t >= 24) center("A GIFT FROM THE MESH", 0);
  rect(0, 45, 128, 1, 1); me(34, 13, t > 24 ? 2 : 0, tick / 8 % 2);
  if (t < 75) {                                       // floats down on a leaf, lands, wobbles
    int x = 88 + (t > 24 ? t / 3 % 2 : 0);
    box(x, y, 13, 10); rect(x + 6, y, 1, 10, 1); rect(x, y + 4, 13, 1, 1);
    if (t < 24) { line(x, y, x + 3, y - 7); line(x + 12, y, x + 9, y - 7); rect(x - 1, y - 9, 15, 2, 1); }
    else {
      rect(x + 3, y - 2, 3, 2, 1); rect(x + 7, y - 2, 3, 2, 1);
      if (!giftHops) center("FROM CLOSE BY", 52);
      else if (giftHops > 0) { text("FROM", 16, 52); int e = num(giftHops, 46, 52); text(giftHops == 1 ? "HOP AWAY" : "HOPS AWAY", e + 6, 52); }
    }
    return;
  }
  if (kind == 6) icon(*TOY_ICONS[what & 7], 90, 34); else icon(kind == 5 ? IC_SNACK : kind == 7 ? IC_HEART : IC_SPARK, 90, 34);
  center(kind == 5 ? "A SNACK!" : kind == 6 ? TOY_NAMES[what & 7] : kind == 7 ? "A CHEERFUL HELLO" : "A SPECIAL PARCEL!", 52);
}

void Game::drawListen() {
  if (!radioOk) { center("RADIO PROBLEM", 20); center("HOLD: BACK", 50); return; }
  center(tastic ? "LISTENING: MESHTASTIC" : "LISTENING: MESHCORE", 0);
  me(48, 9, s.asleep ? 1 : 0, tick / 14 % 2);
  int r = 3 - tick / 8 % 4;                           // waves come in, none go out
  for (int k = r; k < 3; k++) { rect(88 + k * 7, 23 - k * 3, 2, 6 + k * 6, 1); rect(38 - k * 7, 23 - k * 3, 2, 6 + k * 6, 1); }
  text("HEARD", 0, 46); num(heardN, 36, 46);
  text("GIFTS", 74, 46); int x = num(s.meshN, 110, 46); text("/", x, 46); num(MESH_GIFTS, x + 6, 46);
  if (s.loot) center("A GIFT IS WAITING", 56);        // asleep: it opens in the morning
  else if (s.meshN >= MESH_GIFTS) center("ALL GIFTS FOUND", 56);
  else if (s.meshRest) { text("NEXT GIFT IN", 10, 56); x = num(s.meshRest, 88, 56); text("MIN", x + 6, 56); }
  else center("HOLD: STOP", 56);
}

// ---------------------------------------------------------------- eggs from friends
bool Game::nestReady() const { return s.stage == ST_ADULT && !s.asleep && !s.sick && !s.tripMin && !s.eggHeld && s.energy >= 20; }

// Each board makes its own egg, so the two are siblings rather than twins.
void Game::startNest(const Peer& p, uint16_t session) {
  pal = p; dareId = greetId = giftId = 0; nestDone = session; remember(p, 0);
  s.eggHeld = 1;
  s.eggCoat = rnd(10) == 0 ? rnd(COAT_COUNT) : rnd(2) ? s.coat : p.coat;
  s.eggNature = rnd(10) == 0 ? rnd(NATURE_COUNT) : rnd(2) ? s.nature : p.nature;
  s.eggPower = (s.strength + p.power) / 12;
  s.energy = clampU(s.energy - 10, 100); s.mood = 4; dirty = true;
  startAct(AC_NEST, 160);
}

// ---------------------------------------------------------------- album
static const uint8_t PAGES[] = {
  SP_NIB, SP_CHERT, SP_TUFFLE, SP_QUIBBLE, SP_FLINTLET, SP_SKITTER, SP_LUMPKIN, SP_GRUMBIT, SP_SLOUCH,
  SP_PRISMAW, SP_GARNOX, SP_OPALISK, SP_MICANECK, SP_WILLOWBACK, SP_FELDSPIRE, SP_BASALHORN, SP_SHALERAM, SP_GNEISSAW,
  SP_BOULDOZE, SP_LOAMBELLY, SP_TARNBACK, SP_SLATEBACK, SP_RUBBLEFIN, SP_CROOKNECK,
  SP_DUSTCLAW, SP_STALAGDON, SP_CINDERSAIL, SP_GRITWING, SP_SILTSNAP, SP_CRAGTAIL};
constexpr int PAGE_N = sizeof PAGES;
static_assert(PAGE_N == SP_COUNT - 1, "every dinosaur needs an album page");

void Game::clearAlbum() { memset(&album, 0, sizeof album); album.magic = ALBUM_MAGIC; }
bool Game::loadAlbum(const Album& in) {
  if (in.magic != ALBUM_MAGIC || in.crc != checksum(&in, offsetof(Album, crc))) return false;
  album = in;
  for (auto& c : album.coats) c &= (1 << COAT_COUNT) - 1;
  return true;
}
Album Game::storeAlbum() const { Album o = album; o.crc = checksum(&o, offsetof(Album, crc)); return o; }
void Game::record(uint8_t species, uint8_t coat) {
  if (species == SP_EGG || species >= SP_COUNT || coat >= COAT_COUNT || (album.coats[species] >> coat & 1)) return;
  album.coats[species] |= 1 << coat; albumDirty = true;
  int n = 0;
  for (int i = 1; i < SP_COUNT; i++) n += isPet(i) && album.coats[i];
  if (n >= 12) earn(TR_DINOS);
}
void Game::nextPage() {                               // page 0 is the overview, then only what you have found
  do page = (page + 1) % (PAGE_N + 1); while (page && !album.coats[PAGES[page - 1]]);
}

// ---------------------------------------------------------------- drawing
void Game::px(int x, int y, int c) {
  if (x < 0 || y < 0 || x > 127 || y > 63) return;
  uint8_t m = 1 << (y & 7); uint8_t& b = fb[x + (y >> 3) * 128];
  if (c) b |= m; else b &= ~m;
}
void Game::rect(int x, int y, int w, int h, int c) { for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) px(x + i, y + j, c); }
void Game::box(int x, int y, int w, int h) { rect(x, y, w, h, 1); rect(x + 1, y + 1, w - 2, h - 2, 0); }
void Game::icon(const Icon& ic, int x, int y, int c) {
  for (int j = 0; j < ic.h; j++) for (int i = 0; i < ic.w; i++) if (ic.row[j] >> (15 - i) & 1) px(x + i, y + j, c);
}
void Game::text(const char* t, int x, int y, int c, int k) {
  for (; *t; t++, x += 6 * k) {
    int g = *t; if (g >= 'a' && g <= 'z') g -= 32;
    if (g < 32 || g > 95) continue;
    for (int i = 0; i < 5; i++) for (int j = 0; j < 7; j++) if (FONT[g - 32][i] >> j & 1) rect(x + i * k, y + j * k, k, k, c);
  }
}
void Game::center(const char* t, int y, int c, int k) { text(t, 64 - ((int)strlen(t) * 6 * k - k) / 2, y, c, k); }
int Game::num(int v, int x, int y, int c, int pad) {
  char b[8]; int i = 7; b[7] = 0;
  do { b[--i] = '0' + v % 10; v /= 10; pad--; } while ((v || pad > 0) && i);
  text(b + i, x, y, c); return x + (7 - i) * 6;
}
void Game::bar(int x, int y, int w, int v, int m) { box(x, y, w, 7); rect(x + 2, y + 2, imax(0, (w - 4) * imin(v, m) / m), 3, 1); }
void Game::pips(const Icon& on, const Icon& off, int x, int y, int n) { for (int i = 0; i < 4; i++) icon(i < n ? on : off, x + i * 9, y); }
void Game::drawClock(int x, int y) { x = num(s.clockMin / 60, x, y, 1, 2); text(":", x, y); num(s.clockMin % 60, x + 6, y, 1, 2); }

// Coat patterns: which body pixels are dark. x runs tail to head, y runs top to feet.
static bool painted(uint8_t coat, int x, int y) {
  switch (coat) {
    case CT_SPOTS: { int a = (x + (y / 6 % 2) * 3) % 6, b = y % 6; return a < 2 && b < 2; }
    case CT_STRIPES: return x % 4 == 0;
    case CT_BANDS: return y % 4 == 0;
    case CT_SPECKLES: return (x * 7 + y * 11 + x * y) % 9 == 0;
    case CT_SADDLE: return y < 21 && x < 20 && (x + y) % 2 == 0;
    case CT_CHEVRONS: return (y + iabs(x % 8 - 4)) % 6 == 0;
    case CT_SOCKS: return y > 24 && y % 2 == 0;
    case CT_PATCHES: return (x / 5 * 3 + y / 5 * 5) % 4 == 0 && (x + y) % 2 == 0;
    case CT_SHADOW: return true;
    case CT_FROST: { int a = x % 7, b = y % 7; return (a == 3 && b > 1 && b < 5) || (b == 3 && a > 1 && a < 5); }
    case CT_BLOOM: return iabs(x % 6 - 2) + iabs(y % 6 - 2) == 1;
    case CT_SUNNY: return (x - y + 64) % 5 == 0;
    case CT_EMBER: return (y + x % 4 * 3) % 7 < 2;
    default: return false;
  }
}

// Sprites are drawn facing right; left flips them.
// face: 0 open, 1 closed, 2 happy, 3 hurt. squash drops the body by one pixel for idle motion.
void Game::sprite(uint8_t id, int x, int y, int fc, bool squash, bool left, uint8_t coat) {
  const Sprite& sp = SPRITES[id];
  auto at = [&](int i, int j) {
    if (squash) { if (j == 0) return false; if (j <= 26) j--; }
    return i >= 0 && j >= 0 && i < 32 && j < 32 && (sp.row[j] >> (left ? i : 31 - i) & 1);
  };
  for (int j = -1; j < 33; j++) for (int i = -1; i < 33; i++) {
    if (at(i, j)) {
      bool dark = false;                              // only well inside the outline, and never by the eye
      if (coat) {
        int sx = left ? 31 - i : i, sy = j - (squash && j <= 26 ? 1 : 0), ex = sx - sp.eyeL, ey = sy - sp.eyeY;
        bool byEye = id != SP_EGG && ex >= -3 && ex <= 4 && ey >= -3 && ey <= 5;
        dark = !byEye && at(i - 1, j) && at(i + 1, j) && at(i, j - 1) && at(i, j + 1) && painted(coat, sx, sy);
      }
      px(x + i, y + j, !dark);
    }
    else if (at(i - 1, j) || at(i + 1, j) || at(i, j - 1) || at(i, j + 1)) px(x + i, y + j, 0);
  }
  if (id == SP_EGG) return;
  for (int e = 0; e < (sp.eyeL == sp.eyeR ? 1 : 2); e++) {
    int e0 = e ? sp.eyeR : sp.eyeL, ex = x + (left ? 30 - e0 : e0), ey = y + sp.eyeY + (squash ? 1 : 0);
    if (fc == 0) rect(ex, ey, 2, 3, 0);
    else if (fc == 1) rect(ex - 1, ey + 2, 4, 1, 0);
    else if (fc == 2) { rect(ex, ey, 2, 1, 0); px(ex - 1, ey + 1, 0); px(ex + 2, ey + 1, 0); }
    else { px(ex - 1, ey, 0); px(ex + 1, ey, 0); px(ex, ey + 1, 0); px(ex - 1, ey + 2, 0); px(ex + 1, ey + 2, 0); }
  }
}

// ---------------------------------------------------------------- hats, scenes, weather
void Game::line(int x, int y, int x2, int y2) {
  int dx = iabs(x2 - x), dy = -iabs(y2 - y), sx = x < x2 ? 1 : -1, sy = y < y2 ? 1 : -1, e = dx + dy;
  for (;;) { px(x, y, 1); if (x == x2 && y == y2) return; int k = 2 * e; if (k >= dy) { e += dy; x += sx; } if (k <= dx) { e += dx; y += sy; } }
}
void Game::hatOn(uint8_t id, int x, int y, bool squash, bool left, uint8_t hat) {
  if (!hat || hat >= HAT_COUNT || id == SP_EGG) return;
  const Sprite& sp = SPRITES[id]; const Icon& ic = *HAT_ICONS[hat];
  auto lit = [&](int j) { return j >= 0 && (sp.row[j] >> (31 - sp.eyeL) & 1); };
  int top = sp.eyeY;                                  // climb from the eye to the top of the head
  while (lit(top - 1) || lit(top - 2)) top--;
  int cx = x + (left ? 31 - sp.eyeL : sp.eyeL), x0 = cx - ic.w / 2, y0 = imax(0, y + top + (squash ? 1 : 0) - ic.h + 1);
  for (int j = -1; j <= ic.h; j++) for (int i = -1; i <= ic.w; i++) {
    auto at = [&](int a, int b) { return a >= 0 && b >= 0 && a < ic.w && b < ic.h && (ic.row[b] >> (15 - a) & 1); };
    if (at(i, j)) px(x0 + i, y0 + j, 1);
    else if (at(i - 1, j) || at(i + 1, j) || at(i, j - 1) || at(i, j + 1)) px(x0 + i, y0 + j, 0);
  }
}
void Game::me(int x, int y, int fc, bool squash, bool left) {
  sprite(s.species, x, y, fc, squash, left, s.coat); hatOn(s.species, x, y, squash, left, prof.hat);
}
void Game::giant(uint8_t id, int x, int y, uint8_t coat, bool hurt) {  // half as big again, facing left
  const Sprite& sp = SPRITES[id];
  auto at = [&](int i, int j) { return i >= 0 && j >= 0 && i < 32 && j < 32 && (sp.row[j] >> i & 1); };
  for (int j = 0; j < 48; j++) for (int i = 0; i < 48; i++) {
    int a = i * 2 / 3, b = j * 2 / 3, sx = 31 - a, ex = sx - sp.eyeL, ey = b - sp.eyeY;
    if (!at(a, b)) continue;
    bool eye = ex >= 0 && ex < 2 && ey >= 0 && ey < 3, byEye = ex >= -3 && ex <= 4 && ey >= -3 && ey <= 5;
    bool inside = at(a - 1, b) && at(a + 1, b) && at(a, b - 1) && at(a, b + 1);
    px(x + i, y + j, !(eye || (hurt && (i + j) % 2) || (!byEye && inside && painted(coat, sx, b))));
  }
}

// 0 clear, 1 rain, 2 snow, 3 falling leaves. Changes four times a day and follows the season.
int Game::weather() const {
  uint32_t h = (s.month * 31u + s.day) * 4 + s.clockMin / 360;
  h *= 2654435761u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
  int r = h % 100, q = s.month % 12 / 3;              // 0 winter, 1 spring, 2 summer, 3 autumn
  if (q == 0) return r < 50 ? 2 : 0;
  if (q == 1) return r < 45 ? 1 : 0;
  if (q == 2) return r < 20 ? 1 : 0;
  return r < 40 ? 3 : r < 60 ? 1 : 0;
}
void Game::drawScene() {
  int t = tick;
  switch (prof.scene) {
    case 1:
      for (int i = 0; i < 5; i++) { int x = 4 + i * 29, h = 14 + i * 7 % 9; line(x, 50 - h, x - 6, 46); line(x, 50 - h, x + 6, 46); line(x - 6, 46, x + 6, 46); rect(x, 46, 1, 5, 1); }
      break;
    case 2:
      for (int y = 0; y < 3; y++) for (int x = 0; x < 128; x++) if ((x + y * 5 + t / 10) % 12 < 5) px(x, 40 + y * 4 - ((x + y * 5 + t / 10) % 12 == 2), 1);
      line(112, 38, 116, 20); line(116, 20, 106, 22); line(116, 20, 124, 23); line(116, 20, 110, 15); line(116, 20, 123, 15);
      break;
    case 3:
      line(70, 50, 92, 20); line(92, 20, 102, 20); line(102, 20, 125, 50); line(92, 20, 97, 23); line(97, 23, 102, 20);
      for (int i = 0; i < 4; i++) { int k = (t / 4 + i * 5) % 20; px(97 + (i * 7 + k) % 5 - 2, 19 - k / 2, 1); px(98 + (i * 7 + k) % 5 - 2, 19 - k / 2, 1); }
      break;
    case 4:
      for (int i = 0; i < 16; i++) if ((t / 12 + i) % 9) px(i * 37 % 128, 10 + i * 23 % 34, 1);
      for (int j = -6; j <= 6; j++) for (int i = -6; i <= 6; i++) if (i * i + j * j <= 36 && (i - 3) * (i - 3) + (j + 2) * (j + 2) > 30) px(104 + i, 18 + j, 1);
      break;
    case 5:
      for (int i = 0; i < 9; i++) { int x = 3 + i * 15, h = 5 + i * 5 % 11; line(x - 4, 9, x, 9 + h); line(x + 4, 9, x, 9 + h); }
      if (t / 6 % 20 < 12) px(63, 18 + t / 6 % 20 * 3, 1);
      break;
  }
}
void Game::drawWeather() {
  if (prof.scene == 5) return;                        // it is dry in the cave
  int w = weather(), t = tick;
  for (int i = 0; w && i < 14; i++) {
    int sx = i * 47 % 128, sy = i * 29 % 42;
    if (w == 1) { int y = 9 + (sy + t * 3) % 42; px(sx, y, 1); px(sx, y - 1, 1); }
    else if (w == 2) px((sx + (t / 9 + i) % 4) % 128, 9 + (sy + t / 3) % 42, 1);
    else if (i < 7) { int y = 9 + (sy + t / 2) % 42, x = (sx + t / 3 + (t / 8 + i) % 5) % 128; px(x, y, 1); px(x + 1, y + (t / 8 + i) % 2, 1); }
  }
}

static const char* const MONTHS[12] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
void Game::drawPrize() {
  uint8_t c = prof.queue[0]; int id = c & 15;
  box(4, 8, 120, 48); for (int i = 0; i < 4; i++) icon(IC_SPARK, 9 + i % 2 * 104, 13 + i / 2 * 32, (tick / 6 + i) % 2);
  if (c & 0x40) { center("NEW HAT!", 14); icon(*HAT_ICONS[id % HAT_COUNT], 60, 26); center(HAT_NAMES[id % HAT_COUNT], 42); }
  else if (c & 0x80) { center("NEW PLACE!", 14); icon(IC_TRIP, 59, 26); center(SCENE_NAMES[id % SCENE_COUNT], 42); }
  else { center("TROPHY!", 14); icon(IC_CUP, 59, 25); center(TROPHY_NAMES[id], 42); }
}
void Game::drawGift() {
  center("A GIFT FROM", 0); center(nameText(pal.name, pal.species), 9); rect(0, 51, 128, 1, 1);
  me(14, 19, 2, tick / 8 % 2);
  if (gotKind == 1) icon(*HAT_ICONS[gotWhat], 72, 30); else icon(gotKind ? IC_TRIP : IC_SNACK, 72, 30);
  center(gotKind == 1 ? HAT_NAMES[gotWhat] : gotKind == 2 ? SCENE_NAMES[gotWhat] : "A SNACK", 55);
}
void Game::drawFriends() {
  if (!friendN) { center("NO FRIENDS YET", 20); center("CHOOSE MEET", 32); return; }
  const Friend& f = friends[page % friendN];
  center(nameText(f.name, f.species), 0); sprite(f.species, 6, 16, 0, tick / 14 % 2, true, f.coat); rect(0, 48, 44, 1, 1);
  text("YOU WON", 50, 18); num(f.wins, 104, 18); text("THEY WON", 50, 31); num(f.losses, 104, 31);
  int x = num(page % friendN + 1, friendN > 99 ? 43 : 52, 56); text("/", x, 56); num(friendN, x + 6, 56);
}
void Game::drawTrophies() {
  int x = num(bits(prof.trophies), 90, 0); text("/16", x, 0); text("TROPHIES", 4, 0); rect(0, 9, 128, 1, 1);
  for (int i = 0; i < 4; i++) {
    int k = page * 4 + i, y = 14 + i * 12; bool got = prof.trophies >> k & 1;
    if (got) icon(IC_CUP, 2, y - 1); else box(4, y + 1, 5, 5);
    text(TROPHY_NAMES[k], 18, y);
  }
}
void Game::drawName() {
  static const char* const ROWS[5] = {"ABCDEF", "GHIJKL", "MNOPQR", "STUVWX", "YZ-!?<"};
  center("NAME YOUR PET", 0);
  if (nmLen) center(nameText(nmWord, SP_EGG), 11, 1, 2); else center("_", 11, 1, 2);
  for (int r = 0; r < 5; r++) {
    int x = r < 3 ? 2 + r * 44 : 24 + (r - 3) * 44, y = r < 3 ? 31 : 42; bool on = nmRow < 0 && nmPos == r;
    if (on) rect(x - 1, y - 1, 38, 9, 1);
    text(ROWS[r], x, y, !on);
    if (nmRow == r) { rect(x - 1 + nmPos * 6, y - 1, 7, 9, 1); char c[2] = {ROWS[r][nmPos], 0}; text(c, x + nmPos * 6, y, 0); }
  }
  center("PRESS:PICK HOLD:SAVE", 56);
}

void Game::drawHome() {
  int bob = tick / 14 % 2;
  if (s.asleep && !s.lightOn) {
    int zy = 26 - tick / 10 % 3 * 5;
    text("Z", 76, zy + 8); text("Z", 84, zy);
    rect(44, 49, 40, 1, 1);
    for (int x = 48; x < 80; x += 3) px(x, 47 - (x % 2), 1);  // a sleeping mound in the dark
    for (int i = 0; i < 5; i++) px((i * 29 + 9) % 128, 14 + i * 13 % 20, tick / 20 % 5 != (uint32_t)i);
  } else if (s.tripMin) {
    rect(0, 51, 128, 1, 1);
    for (int i = 0; i < s.mess; i++) icon(IC_MESS, 116 - i * 12, 43);
    for (int i = 0; i < 1 + (int)(tick / 12 % 7); i++) { px(20 + i * 9, 47 - i % 2 * 2, 1); px(21 + i * 9, 47 - i % 2 * 2, 1); px(22 + i * 9, 46 - i % 2 * 2, 1); }
    center("OUT EXPLORING", 18);
    int h = s.tripMin / 60, x = num(h, 34, 30); text("H", x, 30); x = num(s.tripMin % 60, x + 12, 30, 1, 2); text("M", x, 30); text("LEFT", x + 12, 30);
  } else {
    drawScene(); drawWeather();
    rect(0, 51, 128, 1, 1);
    if (s.toys && s.stage != ST_EGG) for (int i = 0, n = s.generation + s.trips; i < 8; i++) if (s.toys >> ((i + n) % 8) & 1) { const Icon& ic = *TOY_ICONS[(i + n) % 8]; icon(ic, 2, 51 - ic.h); break; }
    for (int x = 5; x < 128; x += 23) px(x, 49 + x % 2, 1);
    for (int i = 0; i < s.mess; i++) icon(IC_MESS, 116 - i * 12, 43);
    int fc = s.sick ? 3 : s.asleep ? 1 : !s.hunger || !s.mood ? 1 : tick % 90 < 4 ? 1 : s.mood >= 3 && tick % 200 > 170 ? 2 : 0;
    int x = s.stage == ST_EGG ? 48 + (tick % 60 < 8 ? (int)(tick / 2 % 2) * 2 - 1 : 0) : s.mess > 1 ? imin(petX, 104 - s.mess * 12) : petX;
    me(imax(x, 2), 19, fc, bob, petDir < 0);
    if (s.sick) icon(IC_SKULL, imax(x, 2) + 34, 14);
    if (s.asleep) { text("Z", imax(x, 2) + 34, 20 - bob * 2); text("Z", imax(x, 2) + 40, 13 - bob * 2); }
  }
  if (s.paused) {
    rect(14, 18, 100, 28, 0); box(14, 18, 100, 28); center("PAUSED", 23); center("HOLD TO RESUME", 34);
  }
  // top line
  if (cursor >= 0) center(MENU_NAMES[cursor], 0);
  else {
    drawClock(0, 0);
    if (wantsCall() && tick / 10 % 2) icon(IC_ALERT, 62, 0);
    if (battery >= 0) { box(112, 0, 14, 7); rect(126, 2, 2, 3, 1); rect(114, 2, battery / 10, 3, 1); }
  }
  // bottom line
  if (cursor >= 0) {
    for (int i = 0; i < MENU_N; i++) {
      int x = i * 117 / 11;
      if (i == cursor) rect(x, 53, 11, 11, 1);
      icon(*MENU_ICONS[i], x + 1, 54, i != cursor);
    }
  } else if (s.stage == ST_EGG) center("HOLD TO WARM IT", 55);
  else { pips(IC_PEB, IC_PEB0, 2, 55, s.hunger); pips(IC_HEART, IC_HEART0, 91, 55, s.mood); }
}

void Game::drawList(const char* title, const char* const* items, int n) {
  center(title, 1); rect(0, 10, 128, 1, 1);
  int first = imax(0, list - 3);                      // longer lists scroll
  if (n > 4) { if (first) px(124, 5, 1), rect(123, 6, 3, 1, 1); if (first + 4 < n) rect(123, 61, 3, 1, 1), px(124, 62, 1); }
  for (int i = first; i < n && i < first + 4; i++) {
    int y = 14 + (i - first) * 12;
    if (i == list) rect(4, y - 1, 120, 11, 1);
    text(items[i], 12, y + 1, i != list);
  }
}

void Game::drawStatus() {
  if (page == 0) {
    text(SPRITES[s.species].name, 0, 0);
    const char* c = COAT_NAMES[s.coat]; text(c, 128 - (int)strlen(c) * 6, 0);
    if (s.name) text(nameText(s.name, 0), 0, 9);
    me(2, 20, 0, tick / 14 % 2);
    int d = s.ageMin / 1440;
    text("AGE", 46, 16); int x = num(d, 82, 16); text("D", x, 16); if (d < 10) { x = num(s.ageMin / 60 % 24, x + 10, 16); text("H", x, 16); }
    text("WEIGHT", 46, 28); num(s.weight, 94, 28);
    text("LIFE NO.", 46, 40); num(s.generation, 100, 40);
    text(NATURE_NAMES[s.nature], 46, 51);
  } else if (page == 1) {
    text("FOOD", 0, 6);     pips(IC_PEB, IC_PEB0, 60, 6, s.hunger);
    text("MOOD", 0, 20);    pips(IC_HEART, IC_HEART0, 60, 20, s.mood);
    text("ENERGY", 0, 34);  bar(60, 34, 66, s.energy, 100);
    text("POWER", 0, 48);   bar(60, 48, 66, s.strength, 99);
  } else if (page == 3) {
    text("TRIPS", 0, 6);    num(s.trips, 72, 6);
    text("SNACKS", 0, 20);  num(s.snacks, 72, 20);
    text("TOYS", 0, 34);
    for (int i = 0, x = 40; i < 8; i++) if (s.toys >> i & 1) { icon(*TOY_ICONS[i], x, 33); x += 11; }
    text("NEXT EGG", 0, 48); text(s.eggHeld ? COAT_NAMES[s.eggCoat] : "SURPRISE", 60, 48);
  } else {
    text("WINS", 0, 6);     int x = num(s.wins, 72, 6); text("/", x, 6); num(s.battles, x + 6, 6);
    text("FRIENDS", 0, 20); num(s.friends, 72, 20);
    text("SLIP-UPS", 0, 34); num(s.mistakes, 72, 34);
    text("CARE", 0, 48);    text(s.mistakes <= 1 ? "GREAT" : s.mistakes <= 3 ? "GOOD" : "ROCKY", 72, 48);
  }
  for (int i = 0; i < 4; i++) rect(52 + i * 7, 61, i == page ? 4 : 2, 2, 1);
}

void Game::drawAct() {
  int t = actT;
  if (act == AC_NOTE) { box(6, 16, 116, 32); center(msg1, msg2 ? 22 : 28); if (msg2) center(msg2, 34); return; }
  if (act == AC_HATCH || act == AC_EVOLVE) {
    if (t < 60) {
      bool nw = act == AC_EVOLVE && t / imax(1, 8 - t / 8) % 2;
      sprite(nw ? s.species : oldSpecies, 48 + (t % 4 < 2 ? 1 : -1), 16, 1, false, false, s.coat);
      for (int i = 0; i < 6; i++) icon(IC_SPARK, (i * 53 + t * 2) % 128, (i * 17 + 60 - t % 60) % 56);
    } else if (t < 64) rect(0, 0, 128, 64, 1);
    else {
      center(act == AC_HATCH ? "IT HATCHED!" : "IT CHANGED!", 1);
      me(48, 14, 2, t / 6 % 2); center(SPRITES[s.species].name, 54);
    }
    return;
  }
  if (act == AC_LOOT) { drawLoot(); return; }
  if (act == AC_PRIZE) { drawPrize(); return; }
  if (act == AC_GIFT) { drawGift(); return; }
  if (act == AC_NEST) {
    center("AN EGG!", 0); rect(0, 47, 128, 1, 1);
    me(-2, 15, 2, t / 8 % 2); sprite(pal.species, 98, 15, 2, t / 8 % 2, true, pal.coat);
    if (t > 30) sprite(SP_EGG, 48 + (t % 40 < 6 ? t / 2 % 2 * 2 - 1 : 0), 15, 0, false, false, s.eggCoat);
    else icon(IC_HEART, 61, 34 - t / 3);
    center(COAT_NAMES[s.eggCoat], 49); center("IT HATCHES NEXT", 57);
    return;
  }
  if (act == AC_MEET) {
    int in = imin(t, 24), hop = t > 30 ? t / 6 % 2 * 3 : 0;
    center("NEW FRIEND!", 0); rect(0, 47, 128, 1, 1);
    me(in - 4, 15 - hop, t > 30 ? 2 : 0, false);
    sprite(pal.species, 100 - in, 15 - (hop ? 0 : t > 30 ? 3 : 0), t > 30 ? 2 : 0, false, true, pal.coat);
    if (t > 30) icon(IC_HEART, 61, 26 - t / 4 % 10);
    center(nameText(pal.name, pal.species), 53);
    return;
  }
  rect(0, 51, 128, 1, 1);
  if (act == AC_EAT || act == AC_TREAT) {
    me(56, 19, t / 5 % 2 ? 0 : 2, t / 5 % 2, true);
    const Icon& f = act == AC_EAT ? IC_ROCK : IC_GEM;
    int left = 7 - t * 8 / actLen;
    for (int j = 0; j < f.h; j++) for (int i = 0; i < imin(left, f.w); i++) if (f.row[j] >> (15 - i) & 1) px(42 + i, 42 + j, 1);
  } else if (act == AC_CLEAN) {
    int x = t * 4 - 8; me(48, 19, 0, false); rect(0, 40, x, 11, 0); icon(IC_CLEAN, x, 41);
  } else if (act == AC_CURE) {
    me(48, 19, t > 18 ? 2 : 3, false); icon(IC_MED, 60, imin(t, 10));
  } else {
    int hop = t / 5 % 2 * 4;
    me(48, 19 - hop, 2, false);
    if (s.stage != ST_EGG) { icon(IC_HEART, 34, 24 - t / 3 % 8); icon(IC_HEART, 88, 20 - (t / 3 + 4) % 8); }
  }
}

void Game::drawPlay() {
  center("HOP!", 0); num(gScore, 100, 0); text("/8", 106, 0);
  rect(0, 55, 128, 1, 1);
  for (int x = 0; x < 128; x += 16) px((x + 128 - tick * 3 % 16) % 128, 58, 1);
  if (gRound < 8) { me(6, 23 - gy / 4, gHit ? 3 : 0, gy == 0 && tick / 4 % 2); if (gT >= 20) icon(IC_ROCK, gx, 49); }
  else { me(48, 23, gScore >= 4 ? 2 : 0, tick / 5 % 2); center(gScore >= 7 ? "PERFECT FUN!" : gScore >= 4 ? "THAT WAS FUN!" : "OUCH, BUT FUN", 10); }
  if (gT < 20 && gRound == 0) center("PRESS TO JUMP", 12);
}

void Game::drawMeet() {
  if (!radioOk) { center("RADIO PROBLEM", 20); center("HOLD: BACK", 50); return; }
  center(greetId ? "SAYING HELLO..." : giftId ? "SENDING A GIFT..." : dareId ? dareKind == DARE_TEAM ? "ASKING FOR HELP..." : dareKind ? "ASKING FOR AN EGG..." : "ASKING TO BATTLE..." : "NEARBY PETS", 1); rect(0, 10, 128, 1, 1);
  for (int i = 0; i <= peerN; i++) {
    int y = 13 + i * 10, on = i == list, c = !on;
    if (on) rect(0, y - 1, 128, 10, 1);
    if (i == peerN) { text("BACK", 4, y, c); break; }
    text(nameText(peers[i].name, peers[i].species), 4, y, c); num(peers[i].power, 80, y, c);
    int bars = 1 + (peers[i].rssi > -115) + (peers[i].rssi > -95) + (peers[i].rssi > -70);
    for (int b = 0; b < bars; b++) rect(108 + b * 4, y + 6 - b * 2, 3, 1 + b * 2, c);
  }
  if (!peerN) {
    me(48, 29, 0, tick / 14 % 2);
    int r = tick / 8 % 4;
    for (int k = 0; k < r; k++) { rect(86 + k * 7, 42 - k * 3, 2, 6 + k * 6, 1); rect(40 - k * 7, 42 - k * 3, 2, 6 + k * 6, 1); }
  }
}

static void zone(int v, int* x) { *x = 14 + v; }
void Game::drawTrain() {
  center("TRAIN", 0);
  static const char* const W[] = {"", "MISS", "OK", "GOOD!", "PERFECT!"};
  if (gRound >= 3) {
    me(48, 14, 2, tick / 5 % 2); text("POWER +", 38, 53); num(gScore / 2, 80, 53); return;
  }
  me(48, 10 + (gLast && gT < 106 ? 2 : 0), gLast ? 2 : 0, tick / 10 % 2);
  box(13, 46, 103, 9); rect(14 + 44, 48, 13, 5, 1);
  int x; zone(gx, &x); rect(x - 2, 43, 5, 13, 0); rect(x - 1, 44, 3, 11, 1);
  if (gLast) center(W[gLast], 57); else if (gRound == 0) center("PRESS IN MIDDLE", 57);
  for (int i = 0; i < 3; i++) { box(4, 14 + i * 8, 6, 6); if (i < gRound) rect(5, 15 + i * 8, 4, 4, 1); }
}

void Game::drawBattle() {
  bar(0, 0, 54, bHp, bMax); bar(74, 0, 54, bFoeHp, bFoeMax); text("VS", 59, 0);
  rect(0, 46, 128, 1, 1);
  int myX = 2, foeX = 94, mf = 0, ff = 0;
  if (bPhase == 2 && gT < 14) myX += gT < 7 ? gT * 2 : 28 - gT * 2;
  if (bPhase == 2 && gT >= 12 && bDmg) { ff = 3; foeX += gT % 4 < 2 ? 2 : 0; }
  if (bPhase == 4 && bDmg) { mf = 3; myX += gT % 4 < 2 ? 2 : 0; }
  if (bPhase == 5) { mf = 2; ff = 3; }
  if (bPhase == 6) { mf = 3; ff = 2; }
  me(myX, 14, mf, tick / 10 % 2);
  if (!(bPhase == 5 && gT % 6 < 3)) { sprite(bFoe, foeX, 14, ff, tick / 11 % 2, true, bCoat); if (bBoss) hatOn(bFoe, foeX, 14, tick / 11 % 2, true, 3); }
  if (bPhase == 0) { static const char* const KIND[] = {"A WILD", "A SPEEDY", "A SNEAKY", "A RECKLESS"}; center(bBoss ? "BOSS! THE MIGHTY" : KIND[bStyle & 3], 48); center(SPRITES[bFoe].name, 57); }
  else if (bPhase == 1) {
    box(13, 49, 103, 7); rect(8 + bZone, 51, 13, 3, 1);
    int x; zone(gx, &x); rect(x - 2, 47, 5, 9, 0); rect(x - 1, 48, 3, 8, 1); center("STRIKE!", 57);
  } else if (bPhase == 2) center(gLast == 3 ? "PERFECT HIT!" : gLast == 2 ? "GOOD HIT!" : gLast ? "GLANCING HIT" : "MISSED!", 52);
  else if (bPhase == 3) {
    rect(40, 14, 1, 30, bUsed ? (int)(tick % 2) : 1); rect(41, 16, 1, 26, 1);
    icon(IC_BOLT, gx, 28); center(bUsed ? (bBlock ? "BLOCK!" : "TOO SOON!") : "PRESS AT SHIELD", 52);
  } else if (bPhase == 4) center(!bDmg ? "FULLY BLOCKED!" : bBlock ? "HALF BLOCKED" : "OUCH!", 52);
  else center(bPhase == 5 ? "YOU WIN!" : "YOU LOST...", 52);
}

void Game::drawAlbum() {
  if (!page) {
    int own = 0, wild = 0, coats = 0;
    for (int i = 0; i < PAGE_N; i++) {
      int c = bits(album.coats[PAGES[i]]); coats += c;
      if (c) { if (i < 24) own++; else wild++; }
      int x = 5 + i % 10 * 12, y = 11 + i / 10 * 9;
      box(x, y, 10, 7); if (c) rect(x + 2, y + 2, 6, 3, 1);
    }
    center("ALBUM", 1);
    text("RAISED", 0, 40); int x = num(own, 40, 40); text("/24", x, 40);
    text("WILD", 74, 40); x = num(wild, 102, 40); text("/6", x, 40);
    text("COATS", 0, 53); x = num(coats, 40, 53); text("/420", x, 53);
    return;
  }
  uint8_t id = PAGES[page - 1]; unsigned c = album.coats[id];
  int n = bits(c), k = tick / 40 % n, ct = 0;         // show each coat found, one after another
  for (;; ct++) if ((c >> ct & 1) && !k--) break;
  text(SPRITES[id].name, 0, 0); if (!isPet(id)) text("WILD", 104, 0);
  sprite(id, 8, 14, 0, tick / 14 % 2, false, ct); rect(0, 46, 48, 1, 1);
  text(COAT_NAMES[ct], 56, 18); text("COATS", 56, 32); int x = num(n, 92, 32); text("/14", x, 32);
  for (int i = 0; i < COAT_COUNT; i++) { box(1 + i * 9, 53, 8, 7); if (c >> i & 1) rect(3 + i * 9, 55, 4, 3, 1); }
}

void Game::drawTeam() {                               // the two of you against something huge
  int p = bPhase, lunge = p == 5 ? (gT < 7 ? gT * 2 : gT < 14 ? 28 - gT * 2 : 0) : 0, ouch = p == 6 && bDmg && gT % 4 < 2 ? 2 : 0;
  int glad = p == 7 ? (bFoeHp <= 0 ? 2 : 3) : 0;
  sprite(pal.species, 22 + lunge - ouch, 14, glad, tick / 11 % 2, false, pal.coat); me(lunge - ouch, 18, glad, tick / 10 % 2);
  if (!(p == 7 && bFoeHp <= 0 && gT % 6 < 3)) giant(bFoe, 80 - (p == 6 && gT < 8 ? gT : 0), 2, bCoat, p == 5 && gT >= 10 && gT % 4 < 2);
  rect(0, 50, 128, 1, 1); rect(0, 0, 76, 9, 0);
  bar(0, 0, 36, bHp, bMax); bar(40, 0, 36, bFoeHp, bFoeMax);
  if (p == 0) { rect(0, 51, 128, 13, 0); center(SPRITES[bFoe].name, 56); text("GIANT", 2, 9); }
  else if (p == 1) { box(13, 54, 103, 7); rect(14 + 44, 56, 13, 3, 1); rect(12 + gx, 52, 5, 11, 0); rect(13 + gx, 53, 3, 9, 1); }
  else if (p == 2) center(gLast == 3 ? "PERFECT AIM!" : gLast == 2 ? "GOOD AIM!" : gLast ? "GLANCING" : "MISSED!", 55);
  else if (p == 3) {
    rect(39, 9, 4, 41, 0); rect(40, 10, 2, 40, bUsed ? (int)(tick % 2) : 1);
    rect(gx - 1, 27, 9, 9, 0); icon(IC_BOLT, gx, 28); center(bUsed ? (bBlock ? "BLOCK!" : "TOO SOON!") : "PRESS AT SHIELD", 55);
  } else if (p == 4) center(tick / 10 % 2 ? "WAITING.." : "WAITING...", 55);
  else if (p < 7) { text(p == 5 ? "TOGETHER YOU HIT" : "YOU BOTH TAKE", 6, 55); num(bDmg, 108, 55); }
  else center(bFoeHp <= 0 ? "GIANT BEATEN!" : bHp <= 0 ? "TOO STRONG!" : "IT WANDERED OFF", 55);
}

void Game::drawDuel() {
  if (bTeam) { drawTeam(); return; }
  bar(0, 0, 50, bHp, bMax); bar(78, 0, 50, bFoeHp, bFoeMax);
  num(gRound + 1, 53, 0); text("/6", 59, 0); rect(0, 46, 128, 1, 1);
  int mx = 2, fx = 94, mf = 0, ff = 0;
  int p = bPhase, lunge = gT < 7 ? gT * 2 : gT < 14 ? 28 - gT * 2 : 0;
  if (p == 5) { mx += lunge; if (gT >= 10 && bDmg) { ff = 3; fx += gT % 4 < 2 ? 2 : 0; } }
  if (p == 6) { fx -= lunge; if (gT >= 10 && bDmg) { mf = 3; mx += gT % 4 < 2 ? 2 : 0; } }
  if (p == 7) { mf = bHp >= bFoeHp ? 2 : 3; ff = bHp <= bFoeHp ? 2 : 3; }
  me(mx, 14, mf, tick / 10 % 2); sprite(bFoe, fx, 14, ff, tick / 11 % 2, true, bCoat);
  if (p == 0) { center("YOU VS", 48); center(nameText(pal.name, pal.species), 57); }
  else if (p == 1) {
    box(13, 49, 103, 7); rect(14 + 44, 51, 13, 3, 1);
    rect(12 + gx, 47, 5, 9, 0); rect(13 + gx, 48, 3, 8, 1); center("STRIKE!", 57);
  } else if (p == 2) center(gLast == 3 ? "PERFECT AIM!" : gLast == 2 ? "GOOD AIM!" : gLast ? "GLANCING" : "MISSED!", 52);
  else if (p == 3) {
    rect(40, 14, 2, 30, bUsed ? (int)(tick % 2) : 1);
    icon(IC_BOLT, gx, 28); center(bUsed ? (bBlock ? "BLOCK!" : "TOO SOON!") : "PRESS AT SHIELD", 52);
  } else if (p == 4) center(tick / 10 % 2 ? "WAITING.." : "WAITING...", 52);
  else if (p < 7) {
    const char* w = p == 5 ? "YOU HIT" : "YOU TAKE"; int x = 64 - ((int)strlen(w) * 6 + 18) / 2;
    text(w, x, 52); num(bDmg, x + (int)strlen(w) * 6 + 6, 52);
  } else center(bHp > bFoeHp ? "YOU WIN!" : bHp < bFoeHp ? "THEY WIN!" : "A DRAW!", 52);
}

void Game::render() {
  memset(fb, 0, sizeof fb);
  switch (screen) {
    case SC_TITLE:
      center("PEBBLEKIN", 2, 1, 2);
      for (int j = 0; j < (int)(sizeof LOGO / sizeof *LOGO); j++) for (int i = 0; i < 17; i++) if (LOGO[j] >> (31 - i) & 1) px(55 + i, 23 + j, 1);
      text("TEATIME", 77, 26); text("SOFTWARE", 77, 36);
      sprite(tick / 60 % 2 ? SP_NIB : SP_EGG, 10, 19, tick % 60 < 6 ? 1 : 0, tick / 14 % 2);
      if (tick / 15 % 2) center("PRESS TO START", 56);
      break;
    case SC_CLOCK: {
      if (page > 1) {
        center("SET THE DATE", 2); char d[3] = {char('0' + s.day / 10), char('0' + s.day % 10), 0};
        text(MONTHS[s.month - 1], 28, 18, 1, 2); text(d, 76, 18, 1, 2);
        rect(page == 2 ? 28 : 76, 36, page == 2 ? 34 : 22, 2, 1);
        center("PRESS: CHANGE", 47); center("HOLD: NEXT", 56);
        break;
      }
      center("SET THE CLOCK", 2);
      char t[6] = {char('0' + s.clockMin / 600), char('0' + s.clockMin / 60 % 10), ':', char('0' + s.clockMin % 60 / 10), char('0' + s.clockMin % 10), 0};
      center(t, 18, 1, 3); rect(page ? 74 : 20, 42, 33, 2, 1);
      center("PRESS: CHANGE", 47); center("HOLD: NEXT", 56);
      break;
    }
    case SC_HOME: drawHome(); break;
    case SC_FEED: drawList("FEED", FEED_ITEMS, 4); num(s.snacks, 60, 39, list != 2); break;
    case SC_TRIP: drawList("EXPLORE", TRIP_ITEMS, 4); break;
    case SC_RECALL: drawList("OUT EXPLORING", RECALL_ITEMS, 2); center("IT COMES BACK WITH", 43); center("NOTHING IF CALLED", 53); break;
    case SC_SET: drawList("SETTINGS", SET_ITEMS, 8); break;
    case SC_BOOK: drawList("BOOK", BOOK_ITEMS, 4); if (friendN) num(friendN, 90, 27, list != 1); break;
    case SC_LOOK: drawList("DRESS UP", LOOK_ITEMS, 3); text(HAT_NAMES[prof.hat], 60, 15, list != 0); text(SCENE_NAMES[prof.scene], 60, 27, list != 1); center("HOLD TO CHANGE", 55); break;
    case SC_SCREEN: {
      static const char* const LIGHT[] = {"MEDIUM", "HIGH", "LOW"}; static const char* const SLEEP[] = {"30 SEC", "1 MIN", "15 SEC"};
      drawList("SCREEN", SCREEN_ITEMS, 3); text(LIGHT[prof.bright % 3], 60, 15, list != 0); text(SLEEP[prof.sleepSel % 3], 60, 27, list != 1); center("HOLD TO CHANGE", 55); break;
    }
    case SC_BACKUP: center("BACKUP CODE", 1); rect(0, 10, 128, 1, 1); center("PLUG IN TO A COMPUTER", 16); center("OPEN SERIAL MONITOR", 28); center("AND TYPE: BACKUP", 40); center("HOLD: BACK", 55); break;
    case SC_GIFT: drawList("GIVE A GIFT", GIFT_ITEMS, 4); break;
    case SC_FRIENDS: drawFriends(); break;
    case SC_TROPHY: drawTrophies(); break;
    case SC_NAME: drawName(); break;
    case SC_CONFIRM: drawList("GIVE UP THIS PET?", CONFIRM_ITEMS, 2); center("CANNOT BE UNDONE", 48); break;
    case SC_STATUS: drawStatus(); break;
    case SC_RADIO: drawList("MEET", RADIO_ITEMS, 3); center(list == 1 ? "MESHCORE + MESHTASTIC" : "ANTENNA ATTACHED?", 54); break;
    case SC_LISTEN: drawListen(); break;
    case SC_MEET: drawMeet(); break;
    case SC_PICK: drawList(nameText(pal.name, pal.species), PICK_ITEMS, 6); break;
    case SC_DARE: drawList(dareKind == DARE_TEAM ? "FIGHT A GIANT?" : dareKind ? "SHARE AN EGG?" : "WANTS TO BATTLE!", DARE_ITEMS, 2); center(nameText(pal.name, pal.species), 42); text("POWER", 40, 54); num(pal.power, 76, 54); break;
    case SC_DUEL: drawDuel(); break;
    case SC_ALBUM: drawAlbum(); break;
    case SC_ACT: drawAct(); break;
    case SC_PLAY: drawPlay(); break;
    case SC_TRAIN: drawTrain(); break;
    case SC_BATTLE: drawBattle(); break;
    case SC_END:
      center(s.stage == ST_RETIRED ? "A LONG, GOOD LIFE" : "IT TURNED TO STONE", 0);
      if (s.stage == ST_RETIRED) { me(48, 11, 2, tick / 20 % 2); center("HOME TO THE HILLS", 46); }
      else { me(48, 11, 1, false); center("IT NEEDED MORE CARE", 46); }
      if (tick / 15 % 2) center("HOLD: NEW EGG", 56);
      break;
  }
}
