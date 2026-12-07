// Tidbit Mouse: a one-button Bluetooth LE mouse, like the old ones, on an ESP32-C3 SuperMini with a
// PixArt PMW3610 optical sensor (no firmware upload needed). It pairs as "Tidbit Mouse".
//
// The big button is the left button (OK on Tidbit). An optional little button on the side is the right
// button (back on Tidbit). Hold the BOOT button 3 seconds to forget old pairings.
#include <Arduino.h>
#include <NimBLEDevice.h>
#include <NimBLEHIDDevice.h>
#include <HIDTypes.h>

// ---- pins (ESP32-C3 SuperMini)
static const int PIN_SCLK = 4, PIN_SDIO = 6, PIN_NCS = 7;   // PMW3610: SCLK, SDIO, NCS (and VDD 3V3, GND)
static const int PIN_BTN = 10;                              // the big button (to GND)
static const int PIN_BTN2 = 20;                             // optional side button (to GND)
static const int PIN_BATT = 3;                              // battery + -> 100k -> 3 -> 100k -> GND
static const int PIN_PAIR = 9;                              // the BOOT button

// ---- how the sensor sits in the shell (change these if the pointer moves the wrong way)
static const bool SWAP_XY = false, INVERT_X = false, INVERT_Y = true;
static const int CPI = 800;                                 // 200-3200

// ================================================================ PMW3610 over 3-wire SPI (bit-banged, mode 3)
static void sdioOut() { pinMode(PIN_SDIO, OUTPUT); }
static void sdioIn() { pinMode(PIN_SDIO, INPUT); }
static void sendByte(uint8_t b)
{
  sdioOut();
  for (int i = 7; i >= 0; --i) {
    digitalWrite(PIN_SCLK, LOW);
    digitalWrite(PIN_SDIO, (b >> i) & 1);
    delayMicroseconds(1);
    digitalWrite(PIN_SCLK, HIGH);
    delayMicroseconds(1);
  }
}
static uint8_t readByte()
{
  sdioIn();
  uint8_t b = 0;
  for (int i = 7; i >= 0; --i) {
    digitalWrite(PIN_SCLK, LOW);
    delayMicroseconds(1);
    digitalWrite(PIN_SCLK, HIGH);
    b |= (digitalRead(PIN_SDIO) ? 1 : 0) << i;
    delayMicroseconds(1);
  }
  return b;
}
static void rawWrite(uint8_t reg, uint8_t val)
{
  digitalWrite(PIN_NCS, LOW); delayMicroseconds(2);
  sendByte(reg | 0x80); sendByte(val);
  delayMicroseconds(20);
  digitalWrite(PIN_NCS, HIGH); delayMicroseconds(40);
}
static void readMany(uint8_t reg, uint8_t * out, int n)
{
  digitalWrite(PIN_NCS, LOW); delayMicroseconds(2);
  sendByte(reg & 0x7F);
  delayMicroseconds(10);                                   // address-to-data delay
  for (int i = 0; i < n; ++i) out[i] = readByte();
  digitalWrite(PIN_NCS, HIGH); delayMicroseconds(20);
}
static uint8_t readReg(uint8_t reg) { uint8_t v; readMany(reg, &v, 1); return v; }
// most registers need the SPI clock switched on around the write (as the open-source ZMK driver does)
static void write(uint8_t reg, uint8_t val)
{
  rawWrite(0x41, 0xBA); delayMicroseconds(300);
  rawWrite(reg, val);
  rawWrite(0x41, 0xB5);
}
static bool sensorBegin()
{
  digitalWrite(PIN_NCS, HIGH); digitalWrite(PIN_SCLK, HIGH);
  delay(5);
  rawWrite(0x3A, 0x5A);                                    // power-up reset
  delay(60);
  write(0x2D, 0x00);                                       // clear the observation register
  delay(80);
  uint8_t ob = readReg(0x2D), id = readReg(0x00);
  Serial.printf("[mouse] PMW3610 id 0x%02X (want 0x3E), observation 0x%02X\n", id, ob);
  for (uint8_t r = 0x02; r <= 0x05; ++r) readReg(r);      // clear the motion registers
  uint8_t res = (uint8_t)((CPI / 200) & 0x1F) | (SWAP_XY ? 0x80 : 0) | (INVERT_X ? 0x40 : 0) | (INVERT_Y ? 0x20 : 0);
  rawWrite(0x41, 0xBA); delayMicroseconds(300);
  rawWrite(0x7F, 0xFF); rawWrite(0x85, res); rawWrite(0x7F, 0x00);
  rawWrite(0x41, 0xB5);
  return id == 0x3E;
}
static int16_t s12(int v) { return (int16_t)((v & 0x800) ? (v | 0xF000) : v); }

// ================================================================ Bluetooth HID mouse
static const uint8_t REPORT_MAP[] = {
  USAGE_PAGE(1), 0x01, USAGE(1), 0x02, COLLECTION(1), 0x01, REPORT_ID(1), 0x01,
  USAGE(1), 0x01, COLLECTION(1), 0x00,
  USAGE_PAGE(1), 0x09, USAGE_MINIMUM(1), 0x01, USAGE_MAXIMUM(1), 0x03, LOGICAL_MINIMUM(1), 0x00, LOGICAL_MAXIMUM(1), 0x01,
  REPORT_COUNT(1), 0x03, REPORT_SIZE(1), 0x01, HIDINPUT(1), 0x02,
  REPORT_COUNT(1), 0x01, REPORT_SIZE(1), 0x05, HIDINPUT(1), 0x01,
  USAGE_PAGE(1), 0x01, USAGE(1), 0x30, USAGE(1), 0x31, USAGE(1), 0x38, LOGICAL_MINIMUM(1), 0x81, LOGICAL_MAXIMUM(1), 0x7F,
  REPORT_SIZE(1), 0x08, REPORT_COUNT(1), 0x03, HIDINPUT(1), 0x06,
  END_COLLECTION(0), END_COLLECTION(0)
};
static NimBLEHIDDevice * s_hid;
static NimBLECharacteristic * s_input;
static volatile bool s_connected = false;
class ServerCB : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer *) override { s_connected = true; Serial.println("[mouse] connected"); }
  void onDisconnect(NimBLEServer *) override { s_connected = false; Serial.println("[mouse] disconnected"); NimBLEDevice::startAdvertising(); }
};
static ServerCB s_cb;
static void bleBegin()
{
  NimBLEDevice::init("Tidbit Mouse");
  NimBLEDevice::setSecurityAuth(true, false, true);
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_NO_INPUT_OUTPUT);
  NimBLEServer * srv = NimBLEDevice::createServer();
  srv->setCallbacks(&s_cb);
  s_hid = new NimBLEHIDDevice(srv);
  s_input = s_hid->inputReport(1);
  s_hid->manufacturer()->setValue("Tidbit Computer Co.");
  s_hid->pnp(0x02, 0x303A, 0x7DB2, 0x0100);
  s_hid->hidInfo(0x00, 0x01);
  s_hid->reportMap((uint8_t *)REPORT_MAP, sizeof(REPORT_MAP));
  s_hid->startServices();
  s_hid->setBatteryLevel(100);
  NimBLEAdvertising * adv = NimBLEDevice::getAdvertising();
  adv->setAppearance(0x03C2);                                    // a mouse
  adv->addServiceUUID(s_hid->hidService()->getUUID());
  adv->setScanResponse(true);
  adv->start();
}
static void send(uint8_t btn, int dx, int dy)
{
  if (!s_connected) return;
  while (dx || dy) {                                             // big moves in several reports
    int8_t x = (int8_t)constrain(dx, -127, 127), y = (int8_t)constrain(dy, -127, 127);
    uint8_t r[4] = { btn, (uint8_t)x, (uint8_t)y, 0 };
    s_input->setValue(r, 4); s_input->notify();
    dx -= x; dy -= y;
  }
}

static int batteryPct()
{
  uint32_t mv = 0;
  for (int i = 0; i < 8; ++i) mv += analogReadMilliVolts(PIN_BATT);
  mv = mv / 8 * 2;
  if (mv < 2500) return 100;
  int p = (int)(mv - 3300) * 100 / 900;
  return p < 0 ? 0 : p > 100 ? 100 : p;
}

static bool s_sensor = false;
void setup()
{
  Serial.begin(115200);
  pinMode(PIN_NCS, OUTPUT); pinMode(PIN_SCLK, OUTPUT); sdioIn();
  pinMode(PIN_BTN, INPUT_PULLUP); pinMode(PIN_BTN2, INPUT_PULLUP); pinMode(PIN_PAIR, INPUT_PULLUP);
  analogSetPinAttenuation(PIN_BATT, ADC_11db);
  s_sensor = sensorBegin();
  if (!s_sensor) Serial.println("[mouse] no PMW3610 found: check SCLK 4, SDIO 6, NCS 7, 3V3 and GND");
  bleBegin();
}

void loop()
{
  static uint8_t lastBtn = 0; static uint32_t lastSend = 0, pairAt = 0, battAt = 0;
  uint8_t btn = (digitalRead(PIN_BTN) == LOW ? 1 : 0) | (digitalRead(PIN_BTN2) == LOW ? 2 : 0);
  int dx = 0, dy = 0;
  if (s_sensor) {
    uint8_t b[7];
    readMany(0x12, b, 7);                                        // motion burst
    if (b[0] & 0x80) { dx = s12(b[1] | ((b[3] & 0xF0) << 4)); dy = s12(b[2] | ((b[3] & 0x0F) << 8)); }
  }
  if (btn != lastBtn || dx || dy) { send(btn, dx, dy); if (!dx && !dy) { uint8_t r[4] = { btn, 0, 0, 0 }; if (s_connected) { s_input->setValue(r, 4); s_input->notify(); } } lastBtn = btn; lastSend = millis(); }
  if (digitalRead(PIN_PAIR) == LOW) { if (!pairAt) pairAt = millis(); else if (millis() - pairAt > 3000) { NimBLEDevice::deleteAllBonds(); delay(200); ESP.restart(); } }
  else pairAt = 0;
  if (!battAt || millis() - battAt > 60000) { battAt = millis() | 1; s_hid->setBatteryLevel(batteryPct()); }
  (void)lastSend;
  delay(8);                                                      // about 125 reports a second
}
