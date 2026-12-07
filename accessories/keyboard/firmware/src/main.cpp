// Tidbit Keyboard: a hand-wired 65-key Bluetooth LE keyboard on a NodeMCU ESP32.
// It pairs with Tidbit (and with phones and computers too) as "Tidbit Keyboard".
//
// The matrix: 5 rows (driven low one at a time) x 14 columns (read, with pull-ups). One 1N4148 diode per
// key, the black band towards the row wire.  Hold the BOOT button 3 seconds to forget old pairings.
#include <Arduino.h>
#include <NimBLEDevice.h>
#include <NimBLEHIDDevice.h>
#include <HIDTypes.h>

static const uint8_t ROWS[5] = { 4, 5, 13, 15, 16 };
static const uint8_t COLS[14] = { 12, 14, 17, 18, 19, 21, 22, 23, 25, 26, 27, 32, 33, 35 };   // 35 needs a 10k pull-up to 3V3
static const int PIN_BATT = 34;     // battery + -> 100k -> 34 -> 100k -> GND
static const int PIN_PAIR = 0;      // the BOOT button

// ---- the keys (USB HID usage codes); 0xE0-0xE7 are Ctrl / Shift / Alt / GUI, FN is the Fn key
#define FN 0x01
#define K(x) x
// what each key is, and what it is with Fn held
static const uint8_t MAP[5][14] = {
  { 0x29, 0x1E, 0x1F, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x2D, 0x2E, 0x2A },   // Esc 1-0 - = Backspace
  { 0x2B, 0x14, 0x1A, 0x08, 0x15, 0x17, 0x1C, 0x18, 0x0C, 0x12, 0x13, 0x2F, 0x30, 0x31 },   // Tab Q-P [ ] backslash
  { 0x39, 0x04, 0x16, 0x07, 0x09, 0x0A, 0x0B, 0x0D, 0x0E, 0x0F, 0x33, 0x34, 0x28, 0x00 },   // Caps A-L ; ' Enter
  { 0xE1, 0x1D, 0x1B, 0x06, 0x19, 0x05, 0x11, 0x10, 0x36, 0x37, 0x38, 0x52, 0xE5, 0x00 },   // Shift Z-M , . / Up Shift
  { 0xE0, FN,   0xE2, 0xE3, 0x2C, 0x2C, 0x2C, 0xE6, 0x50, 0x51, 0x4F, 0x00, 0x00, 0x00 },   // Ctrl Fn Alt GUI Space x3 Alt Left Down Right
};
static const uint8_t FNMAP[5][14] = {
  { 0x35, 0x3A, 0x3B, 0x3C, 0x3D, 0x3E, 0x3F, 0x40, 0x41, 0x42, 0x43, 0x44, 0x45, 0x4C },   // ` F1-F12 Delete
  { 0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0x46, 0x47, 0x48, 0    },   // ... P = PrintScreen, [ ] = ScrollLock, Pause
  { 0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0    },
  { 0,    0,    0,    0,    0,    0,    0,    0x7F, 0x81, 0x80, 0,    0x4B, 0,    0    },   // M , . = mute, vol down, vol up; Up = Page Up
  { 0,    0,    0,    0,    0,    0,    0,    0,    0x4A, 0x4E, 0x4D, 0,    0,    0    },   // Left Down Right = Home, Page Down, End
};

// ---- Bluetooth HID: one keyboard report (id 1) and the Caps Lock light (output)
static const uint8_t REPORT_MAP[] = {
  USAGE_PAGE(1), 0x01, USAGE(1), 0x06, COLLECTION(1), 0x01, REPORT_ID(1), 0x01,
  USAGE_PAGE(1), 0x07, USAGE_MINIMUM(1), 0xE0, USAGE_MAXIMUM(1), 0xE7, LOGICAL_MINIMUM(1), 0x00, LOGICAL_MAXIMUM(1), 0x01,
  REPORT_SIZE(1), 0x01, REPORT_COUNT(1), 0x08, HIDINPUT(1), 0x02,
  REPORT_COUNT(1), 0x01, REPORT_SIZE(1), 0x08, HIDINPUT(1), 0x01,
  REPORT_COUNT(1), 0x05, REPORT_SIZE(1), 0x01, USAGE_PAGE(1), 0x08, USAGE_MINIMUM(1), 0x01, USAGE_MAXIMUM(1), 0x05, HIDOUTPUT(1), 0x02,
  REPORT_COUNT(1), 0x01, REPORT_SIZE(1), 0x03, HIDOUTPUT(1), 0x01,
  REPORT_COUNT(1), 0x06, REPORT_SIZE(1), 0x08, LOGICAL_MINIMUM(1), 0x00, LOGICAL_MAXIMUM(1), 0xFF,
  USAGE_PAGE(1), 0x07, USAGE_MINIMUM(1), 0x00, USAGE_MAXIMUM(1), 0xFF, HIDINPUT(1), 0x00,
  END_COLLECTION(0)
};

static NimBLEHIDDevice * s_hid;
static NimBLECharacteristic * s_input;
static volatile bool s_connected = false;

class ServerCB : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer *) override { s_connected = true; Serial.println("[kbd] connected"); }
  void onDisconnect(NimBLEServer *) override { s_connected = false; Serial.println("[kbd] disconnected"); NimBLEDevice::startAdvertising(); }
};
static ServerCB s_cb;

static void bleBegin()
{
  NimBLEDevice::init("Tidbit Keyboard");
  NimBLEDevice::setSecurityAuth(true, false, true);              // bond, "Just Works"
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_NO_INPUT_OUTPUT);
  NimBLEServer * srv = NimBLEDevice::createServer();
  srv->setCallbacks(&s_cb);
  s_hid = new NimBLEHIDDevice(srv);
  s_input = s_hid->inputReport(1);
  s_hid->outputReport(1);
  s_hid->manufacturer()->setValue("Tidbit Computer Co.");
  s_hid->pnp(0x02, 0x303A, 0x7DB1, 0x0100);
  s_hid->hidInfo(0x00, 0x01);
  s_hid->reportMap((uint8_t *)REPORT_MAP, sizeof(REPORT_MAP));
  s_hid->startServices();
  s_hid->setBatteryLevel(100);
  NimBLEAdvertising * adv = NimBLEDevice::getAdvertising();
  adv->setAppearance(0x03C1);                                    // a keyboard
  adv->addServiceUUID(s_hid->hidService()->getUUID());
  adv->setScanResponse(true);
  adv->start();
}

// ---- scanning
static bool s_down[5][14], s_raw[5][14];
static uint32_t s_changedAt[5][14];
static uint8_t s_last[8] = { 0 };

static void scan()
{
  uint32_t t = millis();
  for (int r = 0; r < 5; ++r) {
    pinMode(ROWS[r], OUTPUT); digitalWrite(ROWS[r], LOW);
    delayMicroseconds(8);
    for (int c = 0; c < 14; ++c) {
      bool d = digitalRead(COLS[c]) == LOW;
      if (d != s_raw[r][c]) { s_raw[r][c] = d; s_changedAt[r][c] = t; }
      if (d != s_down[r][c] && t - s_changedAt[r][c] >= 5) s_down[r][c] = d;      // 5 ms debounce
    }
    pinMode(ROWS[r], INPUT);                                                      // let the row float again
  }
}

static void report()
{
  bool fn = false;
  for (int r = 0; r < 5; ++r) for (int c = 0; c < 14; ++c) if (s_down[r][c] && MAP[r][c] == FN) fn = true;
  uint8_t rep[8] = { 0 }; int n = 0;
  for (int r = 0; r < 5; ++r) for (int c = 0; c < 14; ++c) {
    if (!s_down[r][c]) continue;
    uint8_t k = MAP[r][c];
    if (k == FN || k == 0) continue;
    if (fn && FNMAP[r][c]) k = FNMAP[r][c];
    if (k >= 0xE0 && k <= 0xE7) rep[0] |= 1 << (k - 0xE0);
    else if (n < 6) { bool dup = false; for (int i = 0; i < n; ++i) if (rep[2 + i] == k) dup = true; if (!dup) rep[2 + n++] = k; }
  }
  if (memcmp(rep, s_last, 8) == 0) return;
  memcpy(s_last, rep, 8);
  if (s_connected) { s_input->setValue(rep, 8); s_input->notify(); }
}

static int batteryPct()
{
  uint32_t mv = 0;
  for (int i = 0; i < 8; ++i) mv += analogReadMilliVolts(PIN_BATT);
  mv = mv / 8 * 2;
  if (mv < 2500) return 100;                       // not wired: say full
  int p = (int)(mv - 3300) * 100 / 900;
  return p < 0 ? 0 : p > 100 ? 100 : p;
}

void setup()
{
  Serial.begin(115200);
  for (int r = 0; r < 5; ++r) pinMode(ROWS[r], INPUT);
  for (int c = 0; c < 14; ++c) pinMode(COLS[c], COLS[c] >= 34 ? INPUT : INPUT_PULLUP);
  pinMode(PIN_PAIR, INPUT_PULLUP);
  analogSetPinAttenuation(PIN_BATT, ADC_11db);
  bleBegin();
  Serial.println("[kbd] Tidbit Keyboard ready - pair with \"Tidbit Keyboard\"");
}

void loop()
{
  scan();
  report();
  static uint32_t pairAt = 0, battAt = 0;
  if (digitalRead(PIN_PAIR) == LOW) {
    if (!pairAt) pairAt = millis();
    else if (millis() - pairAt > 3000) { Serial.println("[kbd] forgetting pairings"); NimBLEDevice::deleteAllBonds(); delay(200); ESP.restart(); }
  } else pairAt = 0;
  if (millis() - battAt > 60000 || !battAt) { battAt = millis() | 1; s_hid->setBatteryLevel(batteryPct()); }
  delay(2);
}
