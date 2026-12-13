// Tidbit 2: the Waveshare ESP32-P4-WIFI6-Touch-LCD-7B's 7" screen (1024 x 600, EK79007 over 2-lane MIPI-DSI) and
// its GT911 touch screen. Tidbit's pages are still drawn at 128 x 64 by the same code as the little OLED (ui.cpp),
// and shown here 7 times bigger as a glowing dot-matrix "OLED" (blue, with the yellow strip at the bottom), with
// three big touch buttons under it in place of the case's three buttons.
//
// The panel start-up, the touch reading and the touch set-up keys come from TidyOS Pro's boot menu
// (hardwaremack-prog/Tidy-Pro-Plus, source/TidyBoot/p4_lcd.h), which runs on this board already.
#pragma once
#include <Arduino.h>
#include <Wire.h>
#include <Preferences.h>
#include <string.h>
#include "freertos/semphr.h"
#include "esp_cache.h"
#include "esp_ldo_regulator.h"
#include "esp_lcd_mipi_dsi.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_io.h"

namespace tscreen {
inline constexpr int W = 1024, H = 600;
inline constexpr int PIN_RST = 33, PIN_BL = 32;
inline constexpr int SCALE = 7, X0 = (W - 128 * SCALE) / 2, Y0 = 14;    // the 128x64 picture: 896 x 448
inline constexpr int YELLOW_ROW = 48;                                     // the yellow strip (as on the real OLED)
static inline constexpr uint16_t rgb(int r, int g, int b) { return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)); }
inline constexpr uint16_t BLUE = rgb(70, 190, 255), YELLOW = rgb(255, 214, 40);
inline constexpr uint16_t BLUE_DIM = rgb(10, 22, 32), YELLOW_DIM = rgb(24, 20, 6);    // pixels that are off
inline constexpr uint16_t GAP = rgb(4, 6, 9), PANEL = rgb(10, 12, 15);
inline constexpr uint16_t BTN_FACE = rgb(46, 50, 58), BTN_EDGE = rgb(84, 90, 102), BTN_HOT = rgb(70, 150, 220), BTN_INK = rgb(225, 230, 238);

// the three touch buttons (◀ ● ▶) under the picture
struct Btn { int x, y, w, h; };
inline constexpr int BTN_Y = Y0 + 64 * SCALE + 14, BTN_H = H - BTN_Y - 12, BTN_W = 220, BTN_GAP = 26;
inline constexpr Btn BTNS[3] = { { W / 2 - BTN_W * 3 / 2 - BTN_GAP, BTN_Y, BTN_W, BTN_H },
                                 { W / 2 - BTN_W / 2, BTN_Y, BTN_W, BTN_H },
                                 { W / 2 + BTN_W / 2 + BTN_GAP, BTN_Y, BTN_W, BTN_H } };

inline uint16_t * fb = nullptr;
inline uint8_t last[1024];
inline bool lastValid = false, blAttached = false;
inline int blPct = 100;
inline uint8_t gtAddr = 0;
inline int gtW = W, gtH = H;

// the touch controller and the audio codec share I2C bus 0
inline SemaphoreHandle_t i2cLock() { static SemaphoreHandle_t m = xSemaphoreCreateRecursiveMutex(); return m; }
struct I2CGuard { I2CGuard() { xSemaphoreTakeRecursive(i2cLock(), portMAX_DELAY); } ~I2CGuard() { xSemaphoreGiveRecursive(i2cLock()); } };

// TidyOS Pro's touch set-up (3 taps) saves how the touch screen lines up with the panel: use it if it's there
struct Cal { bool ok = false, swap = false; int x0 = 0, x1 = 1, y0 = 0, y1 = 1; };
inline Cal cal;
inline constexpr int CX0 = 120, CX1 = W - 120, CY0 = 110, CY1 = H - 110;
inline void calLoad()
{
  Preferences p;
  if (!p.begin("p4board", true)) return;
  if (p.getInt("tcal", 0) == 1) {
    cal.swap = p.getInt("tsw", 0); cal.x0 = p.getInt("tx0", 0); cal.x1 = p.getInt("tx1", 1);
    cal.y0 = p.getInt("ty0", 0); cal.y1 = p.getInt("ty1", 1);
    cal.ok = cal.x1 != cal.x0 && cal.y1 != cal.y0;
  }
  p.end();
}
inline void mapRaw(int rx, int ry, int & px, int & py)
{
  if (cal.ok) {
    int a = cal.swap ? ry : rx, b = cal.swap ? rx : ry;
    px = CX0 + (a - cal.x0) * (CX1 - CX0) / (cal.x1 - cal.x0);
    py = CY0 + (b - cal.y0) * (CY1 - CY0) / (cal.y1 - cal.y0);
  } else { px = W - 1 - rx * W / gtW; py = ry * H / gtH; }   // not set up: the panel's usual way round
  px = px < 0 ? 0 : px >= W ? W - 1 : px;
  py = py < 0 ? 0 : py >= H ? H - 1 : py;
}

inline void backlight(int pct)
{
  pct = pct < 0 ? 0 : pct > 100 ? 100 : pct;
  blPct = pct;
  if (!blAttached) { blAttached = ledcAttach(PIN_BL, 5000, 10); if (blAttached) ledcOutputInvert(PIN_BL, true); }
  if (blAttached) ledcWrite(PIN_BL, (uint32_t)(1023 * pct / 100));
}

inline void flush(int x, int y, int w, int h)              // hand a changed area to the panel's DMA
{
  if (!fb) return;
  if (x < 0) { w += x; x = 0; } if (y < 0) { h += y; y = 0; }
  if (x + w > W) w = W - x; if (y + h > H) h = H - y;
  if (w <= 0 || h <= 0) return;
  for (int j = y; j < y + h; ++j) esp_cache_msync(fb + (size_t)j * W + x, w * 2, ESP_CACHE_MSYNC_FLAG_DIR_C2M | ESP_CACHE_MSYNC_FLAG_UNALIGNED);
}
inline void fill(int x, int y, int w, int h, uint16_t c, bool show = true)
{
  if (!fb) return;
  for (int j = y < 0 ? 0 : y; j < y + h && j < H; ++j) {
    uint16_t * r = fb + (size_t)j * W;
    for (int i = x < 0 ? 0 : x; i < x + w && i < W; ++i) r[i] = c;
  }
  if (show) flush(x, y, w, h);
}

// ---- the three buttons: a rounded key with a ◀, ● or ▶ on it
inline void drawButton(int i, bool down)
{
  const Btn & b = BTNS[i];
  const int r = 18;
  uint16_t face = down ? BTN_HOT : BTN_FACE, edge = down ? BTN_HOT : BTN_EDGE;
  for (int y = 0; y < b.h; ++y) {
    uint16_t * row = fb + (size_t)(b.y + y) * W + b.x;
    int dy = y < r ? r - y : y >= b.h - r ? y - (b.h - r - 1) : 0;
    for (int x = 0; x < b.w; ++x) {
      int dx = x < r ? r - x : x >= b.w - r ? x - (b.w - r - 1) : 0;
      int d2 = dx * dx + dy * dy;
      uint16_t c = PANEL;
      if (d2 <= r * r) c = d2 >= (r - 3) * (r - 3) && (dx || dy) ? edge : face;
      if (!dx && !dy && (x < 3 || x >= b.w - 3 || y < 3 || y >= b.h - 3)) c = edge;
      row[x] = c;
    }
  }
  // the symbol, 30 px tall, in the middle
  int cx = b.x + b.w / 2, cy = b.y + b.h / 2, s = 22;
  for (int y = -s; y <= s; ++y) {
    uint16_t * row = fb + (size_t)(cy + y) * W;
    if (i == 1) { int r = s * 2 / 3; if (abs(y) > r) continue; int half = (int)sqrtf((float)(r * r - y * y)); for (int x = -half; x <= half; ++x) row[cx + x] = BTN_INK; continue; }
    int len = (s - abs(y)) * 3 / 2;                                  // a triangle pointing left or right
    for (int k = 0; k <= len; ++k) row[i == 0 ? cx + s * 3 / 4 - k : cx - s * 3 / 4 + k] = BTN_INK;
  }
  flush(b.x, b.y, b.w, b.h);
}

inline void drawBackground()
{
  fill(0, 0, W, H, PANEL, false);
  fill(X0 - 8, Y0 - 8, 128 * SCALE + 16, 64 * SCALE + 16, GAP, false);     // the dark glass around the "OLED"
  flush(0, 0, W, H);
  for (int i = 0; i < 3; ++i) drawButton(i, false);
  lastValid = false;
}

inline bool why(const char * step, esp_err_t e)
{
  Serial.printf("[Tidbit 2] 7-inch screen: %s failed: %s\n", step, esp_err_to_name(e));
  return false;
}
inline bool begin()
{
  if (fb) return true;
  pinMode(PIN_RST, OUTPUT);
  digitalWrite(PIN_RST, LOW); delay(10); digitalWrite(PIN_RST, HIGH); delay(20);
  esp_ldo_channel_handle_t ldo = nullptr;
  esp_ldo_channel_config_t lc = {}; lc.chan_id = 3; lc.voltage_mv = 2500;
  if (esp_err_t e = esp_ldo_acquire_channel(&lc, &ldo)) return why("LDO 3", e);
  esp_lcd_dsi_bus_config_t bc = {}; bc.bus_id = 0; bc.num_data_lanes = 2;
  bc.phy_clk_src = (mipi_dsi_phy_pllref_clock_source_t)0; bc.lane_bit_rate_mbps = 1000;
  esp_lcd_dsi_bus_handle_t bus = nullptr;
  if (esp_err_t e = esp_lcd_new_dsi_bus(&bc, &bus)) return why("DSI bus", e);
  esp_lcd_dbi_io_config_t ioc = {}; ioc.virtual_channel = 0; ioc.lcd_cmd_bits = 8; ioc.lcd_param_bits = 8;
  esp_lcd_panel_io_handle_t io = nullptr;
  if (esp_err_t e = esp_lcd_new_panel_io_dbi(bus, &ioc, &io)) return why("DBI", e);
  esp_lcd_dpi_panel_config_t pc = {};
  pc.virtual_channel = 0; pc.dpi_clk_src = MIPI_DSI_DPI_CLK_SRC_DEFAULT; pc.dpi_clock_freq_mhz = 52;
  pc.pixel_format = LCD_COLOR_PIXEL_FORMAT_RGB565; pc.num_fbs = 1;
  pc.video_timing.h_size = W; pc.video_timing.v_size = H;
  pc.video_timing.hsync_pulse_width = 10; pc.video_timing.hsync_back_porch = 160; pc.video_timing.hsync_front_porch = 160;
  pc.video_timing.vsync_pulse_width = 1;  pc.video_timing.vsync_back_porch = 23;  pc.video_timing.vsync_front_porch = 12;
  esp_lcd_panel_handle_t panel = nullptr;
  if (esp_err_t e = esp_lcd_new_panel_dpi(bus, &pc, &panel)) return why("DPI panel (frame buffer in PSRAM)", e);
  static const uint8_t init[][2] = { { 0xB2, 0x10 }, { 0x80, 0x8B }, { 0x81, 0x78 }, { 0x82, 0x84 }, { 0x83, 0x88 },
                                     { 0x84, 0xA8 }, { 0x85, 0xE3 }, { 0x86, 0x88 } };   // EK79007, 2 lanes
  for (auto & c : init) esp_lcd_panel_io_tx_param(io, c[0], &c[1], 1);
  esp_lcd_panel_io_tx_param(io, 0x11, nullptr, 0); delay(120);                       // sleep out
  if (esp_err_t e = esp_lcd_panel_init(panel)) return why("panel init", e);
  void * f = nullptr;
  if (esp_lcd_dpi_panel_get_frame_buffer(panel, 1, &f) != ESP_OK || !f) return why("frame buffer", ESP_FAIL);
  fb = (uint16_t *)f;
  drawBackground();
  backlight(blPct);
  return true;
}

// shows a U8g2 full buffer (128x64, SSD1306 page order: byte = 8 pixels down) as big glowing dots
inline void mirror(const uint8_t * buf)
{
  if (!fb || !buf) return;
  if (lastValid && !memcmp(last, buf, 1024)) return;
  const int ow = 128 * SCALE;
  for (int page = 0; page < 8; ++page) {
    if (lastValid && !memcmp(last + page * 128, buf + page * 128, 128)) continue;
    for (int bit = 0; bit < 8; ++bit) {
      int y = page * 8 + bit;
      uint16_t on = y >= YELLOW_ROW ? YELLOW : BLUE, off = y >= YELLOW_ROW ? YELLOW_DIM : BLUE_DIM;
      uint16_t * row = fb + (size_t)(Y0 + y * SCALE) * W + X0;
      for (int x = 0; x < 128; ++x) {
        uint16_t c = (buf[page * 128 + x] >> bit) & 1 ? on : off;
        uint16_t * p = row + x * SCALE;
        for (int k = 0; k < SCALE - 1; ++k) p[k] = c;
        p[SCALE - 1] = GAP;                                         // a thin dark line between the dots
      }
      for (int k = 1; k < SCALE - 1; ++k) memcpy(row + (size_t)k * W, row, ow * 2);
      uint16_t * g = row + (size_t)(SCALE - 1) * W;
      for (int i = 0; i < ow; ++i) g[i] = GAP;
      for (int k = 0; k < SCALE; ++k) esp_cache_msync(row + (size_t)k * W, ow * 2, ESP_CACHE_MSYNC_FLAG_DIR_C2M | ESP_CACHE_MSYNC_FLAG_UNALIGNED);
    }
  }
  memcpy(last, buf, 1024); lastValid = true;
}

// ---- touch (GT911 on I2C SDA 7 / SCL 8)
inline bool gtRead(uint16_t reg, uint8_t * b, int n)
{
  I2CGuard g;
  Wire.beginTransmission(gtAddr); Wire.write(reg >> 8); Wire.write(reg & 0xFF);
  if (Wire.endTransmission() != 0) return false;
  if (Wire.requestFrom((int)gtAddr, n) != n) return false;
  for (int i = 0; i < n; ++i) b[i] = Wire.read();
  return true;
}
inline bool touchBegin()
{
  { I2CGuard g; Wire.begin(7, 8, 400000); }
  // the GT911 needs ~200 ms after power-up before it answers: keep asking for up to a second, at both addresses
  for (int attempt = 0; attempt < 10; ++attempt) {
    if (attempt) delay(100); else if (millis() < 300) delay(300 - millis());
    for (uint8_t a : { (uint8_t)0x5D, (uint8_t)0x14 }) {
      gtAddr = a;
      uint8_t id[4], r[4];
      if (gtRead(0x8140, id, 4) && id[0] >= '0' && id[0] <= '9') {
        calLoad();
        if (gtRead(0x8048, r, 4)) { int w = r[0] | r[1] << 8, h = r[2] | r[3] << 8; if (w >= 100 && h >= 100 && w <= 4096 && h <= 4096) { gtW = w; gtH = h; } }
        Serial.printf("[Tidbit 2] touch: GT911 at 0x%02X%s\n", a, cal.ok ? " (TidyOS Pro's touch set-up)" : "");
        return true;
      }
    }
  }
  gtAddr = 0;
  Serial.println("[Tidbit 2] no touch screen found");
  return false;
}
// true while a finger is down; px / py in panel pixels (0..1023, 0..599)
inline bool touchPanel(int & px, int & py)
{
  static bool down = false;
  static int lx = 0, ly = 0;
  if (!gtAddr) return false;
  uint8_t b[6];
  if (!gtRead(0x814E, b, 6)) return down;
  if (b[0] & 0x80) {
    int n = b[0] & 0x0F;
    { I2CGuard g; Wire.beginTransmission(gtAddr); Wire.write(0x81); Wire.write(0x4E); Wire.write(0); Wire.endTransmission(); }
    down = n > 0;
    if (down) mapRaw(b[2] | b[3] << 8, b[4] | b[5] << 8, lx, ly);
  }
  px = lx; py = ly;
  return down;
}
inline int buttonAt(int px, int py)
{
  for (int i = 0; i < 3; ++i) { const Btn & b = BTNS[i]; if (px >= b.x - 10 && px < b.x + b.w + 10 && py >= b.y - 10 && py < b.y + b.h + 10) return i; }
  return -1;
}
inline bool onPicture(int px, int py) { return px >= X0 && px < X0 + 128 * SCALE && py >= Y0 && py < Y0 + 64 * SCALE; }
}  // namespace tscreen
