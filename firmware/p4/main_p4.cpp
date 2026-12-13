// Tidbit 2 - Tidbit on the Waveshare ESP32-P4-WIFI6-Touch-LCD-7B: a 7" touch screen, 32 MB of PSRAM, Wi-Fi 6
// through its ESP32-C6, a speaker, a microSD slot and a USB-A socket for a keyboard and mouse.
// This file takes the place of src/main.cpp: start-up, the screen and its touch buttons, the SD card, the settings.
// Everything else (the pages, games, music, web page, Wi-Fi) is Tidbit's own code from src/, built with -DTIDBIT_P4.
#include <Arduino.h>
#include <Wire.h>
#include <U8g2lib.h>
#include <Preferences.h>
#include "sdfs.h"
#include "esp_system.h"
#include "esp_heap_caps.h"
#include "esp_ota_ops.h"
#include "esp_partition.h"
#include "hw.h"
#include "tidbit_screen.h"

State S;
Settings gSet;
uint8_t g_frame[1024];
volatile uint32_t g_frameN = 0;
volatile bool g_screenOff = false;

static SemaphoreHandle_t s_dataLock, s_sdLock;
void lockData() { xSemaphoreTakeRecursive(s_dataLock, portMAX_DELAY); }
void unlockData() { xSemaphoreGiveRecursive(s_dataLock); }
void lockSD() { xSemaphoreTakeRecursive(s_sdLock, portMAX_DELAY); }
void unlockSD() { xSemaphoreGiveRecursive(s_sdLock); }

uint32_t hwMillis() { return millis(); }
time_t hwTime() { return time(nullptr); }
float hwCpuTemp() { return temperatureRead(); }
uint32_t hwCpuMhz() { return getCpuFrequencyMhz(); }

// ================================================================ settings
static Preferences s_prefs;
static void settingsLoad()
{
  s_prefs.begin("tidbit", true);
  gSet.ssid = s_prefs.getString("ssid", "");
  gSet.pass = s_prefs.getString("pass", "");
  gSet.apAlways = s_prefs.getBool("apAlways", true);
  gSet.city = s_prefs.getString("city", "");
  gSet.lat = s_prefs.getFloat("lat", 0);
  gSet.lon = s_prefs.getFloat("lon", 0);
  gSet.tz = s_prefs.getString("tz", "");
  gSet.fahrenheit = s_prefs.getBool("fahr", true);
  gSet.pageMask = s_prefs.getUInt("pages", 0xFFFFFFFF);
  gSet.pageSecs = s_prefs.getInt("pageSecs", 8);
  gSet.contrast = s_prefs.getInt("contrast", 207);
  gSet.flip = s_prefs.getBool("flip", false);
  gSet.vol = s_prefs.getInt("vol", 6);
  gSet.dimMins = s_prefs.getInt("dimMins", 10);
  gSet.host = s_prefs.getString("host", "");
  gSet.btNames = s_prefs.getString("btNames", "");
  gSet.newsFeed = s_prefs.getString("news", "npr");
  gSet.stocks = s_prefs.getBool("stocks", true);
  s_prefs.end();
  if (gSet.host.length() == 0) {
    uint64_t mac = ESP.getEfuseMac();
    char b[24]; snprintf(b, sizeof b, "tidbit-%02x%02x", (unsigned)((mac >> 32) & 0xFF), (unsigned)((mac >> 40) & 0xFF));
    gSet.host = b;
  }
  S.fahrenheit = gSet.fahrenheit; S.pageMask = gSet.pageMask; S.pageSecs = gSet.pageSecs < 3 ? 3 : gSet.pageSecs;
  S.contrast = (uint8_t)gSet.contrast; S.flip = gSet.flip; S.vol = gSet.vol;
  strlcpy(S.host, gSet.host.c_str(), sizeof S.host);
  if (gSet.tz.length()) strlcpy(S.tz, gSet.tz.c_str(), sizeof S.tz);
}
void settingsSave()
{
  s_prefs.begin("tidbit", false);
  s_prefs.putString("ssid", gSet.ssid);
  s_prefs.putString("pass", gSet.pass);
  s_prefs.putBool("apAlways", gSet.apAlways);
  s_prefs.putString("city", gSet.city);
  s_prefs.putFloat("lat", gSet.lat);
  s_prefs.putFloat("lon", gSet.lon);
  s_prefs.putString("tz", gSet.tz);
  s_prefs.putBool("fahr", gSet.fahrenheit);
  s_prefs.putUInt("pages", gSet.pageMask);
  s_prefs.putInt("pageSecs", gSet.pageSecs);
  s_prefs.putInt("contrast", gSet.contrast);
  s_prefs.putBool("flip", gSet.flip);
  s_prefs.putInt("vol", gSet.vol);
  s_prefs.putInt("dimMins", gSet.dimMins);
  s_prefs.putString("host", gSet.host);
  s_prefs.putString("btNames", gSet.btNames);
  s_prefs.putString("news", gSet.newsFeed);
  s_prefs.putBool("stocks", gSet.stocks);
  s_prefs.end();
}
int hwLoadScore(const char * game)
{
  Preferences p; p.begin("scores", true); int v = p.getInt(game, 0); p.end(); return v;
}
void hwSaveScore(const char * game, int score)
{
  Preferences p; p.begin("scores", false); p.putInt(game, score); p.end();
}

// ================================================================ the screen
// U8g2 with no wires: Tidbit's 128x64 picture stays in memory and tidbit_screen.h shows it on the 7" panel
class U8G2_MEM : public U8G2 {
public:
  U8G2_MEM() : U8G2() { u8g2_Setup_ssd1306_128x64_noname_f(&u8g2, U8G2_R0, u8x8_byte_empty, u8x8_dummy_cb); }
};
static U8G2_MEM s_g;
static bool s_lcd = false;
static volatile bool s_reinit = false;           // brightness changed
static uint32_t s_lastPress = 0;
static bool s_dim = false;

// "contrast" (0..255 on the web page, as on the OLED) is the backlight here
static int brightPct() { int c = gSet.contrast; return 25 + (c < 0 ? 0 : c > 255 ? 255 : c) * 75 / 255; }
static void lightUp() { if (s_lcd) tscreen::backlight(g_screenOff ? 0 : s_dim ? 8 : brightPct()); }

void screenWake()
{
  s_lastPress = millis();
  if (g_screenOff) { g_screenOff = false; s_reinit = true; }
  if (s_dim) { s_dim = false; s_reinit = true; }
}
void hwScreenOff() { g_screenOff = true; s_reinit = true; }

// every key goes through here: a press on a dark (or dimmed) screen only wakes it
void pushKey(Key k)
{
  bool wasOff = g_screenOff;
  screenWake();
  if (wasOff) return;
  uiKey(k);
}

// ---- touch: the three buttons under the picture work like the case's buttons (left / right repeat when held,
// the middle one held = back), and on the picture itself a tap is OK, a swipe left / right turns the page and a
// swipe up / down is up / down.
static void touch()
{
  static bool was = false;
  static int btn = -1, sx = 0, sy = 0, lx = 0, ly = 0;
  static uint32_t downAt = 0, repAt = 0;
  static bool longSent = false;
  int px, py;
  bool down = tscreen::touchPanel(px, py);
  uint32_t t = millis();
  if (down && !was) {                                   // finger down
    downAt = t; longSent = false; sx = lx = px; sy = ly = py;
    btn = tscreen::buttonAt(px, py);
    if (btn >= 0) {
      tscreen::drawButton(btn, true);
      if (btn != 1) { pushKey((Key)((btn == 0 ? K_LEFT : K_RIGHT) | 0x80)); repAt = t + 350; }
    }
  } else if (down) {                                    // held
    lx = px; ly = py;
    if (btn == 0 || btn == 2) { if (t >= repAt) { repAt = t + 70; pushKey((Key)((btn == 0 ? K_LEFT : K_RIGHT) | 0x80)); } }
    else if (btn == 1 && !longSent && t - downAt >= 600) { longSent = true; pushKey((Key)(K_BACK | 0x80)); }
  } else if (was) {                                     // let go
    if (btn >= 0) {
      tscreen::drawButton(btn, false);
      if (btn == 1 && !longSent && t - downAt >= 25) pushKey((Key)(K_OK | 0x80));
    } else if (tscreen::onPicture(sx, sy)) {
      int dx = lx - sx, dy = ly - sy;
      if (abs(dx) > 90 && abs(dx) > abs(dy)) pushKey((Key)((dx < 0 ? K_RIGHT : K_LEFT) | 0x80));   // swipe: like turning a page
      else if (abs(dy) > 90) pushKey((Key)((dy < 0 ? K_UP : K_DOWN) | 0x80));
      else if (t - downAt >= 600) pushKey((Key)(K_BACK | 0x80));
      else pushKey((Key)(K_OK | 0x80));
    }
    btn = -1;
  }
  was = down;
}

static void screenTask(void *)
{
  uint32_t lastFrame = 0, lastSec = 0, lastTouch = 0;
  bool moving = true;
  for (;;) {
    uint32_t t = millis();
    if (t - lastTouch >= 15) { lastTouch = t; touch(); }
    if (s_reinit) { s_reinit = false; lightUp(); lastFrame = 0; }
    if (!s_dim && gSet.dimMins > 0 && !S.playing && t - s_lastPress > (uint32_t)gSet.dimMins * 60000u) { s_dim = true; lightUp(); }
    if (!g_screenOff && (uiPending() || (moving && t - lastFrame >= 33) || t - lastSec >= 500)) {
      lastFrame = t;
      if (t - lastSec >= 500) lastSec = t;
      moving = uiFrame(t);
      memcpy(g_frame, s_g.getBufferPtr(), 1024);
      ++g_frameN;
      if (s_lcd) tscreen::mirror(g_frame);
    }
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

void uiSplashSend(const char * a, const char * b)
{
  uiSplash(a, b);
  uiFrame(millis());
  memcpy(g_frame, s_g.getBufferPtr(), 1024);
  if (s_lcd) tscreen::mirror(g_frame);
}

// ================================================================ SD card (the board's own 4-bit SD/MMC slot)
static void sdCheck()
{
  lockSD();
  if (!S.sd) {
    SD_MMC.setPins(43, 44, 39, 40, 41, 42);          // CLK, CMD, D0..D3 (the core powers the card itself)
    bool ok = false;
    for (int khz : { (int)SDMMC_FREQ_HIGHSPEED, (int)SDMMC_FREQ_DEFAULT }) {
      if (SD_MMC.begin("/sdcard", false, false, khz, 5) && SD_MMC.cardType() != CARD_NONE) { ok = true; break; }
      SD_MMC.end();
    }
    if (ok) {
      S.sd = true;
      for (const char * d : { "/music", "/files", "/pictures" }) if (!SD.exists(d)) SD.mkdir(d);
      Serial.printf("[Tidbit 2] SD card: %llu MB\n", SD.cardSize() >> 20);
      S.sdTotal = SD.totalBytes(); S.sdUsed = 0;
    }
  } else {
    File r = SD.open("/");                     // still there?
    if (!r) { SD.end(); S.sd = false; S.sdTotal = S.sdUsed = 0; Serial.println("[Tidbit 2] SD card taken out"); }
    else r.close();
  }
  unlockSD();
}
void sdRefresh()
{
  lockSD();
  if (S.sd) { S.sdTotal = SD.totalBytes(); S.sdUsed = SD.usedBytes(); }
  unlockSD();
}

// ================================================================ what the screen asks for
void hwMusicToggle() { audioToggle(); }
void hwMusicNext() { audioNext(); }
void hwMusicStop() { audioStop(); }
void hwMusicPlay(const char * path) { audioPlayFile(path); }
int  hwMusicList(char (*names)[40], char (*paths)[96], int max) { return audioList(names, paths, max); }
void hwSound(int kind) { audioSfx(kind); }
void hwSetVolume(int v) { v = v < 0 ? 0 : v > 10 ? 10 : v; audioSetVolume(v); gSet.vol = v; settingsSave(); }
void hwBtPair() { blePairScan(20); }
void hwBtForget() { bleForget(); }
void hwRestart() { delay(300); ESP.restart(); }
void applyScreenSettings() { S.contrast = (uint8_t)gSet.contrast; S.flip = gSet.flip; s_reinit = true; }

// ================================================================ with TidyOS Pro (triple boot)
// The Tidy Pro Plus flasher can put Tidbit 2 in the "extra" slot next to TidyOS Pro and The Shelf. Its boot menu
// finds it by this line, and Tidbit 2 sets the board back to the menu, so every restart comes back there.
extern "C" const char TIDBIT2_MARK[] = "TIDBIT2-APP-MARK:" TIDBIT2_VERSION;
static bool s_menuSlot = false;
bool hwInBootMenuSlot() { return s_menuSlot; }
static void bootMenuCheck()
{
  const esp_partition_t * run = esp_ota_get_running_partition();
  const esp_partition_t * menu = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_FACTORY, "menu");
  if (!run || !menu || strcmp(run->label, "extra") != 0) return;
  s_menuSlot = true;
  esp_ota_set_boot_partition(menu);
  Serial.printf("[Tidbit 2] started from TidyOS Pro's boot menu (%s); a restart goes back to it\n", TIDBIT2_MARK);
}

// ================================================================ start
void setup()
{
  Serial.begin(115200);
  s_dataLock = xSemaphoreCreateRecursiveMutex();
  s_sdLock = xSemaphoreCreateRecursiveMutex();
  pinMode(PIN_AMP_ENABLE, OUTPUT); digitalWrite(PIN_AMP_ENABLE, LOW);
  bootMenuCheck();
  settingsLoad();
  Serial.printf("\n[Tidbit 2] %s starting, %u KB free (%u KB PSRAM)  %s\n", TIDBIT_VERSION, ESP.getFreeHeap() / 1024, ESP.getFreePsram() / 1024, TIDBIT2_MARK);

  s_lcd = tscreen::begin();
  tscreen::touchBegin();
  lightUp();
  uiBegin(&s_g);
  uiSplashSend("", "starting...");
  s_lastPress = millis();

  sdCheck();
  audioBegin();
  uiSplashSend("", "USB...");
  bleBegin();                                         // (usb_input_p4.cpp: keyboards and mice on the USB-A socket)
  uiSplashSend("", "Wi-Fi...");
  netBegin();
  webBegin();
  uiSplash("", "");
  xTaskCreatePinnedToCore(screenTask, "screen", 8192, nullptr, 2, nullptr, 1);
  Serial.printf("[Tidbit 2] ready, %u KB free\n", ESP.getFreeHeap() / 1024);
}

void loop()
{
  webLoop();
  static uint32_t lastSd = 0, lastStat = 0;
  uint32_t t = millis();
  if (t - lastSd >= 10000) { lastSd = t; sdCheck(); }
  if (t - lastStat >= 2000) {
    lastStat = t;
    lockData();
    S.freeK = heap_caps_get_free_size(MALLOC_CAP_8BIT) / 1024;           // internal RAM + the 32 MB PSRAM
    S.minFreeK = ESP.getMinFreeHeap() / 1024;
    S.cpuTemp = temperatureRead();
    unlockData();
  }
  delay(2);
}
