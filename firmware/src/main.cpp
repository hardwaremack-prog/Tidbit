// Tidbit - a tiny Tidy gadget.  NodeMCU ESP32 + the two-colour 0.96" OLED + three buttons, a speaker,
// a microSD card in the "floppy slot" and a battery, in a little 3D-printed computer.
// This file: start-up, the screen and its buttons, the battery, the SD card and the settings.
#include <Arduino.h>
#include <Wire.h>
#include <U8g2lib.h>
#include <Preferences.h>
#include <SPI.h>
#include <SD.h>
#include "driver/rtc_io.h"
#include "esp_system.h"
#include "hw.h"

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
class U8G2_MEM : public U8G2 {
public:
  U8G2_MEM() : U8G2() { u8g2_Setup_ssd1306_128x64_noname_f(&u8g2, U8G2_R0, u8x8_byte_empty, u8x8_dummy_cb); }
};
static U8G2_MEM s_g;
static bool s_oled = false, s_inline = false;
static uint8_t s_addr = 0x3C;
static volatile bool s_reinit = false;           // contrast / flip changed
static uint32_t s_lastPress = 0;
static bool s_dim = false;

static void cmds(std::initializer_list<uint8_t> list)
{
  Wire.beginTransmission(s_addr);
  Wire.write(0x00);
  for (uint8_t c : list) Wire.write(c);
  Wire.endTransmission();
}
static void sendBuf(const uint8_t * buf)
{
  cmds({ 0x21, 0, 127, 0x22, 0, 7 });
  for (int i = 0; i < 1024; i += 32) {
    Wire.beginTransmission(s_addr);
    Wire.write(0x40);
    Wire.write(buf + i, 32);
    Wire.endTransmission();
  }
}
static void oledSetup()
{
  // turned the same way as TidyOS / The Shelf / Tidy OLED: the yellow strip at the bottom, pins on top
  uint8_t seg = S.flip ? 0xA1 : 0xA0, com = S.flip ? 0xC8 : 0xC0;
  cmds({ 0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00, 0x40, 0x8D, 0x14, 0x20, 0x00, seg, com,
         0xDA, 0x12, 0x81, S.contrast, 0xD9, 0xF1, 0xDB, 0x40, 0xA4, 0xA6, 0x2E, 0xAF });
}
// GPIO 12 powers an in-line screen and is a start-up pin: low before every restart (as TidyOS does)
static void oledBeforeRestart()
{
  if (!s_inline) return;
  if (s_oled) cmds({ 0xAE });
  Wire.end();
  for (int pin : { PIN_INLINE_SDA, PIN_INLINE_SCL }) { pinMode(pin, OUTPUT); digitalWrite(pin, LOW); }
  pinMode(PIN_INLINE_PWR, OUTPUT); digitalWrite(PIN_INLINE_PWR, LOW);
  rtc_gpio_hold_en(GPIO_NUM_12);
  delayMicroseconds(250000);
}
static void oledBegin()
{
  rtc_gpio_hold_dis(GPIO_NUM_12);
  auto probe = [](int sda, int scl) {
    Wire.begin(sda, scl, 400000);
    for (uint8_t a : { (uint8_t)0x3C, (uint8_t)0x3D }) {
      Wire.beginTransmission(a);
      if (Wire.endTransmission() == 0) { s_addr = a; s_oled = true; return true; }
    }
    Wire.end();
    return false;
  };
  if (!probe(PIN_OLED_SDA, PIN_OLED_SCL)) {
    gpio_set_drive_capability(GPIO_NUM_12, GPIO_DRIVE_CAP_3);
    pinMode(PIN_INLINE_PWR, OUTPUT); digitalWrite(PIN_INLINE_PWR, HIGH);
    delay(120);
    if (probe(PIN_INLINE_SDA, PIN_INLINE_SCL)) { s_inline = true; esp_register_shutdown_handler(oledBeforeRestart); }
    else { digitalWrite(PIN_INLINE_PWR, LOW); pinMode(PIN_INLINE_PWR, INPUT); }
  }
  if (!s_oled) { Serial.println("[Tidbit] no OLED found (looked on 21/22 and in line on 27/14)"); return; }
  Wire.setClock(700000);
  oledSetup();
  Serial.printf("[Tidbit] OLED at 0x%02X%s\n", s_addr, s_inline ? " (in line)" : "");
}
void screenWake()
{
  s_lastPress = millis();
  if (g_screenOff) { g_screenOff = false; s_reinit = true; }
  if (s_dim) { s_dim = false; s_reinit = true; }
}
void hwScreenOff() { g_screenOff = true; }

// every key goes through here: a press on a dark (or dimmed) screen only wakes it
void pushKey(Key k)
{
  bool wasOff = g_screenOff;
  screenWake();
  if (wasOff) return;
  uiKey(k);
}

// ---- the three buttons: left / right repeat when held, both together = "down", the middle one held = back
static void buttons()
{
  static bool was[3] = { false, false, false };
  static uint32_t downAt[3] = { 0, 0, 0 }, repAt[2] = { 0, 0 };
  static bool longSent = false, chord = false;
  uint32_t t = millis();
  bool now[3] = { digitalRead(PIN_BTN_LEFT) == LOW,
                  digitalRead(PIN_BTN_OK) == LOW || digitalRead(PIN_BTN_BOOT) == LOW,
                  digitalRead(PIN_BTN_RIGHT) == LOW };
  for (int i : { 0, 2 }) {
    int r = i == 0 ? 0 : 1;
    Key k = i == 0 ? K_LEFT : K_RIGHT;
    if (now[i] && !was[i]) {
      downAt[i] = t; repAt[r] = t + 350;
      if (now[2 - i]) { chord = true; pushKey((Key)(K_DOWN | 0x80)); }      // the other one is already down
      else pushKey((Key)(k | 0x80));
    } else if (now[i] && !chord && t >= repAt[r]) { repAt[r] = t + 70; pushKey((Key)(k | 0x80)); }
  }
  if (!now[0] && !now[2]) chord = false;
  if (now[1] && !was[1]) { downAt[1] = t; longSent = false; }
  if (now[1] && !longSent && t - downAt[1] >= 600) { longSent = true; pushKey((Key)(K_BACK | 0x80)); }
  if (!now[1] && was[1] && !longSent && t - downAt[1] >= 25) pushKey((Key)(K_OK | 0x80));
  for (int i = 0; i < 3; ++i) was[i] = now[i];
}

static void screenTask(void *)
{
  uint32_t lastFrame = 0, lastSec = 0;
  bool moving = true, sleeping = false;
  for (;;) {
    buttons();
    if (s_oled) {
      if (s_reinit) { s_reinit = false; oledSetup(); if (s_dim) cmds({ 0x81, 0x08 }); sleeping = false; lastFrame = 0; }
      if (g_screenOff && !sleeping) { cmds({ 0xAE }); sleeping = true; }
      if (!s_dim && gSet.dimMins > 0 && !S.playing && millis() - s_lastPress > (uint32_t)gSet.dimMins * 60000u) { s_dim = true; cmds({ 0x81, 0x08 }); }
    }
    uint32_t t = millis();
    if (!g_screenOff && (uiPending() || (moving && t - lastFrame >= 45) || t - lastSec >= 500)) {
      lastFrame = t;
      if (t - lastSec >= 500) lastSec = t;
      moving = uiFrame(t);
      memcpy(g_frame, s_g.getBufferPtr(), 1024);
      ++g_frameN;
      if (s_oled) sendBuf(g_frame);
    }
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

void uiSplashSend(const char * a, const char * b)
{
  uiSplash(a, b);
  uiFrame(millis());
  memcpy(g_frame, s_g.getBufferPtr(), 1024);
  if (s_oled) sendBuf(g_frame);
}

// ================================================================ battery, SD card, stats
static void battery()
{
  uint32_t mv = 0;
  for (int i = 0; i < 8; ++i) mv += analogReadMilliVolts(PIN_BATT_SENSE);
  mv = (uint32_t)(mv / 8 * BATT_DIVIDER);
  static float avg = 0;
  if (mv < 2500) { S.battMv = 0; S.battPct = -1; S.battUsb = false; avg = 0; return; }     // not wired
  avg = avg == 0 ? mv : avg * 0.8f + mv * 0.2f;
  static const int MV[] = { 3300, 3500, 3600, 3700, 3800, 3900, 4000, 4100, 4200 };
  static const int PC[] = { 0, 6, 15, 32, 50, 65, 78, 90, 100 };
  int v = (int)avg, p = 100;
  if (v <= MV[0]) p = 0;
  else for (int i = 1; i < 9; ++i) if (v <= MV[i]) { p = PC[i - 1] + (PC[i] - PC[i - 1]) * (v - MV[i - 1]) / (MV[i] - MV[i - 1]); break; }
  lockData();
  S.battMv = v; S.battPct = p; S.battUsb = v > 4170;
  unlockData();
}

static bool s_sdBegun = false;
static void sdCheck()
{
  lockSD();
  if (!S.sd) {
    SPI.begin(PIN_SD_SCK, PIN_SD_MISO, PIN_SD_MOSI, PIN_SD_CS);
    if (SD.begin(PIN_SD_CS, SPI, 20000000) && SD.cardType() != CARD_NONE) {
      s_sdBegun = true; S.sd = true;
      for (const char * d : { "/music", "/files", "/pictures" }) if (!SD.exists(d)) SD.mkdir(d);
      Serial.printf("[Tidbit] SD card: %llu MB\n", SD.cardSize() >> 20);
      S.sdTotal = SD.totalBytes(); S.sdUsed = 0;
    } else SD.end();
  } else {
    File r = SD.open("/");                     // still there? (the card can be pulled out of the slot)
    if (!r) { SD.end(); S.sd = false; S.sdTotal = S.sdUsed = 0; Serial.println("[Tidbit] SD card taken out"); }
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

// ================================================================ start
void setup()
{
  Serial.begin(115200);
  s_dataLock = xSemaphoreCreateRecursiveMutex();
  s_sdLock = xSemaphoreCreateRecursiveMutex();
  for (int p : { PIN_BTN_LEFT, PIN_BTN_OK, PIN_BTN_RIGHT, PIN_BTN_BOOT }) pinMode(p, INPUT_PULLUP);
  pinMode(PIN_AMP_ENABLE, OUTPUT); digitalWrite(PIN_AMP_ENABLE, LOW);
  analogSetPinAttenuation(PIN_BATT_SENSE, ADC_11db);
  settingsLoad();
  Serial.printf("\n[Tidbit] %s starting, %u KB free\n", TIDBIT_VERSION, ESP.getFreeHeap() / 1024);

  oledBegin();
  uiBegin(&s_g);
  uiSplashSend("", "starting...");
  s_lastPress = millis();

  sdCheck();
  battery();
  audioBegin();
  uiSplashSend("", "Bluetooth...");
  bleBegin();
  uiSplashSend("", "Wi-Fi...");
  netBegin();
  webBegin();
  uiSplash("", "");                                   // the face for a moment, then the pages
  xTaskCreatePinnedToCore(screenTask, "screen", 6144, nullptr, 2, nullptr, 1);
  Serial.printf("[Tidbit] ready, %u KB free\n", ESP.getFreeHeap() / 1024);
}

void loop()
{
  webLoop();
  static uint32_t lastBatt = 0, lastSd = 0, lastStat = 0;
  uint32_t t = millis();
  if (t - lastBatt >= 5000) { lastBatt = t; battery(); }
  if (t - lastSd >= 10000) { lastSd = t; sdCheck(); }
  if (t - lastStat >= 2000) {
    lastStat = t;
    lockData();
    S.freeK = ESP.getFreeHeap() / 1024; S.minFreeK = ESP.getMinFreeHeap() / 1024; S.cpuTemp = temperatureRead();
    unlockData();
  }
  delay(2);
}
