// Tidbit: what the screen, the web page and the radios share.
// ui.cpp only uses what's in here (plus U8g2), so the same drawing code runs on the board and in the
// desktop simulator (sim/) that makes the pictures in the README.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <time.h>
#include <string.h>
#include "config.h"

// ---------------------------------------------------------------- keys
enum Key : uint8_t {
  K_NONE = 0,
  K_LEFT, K_RIGHT, K_UP, K_DOWN,
  K_OK,          // middle button tap, Enter
  K_BACK,        // middle button held, Esc
  K_SPACE,       // Space: hold the pages, fire / jump / start-stop in games
  K_MENU,        // M or Tab... opens the menu from the pages
  K_F6, K_F7, K_F8, K_F9,   // music play/pause, next song, pause, back to the menu (as on Tidy OLED)
  K_VOLUP, K_VOLDN,
  K_FLIP,        // Tab on news/stocks: swap them
  K_RESET,       // R (stopwatch reset, new game)
  K_LAP,         // L (stopwatch lap)
  K_WAKE,        // any press on a dark screen
};

// ---------------------------------------------------------------- shared data
struct Weather {
  bool have = false;
  int temp = 0, code = -1, hi = 0, lo = 0;
  char city[32] = "";
  bool haveLoc = false;
  float lat = 0, lon = 0;
  float temps[40];             // every 3 hours, the last 4 days (oldest first), always in °F
  int tempsN = 0;
};
struct Stock { char sym[8]; char name[10]; float last; float pct; bool have; };

struct State {
  // Wi-Fi
  bool staOk = false, apOn = false;
  char ssid[33] = "", ip[16] = "", apName[24] = "", host[32] = "tidbit";
  int rssi = 0, apClients = 0;
  // the world
  Weather wx;
  char news[8][120]; int newsN = 0; char newsSrc[16] = "";
  Stock st[12]; int stN = 0; uint32_t stAt = 0;    // stAt: unix time of the last update
  bool timeOk = false;
  char tz[48] = "EST5EDT,M3.2.0,M11.1.0";        // POSIX time zone (set from the location, or on the web page)
  // the board
  int battMv = 0, battPct = -1; bool battUsb = false;
  bool sd = false; uint64_t sdTotal = 0, sdUsed = 0;
  uint32_t freeK = 0, minFreeK = 0; float cpuTemp = 0;
  // Bluetooth
  int kbds = 0, mice = 0; bool btScanning = false; char btStatus[48] = "";
  // music
  char song[64] = ""; bool playing = false, paused = false; int vol = 6;   // 0..10
  // settings
  bool fahrenheit = true;
  uint32_t pageMask = 0xFFFFFFFF;  // which pages turn (bit per page)
  uint8_t contrast = 0xCF; bool flip = false;
  int pageSecs = 8;
};
extern State S;

// a lock around S for the tasks that change it (the drawing code takes it while it draws a frame)
void lockData();
void unlockData();

// ---------------------------------------------------------------- what the screen asks the board to do
uint32_t hwMillis();
time_t hwTime();                      // the time now (time(nullptr) on the board)
void hwMusicToggle();                 // F6: play / pause (starts the shuffle if nothing is on)
void hwMusicNext();                   // F7
void hwMusicStop();
void hwMusicPlay(const char * path);
int  hwMusicList(char (*names)[40], char (*paths)[96], int max);   // songs on the card
void hwSound(int kind);               // game sounds (SND_*)
void hwSetVolume(int v);              // 0..10
void hwBtPair();                      // look for a keyboard / mouse for 20 s and pair the first one
void hwBtForget();
void hwScreenOff();
void hwRestart();
int  hwLoadScore(const char * game);
void hwSaveScore(const char * game, int score);
float hwCpuTemp();
uint32_t hwCpuMhz();

enum { SND_CLICK = 1, SND_EAT, SND_HIT, SND_LINE, SND_OVER, SND_JUMP, SND_START, SND_MERGE };

// ---------------------------------------------------------------- the screen
class U8G2;
void uiBegin(U8G2 * g);
void uiKey(Key k);                   // from any task: a key / button press
bool uiFrame(uint32_t now);          // draw the next frame into the buffer; true = something moves (redraw soon)
bool uiPending();                    // keys waiting
void uiSplash(const char * line1, const char * line2);
const char * uiModeName();
const char * uiMenuItem();           // the menu line that's picked ("" outside the menu)           // "pages", "menu", "game:Snake"... for the web page
int  uiPageCount();
const char * uiPageName(int p);
