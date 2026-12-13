// Tidbit's screen: the turning pages (drawn the way Tidy OLED, TidyOS and The Shelf draw theirs), the
// menu, the stopwatch, Bluetooth pairing, the Wi-Fi card and the volume. The games are in games.cpp.
// Nothing here touches the hardware: it draws into U8g2's buffer and calls the hw* hooks in tidbit.h.
#include "ui_internal.h"
#include <ctype.h>
#include <stdlib.h>
#ifndef PROGMEM
#define PROGMEM
#endif
#include "tzcalc.h"
#include "world_map_oled.h"
#include "oled_colors.h"

U8G2 * G = nullptr;
bool s_moving = false;
bool s_fromBtn = false;

static const char * const WDAY[] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };
static const char * const MON[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };

static const char * AFFIRM[] = {
  "I can do hard things, one step at a time.", "Today I choose patience with myself and others.",
  "Small progress is still progress.", "I am allowed to rest and start again.",
  "My curiosity makes the world bigger.", "I build things that help the people I love.",
  "Mistakes are how I learn.", "I have handled tough days before. I can handle this one.",
  "I bring something good to every room I walk into.", "I am proud of how far I have come.",
  "Kindness costs nothing and changes everything.", "I focus on what I can control.",
  "Every problem is a puzzle waiting for me.", "I am becoming the person I want to be.",
  "Good things are on their way to me.", "I listen, I learn, and I grow.",
  "Today is a fresh start.", "I make time for what matters most.",
  "My work has value, and so do I.", "I can ask for help - that is strength too.",
  "I keep my promises to myself.", "A calm mind finds the answer.",
  "I celebrate the wins, big and small.", "I am grateful for the people around me.",
  "Done is better than perfect.", "I am creative, capable and resourceful.",
  "I choose to see what is going right.", "Each day I get a little better.",
  "I can fix it, build it, or figure it out.", "My best is enough.",
  "I welcome new ideas.", "I take care of my body and my mind.",
  "I am patient with things that take time.", "I share what I know.",
  "Today I will make someone smile.", "I trust myself to make good choices.",
};
static const int NAFFIRM = sizeof(AFFIRM) / sizeof(AFFIRM[0]);

// ================================================================ little helpers
static uint32_t s_rng = 0x1234567;
uint32_t rnd() { s_rng ^= s_rng << 13; s_rng ^= s_rng >> 17; s_rng ^= s_rng << 5; return s_rng; }
static int imx(int a, int b) { return a > b ? a : b; }
static bool clockOK() { return hwTime() > 1700000000; }
void localNow(struct tm * t) { tzLocal(S.tz, hwTime(), *t); }
static void hhmm(char * b, size_t n, const struct tm & t) { snprintf(b, n, "%d:%02d %s", t.tm_hour % 12 ? t.tm_hour % 12 : 12, t.tm_min, t.tm_hour < 12 ? "AM" : "PM"); }

void centre(int y, const char * t) { g.drawStr((128 - g.getStrWidth(t)) / 2, y, t); }
void fitStr(int x, int y, const char * t, int maxW)
{
  char b[120]; strncpy(b, t, sizeof(b) - 1); b[sizeof(b) - 1] = 0;
  size_t n = strlen(b);
  while (n > 1 && g.getStrWidth(b) > maxW - x) b[--n] = 0;
  g.drawStr(x, y, b);
}
static void header(const char * t)
{
  g.setFont(u8g2_font_5x7_tr);
  g.drawStr((128 - g.getStrWidth(t)) / 2, 7, t);
  g.drawHLine(0, 10, 128);
}
static int degAt(int x, int yTop, int r) { g.drawCircle(x + r + 1, yTop + r, r); return x + 2 * r + 3; }
// plain letters for the screen's fonts: curly quotes and dashes made plain, the rest dropped
static void plain(char * out, size_t max, const char * in)
{
  size_t o = 0;
  for (const unsigned char * p = (const unsigned char *)in; *p && o < max - 1; ++p) {
    if (*p < 0x80) out[o++] = *p;
    else if (p[0] == 0xE2 && p[1] == 0x80 && p[2]) { out[o++] = (p[2] == 0x98 || p[2] == 0x99) ? '\'' : (p[2] == 0x9C || p[2] == 0x9D) ? '"' : '-'; p += 2; }
    else if (*p == 0xC2 && p[1] == 0xA0) { out[o++] = ' '; ++p; }
    else if ((*p & 0xC0) == 0xC0) { out[o++] = ' '; while ((p[1] & 0xC0) == 0x80) ++p; }
  }
  out[o] = 0;
}

static const int SCROLL_PXS = 30;
static uint32_t passMs(int tw) { return tw <= 128 ? 0 : 1500 + (uint32_t)(tw - 128) * 1000 / SCROLL_PXS + 1500; }
static void drawPass(int y, const char * t, uint32_t el)
{
  int tw = g.getStrWidth(t);
  if (tw <= 128) { g.drawStr((128 - tw) / 2, y, t); return; }
  s_moving = true;
  uint32_t o = el < 1500 ? 0 : (el - 1500) * SCROLL_PXS / 1000;
  int off = (int)(o > (uint32_t)(tw - 128) ? (uint32_t)(tw - 128) : o);
  g.drawStr(-off, y, t);
}
static void drawLoop(int y, const char * t, uint32_t el)
{
  int tw = g.getStrWidth(t);
  if (tw <= 128) { g.drawStr((128 - tw) / 2, y, t); return; }
  s_moving = true;
  int span = tw + 40, off = el < 1500 ? 0 : (int)(((el - 1500) * SCROLL_PXS / 1000) % span);
  g.drawStr(-off, y, t);
  g.drawStr(span - off, y, t);
}

// the three buttons as little pictures: \x01 left, \x02 middle, \x03 right
static int glyph(int x, int y, char c)
{
  if (c == 1) { g.drawTriangle(x, y - 3, x + 4, y - 6, x + 4, y); return 6; }
  if (c == 3) { g.drawTriangle(x + 4, y - 3, x, y - 6, x, y); return 6; }
  g.drawDisc(x + 2, y - 3, 2); return 6;
}
static int hintWidth(const char * t)
{
  int w = 0; char ch[2] = { 0, 0 };
  for (const char * p = t; *p; ++p) { if (*p >= 1 && *p <= 3) w += 6; else { ch[0] = *p; w += g.getStrWidth(ch); } }
  return w;
}
void hint(int y, const char * t)
{
  g.setFont(u8g2_font_4x6_tr);
  int x = (128 - hintWidth(t)) / 2;
  char ch[2] = { 0, 0 };
  for (const char * p = t; *p; ++p) {
    if (*p >= 1 && *p <= 3) x += glyph(x, y, *p);
    else { ch[0] = *p; g.drawStr(x, y, ch); x += g.getStrWidth(ch); }
  }
}
// the yellow strip: hints on the first line, the time (and battery) on the second
static void drawBatt(int x, int y, int pct, bool usb)
{
  g.drawFrame(x, y, 12, 7); g.drawBox(x + 12, y + 2, 2, 3);
  if (pct >= 0) { int w = (pct * 10 + 50) / 100; if (w > 10) w = 10; if (w > 0) g.drawBox(x + 1, y + 1, w, 5); }
  if (usb) { g.setDrawColor(2); g.drawLine(x + 4, y + 1, x + 6, y + 3); g.drawLine(x + 6, y + 3, x + 5, y + 3); g.drawLine(x + 5, y + 3, x + 7, y + 5); g.setDrawColor(1); }
}
void yellowHints(const char * t)
{
  hint(55, t);
  g.setFont(u8g2_font_5x7_tr);
  if (clockOK()) { struct tm tm; localNow(&tm); char b[16]; hhmm(b, sizeof b, tm); g.drawStr(0, 63, b); }
  if (S.battPct >= 0) {
    char b[12]; snprintf(b, sizeof b, "%d%%", S.battPct);
    int w = g.getStrWidth(b);
    g.drawStr(128 - w, 63, b);
    drawBatt(128 - w - 17, 57, S.battPct, S.battUsb);
  }
  if (S.kbds) { g.drawRFrame(56, 57, 16, 7, 1); for (int i = 0; i < 4; ++i) g.drawHLine(58 + i * 3, 59, 2); g.drawHLine(59, 61, 10); }
}

// ================================================================ the cute face (start-up, the Face page, the menu)
// Tidbit's face: two eyes and a smile, in a little round computer
static void drawFace(int cx, int cy, int mood, bool blink, uint32_t now)
{
  // mood: 0 happy, 1 sleepy (night), 2 worried (battery low / no Wi-Fi), 3 excited (music)
  int ex = 9, ey = cy - 3;
  for (int s = -1; s <= 1; s += 2) {
    int x = cx + s * ex;
    if (blink || mood == 1) g.drawHLine(x - 3, ey + 1, 7);
    else if (mood == 3) { g.drawLine(x - 3, ey + 2, x, ey - 2); g.drawLine(x, ey - 2, x + 3, ey + 2); }   // ^ ^
    else { g.drawDisc(x, ey, 3); g.setDrawColor(0); g.drawPixel(x + 1, ey - 1); g.setDrawColor(1); }
    if (mood == 2) g.drawLine(x - 3 * s, ey - 6, x + 2 * s, ey - 5);       // worried brows
  }
  if (mood == 2) { for (int i = -5; i <= 5; ++i) g.drawPixel(cx + i, cy + 7 + (i * i) / 6); }      // a little frown
  else if (mood == 1) { g.drawCircle(cx, cy + 8, 2); }                                               // a yawn
  else { for (int i = -6; i <= 6; ++i) g.drawPixel(cx + i, cy + 5 + (36 - i * i) / 12); g.drawPixel(cx - 7, cy + 5); g.drawPixel(cx + 7, cy + 5); }
  // rosy cheeks
  for (int s = -1; s <= 1; s += 2) { int x = cx + s * 15; g.drawPixel(x, cy + 3); g.drawPixel(x + 1, cy + 3); g.drawPixel(x - 1, cy + 4); g.drawPixel(x + 2, cy + 4); }
  if (mood == 1) {                                                      // z z z
    g.setFont(u8g2_font_4x6_tr);
    int k = (now / 600) % 3;
    for (int i = 0; i <= k; ++i) g.drawStr(cx + 20 + i * 5, cy - 8 - i * 5, "z");
  }
  if (mood == 3) {                                                      // little notes
    int k = (now / 300) % 6;
    g.drawDisc(cx + 24, cy - 2 - k, 1); g.drawVLine(cx + 25, cy - 7 - k, 5);
  }
}
static void drawComputer(int x, int y, int w, int h)   // the little computer the face lives in
{
  g.drawRFrame(x, y, w, h, 5);
  g.drawRFrame(x + 4, y + 3, w - 8, h - 13, 3);
  g.drawHLine(x + w - 18, y + h - 6, 10);                 // the floppy (SD) slot
  g.drawBox(x + 5, y + h - 6, 3, 2);                      // power light
}

static int faceMood()
{
  struct tm t; localNow(&t);
  if (S.playing && !S.paused) return 3;
  if (S.battPct >= 0 && S.battPct < 15 && !S.battUsb) return 2;
  if (clockOK() && (t.tm_hour >= 23 || t.tm_hour < 6)) return 1;
  if (!S.staOk && !S.apOn) return 2;
  return 0;
}

// ================================================================ the pages
enum { P_FACE, P_STATUS, P_CLOCK, P_WATCH, P_WEATHER, P_WXGRAPH, P_NEWS, P_STOCKS, P_EARTH, P_WORLD, P_AFFIRM, P_COLOR, P_BOARD, P_NOW, P_SW, P_COUNT };
static const char * const PAGE_NAMES[P_COUNT] = { "Face", "Status", "Big clock", "Watch face", "Weather", "Temperature graph", "News",
  "Stocks", "Sunlit earth", "World time", "Affirmation", "Color of the day", "Board", "Now playing", "Stopwatch" };
int uiPageCount() { return P_COUNT; }
const char * uiPageName(int p) { return p >= 0 && p < P_COUNT ? PAGE_NAMES[p] : ""; }

static int s_page = P_FACE;
static uint32_t s_pageAt = 0, s_pageLen = 8000;
static bool s_held = false;
static uint32_t s_noteAt = 0; static char s_note[24] = "";
static void note(const char * t) { strncpy(s_note, t, sizeof s_note - 1); s_note[sizeof s_note - 1] = 0; s_noteAt = hwMillis() | 1; }

// stopwatch (the page and the tool share it)
static bool s_swRun = false; static uint32_t s_swStart = 0, s_swAcc = 0, s_lap[2] = { 0, 0 };
static uint32_t swMs() { return s_swAcc + (s_swRun ? hwMillis() - s_swStart : 0); }

static void drawFacePage(uint32_t now)
{
  drawComputer(30, 0, 68, 48);
  bool blink = (now % 4200) < 140;
  int mood = faceMood();
  drawFace(64, 18, mood, blink, now);
  s_moving = true;
  const char * say = mood == 1 ? "Sleepy time" : mood == 2 ? (S.battPct >= 0 && S.battPct < 15 ? "Feed me (USB-C)" : "No Wi-Fi yet") :
                     mood == 3 ? "La la la" : "Hi there!";
  g.setFont(u8g2_font_6x10_tr);
  centre(57, say);
  g.setFont(u8g2_font_4x6_tr);
  hint(64, "\x01 \x03 pages   \x02 menu");
}

static void drawStatusPage()
{
  char b[64];
  g.setFont(u8g2_font_helvB08_tr); g.drawStr(0, 9, "TIDBIT");
  int x = g.getStrWidth("TIDBIT") + 4;
  g.setFont(u8g2_font_5x7_tr); g.drawStr(x, 9, TIDBIT_VERSION);
  if (S.battPct >= 0) { snprintf(b, sizeof b, "%d%%", S.battPct); int w = g.getStrWidth(b); g.drawStr(128 - w, 9, b); drawBatt(128 - w - 17, 3, S.battPct, S.battUsb); }
  g.drawHLine(0, 12, 128);
  g.setFont(u8g2_font_6x10_tr);
  const char * bottom;
  char bot[40];
  if (S.staOk) {
    snprintf(b, sizeof b, "%s.local", S.host);
    g.drawStr(0, 24, b);
    snprintf(b, sizeof b, "%s %d dBm", S.ssid, S.rssi);
    fitStr(0, 35, b);
    snprintf(bot, sizeof bot, "%s", S.ip); bottom = bot;
  } else if (S.apOn) {
    snprintf(b, sizeof b, "Join %s", S.apName);
    if (g.getStrWidth(b) > 128) g.setFont(u8g2_font_5x7_tr);
    g.drawStr(0, 24, b);
    g.setFont(u8g2_font_6x10_tr);
    g.drawStr(0, 35, "Password " AP_PASSWORD);
    bottom = "Open 10.1.1.250";
  } else { g.drawStr(0, 24, "Starting Wi-Fi..."); bottom = "Tidbit"; }
  if (S.sd && S.sdTotal) {
    int w = (int)((S.sdUsed * 42) / S.sdTotal);
    g.drawFrame(0, 39, 44, 7); g.drawBox(1, 40, w > 42 ? 42 : w, 5);
    g.setFont(u8g2_font_5x7_tr);
    uint64_t fr = S.sdTotal - S.sdUsed;
    if (fr >= 1073741824ULL) snprintf(b, sizeof b, "SD %.1fG free", fr / 1073741824.0);
    else snprintf(b, sizeof b, "SD %dM free", (int)(fr / 1048576));
    g.drawStr(128 - g.getStrWidth(b), 46, b);
  } else { g.setFont(u8g2_font_5x7_tr); g.drawStr(0, 46, "No SD card in the slot"); }
  g.setFont(u8g2_font_4x6_tr);
  snprintf(b, sizeof b, "Keyboards %d  Mice %d  RAM %uK", S.kbds, S.mice, (unsigned)S.freeK);
  centre(54, b);
  g.setFont(u8g2_font_6x10_tr);
  centre(63, bottom);
}

static void hand(int cx, int cy, float a, int len, float w)
{
  float s = sinf(a), c = cosf(a);
  int tx = cx + (int)lroundf(s * len), ty = cy - (int)lroundf(c * len);
  int px = (int)lroundf(c * w), py = (int)lroundf(s * w);
  g.drawTriangle(cx + px, cy + py, cx - px, cy - py, tx, ty);
  g.drawLine(cx, cy, tx, ty);
}
static void drawWatchPage(uint32_t now)
{
  struct tm t; localNow(&t);
  const int cx = 31, cy = 32;
  g.drawCircle(cx, cy, 31); g.drawCircle(cx, cy, 30);
  for (int i = 0; i < 60; i++) {
    float a = i * (float)M_PI / 30, s = sinf(a), c = cosf(a);
    if (i % 5 == 0) {
      int r0 = i % 15 == 0 ? 22 : 24;
      for (int k = -1; k <= (i % 15 == 0 ? 1 : 0); k++) {
        float ka = a + k * 0.025f;
        g.drawLine(cx + (int)lroundf(sinf(ka) * r0), cy - (int)lroundf(cosf(ka) * r0),
                   cx + (int)lroundf(sinf(ka) * 28), cy - (int)lroundf(cosf(ka) * 28));
      }
    } else g.drawPixel(cx + (int)lroundf(s * 27), cy - (int)lroundf(c * 27));
  }
  float sec = t.tm_sec + (now % 1000) / 1000.0f;
  float mn = t.tm_min + t.tm_sec / 60.0f, hr = (t.tm_hour % 12) + mn / 60.0f;
  hand(cx, cy, hr * (float)M_PI / 6, 15, 2.5f);
  hand(cx, cy, mn * (float)M_PI / 30, 23, 2.0f);
  float sa = sec * (float)M_PI / 30;
  g.drawLine(cx - (int)lroundf(sinf(sa) * 6), cy + (int)lroundf(cosf(sa) * 6),
             cx + (int)lroundf(sinf(sa) * 26), cy - (int)lroundf(cosf(sa) * 26));
  g.drawDisc(cx, cy, 2); g.setDrawColor(0); g.drawPixel(cx, cy); g.setDrawColor(1);
  s_moving = true;
  char b[24], wd[4];
  snprintf(wd, sizeof wd, "%.3s", WDAY[t.tm_wday % 7]);
  for (char * q = wd; *q; ++q) *q = toupper(*q);
  g.setFont(u8g2_font_helvB08_tr);
  g.drawStr(96 - g.getStrWidth(wd) / 2, 12, wd);
  g.setFont(u8g2_font_helvB18_tr);
  snprintf(b, sizeof b, "%d", t.tm_mday);
  g.drawStr(96 - g.getStrWidth(b) / 2, 35, b);
  g.setFont(u8g2_font_5x7_tr);
  snprintf(b, sizeof b, "%s %d", MON[t.tm_mon % 12], t.tm_year + 1900);
  g.drawStr(96 - g.getStrWidth(b) / 2, 45, b);
  g.setFont(u8g2_font_6x10_tr);
  hhmm(b, sizeof b, t);
  g.drawStr(96 - g.getStrWidth(b) / 2, 60, b);
}

static void drawClockPage(uint32_t now)
{
  struct tm t; localNow(&t);
  char b[24];
  int h = t.tm_hour % 12 ? t.tm_hour % 12 : 12;
  bool colon = now % 1000 < 600;
  snprintf(b, sizeof b, colon ? "%d:%02d" : "%d %02d", h, t.tm_min);
  g.setFont(u8g2_font_logisoso32_tn);
  int tw = g.getStrWidth(b);
  g.setFont(u8g2_font_helvB08_tr);
  const char * ap = t.tm_hour < 12 ? "AM" : "PM";
  int aw = g.getStrWidth(ap), x = (128 - tw - aw - 3) / 2;
  g.setFont(u8g2_font_logisoso32_tn);
  g.drawStr(x, 38, b);
  g.setFont(u8g2_font_helvB08_tr);
  g.drawStr(x + tw + 3, 38, ap);
  snprintf(b, sizeof b, ":%02d", t.tm_sec);
  g.drawStr(x + tw + 3, 22, b);
  snprintf(b, sizeof b, "%s, %s %d", WDAY[t.tm_wday % 7], MON[t.tm_mon % 12], t.tm_mday);
  centre(60, b);
  s_moving = true;
}

static const char * wxText(int c)
{
  if (c == 0) return "Clear";
  if (c == 1) return "Mostly clear";
  if (c == 2) return "Partly cloudy";
  if (c == 3) return "Cloudy";
  if (c == 45 || c == 48) return "Fog";
  if (c >= 51 && c <= 57) return "Drizzle";
  if (c >= 61 && c <= 67) return "Rain";
  if (c >= 71 && c <= 77) return "Snow";
  if (c >= 80 && c <= 82) return "Showers";
  if (c == 85 || c == 86) return "Snow showers";
  if (c >= 95) return "Thunderstorms";
  return "";
}
static int toUnit(float f) { return (int)lroundf(S.fahrenheit ? f : (f - 32) * 5 / 9); }
static const char * unitLetter() { return S.fahrenheit ? "F" : "C"; }

// a little weather picture (sun, cloud, rain, snow, storm), 22 px wide
static void wxIcon(int x, int y, int c, uint32_t now)
{
  bool sun = c <= 2, cloud = c >= 2;
  if (sun) {
    int sx = cloud ? x + 6 : x + 11, sy = cloud ? y + 6 : y + 9;
    g.drawDisc(sx, sy, 4);
    for (int k = 0; k < 8; ++k) { float a = k * (float)M_PI / 4 + (now % 8000) / 8000.0f * (float)M_PI / 2; g.drawLine(sx + (int)lroundf(cosf(a) * 6), sy + (int)lroundf(sinf(a) * 6), sx + (int)lroundf(cosf(a) * 8), sy + (int)lroundf(sinf(a) * 8)); }
    s_moving = true;
  }
  if (cloud) {
    g.setDrawColor(0); g.drawBox(x + 3, y + 7, 19, 9); g.setDrawColor(1);
    g.drawDisc(x + 8, y + 12, 4); g.drawDisc(x + 14, y + 10, 5); g.drawDisc(x + 18, y + 13, 3); g.drawBox(x + 8, y + 12, 11, 5);
    if (c >= 3) { g.setDrawColor(0); g.drawBox(x + 9, y + 12, 9, 3); g.drawDisc(x + 14, y + 10, 3); g.setDrawColor(1); }
  }
  int f = (now / 150) % 4;
  if ((c >= 51 && c <= 67) || (c >= 80 && c <= 82)) { for (int i = 0; i < 4; ++i) g.drawLine(x + 6 + i * 4, y + 18 + (f + i) % 3, x + 5 + i * 4, y + 20 + (f + i) % 3); s_moving = true; }
  if ((c >= 71 && c <= 77) || c == 85 || c == 86) { for (int i = 0; i < 4; ++i) g.drawPixel(x + 6 + i * 4, y + 18 + (f + i) % 4); s_moving = true; }
  if (c >= 95) { g.drawLine(x + 13, y + 17, x + 10, y + 21); g.drawLine(x + 10, y + 21, x + 14, y + 21); g.drawLine(x + 14, y + 21, x + 11, y + 25); }
  if (c == 45 || c == 48) { for (int i = 0; i < 3; ++i) g.drawHLine(x + 3 + i * 2, y + 18 + i * 3, 16); }
}

static void drawWeatherPage(uint32_t now)
{
  char b[64];
  header("WEATHER");
  snprintf(b, sizeof b, "%d", toUnit(S.wx.temp));
  g.setFont(u8g2_font_helvB18_tr);
  g.drawStr(0, 38, b);
  int x = degAt(g.getStrWidth(b), 19, 2);
  g.drawStr(x, 38, unitLetter());
  x += g.getStrWidth(unitLetter()) + 4;
  wxIcon(x, 14, S.wx.code, now);
  x += 26;
  g.setFont(u8g2_font_6x10_tr);
  char c[40]; plain(c, sizeof c, wxText(S.wx.code));
  const char * sp = nullptr;
  if (g.getStrWidth(c) > 128 - x) { for (const char * q = c; *q; ++q) if (*q == ' ' && g.getStrWidth(c) * (q - c) / (int)strlen(c) <= 128 - x) sp = q; }
  if (sp) { char a[40]; snprintf(a, sizeof a, "%.*s", (int)(sp - c), c); g.drawStr(x, 25, a); fitStr(x, 36, sp + 1); }
  else fitStr(x, 30, c);
  g.setFont(u8g2_font_5x7_tr);
  snprintf(b, sizeof b, "High %d  Low %d", toUnit(S.wx.hi), toUnit(S.wx.lo));
  centre(47, b);
  g.setFont(u8g2_font_6x10_tr);
  char city[40]; plain(city, sizeof city, S.wx.city[0] ? S.wx.city : "Weather");
  centre(61, city);
}

static void drawWxGraphPage(uint32_t now)
{
  (void)now;
  int n = S.wx.tempsN;
  float lo = S.wx.temps[0], hi = S.wx.temps[0];
  for (int i = 1; i < n; i++) { lo = fminf(lo, S.wx.temps[i]); hi = fmaxf(hi, S.wx.temps[i]); }
  float dlo = lo, dhi = hi;
  if (lo < 45 && hi > 20) { dlo = fminf(dlo, 32.0f); dhi = fmaxf(dhi, 32.0f); }
  if (dhi - dlo < 10) { float m = (dhi + dlo) / 2; dlo = m - 5; dhi = m + 5; }
  const int X0 = 16, X1 = 127, Y0 = 12, Y1 = 46;
  auto Y = [&](float f) { return Y1 - (int)lroundf((f - dlo) * (Y1 - Y0) / (dhi - dlo)); };
  auto X = [&](int i) { return X0 + (int)lroundf((float)i * (X1 - X0) / (n - 1)); };
  char b[48];
  g.setFont(u8g2_font_5x7_tr);
  g.drawStr(0, 7, "OUTSIDE - 4 DAYS");
  snprintf(b, sizeof b, "%d", toUnit(S.wx.have ? S.wx.temp : S.wx.temps[n - 1]));
  char un[8]; snprintf(un, sizeof un, "%s now", unitLetter());
  int w = g.getStrWidth(b) + 4 + g.getStrWidth(un);
  g.drawStr(128 - w, 7, b);
  degAt(128 - w + g.getStrWidth(b) - 1, 1, 1);
  g.drawStr(128 - g.getStrWidth(un), 7, un);
  g.setFont(u8g2_font_4x6_tr);
  snprintf(b, sizeof b, "%d", toUnit(dhi)); g.drawStr(0, Y0 + 5, b);
  snprintf(b, sizeof b, "%d", toUnit(dlo)); g.drawStr(0, Y1, b);
  if (32 >= dlo && 32 <= dhi) {
    int fy = Y(32);
    for (int x = X0; x <= X1; x += 4) g.drawHLine(x, fy, 2);
  }
  time_t tnow = hwTime(), start = tnow - (time_t)(n - 1) * 10800;
  struct tm d; tzLocal(S.tz, start, d);
  time_t mid = start - (d.tm_hour * 3600 + d.tm_min * 60 + d.tm_sec) + 86400;
  int prevX = X(0);
  g.setFont(u8g2_font_5x7_tr);
  for (;; mid += 86400) {
    float fi = (float)(mid - start) / 10800;
    int mx = fi < n - 1 ? X0 + (int)lroundf(fi * (X1 - X0) / (n - 1)) : X(n - 1);
    time_t dayT = mid - 43200; tzLocal(S.tz, dayT, d);
    char nm[4]; snprintf(nm, sizeof nm, "%.3s", WDAY[d.tm_wday % 7]);
    if (mx - prevX > 16) g.drawStr((prevX + mx) / 2 - g.getStrWidth(nm) / 2, 56, nm);
    if (fi >= n - 1) break;
    for (int y = Y0; y <= Y1; y += 3) g.drawPixel(mx, y);
    prevX = mx;
  }
  for (int i = 1; i < n; i++) g.drawLine(X(i - 1), Y(S.wx.temps[i - 1]), X(i), Y(S.wx.temps[i]));
  g.drawDisc(X(n - 1), Y(S.wx.temps[n - 1]), 1);
  g.setFont(u8g2_font_4x6_tr);
  snprintf(b, sizeof b, "lo %d  hi %d  - - freezing", toUnit(lo), toUnit(hi));
  centre(63, b);
}

// news: one headline at a time, each sliding along once when it's too long
static char s_nh[8][120]; static int s_nhN = 0;
static uint32_t headlineMs(const char * t) { g.setFont(u8g2_font_helvB12_tr); return imx(4500, passMs(g.getStrWidth(t))); }
static uint32_t newsDuration()
{
  s_nhN = S.newsN;
  for (int i = 0; i < s_nhN; ++i) plain(s_nh[i], sizeof s_nh[0], S.news[i]);
  uint32_t t = 0; for (int i = 0; i < s_nhN; i++) t += headlineMs(s_nh[i]);
  return t ? t : 6000;
}
static void drawNewsPage(uint32_t el)
{
  if (!s_nhN) { header("NEWS"); g.setFont(u8g2_font_6x10_tr); centre(32, "Waiting for Wi-Fi..."); return; }
  int i = 0; uint32_t start = 0;
  while (i < s_nhN - 1 && el - start >= headlineMs(s_nh[i])) { start += headlineMs(s_nh[i]); i++; }
  char b[40]; snprintf(b, sizeof b, "%s NEWS - %d OF %d", S.newsSrc, i + 1, s_nhN);
  header(b);
  g.setFont(u8g2_font_helvB12_tr);
  drawPass(34, s_nh[i], el - start);
  s_moving = true;
  for (int k = 0; k < s_nhN; k++) { int x = 128 - (s_nhN - k) * 7 + 2; if (k == i) g.drawDisc(x, 44, 2); else g.drawCircle(x, 44, 2); }
  yellowHints("\x01 \x03 pages  Tab stocks  \x02 menu");
}

// stocks, as on TidyOS's desktop: the companies gliding along, the S&P 500 and the Dow under them
static void arrow(int x, int y, bool up)
{
  if (up) g.drawTriangle(x, y, x + 6, y, x + 3, y - 4);
  else g.drawTriangle(x, y - 4, x + 6, y - 4, x + 3, y);
}
static void drawStocksPage(uint32_t el)
{
  header("STOCKS");
  // the companies: one long line that glides round
  char line[200] = ""; int pos[12]; int nItems = 0; int idx[12];
  g.setFont(u8g2_font_helvB10_tr);
  int x = 0;
  for (int i = 0; i < S.stN; ++i) {
    if (!S.st[i].have || S.st[i].sym[0] == '.') continue;
    pos[nItems] = x; idx[nItems++] = i;
    char b[32]; snprintf(b, sizeof b, "%s %.2f", S.st[i].name, S.st[i].last);
    x += g.getStrWidth(b) + 12 + 22;
  }
  (void)line;
  if (nItems) {
    int span = x, off = (int)((el * 28 / 1000) % (uint32_t)span);
    for (int rep = 0; rep < 2; ++rep)
      for (int k = 0; k < nItems; ++k) {
        int px = pos[k] - off + rep * span;
        if (px > 128 || px < -120) continue;
        const Stock & s = S.st[idx[k]];
        char b[32]; snprintf(b, sizeof b, "%s %.2f", s.name, s.last);
        g.drawStr(px, 26, b);
        int ax = px + g.getStrWidth(b) + 3;
        arrow(ax, 25, s.pct >= 0);
      }
    s_moving = true;
  }
  // the indexes
  g.setFont(u8g2_font_5x7_tr);
  int row = 0;
  for (int i = 0; i < S.stN; ++i) {
    if (!S.st[i].have || S.st[i].sym[0] != '.') continue;
    const Stock & s = S.st[i];
    int y = 37 + row * 9; if (row > 1) break;
    g.drawStr(0, y, s.name);
    char b[24]; snprintf(b, sizeof b, "%.0f", s.last); g.drawStr(52, y, b);
    snprintf(b, sizeof b, "%+.2f%%", s.pct);
    g.drawStr(128 - g.getStrWidth(b), y, b);
    arrow(128 - g.getStrWidth(b) - 9, y, s.pct >= 0);
    ++row;
  }
  if (!S.stN) { g.setFont(u8g2_font_6x10_tr); centre(32, "Waiting for Wi-Fi..."); }
  yellowHints("\x01 \x03 pages  Tab news  \x02 menu");
}

static void sunPosition(time_t t, float & decl, float & subLon)
{
  struct tm gm; gmtime_r(&t, &gm);
  float hours = gm.tm_hour + gm.tm_min / 60.0f + gm.tm_sec / 3600.0f;
  float y = 2 * (float)M_PI / 365 * (gm.tm_yday + (hours - 12) / 24);
  decl = 0.006918f - 0.399912f * cosf(y) + 0.070257f * sinf(y) - 0.006758f * cosf(2 * y) + 0.000907f * sinf(2 * y)
       - 0.002697f * cosf(3 * y) + 0.00148f * sinf(3 * y);
  float eqt = 229.18f * (0.000075f + 0.001868f * cosf(y) - 0.032077f * sinf(y) - 0.014615f * cosf(2 * y) - 0.040849f * sinf(2 * y));
  subLon = -15.0f * (hours - 12 + eqt / 60);
  while (subLon < -180) subLon += 360;
  while (subLon > 180) subLon -= 360;
}
static void drawEarthPage(uint32_t now)
{
  float decl, subLon; sunPosition(hwTime(), decl, subLon);
  float sd = sinf(decl), cd = cosf(decl);
  static float cosCol[128];
  for (int x = 0; x < 128; x++) cosCol[x] = cosf(((-180 + (x + 0.5f) * 360 / 128) - subLon) * (float)M_PI / 180);
  for (int y = 0; y < 64; y++) {
    float lat = (WORLD_TOP - (y + 0.5f) * (WORLD_TOP - WORLD_BOTTOM) / 64) * (float)M_PI / 180, a = sinf(lat) * sd, b = cosf(lat) * cd;
    for (int x = 0; x < 128; x++) {
      float z = a + b * cosCol[x];
      bool land = (WORLD_MAP[y][x >> 3] >> (7 - (x & 7))) & 1;
      bool on;
      if (land) on = z > 0.05f ? true : z > -0.10f ? ((x + y) & 1) : (!(x & 1) && !(y & 1));
      else on = fabsf(z) < 0.025f && ((x + y) % 3 == 0);
      if (on) g.drawPixel(x, y);
    }
  }
  int sx = (int)lroundf((subLon + 180) * 128 / 360), sy = (int)lroundf((WORLD_TOP - decl * 180 / (float)M_PI) * 64 / (WORLD_TOP - WORLD_BOTTOM));
  g.setDrawColor(0); g.drawDisc(sx, sy, 6); g.setDrawColor(1);
  g.drawDisc(sx, sy, 2);
  for (int k = 0; k < 8; k++) {
    float a = k * (float)M_PI / 4, c = cosf(a), d = sinf(a);
    g.drawLine(sx + (int)lroundf(c * 4), sy + (int)lroundf(d * 4), sx + (int)lroundf(c * 6), sy + (int)lroundf(d * 6));
  }
  if (S.wx.haveLoc) {
    int hx = (int)lroundf((S.wx.lon + 180) * 128 / 360), hy = (int)lroundf((WORLD_TOP - S.wx.lat) * 64 / (WORLD_TOP - WORLD_BOTTOM));
    g.setDrawColor(0); g.drawDisc(hx, hy, 4); g.setDrawColor(1);
    if ((now / 400) % 2) g.drawCircle(hx, hy, 3); else g.drawDisc(hx, hy, 2);
    g.drawPixel(hx, hy);
  }
  struct tm t; localNow(&t);
  char b[16]; hhmm(b, sizeof b, t);
  g.setFont(u8g2_font_5x7_tr);
  int w = g.getStrWidth(b);
  g.setDrawColor(0); g.drawBox(0, 55, w + 3, 9); g.setDrawColor(1);
  g.drawStr(1, 63, b);
  s_moving = true;
}

static void drawWorldPage()
{
  static const char * Z[3][2] = { { "London", "GMT0BST,M3.5.0/1,M10.5.0" }, { "Los Angeles", "PST8PDT,M3.2.0,M11.1.0" }, { "Tokyo", "JST-9" } };
  header("WORLD TIME");
  time_t now = hwTime();
  g.setFont(u8g2_font_6x10_tr);
  for (int i = 0; i < 3; ++i) {
    struct tm w; tzLocal(Z[i][1], now, w);
    char b[24];
    int y = 21 + i * 11;
    g.drawStr(0, y, Z[i][0]);
    snprintf(b, sizeof b, "%d:%02d %s", w.tm_hour % 12 == 0 ? 12 : w.tm_hour % 12, w.tm_min, w.tm_hour < 12 ? "am" : "pm");
    g.drawStr(128 - g.getStrWidth(b), y, b);
  }
  struct tm t; localNow(&t);
  char b[24], h[16]; hhmm(h, sizeof h, t); snprintf(b, sizeof b, "Here %s", h);
  centre(62, b);
}

static const char * todaysAffirmation() { struct tm t; localNow(&t); return AFFIRM[(t.tm_yday + t.tm_year) % NAFFIRM]; }
static int todaysColor() { return (int)(((uint64_t)(hwTime() / 86400) * 7) % (sizeof DAILY_COLOR_NAMES / sizeof DAILY_COLOR_NAMES[0])); }
static void drawAffirmPage(uint32_t el)
{
  header("TODAY'S AFFIRMATION");
  for (int sx : { 6, 121 }) { g.drawHLine(sx - 2, 4, 5); g.drawVLine(sx, 2, 5); }
  char a[160]; plain(a, sizeof a, todaysAffirmation());
  g.setFont(u8g2_font_helvB12_tr);
  drawPass(34, a, el);
  struct tm t; localNow(&t);
  char b[24]; snprintf(b, sizeof b, "%s, %s %d", WDAY[t.tm_wday % 7], MON[t.tm_mon % 12], t.tm_mday);
  g.setFont(u8g2_font_6x10_tr);
  centre(60, b);
}
static void drawColorPage(uint32_t el)
{
  header("COLOR OF THE DAY");
  int c = todaysColor();
  g.setFont(u8g2_font_helvB14_tr);
  if (g.getStrWidth(DAILY_COLOR_NAMES[c]) > 112) g.setFont(u8g2_font_helvB10_tr);
  int tw = g.getStrWidth(DAILY_COLOR_NAMES[c]), x = (128 - tw - 12) / 2;
  g.drawDisc(x + 4, 29, 4);
  g.drawStr(x + 12, 35, DAILY_COLOR_NAMES[c]);
  g.setFont(u8g2_font_6x10_tr);
  drawPass(60, DAILY_COLOR_MEANINGS[c], el);
}

static void bar(int x, int y, int w, int pct)
{
  g.drawFrame(x, y, w, 6);
  int f = (w - 2) * (pct < 0 ? 0 : pct > 100 ? 100 : pct) / 100;
  if (f > 0) g.drawBox(x + 1, y + 1, f, 4);
}
static void drawBoardPage()
{
  header("THE BOARD");
  char b[48];
  g.setFont(u8g2_font_5x7_tr);
  float c = S.cpuTemp;
  snprintf(b, sizeof b, "Chip  %.0fC / %.0fF", c, c * 9 / 5 + 32); g.drawStr(0, 19, b);
  bar(84, 13, 44, (int)((c - 20) * 100 / 60));
  if (S.freeK > 9999) snprintf(b, sizeof b, "RAM   %.1fM free", S.freeK / 1024.0f);
  else snprintf(b, sizeof b, "RAM   %uK free", (unsigned)S.freeK);
  g.drawStr(0, 28, b);
  bar(84, 22, 44, (int)(100 - (int64_t)S.freeK * 100 / TIDBIT_RAM_K));
  if (S.battMv > 500) snprintf(b, sizeof b, "Batt  %.2fV %s", S.battMv / 1000.0f, S.battUsb ? "charging" : "");
  else snprintf(b, sizeof b, "Batt  not wired");
  g.drawStr(0, 37, b);
  if (S.battPct >= 0) bar(84, 31, 44, S.battPct);
  uint32_t up = hwMillis() / 60000;
  if (up >= 1440) snprintf(b, sizeof b, "Up    %ud %uh  %u MHz", (unsigned)(up / 1440), (unsigned)(up % 1440 / 60), (unsigned)hwCpuMhz());
  else snprintf(b, sizeof b, "Up    %uh %um  %u MHz", (unsigned)(up / 60), (unsigned)(up % 60), (unsigned)hwCpuMhz());
  g.drawStr(0, 46, b);
  g.setFont(u8g2_font_4x6_tr);
  snprintf(b, sizeof b, "Wi-Fi %s  Keyboards %d  Mice %d", S.staOk ? "home" : S.apOn ? "hotspot" : "off", S.kbds, S.mice);
  centre(55, b);
  snprintf(b, sizeof b, "%s %s  lowest RAM %uK", TIDBIT_MODEL, TIDBIT_VERSION, (unsigned)S.minFreeK);
  centre(63, b);
}

static void drawNowPage(uint32_t el, uint32_t now)
{
  g.setFont(u8g2_font_5x7_tr);
  g.drawDisc(3, 7, 2); g.drawVLine(5, 0, 8); g.drawLine(5, 0, 9, 2);
  g.drawStr(13, 7, S.paused ? "PAUSED" : "NOW PLAYING");
  g.drawHLine(0, 10, 128);
  char n[96]; plain(n, sizeof n, S.song);
  char * dot = strrchr(n, '.'); if (dot && strlen(dot) <= 5) *dot = 0;
  for (char * q = n; *q; ++q) if (*q == '_') *q = ' ';
  g.setFont(u8g2_font_helvB12_tr);
  drawLoop(31, n, el);
  s_moving = true;
  uint32_t f = S.paused ? 0 : now / 110;
  for (int i = 0; i < 16; i++) {
    uint32_t h = (f * 2654435761u + i * 40503u) ^ (f >> 3) * 977u;
    int bh = S.paused ? 1 : 2 + (int)((h >> 7) % 12);
    g.drawBox(i * 8 + 1, 47 - bh, 6, bh);
  }
  yellowHints("F6 pause  F7 next  \x02 menu");
}

static void drawStopwatch(bool tool)
{
  char b[24];
  uint32_t ms = swMs(), sec = ms / 1000, h = sec / 3600, m = (sec / 60) % 60;
  if (h) snprintf(b, sizeof b, "%u:%02u:%02u", (unsigned)h, (unsigned)m, (unsigned)(sec % 60));
  else snprintf(b, sizeof b, "%02u:%02u.%u", (unsigned)m, (unsigned)(sec % 60), (unsigned)(ms / 100 % 10));
  header(s_swRun ? "STOPWATCH - RUNNING" : ms ? "STOPWATCH - STOPPED" : "STOPWATCH");
  g.setFont(u8g2_font_logisoso22_tn);
  centre(40, b);
  if (s_swRun) s_moving = true;
  g.setFont(u8g2_font_4x6_tr);
  if (s_lap[0]) {
    char l[40]; unsigned a = s_lap[0] / 100, c2 = s_lap[1] / 100;
    if (s_lap[1]) snprintf(l, sizeof l, "Lap %u:%02u.%u   %u:%02u.%u", a / 600, a / 10 % 60, a % 10, c2 / 600, c2 / 10 % 60, c2 % 10);
    else snprintf(l, sizeof l, "Lap %u:%02u.%u", a / 600, a / 10 % 60, a % 10);
    centre(47, l);
  }
  if (tool) hint(56, s_swRun ? "\x02 stop  \x01 lap  hold \x02 back" : "\x02 start  \x03 reset  hold \x02 back");
  else hint(56, "Open Stopwatch in the menu to use it");
  hint(63, "Keyboard: Space go/stop  L lap  R reset");
}
static void swStartStop() { if (s_swRun) { s_swAcc += hwMillis() - s_swStart; s_swRun = false; } else { s_swStart = hwMillis(); s_swRun = true; } hwSound(SND_CLICK); }
static void swReset() { s_swRun = false; s_swAcc = 0; s_lap[0] = s_lap[1] = 0; hwSound(SND_CLICK); }
static void swLap() { if (s_swRun) { s_lap[1] = s_lap[0]; s_lap[0] = swMs(); hwSound(SND_CLICK); } }

static bool pageReady(int p)
{
  if (!(S.pageMask & (1u << p))) return p == P_FACE && S.pageMask == 0;
  switch (p) {
    case P_NOW: return S.song[0] != 0;
    case P_WATCH: case P_CLOCK: case P_AFFIRM: case P_COLOR: case P_EARTH: case P_WORLD: return clockOK();
    case P_WEATHER: return S.wx.have;
    case P_WXGRAPH: return S.wx.tempsN > 1 && clockOK();
    case P_NEWS: return S.newsN > 0;
    case P_STOCKS: return S.stN > 0;
    case P_SW: return s_swRun;
    default: return true;
  }
}
static uint32_t pageLength(int p)
{
  uint32_t base = (uint32_t)S.pageSecs * 1000;
  switch (p) {
    case P_NEWS: return newsDuration();
    case P_STOCKS: return base + 6000;
    case P_AFFIRM: { char a[160]; plain(a, sizeof a, todaysAffirmation()); g.setFont(u8g2_font_helvB12_tr); return (uint32_t)imx((int)base, (int)passMs(g.getStrWidth(a))); }
    case P_COLOR: g.setFont(u8g2_font_6x10_tr); return (uint32_t)imx((int)base, (int)passMs(g.getStrWidth(DAILY_COLOR_MEANINGS[todaysColor()])));
    default: return base;
  }
}
static void goPage(int p) { s_page = p; s_pageAt = hwMillis(); s_pageLen = pageLength(p); }
static void stepPage(int dir)
{
  int p = s_page;
  for (int k = 0; k < P_COUNT; ++k) { p = (p + dir + P_COUNT) % P_COUNT; if (pageReady(p)) break; }
  goPage(p);
}

static void drawPage(uint32_t now)
{
  uint32_t el = now - s_pageAt;
  switch (s_page) {
    case P_FACE: drawFacePage(now); break;
    case P_STATUS: drawStatusPage(); break;
    case P_CLOCK: drawClockPage(now); break;
    case P_WATCH: drawWatchPage(now); break;
    case P_WEATHER: drawWeatherPage(now); break;
    case P_WXGRAPH: drawWxGraphPage(now); break;
    case P_NEWS: drawNewsPage(el); break;
    case P_STOCKS: drawStocksPage(el); break;
    case P_EARTH: drawEarthPage(now); break;
    case P_WORLD: drawWorldPage(); break;
    case P_AFFIRM: drawAffirmPage(el); break;
    case P_COLOR: drawColorPage(el); break;
    case P_BOARD: drawBoardPage(); break;
    case P_NOW: drawNowPage(el, now); break;
    case P_SW: drawStopwatch(false); break;
  }
  if (s_held || (s_noteAt && now - s_noteAt < 1500)) {
    g.setFont(u8g2_font_5x7_tr);
    const char * t = s_held && !(s_noteAt && now - s_noteAt < 1500) ? "HOLD" : s_note;
    int w = g.getStrWidth(t) + 4;
    g.setDrawColor(1); g.drawBox(128 - w, 0, w, 9);
    g.setDrawColor(0); g.drawStr(128 - w + 2, 7, t); g.setDrawColor(1);
    if (!s_held) s_moving = true;
  }
}

// ================================================================ modes, the menu, the tools
enum Mode { M_PAGES, M_MENU, M_GAME, M_STOPWATCH, M_PAIR, M_WIFI, M_VOLUME, M_SPLASH };
static Mode s_mode = M_SPLASH;
static uint32_t s_modeAt = 0;
static char s_splash[2][32] = { "", "" };

// the menu: a few folders, like Tidy OLED's APPS
enum MenuId { MN_ROOT, MN_GAMES, MN_MUSIC, MN_BT, MN_PAGES };
enum Act { A_NONE, A_FOLDER, A_GAME, A_PAGES, A_STOPWATCH, A_PAIR, A_FORGET, A_WIFI, A_VOLUME, A_SCREENOFF, A_RESTART,
           A_SHUFFLE, A_PAUSE, A_STOP, A_SONG, A_PAGE, A_BACK };
struct Item { char label[40]; uint8_t act; int16_t arg; };
static Item s_items[44]; static int s_nItems = 0, s_cur = 0, s_top = 0;
static MenuId s_menu = MN_ROOT;
static char s_songPaths[40][96];

static void add(const char * label, uint8_t act, int arg = 0)
{
  if (s_nItems >= (int)(sizeof s_items / sizeof s_items[0])) return;
  Item & it = s_items[s_nItems++];
  strncpy(it.label, label, sizeof it.label - 1); it.label[sizeof it.label - 1] = 0;
  it.act = act; it.arg = (int16_t)arg;
}
static void openMenu(MenuId m, int keepCur = 0)
{
  s_menu = m; s_nItems = 0; s_cur = keepCur; s_top = 0;
  switch (m) {
    case MN_ROOT:
      add("Back to the pages", A_PAGES);
      add("Games", A_FOLDER, MN_GAMES);
      add("Music", A_FOLDER, MN_MUSIC);
      add("Stopwatch", A_STOPWATCH);
      add("Go to a page", A_FOLDER, MN_PAGES);
      add(TIDBIT_KBD_MENU, A_FOLDER, MN_BT);
      add("Wi-Fi & web page", A_WIFI);
      add("Volume", A_VOLUME);
      add("Screen off", A_SCREENOFF);
      add("Restart", A_RESTART);
      break;
    case MN_GAMES:
      for (int i = 0; i < NGAMES; ++i) {
        char b[40]; int best = hwLoadScore(GAMES[i].id);
        if (best > 0) snprintf(b, sizeof b, "%-9s best %d", GAMES[i].name, best); else snprintf(b, sizeof b, "%s", GAMES[i].name);
        add(b, A_GAME, i);
      }
      break;
    case MN_MUSIC: {
      if (S.song[0]) { add(S.paused ? "Resume" : "Pause", A_PAUSE); add("Stop", A_STOP); }
      add("Shuffle all songs", A_SHUFFLE);
      static char names[40][40];
      int n = hwMusicList(names, s_songPaths, 40);
      for (int i = 0; i < n; ++i) add(names[i], A_SONG, i);
      if (!n) add(S.sd ? "(no .mid songs in /music)" : "(no SD card)", A_NONE);
      break;
    }
    case MN_BT: {
      add("Pair a keyboard / mouse", A_PAIR);
      add("Forget them all", A_FORGET);
      char b[40]; snprintf(b, sizeof b, "Now: %d kbd, %d mice", S.kbds, S.mice);
      add(b, A_NONE);
      break;
    }
    case MN_PAGES:
      for (int p = 0; p < P_COUNT; ++p) add(PAGE_NAMES[p], A_PAGE, p);
      break;
  }
  if (s_cur >= s_nItems) s_cur = 0;
  s_mode = M_MENU; s_modeAt = hwMillis();
}
static const char * menuTitle()
{
  switch (s_menu) { case MN_GAMES: return "GAMES"; case MN_MUSIC: return "MUSIC"; case MN_BT: return "BLUETOOTH"; case MN_PAGES: return "PAGES"; default: return "TIDBIT"; }
}
static void drawMenu()
{
  g.setFont(u8g2_font_5x7_tr);
  g.drawStr(0, 7, menuTitle());
  if (s_menu == MN_ROOT) { // a tiny face next to the title
    int x = g.getStrWidth(menuTitle()) + 4; g.drawRFrame(x, 0, 9, 8, 2); g.drawPixel(x + 3, 3); g.drawPixel(x + 5, 3); g.drawHLine(x + 3, 5, 3);
  }
  char pos[24]; snprintf(pos, sizeof pos, "%d/%d", s_cur + 1, s_nItems);
  g.drawStr(128 - g.getStrWidth(pos), 7, pos);
  g.drawHLine(0, 9, 128);
  const int rows = 4, rowH = 9, y0 = 11;
  if (s_cur < s_top) s_top = s_cur;
  if (s_cur >= s_top + rows) s_top = s_cur - rows + 1;
  g.setFont(u8g2_font_6x10_tr);
  for (int r = 0; r < rows && s_top + r < s_nItems; ++r) {
    int i = s_top + r, y = y0 + r * rowH;
    const Item & it = s_items[i];
    bool sel = i == s_cur;
    if (sel) { g.drawBox(0, y, 122, rowH); g.setDrawColor(0); }
    bool songOn = it.act == A_SONG && S.song[0] && strstr(s_songPaths[it.arg], S.song);
    fitStr(songOn ? 9 : 2, y + 8, it.label, 116);
    if (songOn) { g.drawDisc(3, y + 6, 1); g.drawVLine(4, y + 2, 5); }
    if (it.act == A_FOLDER) g.drawTriangle(116, y + 2, 116, y + 7, 119, y + 4);
    g.setDrawColor(1);
  }
  if (s_nItems > rows) {           // a scroll bar
    int h = 36 * rows / s_nItems; if (h < 4) h = 4;
    int y = y0 + (36 - h) * s_top / (s_nItems - rows);
    g.drawVLine(126, y0, 36); g.drawBox(125, y, 3, h);
  }
  yellowHints(s_fromBtn ? "\x01 \x03 move  \x02 open  hold \x02 back" : "Up Down  Enter open  Esc back");
}

static int s_game = 0;
enum GState { GS_TITLE, GS_PLAY, GS_PAUSE, GS_OVER };
static GState s_gs = GS_TITLE;
static int s_gameBest = 0; static bool s_newBest = false;
static uint32_t s_gameTick = 0;

static void startGame(int i) { s_game = i; s_gs = GS_TITLE; s_gameBest = hwLoadScore(GAMES[i].id); s_mode = M_GAME; s_modeAt = hwMillis(); }

static void drawGame(uint32_t now)
{
  const GameDef & gd = GAMES[s_game];
  char b[40];
  if (s_gs == GS_TITLE) {
    g.setFont(u8g2_font_helvB12_tr); centre(16, gd.name);
    g.setFont(u8g2_font_5x7_tr);
    snprintf(b, sizeof b, "Best %d", s_gameBest); centre(27, b);
    g.setFont(u8g2_font_4x6_tr);
    hint(37, gd.help1); hint(45, gd.help2);
    hint(55, "\x02 / Space start   hold \x02 / Esc back");
    g.setFont(u8g2_font_4x6_tr); centre(63, "F6 music  F7 next song  F8 pause");
    return;
  }
  gd.draw();
  if (s_gs == GS_PAUSE) {
    g.setDrawColor(0); g.drawBox(30, 14, 68, 22); g.setDrawColor(1); g.drawFrame(30, 14, 68, 22);
    g.setFont(u8g2_font_6x10_tr); centre(25, "PAUSED"); g.setFont(u8g2_font_4x6_tr); centre(33, "F8 / \x02 to go on");
  }
  if (s_gs == GS_OVER) {
    g.setDrawColor(0); g.drawBox(18, 6, 92, 36); g.setDrawColor(1); g.drawRFrame(18, 6, 92, 36, 3);
    g.setFont(u8g2_font_helvB08_tr); centre(17, "GAME OVER");
    g.setFont(u8g2_font_5x7_tr);
    snprintf(b, sizeof b, "Score %d", gd.score()); centre(27, b);
    if (s_newBest) { if ((now / 300) % 2) centre(36, "NEW BEST!"); s_moving = true; }
    else { snprintf(b, sizeof b, "Best %d", s_gameBest); centre(36, b); }
  }
}
static void gameOverCheck()
{
  const GameDef & gd = GAMES[s_game];
  if (s_gs == GS_PLAY && gd.over()) {
    s_gs = GS_OVER;
    int sc = gd.score();
    s_newBest = sc > s_gameBest;
    if (s_newBest) { s_gameBest = sc; hwSaveScore(gd.id, sc); }
    hwSound(SND_OVER);
  }
}
static void gameKey(Key k)
{
  const GameDef & gd = GAMES[s_game];
  if (k == K_F9 || (k == K_BACK && s_gs != GS_PLAY)) { openMenu(MN_GAMES, s_game); return; }
  if (k == K_BACK && s_gs == GS_PLAY) { s_gs = GS_PAUSE; return; }
  if (s_gs == GS_TITLE || s_gs == GS_OVER) {
    if (k == K_OK || k == K_SPACE || k == K_RESET) { gd.start(); s_gs = GS_PLAY; s_gameTick = hwMillis(); hwSound(SND_START); }
    return;
  }
  if (s_gs == GS_PAUSE) { if (k == K_F8 || k == K_OK || k == K_SPACE) s_gs = GS_PLAY; return; }
  if (k == K_F8) { s_gs = GS_PAUSE; return; }
  gd.key(k);
  gameOverCheck();
}

// Bluetooth pairing, the Wi-Fi card, the volume
static void drawPair(uint32_t now)
{
#ifdef TIDBIT_P4
  // Tidbit 2: keyboards and mice plug into the board's USB-A socket (no pairing)
  (void)now;
  header("USB KEYBOARD / MOUSE");
  g.setFont(u8g2_font_5x7_tr);
  char b[48];
  snprintf(b, sizeof b, "%d keyboard%s, %d mice", S.kbds, S.kbds == 1 ? "" : "s", S.mice);
  centre(26, b);
  centre(37, "Plug them into the");
  centre(46, "USB-A socket on the side");
  hint(56, "hold \x02 back");
  hint(63, "Most wireless ones work");
  return;
#endif
  header("PAIR A KEYBOARD / MOUSE");
  g.setFont(u8g2_font_5x7_tr);
  if (S.btScanning) {
    int k = (now / 150) % 8;                                // a little radar
    for (int i = 0; i < 3; ++i) g.drawCircle(14, 30, 3 + i * 4, U8G2_DRAW_UPPER_RIGHT | U8G2_DRAW_LOWER_RIGHT);
    g.drawDisc(14, 30, 2);
    g.drawDisc(14 + (k < 4 ? k : 8 - k) * 3, 30, 1);
    s_moving = true;
    g.drawStr(32, 22, "Looking... put");
    g.drawStr(32, 31, "your keyboard or");
    g.drawStr(32, 40, "mouse in pairing.");
  } else {
    char b[48];
    snprintf(b, sizeof b, "%d keyboard%s, %d mice", S.kbds, S.kbds == 1 ? "" : "s", S.mice);
    centre(24, b);
    fitStr(0, 35, S.btStatus[0] ? S.btStatus : "Bluetooth LE keyboards and mice");
    hint(45, "\x02 to look again");
  }
  hint(56, "\x02 look  hold \x02 back");
  hint(63, "Or pair from the web page");
}
static void drawWifi()
{
  header("WI-FI & WEB PAGE");
  g.setFont(u8g2_font_5x7_tr);
  char b[64];
  snprintf(b, sizeof b, "Hotspot  %s", S.apOn ? S.apName : "off"); fitStr(0, 19, b);
  if (S.apOn) { g.drawStr(0, 28, "Password " AP_PASSWORD); g.drawStr(0, 37, "Then open 10.1.1.250"); }
  snprintf(b, sizeof b, "Home     %s", S.staOk ? S.ssid : "not set"); fitStr(0, 46, b);
  g.setFont(u8g2_font_6x10_tr);
  if (S.staOk) { snprintf(b, sizeof b, "%s", S.ip); centre(57, b); }
  else centre(57, "Set it on the page");
  hint(63, "hold \x02 back");
}
static void drawVolume()
{
  header("VOLUME");
  g.drawFrame(10, 22, 108, 12);
  int w = 106 * S.vol / 10; if (w) g.drawBox(11, 23, w, 10);
  char b[16]; snprintf(b, sizeof b, "%d", S.vol);
  g.setFont(u8g2_font_6x10_tr); centre(46, b);
  hint(56, "\x01 quieter  \x03 louder  hold \x02 back");
  hint(63, "Keyboard: + and -");
}

static void drawSplash(uint32_t now)
{
  drawComputer(30, 0, 68, 48);
  drawFace(64, 18, 0, (now % 1000) < 120, now);
  g.setFont(u8g2_font_helvB08_tr); centre(58, s_splash[0][0] ? s_splash[0] : "Tidbit");
  g.setFont(u8g2_font_4x6_tr); centre(64, s_splash[1]);
  s_moving = true;
}

// ================================================================ keys
static Key s_q[24]; static uint8_t s_qr = 0, s_qw = 0; static bool s_qb[24];
void uiKey(Key k)
{
  bool btn = (k & 0x80) != 0; k = (Key)(k & 0x7F);
  lockData();
  uint8_t n = (uint8_t)((s_qw + 1) % 24);
  if (n != s_qr) { s_q[s_qw] = k; s_qb[s_qw] = btn; s_qw = n; }
  unlockData();
}
bool uiPending() { return s_qr != s_qw; }

static void doItem(const Item & it)
{
  switch (it.act) {
    case A_FOLDER: openMenu((MenuId)it.arg); break;
    case A_GAME: startGame(it.arg); break;
    case A_PAGES: s_mode = M_PAGES; goPage(s_page); break;
    case A_PAGE: s_mode = M_PAGES; s_held = true; goPage(it.arg); note("HOLD"); break;
    case A_STOPWATCH: s_mode = M_STOPWATCH; break;
    case A_PAIR: s_mode = M_PAIR; hwBtPair(); break;
    case A_FORGET: hwBtForget(); openMenu(MN_BT, 1); break;
    case A_WIFI: s_mode = M_WIFI; break;
    case A_VOLUME: s_mode = M_VOLUME; break;
    case A_SCREENOFF: s_mode = M_PAGES; hwScreenOff(); break;
    case A_RESTART: uiSplash("Restarting...", ""); hwRestart(); break;
    case A_SHUFFLE: hwMusicStop(); hwMusicNext(); openMenu(MN_MUSIC, 0); break;
    case A_PAUSE: hwMusicToggle(); openMenu(MN_MUSIC, s_cur); break;
    case A_STOP: hwMusicStop(); openMenu(MN_MUSIC, 0); break;
    case A_SONG: hwMusicPlay(s_songPaths[it.arg]); { int c = s_cur; openMenu(MN_MUSIC, c + (S.song[0] && c < 2 ? 2 : 0)); } break;
    default: break;
  }
  hwSound(SND_CLICK);
}

static void handleKey(Key k)
{
  // music and volume keys work everywhere
  if (k == K_F6) { hwMusicToggle(); note(S.paused || !S.song[0] ? "PAUSE" : "PLAY"); return; }
  if (k == K_F7) { hwMusicNext(); note("NEXT SONG"); return; }
  if (k == K_VOLUP || k == K_VOLDN) { hwSetVolume(S.vol + (k == K_VOLUP ? 1 : -1)); char b[16]; snprintf(b, sizeof b, "VOL %d", S.vol); note(b); return; }
  switch (s_mode) {
    case M_SPLASH: s_mode = M_PAGES; goPage(P_FACE); break;
    case M_PAGES:
      if (k == K_LEFT || k == K_UP) { stepPage(-1); s_held = false; }
      else if (k == K_RIGHT || k == K_DOWN) { stepPage(1); s_held = false; }
      else if (k == K_OK || k == K_MENU || k == K_F9) openMenu(MN_ROOT);
      else if (k == K_SPACE || k == K_BACK) { s_held = !s_held; note(s_held ? "HOLD" : "TURNING"); if (!s_held) s_pageAt = hwMillis(); }
      else if (k == K_FLIP) { if (s_page == P_NEWS && pageReady(P_STOCKS)) goPage(P_STOCKS); else if (pageReady(P_NEWS)) goPage(P_NEWS); }
      else if (k == K_F8) hwScreenOff();
      else if (k == K_RESET && s_page == P_SW) swReset();
      break;
    case M_MENU:
      if (k == K_LEFT || k == K_UP) { s_cur = (s_cur + s_nItems - 1) % s_nItems; }
      else if (k == K_RIGHT || k == K_DOWN) { s_cur = (s_cur + 1) % s_nItems; }
      else if (k == K_OK || k == K_SPACE) doItem(s_items[s_cur]);
      else if (k == K_BACK || k == K_F9 || k == K_MENU) {
        if (s_menu == MN_ROOT) { s_mode = M_PAGES; goPage(s_page); }
        else { int back = s_menu == MN_GAMES ? 1 : s_menu == MN_MUSIC ? 2 : s_menu == MN_PAGES ? 4 : 5; openMenu(MN_ROOT, back); }
      }
      break;
    case M_GAME: gameKey(k); break;
    case M_STOPWATCH:
      if (k == K_BACK || k == K_F9) openMenu(MN_ROOT, 3);
      else if (k == K_OK || k == K_SPACE) swStartStop();
      else if (k == K_RESET || (k == K_RIGHT && !s_swRun)) swReset();
      else if (k == K_LAP || (k == K_LEFT && s_swRun)) swLap();
      break;
    case M_PAIR:
      if (k == K_BACK || k == K_F9) openMenu(MN_BT, 0);
      else if (k == K_OK || k == K_SPACE) hwBtPair();
      break;
    case M_WIFI: if (k == K_BACK || k == K_F9 || k == K_OK) openMenu(MN_ROOT, 6); break;
    case M_VOLUME:
      if (k == K_LEFT || k == K_DOWN) hwSetVolume(S.vol - 1);
      else if (k == K_RIGHT || k == K_UP) hwSetVolume(S.vol + 1);
      else if (k == K_BACK || k == K_OK || k == K_F9) openMenu(MN_ROOT, 7);
      if (k == K_LEFT || k == K_RIGHT || k == K_UP || k == K_DOWN) hwSound(SND_CLICK);
      break;
  }
}

// ================================================================ the frame
void uiBegin(U8G2 * gp) { G = gp; s_mode = M_SPLASH; s_modeAt = hwMillis(); s_rng ^= hwMillis() * 2654435761u; }
void uiSplash(const char * a, const char * b)
{
  strncpy(s_splash[0], a, 31); strncpy(s_splash[1], b, 31);
  s_mode = M_SPLASH; s_modeAt = hwMillis();
}
const char * uiMenuItem() { return s_mode == M_MENU && s_nItems ? s_items[s_cur].label : ""; }
const char * uiModeName()
{
  static char b[40];
  switch (s_mode) {
    case M_PAGES: snprintf(b, sizeof b, "page: %s%s", PAGE_NAMES[s_page], s_held ? " (held)" : ""); return b;
    case M_MENU: snprintf(b, sizeof b, "menu: %s", menuTitle()); return b;
    case M_GAME: snprintf(b, sizeof b, "game: %s", GAMES[s_game].name); return b;
    case M_STOPWATCH: return "stopwatch";
    case M_PAIR: return "Bluetooth pairing";
    case M_WIFI: return "Wi-Fi card";
    case M_VOLUME: return "volume";
    default: return "starting";
  }
}

bool uiFrame(uint32_t now)
{
  // keys first
  for (;;) {
    lockData();
    if (s_qr == s_qw) { unlockData(); break; }
    Key k = s_q[s_qr]; s_fromBtn = s_qb[s_qr]; s_qr = (uint8_t)((s_qr + 1) % 24);
    unlockData();
    handleKey(k);
  }
  // the splash goes after 2.5 s once the board has started
  if (s_mode == M_SPLASH && !s_splash[0][0] && now - s_modeAt > 2500) { s_mode = M_PAGES; goPage(P_FACE); }
  if (s_mode == M_PAGES) {
    if (!s_held && now - s_pageAt >= s_pageLen) stepPage(1);
    else if (!pageReady(s_page) && s_page != P_FACE) stepPage(1);
  }
  if (s_mode == M_GAME && s_gs == GS_PLAY) {
    if (GAMES[s_game].tick(now)) {}
    gameOverCheck();
  }
  lockData();
  g.clearBuffer();
  g.setDrawColor(1); g.setFontMode(1); g.setFontPosBaseline();
  s_moving = false;
  switch (s_mode) {
    case M_SPLASH: drawSplash(now); break;
    case M_PAGES: drawPage(now); break;
    case M_MENU: drawMenu(); break;
    case M_GAME: drawGame(now); if (s_gs == GS_PLAY) s_moving = true; break;
    case M_STOPWATCH: drawStopwatch(true); break;
    case M_PAIR: drawPair(now); break;
    case M_WIFI: drawWifi(); break;
    case M_VOLUME: drawVolume(); break;
  }
  if (s_mode != M_PAGES && s_noteAt && now - s_noteAt < 1200) {     // a note over anything (volume, next song...)
    g.setFont(u8g2_font_5x7_tr);
    int w = g.getStrWidth(s_note) + 4;
    g.setDrawColor(1); g.drawBox(128 - w, 0, w, 9);
    g.setDrawColor(0); g.drawStr(128 - w + 2, 7, s_note); g.setDrawColor(1);
    s_moving = true;
  }
  unlockData();
  return s_moving;
}
