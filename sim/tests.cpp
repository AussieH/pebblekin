// Rule tests, a button-only caretaker, fuzzing and screenshots. Usage: tests [fuzz-seed]
#include <initializer_list>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
static int fails = 0;
static bool in(uint8_t v, std::initializer_list<int> l) { for (int x : l) if (x == v) return true; return false; }
#define CHAMPS {SP_PRISMAW, SP_GARNOX, SP_OPALISK}
#define GENTLES {SP_MICANECK, SP_WILLOWBACK, SP_FELDSPIRE}
#define CHECK(c) do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

struct Tester {
  Game g;
  void run(int f, bool b = false) { while (f--) g.frame(33, b); }
  void tap() { run(3, true); run(2); }
  void hold() { run(16, true); run(2); }
  void settle() { for (int i = 0; i < 3000 && g.busy(); i++) run(1); }
  void start(uint32_t seed, int hour = 8) {
    g.newGame(seed); run(12); tap(); CHECK(g.screen == SC_CLOCK);
    while (g.s.clockMin / 60 != hour) tap();
    hold(); hold(); hold(); hold(); CHECK(g.screen == SC_HOME);
  }
  void mins(int n) { while (n--) { g.seconds(60); settle(); } }
  void menu(int i) { settle(); g.goHome(); for (int k = 0; k <= i; k++) tap(); hold(); }
  void as(uint8_t st, uint8_t sp) { g.s.stage = st; g.s.species = sp; g.s.hunger = g.s.mood = 3; g.s.energy = 100; g.goHome(); }

  void play(bool good) {
    menu(1); if (g.screen != SC_PLAY) return;
    for (int i = 0; i < 2000 && g.screen == SC_PLAY; i++) run(1, good && g.gy == 0 && g.gx < 52 && g.gx > 30);
    settle();
  }
  void train() {
    menu(2); if (g.screen != SC_TRAIN) return;
    for (int i = 0; i < 2000 && g.screen == SC_TRAIN; i++) run(1, abs(g.gx - 50) < 6 && !g.gLast);
    settle();
  }
  bool battle(int skill) {                            // 0 never presses, 1 sloppy, 2 sharp
    menu(3); if (g.screen != SC_BATTLE) return false;
    int w = g.s.wins;
    for (int i = 0; i < 20000 && g.screen == SC_BATTLE; i++) {
      bool p = false;                                 // sloppy: strikes at random moments, blocks about half the time
      if (skill == 2) p = !g.bUsed && ((g.bPhase == 1 && g.gT > 8 && abs(g.gx - g.bZone) <= 6) || (g.bPhase == 3 && abs(g.gx - 40) <= 5));
      if (skill == 1) p = !g.bUsed && ((g.bPhase == 1 && g.gT > 8 && rand() % 12 == 0) || (g.bPhase == 3 && g.gx < 60 && rand() % 8 == 0));
      run(1, p);
    }
    CHECK(g.screen != SC_BATTLE); settle();
    return g.s.wins > w;
  }
  void care() {
    uint8_t n = g.needs();
    if (n >> ND_LIGHT & 1) menu(5);
    if (g.s.sick) { menu(6); if (g.s.sick) menu(6); }
    if (g.s.asleep) return;
    if (g.s.mess) menu(4);
    while (g.s.hunger < 3) { int h = g.s.hunger; menu(0); CHECK(g.screen == SC_FEED); hold(); settle(); CHECK(g.s.hunger == h + 1); if (g.s.hunger == h) break; }
    if (g.s.mood < 3) { if (g.s.energy >= 8) play(true); else { menu(0); tap(); hold(); settle(); } }
  }
  void shots();
  // carries packets between two boards, losing some of them
  static void air(Tester& a, Tester& b, int frames, int lossPct, bool untilMet = false, int rssi = -90) {
    uint8_t p[PACKET];
    while (frames--) {
      a.run(1); b.run(1);
      if (a.g.takePacket(p) && rand() % 100 >= lossPct) b.g.gotPacket(p, PACKET, rssi);
      if (b.g.takePacket(p) && rand() % 100 >= lossPct) a.g.gotPacket(p, PACKET, rssi);
      if (untilMet && a.g.s.friends && b.g.s.friends) return;
    }
  }
  // plays its side of a board battle
  void duelBot(int skill) {
    bool p = false;
    if (g.screen == SC_DUEL && !g.bUsed) {
      if (skill == 2) p = (g.bPhase == 1 && g.gT > 8 && abs(g.gx - 50) <= 6) || (g.bPhase == 3 && abs(g.gx - 40) <= 5);
      else p = (g.bPhase == 1 && g.gT > 8 && rand() % 12 == 0) || (g.bPhase == 3 && g.gx < 60 && rand() % 8 == 0);
    }
    run(1, p);
  }
  static void link(Tester& a, Tester& b, int lossPct) {
    uint8_t p[PACKET];
    if (a.g.takePacket(p) && rand() % 100 >= lossPct) b.g.gotPacket(p, PACKET, -90);
    if (b.g.takePacket(p) && rand() % 100 >= lossPct) a.g.gotPacket(p, PACKET, -90);
  }
  static void pair(Tester& a, Tester& b, int k, int loss) {
    a.start(k + 1); b.start(k + 900); a.g.myId = 10 + k % 3; b.g.myId = k % 2 ? 5 : 20;
    a.as(ST_CHILD, SP_SKITTER); b.as(ST_ADULT, SP_GNEISSAW);
    for (Tester* t : {&a, &b}) { t->g.s.mood = 2; t->menu(9); t->hold(); }
    for (int w = 0; w < 120 && !(a.g.peerN && b.g.peerN); w++) air(a, b, 15, loss);
    CHECK(a.g.peerN && b.g.peerN);
  }
  void dare() { hold(); CHECK(g.screen == SC_PICK); tap(); hold(); }
  static void duel() {
    srand(9); int won = 0, drew = 0, lost = 0, sharp = 0, odd = 0; long frames = 0;
    for (int k = 0; k < 150; k++) {
      int loss = k % 3 == 0 ? 0 : k % 3 == 1 ? 20 : 35; Tester a, b; pair(a, b, k, loss);
      a.g.s.strength = rand() % 100; b.g.s.strength = k % 2 ? a.g.s.strength : rand() % 100;
      for (int w = 0; w < 200; w++) { a.run(1); b.run(1); link(a, b, loss); }  // let the beacons carry the new power
      if (a.g.screen != SC_MEET || b.g.screen != SC_MEET || !a.g.peerN || !b.g.peerN) continue;
      a.dare(); bool both = k % 5 == 0; if (both) b.dare();
      for (int w = 0; w < 900 && !(a.g.screen == SC_DUEL && b.g.screen == SC_DUEL); w++) {
        a.run(1); b.run(1); link(a, b, loss);
        if (b.g.screen == SC_DARE) b.hold();
        if (a.g.screen == SC_DARE) a.hold();
      }
      if (a.g.screen != SC_DUEL && b.g.screen != SC_DUEL) { CHECK(loss); continue; }
      int f = 0, sb = k % 2 ? 1 : 2;
      while (f < 6000 && (a.g.screen == SC_DUEL || b.g.screen == SC_DUEL || a.g.busy() || b.g.busy())) { a.duelBot(2); b.duelBot(sb); link(a, b, loss); f++; }
      CHECK(f < 6000); frames += f; const Save &x = a.g.s, &y = b.g.s;
      CHECK(a.g.radioOn() && b.g.radioOn());
      if (x.battles != 1 || y.battles != 1) { lost++; CHECK(loss); if (x.battles != y.battles) odd++; continue; }
      CHECK(x.wins + y.wins <= 1);                    // never two winners
      CHECK(a.g.bHp == b.g.bFoeHp && a.g.bFoeHp == b.g.bHp);  // both boards saw the same fight
      if (!x.wins && !y.wins) { drew++; CHECK(a.g.bHp == b.g.bHp); } else won++;
      if (k % 2 && x.wins) sharp++;
    }
    printf("board battles: %d decided, %d drawn, %d lost signal (%d one-sided); sharp beats sloppy %d times; about %ld s each\n", won, drew, lost, odd, sharp, frames / 30 / (won + drew + lost));
    CHECK(won + drew >= 135); CHECK(sharp >= 65);
    { Tester a, b; pair(a, b, 1, 0); a.dare(); for (int w = 0; w < 200 && b.g.screen != SC_DARE; w++) air(a, b, 1, 0); CHECK(b.g.screen == SC_DARE);
      b.shot("36dare"); b.tap(); b.hold(); air(a, b, 60, 0); CHECK(a.g.screen == SC_ACT || a.g.screen == SC_MEET); a.settle(); air(a, b, 300, 0); CHECK(a.g.screen == SC_MEET && b.g.screen == SC_MEET && !a.g.dareId); }  // refused
    { Tester a, b; pair(a, b, 2, 0); b.g.s.sick = 1; a.dare(); air(a, b, 100, 0); CHECK(b.g.screen == SC_MEET && !a.g.dareId && !a.g.s.battles); }  // unfit
    { Tester a, b; pair(a, b, 3, 0); a.dare(); air(a, b, 1200, 100); CHECK(!a.g.dareId && a.g.screen == SC_MEET); }                       // nobody there
    { Tester a, b; pair(a, b, 4, 0); a.dare(); for (int w = 0; w < 300 && b.g.screen != SC_DARE; w++) air(a, b, 1, 0); b.hold(); air(a, b, 60, 0); CHECK(a.g.screen == SC_DUEL && b.g.screen == SC_DUEL);
      for (int i = 0; i < 1500 && a.g.screen == SC_DUEL; i++) a.duelBot(2); a.settle(); CHECK(a.g.screen == SC_MEET && !a.g.s.battles); }   // walked away mid-battle
    { Tester a, b; pair(a, b, 5, 0); a.as(ST_BABY, SP_NIB); a.menu(9); a.hold(); air(a, b, 200, 0); a.dare(); CHECK(a.g.screen == SC_ACT); }  // babies do not fight
  }
  // valid-looking packets of every type in any order, with random presses
  static void storm() {
    srand(3); Tester a, b; a.start(1); b.start(2); a.g.myId = 1; b.g.myId = 2; b.as(ST_ADULT, SP_PRISMAW); b.g.meeting = true;
    int fights = 0, asked = 0, left = 0; uint8_t was = 0; bool btn = false;
    for (int i = 0; i < 300000; i++) {
      if (a.g.screen != was) { was = a.g.screen; fights += was == SC_DUEL; asked += was == SC_DARE; }
      if (!a.g.radioOn() && i % 50 == 0) { a.as(ST_ADULT, SP_OPALISK); a.g.s.sick = a.g.s.asleep = 0; a.menu(9); a.hold(); }
      if (left-- <= 0) { btn = !btn; left = btn ? (rand() % 2 ? 2 : 16) : rand() % 12; }
      a.g.frame(33, btn);
      if (i % 6 == 0) {
        uint8_t p[PACKET]; b.g.s.species = rand() % SP_COUNT; b.g.s.coat = rand() % 16; b.g.s.strength = rand() % 128;
        uint16_t ses = rand() % 3 ? (rand() % 2 ? a.g.duelId : a.g.dareSession) : rand();
        b.g.queue(rand() % 16, rand() % 4 ? 1 : 0, 0, ses, rand() % 9, rand()); b.g.outMs = 0; if (b.g.takePacket(p)) a.g.gotPacket(p, PACKET, -60);
      }
      if (i % 4 == 0) a.g.render();
      const Save& s = a.g.s; if (s.mood > 4 || s.energy > 100 || s.strength > 99 || a.g.peerN > MAX_PEERS || a.g.gRound > 8 || a.g.bFoe >= SP_COUNT) { CHECK(!"storm broke something"); break; }
    }
    printf("packet storm survived: asked %d times, entered %d battles\n", asked, fights); CHECK(asked > 20 && fights > 5);
  }
  static uint32_t crc(const uint8_t* p, int n) { uint32_t c = ~0u; while (n--) { c ^= *p++; for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320 & (0 - (c & 1))); } return ~c; }
  static void extras() {
    { Tester t; t.start(1); t.as(ST_ADULT, SP_OPALISK); t.g.s.wins = 12; t.g.s.coat = CT_BANDS; Save v = t.g.store(); uint8_t old[68]; memcpy(old, &v, 64);  // a save from the last version
      uint32_t m = OLD_MAGIC; memcpy(old, &m, 4); uint32_t c = crc(old, 64); memcpy(old + 64, &c, 4);
      Game g; CHECK(g.loadBytes(old, 68)); CHECK(g.s.species == SP_OPALISK && g.s.wins == 12 && g.s.coat == CT_BANDS && g.s.nature < NATURE_COUNT && !g.s.tripMin && !g.s.eggHeld);
      Save w = g.store(); CHECK(g.loadBytes((uint8_t*)&w, sizeof w)); old[20] ^= 1; CHECK(!g.loadBytes(old, 68)); CHECK(!g.loadBytes(old, 7)); }
    unsigned seen = 0; for (int k = 0; k < 40; k++) { Game g; g.newGame(k * 31 + 5); seen |= 1 << g.s.nature; } CHECK(seen == 15);
    int fed[4], glad[4];
    for (int n = 0; n < 4; n++) { Tester t; t.start(9, 8); t.as(ST_ADULT, SP_GARNOX); t.g.s.nature = n; t.g.s.hunger = t.g.s.mood = 4; int m = 0; fed[n] = glad[n] = 0; while (m++ < 700) { t.mins(1); if (!fed[n] && !t.g.s.hunger) fed[n] = m; if (!glad[n] && !t.g.s.mood) glad[n] = m; } }
    CHECK(fed[NT_GREEDY] < fed[NT_LAZY] && glad[NT_BRAVE] < glad[NT_LAZY] && glad[NT_SHY] > glad[NT_LAZY]);
    int kinds[5] = {}; srand(2);
    for (int k = 0; k < 300; k++) {                   // trips
      Tester t; t.start(k + 1, 9); t.as(ST_CHILD, SP_FLINTLET); t.g.s.nature = k % 4; int mist = t.g.s.mistakes, place = k % 3, power = t.g.s.strength;
      t.menu(10); CHECK(t.g.screen == SC_TRIP); for (int i = 0; i < place; i++) t.tap(); t.hold(); CHECK(t.g.s.tripMin && t.g.screen == SC_HOME);
      if (k < 3) { t.menu(0); CHECK(t.g.screen == SC_ACT); t.settle(); }
      int m = 0; while (t.g.s.tripMin && m < 200) { t.g.catchUp(60); m++; }
      int want = place == 0 ? 30 : place == 1 ? 60 : 120; if (k % 4 == NT_LAZY) want += want / 4; CHECK(m == want);
      CHECK(t.g.s.loot && t.g.wantsCall()); CHECK(t.g.s.mistakes == mist && t.g.s.trips == 1); int kind = t.g.s.loot >> 4; kinds[kind]++;
      if (kind == 1) CHECK(t.g.s.snacks == place + 1); if (kind == 2) CHECK(t.g.s.toys); if (kind == 4) CHECK(t.g.s.strength > power);
      t.run(3); CHECK(t.g.screen == SC_ACT); for (int i = 0; i < 150; i++) { t.g.render(); t.run(1); } t.settle(); CHECK(!t.g.s.loot && t.g.screen == SC_HOME);
      if (kind == 1) { int sn = t.g.s.snacks; t.g.s.hunger = 1; t.menu(0); t.tap(); t.tap(); t.hold(); t.settle(); CHECK(t.g.s.snacks == sn - 1 && t.g.s.hunger == 2); }
    }
    printf("300 trips: %d snacks, %d toys, %d stories, %d stronger\n", kinds[1], kinds[2], kinds[3], kinds[4]); for (int i = 1; i < 5; i++) CHECK(kinds[i] > 15);
    { Tester t; t.start(3, 20); t.as(ST_CHILD, SP_FLINTLET); t.menu(10); t.tap(); t.hold(); CHECK(!t.g.s.tripMin); }                      // too late in the day
    { Tester t; t.start(3, 9); t.as(ST_CHILD, SP_FLINTLET); t.menu(10); t.hold(); t.mins(5); t.menu(10); CHECK(t.g.screen == SC_RECALL); t.tap(); t.hold(); CHECK(!t.g.s.tripMin && !t.g.s.loot); }
    int mineC = 0, mineN = 0, eggs = 0, oneSided = 0;
    for (int k = 0; k < 120; k++) {                   // eggs
      int loss = k % 3 ? 25 : 0; Tester a, b; pair(a, b, k, 0); a.as(ST_ADULT, SP_PRISMAW); b.as(ST_ADULT, SP_TARNBACK);
      a.g.s.coat = CT_SPOTS; b.g.s.coat = CT_SOCKS; a.g.s.nature = NT_BRAVE; b.g.s.nature = NT_SHY; a.g.s.strength = 60; b.g.s.strength = 60;
      for (Tester* t : {&a, &b}) { t->menu(9); t->hold(); } for (int w = 0; w < 200 && !(a.g.peerN && b.g.peerN); w++) air(a, b, 15, loss);
      auto ask = [](Tester& t) { t.hold(); t.tap(); t.tap(); t.hold(); }; ask(a); if (k % 6 == 0) ask(b);
      for (int w = 0; w < 1200 && !(a.g.s.eggHeld && b.g.s.eggHeld); w++) { air(a, b, 1, loss); if (b.g.screen == SC_DARE) { if (k == 1) b.shot("46share"); b.hold(); } if (a.g.screen == SC_DARE) a.hold(); }
      int n = a.g.s.eggHeld + b.g.s.eggHeld; oneSided += n == 1; if (!loss) CHECK(n == 2); if (n != 2) continue;
      eggs++; CHECK(a.g.s.battles == 0); if (k == 1) { a.run(60); a.shot("47nest"); }
      a.settle(); Save h = a.g.s; mineC += h.eggCoat == CT_SPOTS || h.eggCoat == CT_SOCKS; mineN += h.eggNature == NT_BRAVE || h.eggNature == NT_SHY; CHECK(h.eggPower == 10);
      if (a.g.screen == SC_MEET && a.g.peerN) { ask(a); CHECK(a.g.screen == SC_ACT); a.settle(); }  // only one egg at a time
      a.g.s.stage = ST_RETIRED; a.g.s.legacy = 12; a.g.s.toys = 5; a.g.goHome(); a.run(3); a.hold();
      CHECK(a.g.s.stage == ST_EGG && a.g.s.coat == h.eggCoat && a.g.s.nature == h.eggNature && a.g.s.strength == 22 && !a.g.s.eggHeld && a.g.s.toys == 5);
    }
    printf("shared eggs: %d of 120 pairs, %d one-sided; coat from a parent %d, personality from a parent %d\n", eggs, oneSided, mineC, mineN); CHECK(eggs >= 110 && mineC > eggs * 8 / 10 && mineN > eggs * 8 / 10);
    { Tester a, b; pair(a, b, 1, 0); a.hold(); a.tap(); a.tap(); a.hold(); CHECK(a.g.screen == SC_ACT && !a.g.dareId); }                   // children cannot
  }
  static void gameplay() {
    int styles = 0, won[3] = {}; for (int k = 0; k < 90; k++) {   // bosses, one kind of player each
      Tester t; t.start(k + 40); t.as(ST_ADULT, SP_GARNOX); t.g.s.strength = 40; t.g.s.wins = 8; t.g.s.battles = 5; t.menu(3); CHECK(t.g.bBoss); styles |= 1 << t.g.bStyle; t.g.goHome();
      if (t.battle(k % 3)) { won[k % 3]++; CHECK(t.g.prof.trophies >> TR_BOSS & 1); CHECK(t.g.prof.hats | t.g.prof.scenes); CHECK(t.g.prof.queueN >= 2); }
      t.as(ST_ADULT, SP_GARNOX); t.g.s.sick = 0; t.menu(3); CHECK(!t.g.bBoss);
    }
    printf("bosses beaten of 30: idle %d, sloppy %d, sharp %d\n", won[0], won[1], won[2]); CHECK(styles == 14 && won[0] == 0 && won[1] < 15 && won[2] > 22);
    { Tester t; t.start(1); for (int i = 0; i < 16; i++) t.g.earn(i); CHECK(t.g.prof.queueN == 8); for (int i = 0; i < 1200; i++) { t.run(1); if (i % 5 == 0) t.g.render(); } CHECK(t.g.prof.queueN == 0 && t.g.screen == SC_HOME); int q = 0; for (int i = 0; i < 40; i++) t.g.prize();
      for (int i = 1; i < HAT_COUNT; i++) q += t.g.prof.hats >> i & 1; for (int i = 1; i < SCENE_COUNT; i++) q += t.g.prof.scenes >> i & 1; CHECK(q == 12);
      t.settle(); t.g.prof.queueN = 0; t.menu(11); for (int i = 0; i < 4; i++) t.tap(); t.hold(); CHECK(t.g.screen == SC_LOOK); for (int i = 1; i <= 8; i++) { t.hold(); CHECK(t.g.prof.hat == i % 8); } t.tap(); for (int i = 0; i < 6; i++) t.hold(); CHECK(t.g.prof.scene == 0); t.tap(); t.hold(); CHECK(t.g.screen == SC_HOME); }
    { Tester t; t.start(1); t.menu(11); for (int i = 0; i < 5; i++) t.tap(); t.hold(); CHECK(t.g.screen == SC_SCREEN); t.hold(); CHECK(t.g.brightness() == 1); t.tap(); t.hold(); CHECK(t.g.sleepMs() == 60000); }
    { Tester t; t.start(1); t.menu(11); for (int i = 0; i < 3; i++) t.tap(); t.hold(); CHECK(t.g.screen == SC_NAME);   // REX, picked off the moving highlight
      auto pick = [&](int r, int c) { for (int i = 0; i < 400 && !(t.g.nmRow < 0 && t.g.nmPos == r); i++) t.run(1); t.tap(); for (int i = 0; i < 400 && !(t.g.nmRow == r && t.g.nmPos == c); i++) t.run(1); t.tap(); };
      pick(2, 5); pick(0, 4); pick(3, 5); pick(0, 0); pick(4, 5); t.shot("60name"); t.hold(); CHECK(t.g.s.name == (18u | 5u << 5 | 24u << 10)); CHECK(t.g.screen == SC_HOME); }
    { Tester t; t.start(1); t.g.s.month = 2; t.g.s.day = 28; t.g.s.clockMin = 1439; t.g.catchUp(60); CHECK(t.g.s.month == 3 && t.g.s.day == 1); t.g.s.month = 12; t.g.s.day = 31; t.g.s.clockMin = 1439; t.g.catchUp(60); CHECK(t.g.s.month == 1 && t.g.s.day == 1); }
    int sp[COAT_COUNT] = {}; for (int k = 0; k < 400; k++) { Game g; g.newGame(k * 77 + 3); static const uint8_t M[] = {12, 4, 7, 10}; g.s.month = M[k % 4]; g.s.day = k % 4 == 3 || k % 4 == 0 ? 28 : 3; g.startLife(); sp[g.s.coat]++; CHECK(g.s.coat < CT_FROST || g.s.coat == CT_FROST + k % 4); }
    printf("special eggs in season: %d frost, %d bloom, %d sunny, %d ember of 100 each\n", sp[CT_FROST], sp[CT_BLOOM], sp[CT_SUNNY], sp[CT_EMBER]); for (int c = CT_FROST; c < COAT_COUNT; c++) CHECK(sp[c] > 30 && sp[c] < 70);
    int w[4][4] = {}; for (int m = 1; m <= 12; m++) for (int d = 1; d <= 28; d++) for (int q = 0; q < 4; q++) { Game g; g.newGame(1); g.s.month = m; g.s.day = d; g.s.clockMin = q * 360; w[m % 12 / 3][g.weather()]++; }
    CHECK(w[0][2] > 100 && !w[0][1] && w[1][1] > 90 && !w[1][2] && w[2][1] > 30 && w[3][3] > 80);
    { Tester a, b; a.start(1); a.as(ST_ADULT, SP_FELDSPIRE); a.g.s.name = 1234567; a.g.s.wins = 31; a.g.earn(TR_GIANT); a.g.record(SP_SILTSNAP, 3); char c[CODE_MAX]; int n = a.g.exportCode(c); CHECK(n < CODE_MAX && n == (int)strlen(c)); printf("backup code is %d characters\n", n);
      b.start(2, 15); b.g.s.month = 9; CHECK(b.g.importCode(c)); CHECK(b.g.s.name == 1234567 && b.g.s.wins == 31 && b.g.s.species == SP_FELDSPIRE && b.g.album.coats[SP_SILTSNAP] == 8 && (b.g.prof.trophies >> TR_GIANT & 1)); CHECK(b.g.s.clockMin / 60 == 15 && b.g.s.month == 9);
      srand(1); for (int i = 0; i < 3000; i++) { char d[CODE_MAX]; memcpy(d, c, n + 1); int at = 4 + rand() % (n - 4); char was = d[at]; d[at] = "ABCxyz09-_ !"[rand() % 12]; if (rand() % 4 == 0) d[rand() % n] = 0; else if (d[at] == was || at >= n - 1) continue; CHECK(!b.g.importCode(d)); }
      CHECK(b.g.s.wins == 31); Game g; g.newGame(3); CHECK(g.importCode(c)); CHECK(g.screen == SC_CLOCK); }
    { Tester t; t.start(1); t.as(ST_ADULT, SP_OPALISK); t.g.s.nature = NT_SHY; t.g.s.toys = 9; Save v = t.g.store(); uint8_t old[80]; memcpy(old, &v, 76); uint32_t m = OLD_MAGIC2; memcpy(old, &m, 4); uint32_t c = crc(old, 76); memcpy(old + 76, &c, 4);
      Game g; CHECK(g.loadBytes(old, 80)); CHECK(g.s.nature == NT_SHY && g.s.toys == 9 && !g.s.name && g.s.month && g.screen == SC_CLOCK); }  // the save from this morning
  }
  // gifts, records and giants between two boards
  static void together() {
    srand(5); int gifts = 0, asked = 0;
    for (int k = 0; k < 90; k++) {
      int loss = k % 3 ? 25 : 0; Tester a, b; pair(a, b, k, loss); if (a.g.screen != SC_MEET || !a.g.peerN || b.g.screen != SC_MEET) continue;
      a.g.s.snacks = 2; a.g.prof.hats = 1 << 3; a.g.prof.hat = 3; a.g.prof.scenes = 1 << 4; a.g.prof.scene = 4; a.g.s.name = 1; asked++;
      a.hold(); a.tap(); a.tap(); a.tap(); a.hold(); CHECK(a.g.screen == SC_GIFT); for (int i = 0; i < k % 3; i++) a.tap(); a.hold();
      for (int w = 0; w < 500 && a.g.giftId; w++) { air(a, b, 1, loss); if (k < 3 && b.g.screen == SC_ACT && b.g.act == AC_GIFT) { char n[12]; snprintf(n, 12, "61gift%d", k); b.shot(n); } }
      bool got = k % 3 == 0 ? b.g.s.snacks == 1 : k % 3 == 1 ? b.g.prof.hats == 1 << 3 : b.g.prof.scenes == 1 << 4; gifts += got; if (!loss) CHECK(got);
      if (k % 3 == 0) CHECK(a.g.s.snacks == 1 && b.g.s.snacks == 1); CHECK(b.g.s.snacks <= 1);
      if (got) CHECK(b.g.friendN == 1 && b.g.friends[0].name == 1 && b.g.friends[0].id == a.g.myId);
    }
    printf("gifts delivered: %d of %d\n", gifts, asked); CHECK(gifts >= asked * 9 / 10);
    int beat[2] = {}, fought[2] = {}, lost = 0;
    for (int k = 0; k < 100; k++) {
      int loss = k % 2 ? 25 : 0, sk = k / 2 % 2; Tester a, b; pair(a, b, k, 0); a.g.s.strength = rand() % 100; b.g.s.strength = rand() % 100; air(a, b, 200, 0); if (a.g.screen != SC_MEET || b.g.screen != SC_MEET) continue;
      a.hold(); for (int i = 0; i < 4; i++) a.tap(); a.hold(); CHECK(a.g.dareKind == DARE_TEAM);
      for (int w = 0; w < 900 && !(a.g.screen == SC_DUEL && b.g.screen == SC_DUEL); w++) { air(a, b, 1, loss); if (b.g.screen == SC_DARE) b.hold(); }
      if (a.g.screen != SC_DUEL || b.g.screen != SC_DUEL) { CHECK(loss); continue; }
      CHECK(a.g.bTeam && b.g.bTeam && a.g.bFoe == b.g.bFoe && a.g.bCoat == b.g.bCoat && a.g.bFoeHp == b.g.bFoeHp && a.g.bHp == b.g.bHp);
      int f = 0; for (; f < 6000 && (a.g.busy() || b.g.busy()); f++) { a.duelBot(sk ? 2 : 1); b.duelBot(sk ? 2 : 1); link(a, b, loss); if (f % 7 == 0) a.g.render(); if (k == 2 && a.g.gT == 12) { char n[12]; snprintf(n, 12, "62team%d", a.g.bPhase); a.shot(n); } }
      CHECK(f < 6000); bool x = a.g.prof.trophies >> TR_GIANT & 1, y = b.g.prof.trophies >> TR_GIANT & 1; if (x != y) { lost++; CHECK(loss); continue; }
      CHECK(a.g.bHp == b.g.bHp && a.g.bFoeHp == b.g.bFoeHp); CHECK(!a.g.s.battles); fought[sk]++; beat[sk] += x; if (x) CHECK(a.g.album.coats[a.g.bFoe] && a.g.prof.hats + a.g.prof.scenes);
    }
    printf("giants beaten: sloppy pairs %d of %d, sharp pairs %d of %d, %d split results\n", beat[0], fought[0], beat[1], fought[1], lost); CHECK(beat[1] >= fought[1] * 9 / 10 && beat[0] < fought[0] * 7 / 10 && lost <= 2);
    { Tester t; t.start(1); for (int i = 1; i <= 13; i++) { Peer p = {(uint32_t)i, 0, SP_NIB, 5, -50, 0, 0, 7}; t.g.remember(p, i == 13 ? 1 : 0); } CHECK(t.g.friendN == 13 && t.g.friends[0].id == 13 && t.g.friends[12].id == 1);
      Peer p = {13, 0, SP_NIB, 5, -50, 0, 0, 7}; t.g.remember(p, -1); CHECK(t.g.friendN == 13 && t.g.friends[0].wins == 1 && t.g.friends[0].losses == 1);
      Profile q = t.g.storeProfile(); Game g; CHECK(g.loadProfile(q) && g.friendN == 10 && g.friends[9].id == 4); q.pals[2].coat = 99; CHECK(!g.loadProfile(q)); }   // a profile from before the full list
    { Tester t; t.start(1); for (int i = 1; i <= 260; i++) { Peer p = {(uint32_t)i, 0, (uint8_t)(i % 2 ? SP_GNEISSAW : SP_NIB + i % 4), 5, -50, (uint8_t)(i % COAT_COUNT), 0, (uint32_t)i * 7919}; t.g.remember(p, i % 3 - 1); } CHECK(t.g.friendN == 250 && t.g.friends[0].id == 260 && t.g.friends[249].id == 11);
      Peer old = {100, 0, SP_NIB, 5, -50, 0, 0, 9}; t.g.remember(old, 1); CHECK(t.g.friendN == 250 && t.g.friends[0].id == 100 && t.g.friends[1].id == 260 && t.g.friends[249].id == 11); int seen = 0; for (int i = 0; i < 250; i++) seen += t.g.friends[i].id == 100; CHECK(seen == 1);
      static uint8_t b[FRIEND_BYTES]; int n = t.g.storeFriends(b); CHECK(n == FRIEND_BYTES); Game g; CHECK(g.loadFriends(b, n) && !memcmp(g.friends, t.g.friends, sizeof g.friends)); for (int i = 0; i < n; i += 7) { b[i] ^= 4; CHECK(!g.loadFriends(b, n)); b[i] ^= 4; } CHECK(!g.loadFriends(b, n - 12) && !g.loadFriends(b, 3));
      static char c[CODE_MAX], d[CODE_MAX]; int len = t.g.exportCode(c); printf("backup code with %d friends is %d characters\n", t.g.friendN, len); CHECK(len < CODE_MAX);
      Tester u; u.start(2); CHECK(u.g.importCode(c) && u.g.friendN == 250 && !memcmp(u.g.friends, t.g.friends, sizeof u.g.friends)); srand(4);
      for (int i = 0; i < 1500; i++) { memcpy(d, c, len + 1); if (i % 3) { int at = 4 + rand() % (len - 6); char was = d[at]; d[at] = "ABCxyz09-_"[rand() % 10]; if (d[at] == was) continue; } else d[4 + rand() % (len - 5)] = 0; CHECK(!u.g.importCode(d)); } d[464] = 0; memcpy(d, c, 464); CHECK(!u.g.importCode(d));  // cut off just before the friends
      CHECK(u.g.friendN == 250); Tester v; v.start(5); v.g.exportCode(d); CHECK(u.g.importCode(d) && u.g.friendN == 0);
      t.menu(8); t.tap(); t.shot("89book"); t.hold(); t.tap(); t.shot("89list"); for (int i = 0; i < 249; i++) t.tap(); CHECK(t.g.screen == SC_FRIENDS && t.g.page == 0); }
  }
  static void meshes() {
    srand(8); int kinds[16] = {}; uint8_t p[256], none[PACKET];
    auto msg = [&](int type, int route, int hops, int size, int id, int body) {   // laid out like MeshCore's Packet::writeTo
      int n = 0; p[n++] = type << 2 | route; if (route == 0 || route == 3) for (int i = 0; i < 4; i++) p[n++] = rand();
      p[n++] = (size - 1) << 6 | hops; for (int i = 0; i < hops * size; i++) p[n++] = rand();
      for (int i = 0; i < body; i++) p[n++] = i < 4 ? id >> i * 8 : i * 7; return n; };
    { Tester t; t.start(1); t.as(ST_ADULT, SP_PRISMAW); CHECK(!t.g.gotMesh(p, msg(5, 1, 0, 1, 1, 35)));   // not listening
      t.menu(9); t.tap(); t.shot("82meet"); t.hold(); CHECK(t.g.screen == SC_LISTEN && t.g.meshOn() && !t.g.radioOn()); t.run(20); t.shot("83listen"); t.g.tastic = true; t.shot("83tastic"); t.g.tastic = false;
      for (int type = 0; type < 16; type++) if (type != 2 && type != 5) CHECK(!t.g.gotMesh(p, msg(type, 1, 2, 1, type, 35)));
      CHECK(!t.g.gotMesh(p, msg(5, 1, 0, 1, 1, 10))); p[0] = 0x40 | 5 << 2 | 1; CHECK(!t.g.gotMesh(p, 40)); CHECK(!t.g.s.loot && !t.g.heardN);
      CHECK(t.g.gotMesh(p, msg(5, 1, 0, 1, 7, 35))); CHECK(t.g.s.loot && t.g.s.meshN == 1); t.g.s.loot = 0x63; t.run(12); t.shot("84drop"); CHECK(t.g.giftHops == 0); t.g.giftHops = 4; t.run(30); t.shot("85land"); t.run(50); t.shot("86open"); t.settle(); CHECK(t.g.screen == SC_LISTEN && !t.g.s.loot);
      for (int r = 0; r < 4; r++) for (int size = 1; size < 4; size++) CHECK(!t.g.gotMesh(p, msg(5, r, 1 + r * size, size, 7, 35)));   // the same one, repeated
      CHECK(t.g.gotMesh(p, msg(2, 0, 21, 3, 8, 36)) && t.g.heardN == 2 && !t.g.s.loot); t.shot("87rest");       // too soon for another gift
      t.g.queue(TK_HERE, 0, 0); CHECK(!t.g.takePacket(none)); t.hold(); CHECK(t.g.screen == SC_HOME && !t.g.meshOn()); }
    { Tester t; t.start(6); t.as(ST_ADULT, SP_PRISMAW); uint8_t q[60]; auto pkt = [&](uint32_t from, uint32_t id, int n) { for (uint8_t& v : q) v = rand(); memcpy(q + 4, &from, 4); memcpy(q + 8, &id, 4); return n; };
      CHECK(!t.g.gotTastic(q, pkt(5, 6, 40))); t.menu(9); t.tap(); t.hold(); CHECK(!t.g.gotTastic(q, pkt(5, 6, 16)) && !t.g.gotTastic(q, pkt(0, 6, 40)) && !t.g.gotTastic(q, pkt(5, 0, 40)) && !t.g.heardN);
      CHECK(t.g.gotTastic(q, pkt(5, 6, 40)) && t.g.s.meshN == 1 && t.g.s.loot); for (int i = 0; i < 5; i++) CHECK(!t.g.gotTastic(q, pkt(5, 6, 40))); CHECK(t.g.gotTastic(q, pkt(5, 7, 17)) && t.g.gotTastic(q, pkt(8, 6, 60)) && t.g.heardN == 3 && t.g.s.meshN == 1);
      CHECK(t.g.gotMesh(p, msg(5, 1, 0, 1, 7, 35)) && t.g.heardN == 4 && t.g.s.meshN == 1); t.g.queue(TK_HERE, 0, 0); CHECK(!t.g.takePacket(none)); }   // one shared gift allowance
    { Tester t; t.start(9); t.as(ST_ADULT, SP_PRISMAW); t.menu(9); t.tap(); t.hold(); int id = 50; auto fresh = [&] { t.g.s.loot = 0; t.g.s.meshN = t.g.s.meshRest = 0; t.g.giftHops = 9; };   // how far it came
      for (int r = 0; r < 4; r++) for (int size = 1; size < 4; size++) for (int hops : {0, 1, 5, 20}) { fresh(); CHECK(t.g.gotMesh(p, msg(5, r, hops, size, ++id, 35)) && t.g.giftHops == (r < 2 ? hops : -1)); }
      uint8_t q[40] = {}; q[4] = 1; for (int start = 0; start < 8; start++) for (int left = 0; left < 8; left++) { fresh(); q[8] = ++id; q[9] = 1; q[12] = start << 5 | 24 | left; CHECK(t.g.gotTastic(q, 40) && t.g.giftHops == (start && start >= left ? start - left : -1)); }
      int near = 0, last = 0; for (int hops = -1; hops <= 8; hops++) { int k[16] = {}; for (int i = 0; i < 4000; i++) { fresh(); t.g.s.toys = 0; t.g.meshGift(hops); k[t.g.s.loot >> 4]++; } int good = (k[6] + k[8]) / 40; if (hops == 0) near = good; if (hops >= 0 && hops <= 6) { CHECK(good > last); last = good; } if (hops == 8) CHECK(good > 72 && k[5] > 400 && k[7] > 250); if (hops == -1) CHECK(abs(good - 28) < 4);
        printf("gift from %d hops: %d%% snack, %d%% cheer, %d%% toy, %d%% parcel\n", hops, k[5] / 40, k[7] / 40, k[6] / 40, k[8] / 40); } CHECK(abs(near - 28) < 4); }
    int days = 0, gifts = 0; for (int k = 0; k < 40; k++) { Tester t; t.start(k + 1, 8); t.as(ST_ADULT, SP_OPALISK); t.g.prof.queueN = 0; int id = 0, got = 0; days++;
      for (int m = 0; m < 600; m++) { t.g.s.hunger = t.g.s.mood = 3; t.g.s.mess = t.g.s.sick = 0; if (!t.g.meshOn()) { t.settle(); t.menu(9); t.tap(); t.hold(); t.settle(); }
        t.g.gotMesh(p, msg(5, 1, 0, 1, ++id, 35)); if (t.g.s.loot) { got++; kinds[t.g.s.loot >> 4]++; } if (k % 2) t.g.catchUp(60); else t.g.seconds(60); t.run(160); }
      CHECK(got == MESH_GIFTS && t.g.s.meshN == MESH_GIFTS); gifts += got; if (k == 0) { t.g.s.clockMin = 1439; t.g.goHome(); t.g.catchUp(60); CHECK(!t.g.s.meshN); } }
    printf("mesh gifts on a busy mesh: %d in %d days (%d snacks, %d toys, %d cheers, %d parcels)\n", gifts, days, kinds[5], kinds[6], kinds[7], kinds[8]); CHECK(kinds[5] && kinds[6] && kinds[7] && kinds[8]);
    { Tester t; t.start(3, 20); t.as(ST_ADULT, SP_OPALISK); t.menu(9); t.tap(); t.hold(); t.g.catchUp(3700); t.g.s.lightOn = 0; CHECK(t.g.s.asleep && t.g.screen == SC_LISTEN); t.g.gotMesh(p, msg(2, 2, 0, 1, 5, 36)); t.run(60); CHECK(t.g.s.loot && t.g.screen == SC_LISTEN && !t.g.wantsCall()); t.shot("88night"); }  // kept for the morning
    { Tester t; t.start(4); t.as(ST_ADULT, SP_OPALISK); t.menu(9); t.tap(); t.hold(); for (int i = 0; i < 400000; i++) { int n = rand() % 256; for (int j = 0; j < n; j += 1 + rand() % 3) p[j] = rand(); if (rand() % 2) p[0] = (rand() % 2 ? 2 : 5) << 2 | rand() % 4; if (i % 2) t.g.gotTastic(p, n); else t.g.gotMesh(p, n); if (i % 50 == 0) t.run(1); CHECK(!t.g.takePacket(none)); }
      CHECK(t.g.s.meshN == 1 && t.g.meshOn()); }
  }
  static void albums() {
    Tester t; t.start(1); CHECK(!t.g.takeAlbumDirty()); t.mins(HATCH_MIN); CHECK(t.g.album.coats[t.g.s.species] == 1 << t.g.s.coat); CHECK(t.g.takeAlbumDirty());
    uint8_t baby = t.g.s.species; t.menu(8); t.hold(); CHECK(t.g.screen == SC_ALBUM); t.tap(); CHECK(t.g.page > 0); t.tap(); CHECK(t.g.page == 0); t.hold(); CHECK(t.g.screen == SC_HOME);
    Album k = t.g.storeAlbum(); Game h; CHECK(h.loadAlbum(k)); h.newGame(4); CHECK(h.album.coats[baby]);  // outlives the pet
    k.coats[3] ^= 1; CHECK(!h.loadAlbum(k));
    Game old; Save sv = t.g.store(); CHECK(old.load(sv) && old.album.coats[baby]);                          // a pet from before the album is added to it
    t.as(ST_ADULT, SP_PRISMAW); t.g.s.strength = 60; while (!t.battle(2)) t.as(ST_ADULT, SP_PRISMAW);
    int wild = 0; for (int sp = 1; sp < SP_COUNT; sp++) if (!isPet(sp) && t.g.album.coats[sp]) wild++; CHECK(wild == 1);
    int pages = 0; for (int sp = 1; sp < SP_COUNT; sp++) for (int c = 0; c < COAT_COUNT; c++) t.g.record(sp, c);
    t.menu(8); t.hold(); do { t.g.render(); t.tap(); pages++; } while (t.g.page); CHECK(pages == 31);
  }
  static void meet() {
    int both = 0, half = 0; srand(4);
    for (int k = 0; k < 200; k++) {
      int loss = k < 100 ? 0 : 30; Tester a, b;
      a.start(k + 1); b.start(k + 500); a.g.myId = 1001; b.g.myId = 2002;
      a.as(ST_CHILD, SP_LUMPKIN); b.as(ST_ADULT, SP_PRISMAW); a.g.s.mood = b.g.s.mood = 1;
      b.g.s.coat = k % COAT_COUNT; a.menu(9); CHECK(a.g.screen == SC_RADIO); CHECK(!a.g.radioOn()); a.hold(); CHECK(a.g.radioOn());
      b.menu(9); b.hold(); for (int w = 0; w < 120 && !(a.g.peerN && b.g.peerN); w++) air(a, b, 15, loss);
      CHECK(a.g.peerN == 1 && b.g.peerN == 1);
      if (a.g.peerN) CHECK(a.g.peers[0].species == SP_PRISMAW && a.g.peers[0].coat == b.g.s.coat);
      a.hold(); a.hold(); if (k % 2) { b.hold(); b.hold(); }                  // sometimes both say hello at once
      air(a, b, 500, loss); a.settle(); b.settle();
      int f = a.g.s.friends + b.g.s.friends;
      if (!loss) { CHECK(a.g.s.friends == 1 && b.g.s.friends == 1 && a.g.s.mood == 3); CHECK(a.g.screen == SC_MEET && a.g.radioOn()); }
      else { both += a.g.s.friends == 1 && b.g.s.friends == 1; half += f == 1; CHECK(a.g.s.friends <= 1 && b.g.s.friends <= 1); }
    }
    printf("meeting with 30%% of packets lost: both friends %d%%, only one %d%%\n", both, half); CHECK(both >= 85);
    Tester a, b; a.start(1); b.start(2); a.g.myId = 1; b.g.myId = 2; for (Tester* p : {&a, &b}) { p->as(ST_CHILD, SP_QUIBBLE); p->menu(9); p->hold(); }
    air(a, b, 200, 0); CHECK(a.g.peerN == 1); a.run(420); CHECK(a.g.peerN == 0);   // out of range: forgotten
    uint8_t p[PACKET]; for (int i = 0; i < 200000; i++) { for (auto& c : p) c = rand(); if (i % 2) { p[0] = 'P'; p[1] = 'K'; p[2] = 5; } a.g.gotPacket(p, rand() % 20, -rand() % 200); }
    CHECK(a.g.peerN <= MAX_PEERS); a.g.render(); a.run(6000); CHECK(!a.g.radioOn());  // three minute limit
    Tester e; e.start(3); e.menu(9); CHECK(e.g.screen == SC_ACT);                 // eggs stay home
  }
  void shot(const char* name) {
    g.render(); char f[80]; snprintf(f, sizeof f, "build/shots/%s.pbm", name);
    FILE* o = fopen(f, "wb"); if (!o) return; fprintf(o, "P1\n128 64\n");
    for (int y = 0; y < 64; y++) { for (int x = 0; x < 128; x++) fputc('0' + !(g.fb[x + y / 8 * 128] >> (y & 7) & 1), o); fputc('\n', o); }
    fclose(o);
  }
};

static void evolve(int mist, int str, int wins, int weight, std::initializer_list<int> want) {
  unsigned got = 0;
  for (int k = 0; k < 60; k++) {
  Tester t; t.start(5 + k); t.as(ST_CHILD, SP_QUIBBLE);
  t.g.s.stageMin = CHILD_MIN - 1; t.g.s.mistakes = mist; t.g.s.strength = str; t.g.s.wins = wins; t.g.s.weight = weight;
  t.mins(1); CHECK(t.g.s.stage == ST_ADULT); CHECK(in(t.g.s.species, want)); got |= 1u << t.g.s.species; }
  for (int w : want) CHECK(got >> w & 1);             // every member of the family turns up
}

static void rules() {
  { Tester t; t.start(1); CHECK(t.g.s.stage == ST_EGG); t.mins(HATCH_MIN); CHECK(in(t.g.s.species, {SP_NIB, SP_CHERT, SP_TUFFLE})); }
  { unsigned c = 0; for (int k = 0; k < 600; k++) { Game g; g.newGame(k * 7919 + 1); CHECK(g.s.coat < COAT_COUNT); c |= 1u << g.s.coat; } CHECK(c == (1u << CT_FROST) - 1); CHECK(sizeof(Save) == 88); }
  { Tester t; t.start(1); for (int i = 0; i < 3; i++) { t.hold(); t.settle(); } CHECK(t.g.s.stage == ST_BABY); }
  evolve(0, 45, 6, 12, CHAMPS); evolve(3, 45, 4, 12, GENTLES); evolve(6, 35, 0, 12, {SP_BASALHORN, SP_SHALERAM, SP_GNEISSAW});
  evolve(6, 5, 0, 30, {SP_BOULDOZE, SP_LOAMBELLY, SP_TARNBACK}); evolve(6, 5, 0, 12, {SP_SLATEBACK, SP_RUBBLEFIN, SP_CROOKNECK});
  { Tester t; t.start(2); int m = 0; while (t.g.s.stage < ST_DORMANT && m < 9999) { t.mins(1); m++; }
    CHECK(t.g.s.stage == ST_DORMANT); CHECK(t.g.screen == SC_END); printf("ignored pet turns to stone after %.1f h\n", m / 60.0);
    t.hold(); CHECK(t.g.s.stage == ST_EGG && t.g.s.generation == 2); }
  { Tester t; t.start(3, 20); t.as(ST_CHILD, SP_QUIBBLE); t.mins(60); CHECK(t.g.s.asleep); CHECK(t.g.needs() >> ND_LIGHT & 1);
    int before = t.g.s.mistakes; t.menu(5); CHECK(!t.g.s.lightOn); t.g.s.energy = 10; t.mins(600);
    CHECK(!t.g.s.asleep); CHECK(t.g.s.energy == 100); CHECK(t.g.s.mistakes == before); }
  { Tester t; t.start(3, 20); t.as(ST_CHILD, SP_QUIBBLE); t.mins(200); CHECK(t.g.s.mistakes == 1); }
  { Tester t; t.start(4); t.mins(10); Save a = t.g.store(); Game h; h.newGame(9); CHECK(h.load(a)); CHECK(h.s.ageMin == t.g.s.ageMin);
    a.hunger ^= 1; CHECK(!h.load(a)); memset(&a, 0xFF, sizeof a); CHECK(!h.load(a)); }
  { Tester a, b; a.start(6); b.start(6); a.g.catchUp(7205); b.mins(120);
    CHECK(a.g.pending() == 5); CHECK(a.g.s.clockMin == b.g.s.clockMin); CHECK(a.g.s.ageMin == b.g.s.ageMin);
    CHECK(a.g.s.stage == ST_CHILD && a.g.s.news); a.g.showNews(); CHECK(a.g.screen == SC_ACT); a.settle(); CHECK(!a.g.s.news); }
  { Tester t; t.start(7); t.as(ST_CHILD, SP_QUIBBLE); t.menu(11); t.tap(); t.hold(); CHECK(t.g.s.paused);
    uint32_t age = t.g.s.ageMin; t.mins(3000); CHECK(t.g.s.ageMin == age && t.g.s.stage == ST_CHILD); t.hold(); CHECK(!t.g.s.paused); }
  { Tester t; t.start(8); t.as(ST_CHILD, SP_QUIBBLE); for (int i = 0; i < 6; i++) { t.menu(0); t.tap(); t.hold(); t.settle(); } CHECK(t.g.s.sick); 
    t.menu(3); CHECK(t.g.screen == SC_ACT); t.settle(); t.menu(6); t.settle(); if (t.g.s.sick) t.menu(6); CHECK(!t.g.s.sick); }
  for (int sc : {(int)SC_FEED, (int)SC_STATUS, (int)SC_SET, (int)SC_CONFIRM}) { Tester t; t.start(9); t.as(ST_CHILD, SP_QUIBBLE); t.g.screen = (Screen)sc; t.run(700); CHECK(t.g.screen == SC_HOME); }
}

static void lateHold() {                              // holding as life ends must not skip the farewell
  Tester t; t.start(12); t.as(ST_ADULT, SP_SLATEBACK); t.g.s.mistakes = 9; t.g.s.stageMin = ADULT_MIN - 1;
  t.run(5, true); t.g.seconds(60); CHECK(t.g.screen == SC_END); t.run(40, true); t.run(3); CHECK(t.g.s.stage == ST_RETIRED);
  t.hold(); CHECK(t.g.s.stage == ST_EGG);
}

static void lives() {
  for (uint32_t seed = 1; seed <= 6; seed++) {        // button presses only, checking in every 15 minutes
    Tester t; t.start(seed * 77, 6 + seed * 2); int days = 0; bool active = seed % 2;
    uint8_t adult = 0;
    for (int m = 0; m < 14 * 1440 && t.g.s.stage < ST_DORMANT; m += 15) {
      t.mins(15); if (t.g.s.stage == ST_EGG || t.g.s.stage >= ST_DORMANT) continue;
      t.care();
      if (active && !t.g.s.asleep && !t.g.s.sick && t.g.s.energy >= 50) { if (t.g.s.strength < 50) t.train(); else if (t.g.s.stage >= ST_CHILD) t.battle(2); }
      if (active && t.g.s.stage == ST_CHILD && t.g.s.wins < 6 && t.g.s.energy > 40) t.battle(2);
      if (t.g.s.stage == ST_ADULT) adult = t.g.s.species;
      days = m / 1440;
    }
    printf("life %u (%s): %s, power %d, wins %d/%d, slip-ups %d, retired=%d on day %d\n", (unsigned)seed, active ? "trainer" : "gentle", SPRITES[adult].name,
           t.g.s.strength, t.g.s.wins, t.g.s.battles, t.g.s.mistakes, t.g.s.stage == ST_RETIRED, days);
    CHECK(t.g.s.stage == ST_RETIRED); CHECK(active ? in(adult, CHAMPS) : in(adult, GENTLES));
  }
}

static void balance() {
  for (int str : {5, 30, 60, 95}) for (int k = 0; k < 3; k++) {
    Tester t; t.start(100 + str + k); int w = 0;
    for (int i = 0; i < 60; i++) { t.as(str > 40 ? ST_ADULT : ST_CHILD, SP_QUIBBLE); t.g.s.sick = 0; t.g.s.strength = str; t.g.s.wins = str < 20 ? 0 : 20; t.g.s.battles = 0; w += t.battle(k); }
    printf("power %2d, %s player: wins %d%%\n", str, k == 0 ? "idle  " : k == 1 ? "sloppy" : "sharp ", w * 100 / 60);
    if (k == 0) CHECK(w == 0);
    if (k == 1) CHECK(w >= 9 && w <= 54);
    if (k == 2) CHECK(w > 45);
  }
  Tester t; t.start(50); t.as(ST_CHILD, SP_QUIBBLE); t.g.s.mood = 0; t.play(true); int good = t.g.s.mood;
  t.as(ST_CHILD, SP_QUIBBLE); t.g.s.mood = 0; t.play(false); printf("hop: skilled mood +%d, idle +%d\n", good, t.g.s.mood); CHECK(good == 3); CHECK(t.g.s.mood == 1);
}

static void fuzz(uint32_t seed) {
  Tester t; t.g.newGame(seed); srand(seed); unsigned seen = 0;
  for (int i = 0; i < 400000; i++) {
    static int left = 0; static bool b = false;
    if (left-- <= 0) { b = !b; left = b ? (rand() % 3 ? 2 : 16) : rand() % 12; }
    t.g.frame(20 + rand() % 40, b);
    if (rand() % 20 == 0) t.g.seconds(rand() % 90);
    if (i % 8 == 0) t.g.render();
    if (rand() % 20000 == 0) { Save s = t.g.store(); CHECK(t.g.load(s)); }
    const Save& s = t.g.s; seen |= 1u << t.g.screen;
    if (s.hunger > 4 || s.mood > 4 || s.energy > 100 || s.strength > 99 || s.mess > 4 || s.clockMin > 1439 || s.species >= SP_COUNT || s.stage > ST_RETIRED) { CHECK(!"stat out of range"); break; }
  }
  printf("fuzz %u: screens reached 0x%03x\n", (unsigned)seed, seen);
}

void Tester::shots() {
  FILE* o = fopen("build/coats.pbm", "wb");           // every pet in every coat
  if (o) {
    static uint8_t big[SP_COUNT * 34][COAT_COUNT * 34]; Game c; c.newGame(1);
    for (int sp = 0; sp < SP_COUNT; sp++) for (int ct = 0; ct < COAT_COUNT; ct++) {
      memset(c.fb, 0, sizeof c.fb); c.sprite(sp, 1, 1, 0, false, ct % 2, ct);
      for (int y = 0; y < 34; y++) for (int x = 0; x < 34; x++) big[sp * 34 + y][ct * 34 + x] = c.fb[x + y / 8 * 128] >> (y & 7) & 1;
    }
    fprintf(o, "P1\n%d %d\n", COAT_COUNT * 34, SP_COUNT * 34);
    for (auto& r : big) { for (uint8_t v : r) fputc(v ? '0' : '1', o); fputc('\n', o); }
    fclose(o);
  }
  Tester& t = *this; g.battery = 80; g.newGame(3); t.run(40); t.shot("01title"); t.run(65); t.shot("01title2"); t.tap(); t.shot("02clock");
  t.start(3, 10); t.shot("03geode"); g.pat(); g.goHome(); g.s.stageMin = 2; g.seconds(60); t.run(30); t.shot("04hatch"); t.run(50); t.shot("05hatched"); t.settle();
  t.shot("06baby"); t.as(ST_CHILD, SP_QUIBBLE); t.run(10); t.shot("07child"); t.tap(); t.shot("08menu"); t.tap(); t.tap(); t.tap(); t.shot("09menu");
  t.menu(0); t.shot("10feed"); t.hold(); t.run(12); t.shot("11eat"); t.settle();
  t.menu(7); t.shot("12status"); t.tap(); t.shot("13status"); t.tap(); t.shot("14status"); t.hold();
  t.menu(11); t.shot("15settings"); t.tap(); t.tap(); t.hold(); t.shot("16confirm"); g.goHome();
  t.menu(1); t.run(48); t.shot("17hop"); for (int i = 0; i < 999 && !(g.gy > 20 && g.gx < 40 && g.gx > 5); i++) t.run(1, g.gy == 0 && g.gx < 52 && g.gx > 30); t.shot("18hop");
  g.goHome(); t.menu(2); t.run(34); t.shot("19train"); g.goHome(); g.s.strength = 40; t.as(ST_ADULT, SP_PRISMAW);
  t.menu(3); g.bFoe = SP_CINDERSAIL; t.run(10); t.shot("20battle"); t.run(40); t.shot("21battle"); g.bPhase = 2; g.gT = 13; g.bDmg = 8; g.gLast = 3; t.shot("22battle");
  g.bPhase = 3; g.gx = 70; g.bUsed = false; t.shot("23battle"); g.goHome();
  g.s.mess = 3; g.s.sick = 1; g.petX = 60; t.run(12); t.shot("24sick"); g.s.sick = 0; g.s.mess = 0; g.s.asleep = 1; g.s.lightOn = 1; t.shot("25sleep"); g.s.lightOn = 0; t.shot("26dark");
  g.s.asleep = 0; g.s.paused = 1; t.shot("27paused"); g.s.paused = 0; g.note("TOO TIRED", "LET IT REST"); t.shot("28note");
  g.s.stage = ST_RETIRED; g.goHome(); t.shot("29retired"); g.s.stage = ST_DORMANT; g.s.species = SP_LUMPKIN; t.shot("30stone");
  Tester u; for (Tester* p : {&t, &u}) { p->start(p == &t ? 5 : 6, 10); p->as(ST_ADULT, p == &t ? SP_BASALHORN : SP_MICANECK); p->g.myId = p == &t ? 11 : 22; p->g.s.strength = 37; p->menu(9); }
  t.shot("31meet"); t.hold(); u.hold(); t.run(30); t.shot("32looking"); air(t, u, 200, 0, false, -80); t.shot("33found"); t.hold(); t.shot("33pick"); t.hold(); air(t, u, 60, 0, true, -80); t.shot("34friends"); t.run(20); t.shot("35friends");
  t.settle(); Peer foe = {22, 0, SP_FELDSPIRE, 60, -70, CT_STRIPES, NT_SHY}; g.startDuel(foe, 7); t.run(20); t.shot("37duel"); t.run(60); t.shot("38duel"); g.bPhase = 3; g.gx = 70; g.bUsed = false; t.shot("39duel"); g.bPhase = 4; t.shot("40duel"); g.bPhase = 5; g.gT = 12; g.bDmg = 14; g.bFoeHp -= 14; t.shot("41duel"); g.bPhase = 7; t.shot("42duel");
  g.goHome(); g.s.mess = 0; for (int i = 0; i < 40; i++) g.record(1 + g.rnd(SP_COUNT - 1), g.rnd(COAT_COUNT)); g.record(SP_CRAGTAIL, 2); t.menu(8); t.hold(); t.shot("43album"); t.tap(); t.shot("44album"); g.page = 30; t.shot("45album");
  g.goHome(); g.s.toys = 0xB7; g.s.snacks = 3; g.s.trips = 9; g.s.eggHeld = 1; g.s.eggCoat = CT_SHADOW; t.menu(0); t.shot("48feed"); g.goHome(); t.menu(7); t.shot("49status"); t.tap(); t.tap(); t.tap(); t.shot("50status"); t.hold(); t.menu(10); t.shot("51explore"); t.tap(); t.hold(); t.run(60); t.shot("52away"); t.menu(10); t.shot("53recall"); g.goHome(); g.s.tripMin = 0;
  for (int l : {0x12, 0x23, 0x35, 0x42}) { g.goHome(); g.s.loot = l; t.run(50); char n[12]; snprintf(n, 12, "54loot%x", l); t.shot(n); t.settle(); } t.run(10); t.shot("55home");
  g.prof.queueN = 0; g.s.name = 18u | 5u << 5 | 24u << 10; static const uint8_t MO[] = {1, 4, 10, 7, 2, 5}; for (int i = 0; i < 6; i++) { g.goHome(); g.prof.scene = i; g.prof.hat = i + 2; g.s.month = MO[i]; g.petX = 40; for (g.s.day = 1; g.s.day < 28 && !g.weather(); g.s.day++) {} char n[12]; snprintf(n, 12, "70scene%d", i); t.shot(n); }
  { Tester h; h.start(1); h.as(ST_ADULT, SP_PRISMAW); h.g.s.coat = 0; h.g.prof.scene = 0; for (int sp = 0; sp < 24; sp++) { h.g.s.species = sp + 1; h.g.prof.hat = 1 + sp % 7; h.g.petX = 48; h.g.s.mess = 0; char n[12]; snprintf(n, 12, "90hat%02d", sp); h.shot(n); } }
  t.menu(8); t.shot("71book"); g.prof.trophies = 0x5A7; t.tap(); t.tap(); t.hold(); t.shot("72trophies"); g.goHome(); Peer fr = {5, 0, SP_WILLOWBACK, 40, -60, CT_BLOOM, 0, 13u | 15u << 5 | 19u << 10 | 19u << 15}; g.remember(fr, 1); t.menu(8); t.tap(); t.hold(); t.shot("73friends");
  g.prof.queueN = 0; for (int c : {0x04, 0x43, 0x83}) { g.goHome(); g.tell(c); t.run(40); char n[12]; snprintf(n, 12, "74prize%x", c); t.shot(n); t.settle(); } t.menu(11); for (int i = 0; i < 6; i++) t.tap(); t.shot("75settings"); t.hold(); t.shot("76backup"); g.goHome(); t.menu(11); for (int i = 0; i < 4; i++) t.tap(); t.hold(); t.shot("77look");
  g.goHome(); g.askClock(); g.page = 2; t.shot("78date"); g.page = 3; t.shot("79date"); g.goHome(); g.s.battles = 5; g.s.wins = 9; g.s.energy = 100; g.s.strength = 60; t.menu(3); t.run(10); t.shot("80boss"); t.run(40); g.bZone = 72; t.shot("81boss"); g.goHome();
}

int main(int c, char** v) {
  const char* what = c > 1 ? v[1] : "rules";
  if (!strcmp(what, "rules")) { rules(); lateHold(); } else if (!strcmp(what, "lives")) lives(); else if (!strcmp(what, "balance")) balance(); else if (!strcmp(what, "meet")) Tester::meet(); else if (!strcmp(what, "duel")) Tester::duel(); else if (!strcmp(what, "storm")) { Tester::storm(); Tester::albums(); } else if (!strcmp(what, "extras")) Tester::extras(); else if (!strcmp(what, "gameplay")) Tester::gameplay(); else if (!strcmp(what, "mesh")) Tester::meshes(); else if (!strcmp(what, "together")) Tester::together();
  else if (!strcmp(what, "shots")) { Tester t; t.shots(); } else fuzz(atoi(what));
  printf("%s: %s\n", what, fails ? "FAILED" : "ok"); return fails != 0;
}
