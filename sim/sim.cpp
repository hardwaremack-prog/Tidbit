// Tidbit desktop simulator: runs the real screen code (firmware/src/ui.cpp + games.cpp) on a PC
// with made-up data, presses keys, and saves each screen as a picture (yellow strip and all).
// Build and run with sim/run.sh (it needs the U8g2 library's source next to it).
#include <U8g2lib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <math.h>
#include "../firmware/src/tidbit.h"

State S;
static uint32_t g_ms = 0;
static time_t g_t0 = 1796600000;      // a fixed moment (Dec 2026, early evening in Detroit)
uint32_t hwMillis() { return g_ms; }
time_t hwTime() { return g_t0 + g_ms / 1000; }
void lockData() {}
void unlockData() {}
void hwMusicToggle() { if (!S.song[0]) { strcpy(S.song, "Take_On_Me.mid"); S.playing = true; S.paused = false; } else S.paused = !S.paused; }
void hwMusicNext() { strcpy(S.song, "Sweet_Child_O_Mine.mid"); S.playing = true; S.paused = false; }
void hwMusicStop() { S.song[0] = 0; S.playing = false; }
void hwMusicPlay(const char * p) { const char * n = strrchr(p, '/'); strcpy(S.song, n ? n + 1 : p); S.playing = true; S.paused = false; }
int hwMusicList(char (*names)[40], char (*paths)[96], int max)
{
  const char * L[] = { "Take On Me", "Sweet Child O Mine", "Tetris Theme A", "Super Mario Bros", "Africa", "Final Countdown" };
  int n = 0; for (auto s : L) { if (n >= max) break; strcpy(names[n], s); snprintf(paths[n], 96, "/music/%s.mid", s); ++n; }
  return n;
}
void hwSound(int) {}
void hwSetVolume(int v) { S.vol = v < 0 ? 0 : v > 10 ? 10 : v; }
void hwBtPair() { S.btScanning = true; }
void hwBtForget() { S.kbds = S.mice = 0; }
void hwScreenOff() {}
void hwRestart() {}
int hwLoadScore(const char * id) { return id[0] == 's' ? 340 : id[0] == 'b' && id[1] == 'l' ? 2400 : 0; }
void hwSaveScore(const char *, int) {}
float hwCpuTemp() { return 47; }
uint32_t hwCpuMhz() { return 240; }

class U8G2_MEM : public U8G2 {
public:
  U8G2_MEM() : U8G2() { u8g2_Setup_ssd1306_128x64_noname_f(&u8g2, U8G2_R0, u8x8_byte_empty, u8x8_dummy_cb); }
};
static U8G2_MEM disp;

static void save(const char * name)
{
  // 4x scale, black background, blue pixels on top, yellow in the bottom 16 rows, a little gap between pixels
  const int SC = 4, W = 128 * SC, H = 64 * SC;
  std::string path = std::string(getenv("OUT") ? getenv("OUT") : ".") + "/" + name + ".ppm";
  FILE * f = fopen(path.c_str(), "wb");
  fprintf(f, "P6 %d %d 255\n", W, H);
  uint8_t * buf = disp.getBufferPtr();
  for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) {
    int px = x / SC, py = y / SC;
    bool on = (buf[(py / 8) * 128 + px] >> (py % 8)) & 1;
    bool gap = (x % SC == SC - 1) || (y % SC == SC - 1);
    uint8_t c[3] = { 8, 10, 14 };
    if (on && !gap) { if (py >= 48) { c[0] = 255; c[1] = 214; c[2] = 40; } else { c[0] = 70; c[1] = 190; c[2] = 255; } }
    fwrite(c, 1, 3, f);
  }
  fclose(f);
  printf("saved %s\n", name);
}
static void run(uint32_t ms, int stepMs = 16) { for (uint32_t t = 0; t < ms; t += stepMs) { g_ms += stepMs; uiFrame(g_ms); } }
static void key(Key k, bool btn = false) { uiKey((Key)(k | (btn ? 0x80 : 0))); run(40); }
static void home() { for (int i = 0; i < 10 && strncmp(uiModeName(), "page", 4) != 0; ++i) key(K_F9); }
// from the pages: open the menu and pick each line that starts with these words
static void open(std::initializer_list<const char *> path, bool btn = false)
{
  home(); key(K_OK, btn);
  for (const char * p : path) {
    for (int i = 0; i < 50 && strncmp(uiMenuItem(), p, strlen(p)) != 0; ++i) key(btn ? K_RIGHT : K_DOWN, btn);
    if (strncmp(uiMenuItem(), p, strlen(p)) != 0) { printf("!! no menu line '%s' (mode %s)\n", p, uiModeName()); exit(1); }
    key(K_OK, btn);
  }
}

int main()
{
  // made-up data, like a normal evening
  S.staOk = true; S.apOn = true; strcpy(S.ssid, "Phillips-Home"); strcpy(S.ip, "192.168.1.57"); strcpy(S.apName, "Tidbit-3F2A");
  S.rssi = -54; S.timeOk = true;
  S.wx.have = true; S.wx.temp = 34; S.wx.code = 71; S.wx.hi = 37; S.wx.lo = 26; strcpy(S.wx.city, "Harsens Island");
  S.wx.haveLoc = true; S.wx.lat = 42.6f; S.wx.lon = -82.6f;
  S.wx.tempsN = 32;
  for (int i = 0; i < 32; ++i) S.wx.temps[i] = 33 + 8 * sinf(i * 0.78f - 1.2f) + (i > 20 ? -6 : 0) + (i % 5) * 0.6f;
  const char * N[] = { "Great Lakes ice season arrives early as cold snap settles over Michigan",
                       "New space telescope images show the birth of a distant star cluster",
                       "Detroit auto show returns with a record number of electric trucks" };
  for (int i = 0; i < 3; ++i) strcpy(S.news[i], N[i]);
  S.newsN = 3; strcpy(S.newsSrc, "NPR");
  struct { const char * s, * n; float l, p; } ST[] = { { "NVDA", "NVDA", 182.31f, 1.8f }, { "AMD", "AMD", 214.07f, -0.6f }, { "AAPL", "AAPL", 268.40f, 0.4f },
    { "MSFT", "MSFT", 512.88f, 0.9f }, { ".SPX", "S&P 500", 6871, 0.42f }, { ".DJI", "Dow", 47310, -0.12f } };
  for (auto & s : ST) { Stock & o = S.st[S.stN++]; strcpy(o.sym, s.s); strcpy(o.name, s.n); o.last = s.l; o.pct = s.p; o.have = true; }
  S.battMv = 3950; S.battPct = 78; S.sd = true; S.sdTotal = 16ull << 30; S.sdUsed = 3ull << 30;
  S.freeK = 96; S.minFreeK = 71; S.cpuTemp = 47; S.kbds = 1; S.mice = 0;
  strcpy(S.host, "tidbit-3f2a");

  uiBegin(&disp);
  uiSplash("", "starting...");  // the start-up picture
  run(300); save("00-splash");
  uiSplash("", "");
  run(2600);
  // the pages, one by one (right button)
  const char * pages[] = { "01-face", "02-status", "03-clock", "04-watch", "05-weather", "06-tempgraph", "07-news", "08-stocks",
                           "09-earth", "10-world", "11-affirmation", "12-color", "13-board" };
  for (int i = 0; i < 13; ++i) {
    run(i == 6 ? 2200 : i == 7 ? 1500 : 700);
    save(pages[i]);
    key(K_RIGHT, true);
  }
  // music: now playing
  hwMusicPlay("/music/Take_On_Me.mid");
  for (int i = 0; i < 20 && strcmp(uiModeName(), "page: Now playing") != 0; ++i) key(K_RIGHT, true);
  run(700); save("14-nowplaying");
  // the menu
  key(K_OK, true); save("20-menu");
  open({ "Games" }, true); save("21-games");
  // Snake (buttons)
  open({ "Games", "Snake" }, true); save("30-snake-title");
  key(K_OK); run(1900); key(K_DOWN); run(450); key(K_LEFT); run(900); key(K_UP); run(600); key(K_RIGHT); run(300); save("31-snake");
  // Blocks (keyboard)
  open({ "Games", "Blocks" }); key(K_OK); save("32-blocks-title");
  for (int i = 0; i < 9; ++i) { for (int k = 0; k < i % 5; ++k) key(i % 2 ? K_LEFT : K_RIGHT); if (i % 3 == 0) key(K_UP); key(K_SPACE); run(200); }
  run(900); save("33-blocks");
  // Bricks (buttons)
  open({ "Games", "Bricks" }, true); key(K_OK, true); key(K_OK, true);
  for (int i = 0; i < 90; ++i) { run(50); key(i % 40 < 20 ? K_LEFT : K_RIGHT, true); }
  save("34-bricks");
  // 2048 (keyboard)
  open({ "Games", "2048" }); key(K_OK);
  Key mv[] = { K_LEFT, K_UP, K_RIGHT, K_UP, K_LEFT, K_DOWN };
  for (int i = 0; i < 40; ++i) key(mv[i % 6]);
  save("35-2048");
  // Hop
  open({ "Games", "Hop" }); key(K_OK);
  run(900); key(K_SPACE); run(260);
  save("36-hop");
  // music folder
  open({ "Music" }); save("22-music");
  // stopwatch
  open({ "Stopwatch" }); key(K_OK); run(3400); key(K_LAP); run(1500); save("40-stopwatch");
  // Bluetooth
  open({ "Bluetooth" }); save("23-bluetooth");
  open({ "Bluetooth", "Pair" }); run(400); save("41-pairing");
  S.btScanning = false; strcpy(S.btStatus, "Paired: Rii Mini K12"); run(100); save("42-paired");
  // Wi-Fi card, volume
  open({ "Wi-Fi" }); save("43-wifi");
  open({ "Volume" }); key(K_RIGHT); save("44-volume");
  // a sleepy face late at night, a worried one on low battery
  home(); hwMusicStop();
  g_t0 = 1796630000; S.battPct = 60; for (int i = 0; i < 20 && strcmp(uiModeName(), "page: Face") != 0; ++i) key(K_RIGHT, true);
  run(900); save("50-face-sleepy");
  g_t0 = 1796600000; S.battPct = 9; key(K_RIGHT, true); key(K_LEFT, true); run(900); save("51-face-lowbatt");
  printf("mode at the end: %s\n", uiModeName());
  return 0;
}
