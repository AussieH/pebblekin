// Browser wrapper around the same game core.
#include "game.h"
#include <string.h>
static Game g; static Save io;
#define API(n) extern "C" __attribute__((export_name(#n)))
API(start) void start(uint32_t seed) { g.newGame(seed); g.battery = 80; }
API(screen) uint8_t* screen() { return g.fb; }
API(frame) void frame(uint32_t ms, int b) { g.frame(ms, b); g.render(); }
API(seconds) void seconds(uint32_t n) { g.seconds(n); }
API(calling) int calling() { return g.wantsCall(); }
API(saveBuf) uint8_t* saveBuf() { return (uint8_t*)&io; }
API(saveSize) int saveSize() { return sizeof io; }
API(save) void save() { io = g.store(); }
API(started) int started() { return g.screen != SC_TITLE && g.screen != SC_CLOCK; }
API(setId) void setId(uint32_t id) { g.myId = id; }
static uint8_t pkt[PACKET];
API(packet) uint8_t* packet() { return pkt; }
API(send) int send() { return g.takePacket(pkt); }
API(receive) void receive(int rssi) { g.gotPacket(pkt, PACKET, rssi); }
API(packetSize) int packetSize() { return PACKET; }
API(listening) int listening() { return g.meshOn(); }
API(mesh) void mesh(uint32_t n) {                     // a made-up channel message, for trying it out
  uint8_t m[21] = {5 << 2 | 1, 0, 0x11}; memcpy(m + 5, &n, 4); g.gotMesh(m, sizeof m);
}
static Album book;
API(albumBuf) uint8_t* albumBuf() { return (uint8_t*)&book; }
API(albumSize) int albumSize() { return sizeof book; }
API(saveAlbum) void saveAlbum() { book = g.storeAlbum(); }
API(loadAlbum) int loadAlbum() { return g.loadAlbum(book); }
API(wipeAlbum) void wipeAlbum() { g.clearAlbum(); }
static Profile own;
API(profBuf) uint8_t* profBuf() { return (uint8_t*)&own; }
API(profSize) int profSize() { return sizeof own; }
API(saveProf) void saveProf() { own = g.storeProfile(); }
API(loadProf) int loadProf() { return g.loadProfile(own); }
API(wipeProf) void wipeProf() { g.clearProfile(); }
API(light) int light() { return g.brightness(); }
static uint8_t folk[FRIEND_BYTES];
API(folkBuf) uint8_t* folkBuf() { return folk; }
API(saveFolk) int saveFolk() { return g.storeFriends(folk); }
API(loadFolk) int loadFolk(int n) { return g.loadFriends(folk, n); }
static char code[CODE_MAX];
API(codeBuf) char* codeBuf() { return code; }
API(codeMax) int codeMax() { return CODE_MAX; }
API(exportCode) int exportCode() { return g.exportCode(code); }
API(importCode) int importCode() { code[CODE_MAX - 1] = 0; return !g.busy() && g.importCode(code); }
API(load) int load(int n) { return g.loadBytes((uint8_t*)&io, n); }
