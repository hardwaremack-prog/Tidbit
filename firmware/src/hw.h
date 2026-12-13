// What the board's own parts tell each other (not used by the screen code)
#pragma once
#include <Arduino.h>
#include "tidbit.h"

// main.cpp
void lockSD();
void unlockSD();
void settingsSave();
void sdRefresh();                       // card size / free space (slow on big cards: called from the net task)
extern uint8_t g_frame[1024];           // the last picture sent to the screen (for the web page's mirror)
extern volatile uint32_t g_frameN;
extern volatile bool g_screenOff;
void screenWake();
void pushKey(Key k);                    // every key / button / web press goes through here (wakes the screen)
void applyScreenSettings();             // contrast / flip changed

// settings kept in flash
struct Settings {
  String ssid, pass;                    // home Wi-Fi
  bool apAlways = true;                 // keep the hotspot on even at home
  String city; float lat = 0, lon = 0;  // empty city = find it from the internet address
  String tz;                            // POSIX time zone; empty = from the location
  bool fahrenheit = true;
  uint32_t pageMask = 0xFFFFFFFF;
  int pageSecs = 8;
  int contrast = 207;
  bool flip = false;
  int vol = 6;
  int dimMins = 10;                     // dim after this long without a press (0 = never)
  String host = "";                     // name on the network (tidbit-xxxx.local)
  String btNames;                       // keyboards / mice we've paired (';' between)
  String newsFeed = "npr";              // npr, bbc, nyt
  bool stocks = true;
};
extern Settings gSet;

// ble_kbd.cpp
void bleBegin();
void blePairScan(int seconds);
void blePairIndex(int i);
void bleForget();
int  bleFoundCount();
bool bleFoundGet(int i, String & name, String & addr, bool & kbd, bool & mouse, bool & bonded);

// audio.cpp
void audioBegin();
void audioPlayFile(const char * path);
void audioToggle();
void audioNext();
void audioStop();
void audioSfx(int kind);
void audioSetVolume(int v);
int  audioList(char (*names)[40], char (*paths)[96], int max);

// net.cpp
void netBegin();
void netJoin(const String & ssid, const String & pass);
void netForget();
String netScanJson();
void netRefreshSoon();                  // weather / news / stocks again now (settings changed)

// web.cpp
void webBegin();
void webLoop();
#ifdef TIDBIT_P4
bool hwInBootMenuSlot();               // Tidbit 2 started from TidyOS Pro's boot menu (its "extra" slot)
#endif
