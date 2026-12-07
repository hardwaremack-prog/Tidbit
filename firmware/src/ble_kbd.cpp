// Bluetooth keyboards and mice (Bluetooth LE, through NimBLE), taken from TidyOS's input code:
// the same HID report parser, "Just Works" pairing and reconnecting. Here the keys become Tidbit keys,
// and a mouse works too: move left / right, scroll up / down, click = OK, right-click = back.
#include <Arduino.h>
#include <NimBLEDevice.h>
#include <mutex>
#include <vector>
#include "hw.h"

// ============================================================ HID report descriptor parsing (as TidyOS)
struct KbdFmt { bool valid = false, hasMod = false; uint16_t modOff = 0, keysOff = 0; uint8_t keysSize = 0, keysCount = 0;
                bool bitmap = false; uint16_t bmOff = 0, bmMin = 0, bmCount = 0; };
struct MouseFmt { bool valid = false, hasBtn = false; uint16_t btnOff = 0; uint8_t btnCount = 0;
                  uint16_t xOff = 0, yOff = 0, wOff = 0; uint8_t xSize = 0, ySize = 0, wSize = 0; bool hasWheel = false; };
struct ReportFmt { uint8_t id = 0; KbdFmt kb; MouseFmt ms; };
struct HidLayout {
  ReportFmt r[10]; int n = 0;
  ReportFmt * get(uint8_t id, bool create) {
    for (int i = 0; i < n; ++i) if (r[i].id == id) return &r[i];
    if (!create || n >= 10) return nullptr;
    r[n].id = id; return &r[n++];
  }
};

static void hidParse(const uint8_t * d, size_t len, HidLayout & L)
{
  struct Glob { uint16_t page; uint32_t rsize, rcount; uint8_t rid; };
  Glob gl = { 0, 0, 0, 0 }; Glob stack[4]; int sp = 0;
  uint32_t usages[24]; int nus = 0; uint32_t umin = 0, umax = 0; bool range = false;
  static uint16_t bitpos[256]; memset(bitpos, 0, sizeof bitpos);
  size_t i = 0;
  while (i < len) {
    uint8_t p = d[i++];
    if (p == 0xFE) { if (i + 1 >= len) break; i += 2 + d[i]; continue; }
    int sz = p & 3; if (sz == 3) sz = 4;
    if (i + sz > len) break;
    uint32_t v = 0; for (int k = 0; k < sz; ++k) v |= (uint32_t)d[i + k] << (8 * k);
    i += sz;
    uint8_t type = (p >> 2) & 3, tag = p >> 4;
    if (type == 1) {
      switch (tag) { case 0: gl.page = v; break; case 7: gl.rsize = v; break; case 8: gl.rid = v; break; case 9: gl.rcount = v; break;
                     case 10: if (sp < 4) stack[sp++] = gl; break; case 11: if (sp > 0) gl = stack[--sp]; break; default: break; }
    } else if (type == 2) {
      switch (tag) { case 0: if (nus < 24) usages[nus++] = (sz == 4) ? v : (((uint32_t)gl.page << 16) | v); break;
                     case 1: umin = v; range = true; break; case 2: umax = v; break; default: break; }
    } else if (type == 0) {
      if (tag == 8) {
        uint16_t off = bitpos[gl.rid]; bool isConst = v & 1, isVar = v & 2;
        if (!isConst && gl.rsize > 0) {
          ReportFmt * R = L.get(gl.rid, true);
          if (R) {
            uint32_t first = range ? umin : (nus ? (usages[0] & 0xFFFF) : 0);
            uint16_t page = (!range && nus && (usages[0] >> 16)) ? (usages[0] >> 16) : gl.page;
            if (page == 0x07) {
              if (isVar) {
                if (first == 0xE0 && gl.rsize == 1 && gl.rcount <= 8) { R->kb.hasMod = true; R->kb.modOff = off; R->kb.valid = true; }
                else if (gl.rsize == 1 && gl.rcount > 8) { R->kb.bitmap = true; R->kb.bmOff = off; R->kb.bmMin = first; R->kb.bmCount = gl.rcount; R->kb.valid = true; }
              } else { R->kb.keysOff = off; R->kb.keysSize = gl.rsize; R->kb.keysCount = gl.rcount; R->kb.valid = true; }
            } else if (page == 0x09 && isVar) {
              if (!R->ms.hasBtn) { R->ms.hasBtn = true; R->ms.btnOff = off; R->ms.btnCount = gl.rcount; }
            } else if (page == 0x01 && isVar) {
              for (uint32_t j = 0; j < gl.rcount; ++j) {
                uint32_t u = range ? (umin + j) : (nus ? (usages[j < (uint32_t)nus ? j : nus - 1] & 0xFFFF) : 0);
                uint16_t fo = off + j * gl.rsize;
                if (u == 0x30) { R->ms.xOff = fo; R->ms.xSize = gl.rsize; R->ms.valid = true; }
                else if (u == 0x31) { R->ms.yOff = fo; R->ms.ySize = gl.rsize; R->ms.valid = true; }
                else if (u == 0x38) { R->ms.wOff = fo; R->ms.wSize = gl.rsize; R->ms.hasWheel = true; }
              }
            }
          }
        }
        bitpos[gl.rid] += gl.rsize * gl.rcount;
      }
      nus = 0; range = false; umin = umax = 0;
    }
  }
  (void)umax;
}

static int32_t getBits(const uint8_t * d, size_t len, uint32_t off, uint8_t size, bool sgn)
{
  uint32_t v = 0;
  for (int b = 0; b < size && b < 32; ++b) { uint32_t bit = off + b; if ((bit >> 3) >= len) break; if ((d[bit >> 3] >> (bit & 7)) & 1) v |= 1u << b; }
  if (sgn && size > 0 && size < 32 && ((v >> (size - 1)) & 1)) v |= ~0u << size;
  return (int32_t)v;
}

// ============================================================ keys -> Tidbit keys (with repeat for the arrows)
static Key usageKey(uint8_t u)
{
  switch (u) {
    case 0x4F: case 0x07: return K_RIGHT;      // Right, D
    case 0x50: case 0x04: return K_LEFT;       // Left, A
    case 0x51: case 0x16: return K_DOWN;       // Down, S
    case 0x52: case 0x1A: return K_UP;         // Up, W
    case 0x28: case 0x58: return K_OK;         // Enter
    case 0x29: case 0x2A: return K_BACK;       // Esc, Backspace
    case 0x2C: return K_SPACE;
    case 0x2B: return K_FLIP;                  // Tab
    case 0x10: return K_MENU;                  // M
    case 0x3F: return K_F6;
    case 0x40: return K_F7;
    case 0x41: return K_F8;
    case 0x42: return K_F9;
    case 0x2E: case 0x57: return K_VOLUP;      // = / + , keypad +
    case 0x2D: case 0x56: return K_VOLDN;      // - , keypad -
    case 0x15: return K_RESET;                 // R
    case 0x0F: return K_LAP;                   // L
    default: return K_NONE;
  }
}
static volatile uint8_t s_repUsage = 0;
static volatile uint32_t s_repAt = 0;
static void pressUsage(uint8_t u, bool down)
{
  Key k = usageKey(u);
  if (k == K_NONE) return;
  if (down) {
    pushKey(k);
    if (k == K_LEFT || k == K_RIGHT || k == K_UP || k == K_DOWN) { s_repUsage = u; s_repAt = millis() + 350; }
  } else if (s_repUsage == u) s_repUsage = 0;
}

// ============================================================ connections
struct Conn {
  NimBLEClient * client = nullptr; HidLayout layout; bool kbd = false, mouse = false;
  uint8_t keys[16] = { 0 }; int nkeys = 0; uint8_t mods = 0, btn = 0; int accX = 0, accY = 0;
  volatile bool dead = false; std::string name;
};
static std::vector<Conn *> s_conns;
static std::mutex s_lock;
struct Found { NimBLEAddress addr; std::string name; bool kbd, mouse, bonded; };
static std::vector<Found> s_found;
static volatile bool s_pairMode = false, s_scanning = false, s_havePending = false;
static volatile int s_pendingIdx = -1;
static NimBLEAddress s_pendingAddr;
static int64_t s_lastScanEndUS = 0;
static uint32_t s_pairUntil = 0;

static void status(const std::string & s) { lockData(); strlcpy(S.btStatus, s.c_str(), sizeof S.btStatus); unlockData(); }
static int countKind(bool kbd) { std::lock_guard<std::mutex> lk(s_lock); int n = 0; for (auto c : s_conns) if (!c->dead && (kbd ? c->kbd : c->mouse)) ++n; return n; }
static void counts() { int k = countKind(true), m = countKind(false); lockData(); S.kbds = k; S.mice = m; unlockData(); }
// brand-new devices are taken on their own only while pairing (or when there's no keyboard at all yet)
static bool autoAcceptNew() { return (s_pairUntil && (int32_t)(s_pairUntil - millis()) > 0) || countKind(true) == 0; }
static bool knownName(const std::string & n)
{
  if (n.empty()) return false;
  String names = ";" + gSet.btNames + ";";
  return names.indexOf(String(";") + n.c_str() + ";") >= 0;
}
static void rememberName(const std::string & n)
{
  if (n.empty() || knownName(n)) return;
  if (gSet.btNames.length()) gSet.btNames += ";";
  gSet.btNames += n.c_str();
  settingsSave();
}
static bool isConnectedTo(const NimBLEAddress & a)
{
  std::lock_guard<std::mutex> lk(s_lock);
  for (auto c : s_conns) if (!c->dead && c->client && c->client->getPeerAddress() == a) return true;
  return false;
}

static void handleKeyboard(Conn * c, const uint8_t * d, size_t len, const KbdFmt & f)
{
  uint8_t keys[16]; int n = 0;
  if (f.bitmap) for (uint16_t i = 0; i < f.bmCount && n < 16; ++i) if (getBits(d, len, f.bmOff + i, 1, false)) { uint16_t u = f.bmMin + i; if (u >= 4 && u < 0xE0) keys[n++] = u; }
  for (int i = 0; i < f.keysCount && n < 16; ++i) {
    uint32_t u = getBits(d, len, f.keysOff + i * f.keysSize, f.keysSize, false);
    if (u == 1) return;
    if (u >= 4 && u < 0xE0) keys[n++] = (uint8_t)u;
  }
  c->mods = f.hasMod ? (uint8_t)getBits(d, len, f.modOff, 8, false) : 0;
  for (int i = 0; i < c->nkeys; ++i) { bool still = false; for (int j = 0; j < n; ++j) if (keys[j] == c->keys[i]) still = true; if (!still) pressUsage(c->keys[i], false); }
  for (int j = 0; j < n; ++j) { bool was = false; for (int i = 0; i < c->nkeys; ++i) if (keys[j] == c->keys[i]) was = true; if (!was) pressUsage(keys[j], true); }
  memcpy(c->keys, keys, n); c->nkeys = n;
}
static void handleMouse(Conn * c, const uint8_t * d, size_t len, const MouseFmt & f)
{
  uint8_t btn = f.hasBtn ? (uint8_t)getBits(d, len, f.btnOff, f.btnCount > 8 ? 8 : f.btnCount, false) : 0;
  int dx = getBits(d, len, f.xOff, f.xSize, true), dy = getBits(d, len, f.yOff, f.ySize, true);
  int w = f.hasWheel ? getBits(d, len, f.wOff, f.wSize, true) : 0;
  uint8_t pressed = btn & ~c->btn; c->btn = btn;
  if (pressed & 1) pushKey(K_OK);
  if (pressed & 2) pushKey(K_BACK);
  if (pressed & 4) pushKey(K_SPACE);
  if (w > 0) pushKey(K_UP); else if (w < 0) pushKey(K_DOWN);
  c->accX += dx; c->accY += dy;
  if (c->accX > 40) { pushKey(K_RIGHT); c->accX = 0; c->accY = 0; }
  else if (c->accX < -40) { pushKey(K_LEFT); c->accX = 0; c->accY = 0; }
  else if (c->accY > 40) { pushKey(K_DOWN); c->accY = 0; c->accX = 0; }
  else if (c->accY < -40) { pushKey(K_UP); c->accY = 0; c->accX = 0; }
}
static void onReport(Conn * c, uint8_t rid, uint8_t * d, size_t len, int bootKind)
{
  if (bootKind == 1) { KbdFmt f; f.valid = true; f.hasMod = true; f.modOff = 0; f.keysOff = 16; f.keysSize = 8; f.keysCount = 6; handleKeyboard(c, d, len, f); return; }
  if (bootKind == 2) { MouseFmt f; f.hasBtn = true; f.btnCount = 3; f.xOff = 8; f.xSize = 8; f.yOff = 16; f.ySize = 8; f.hasWheel = len >= 4; f.wOff = 24; f.wSize = 8; handleMouse(c, d, len, f); return; }
  ReportFmt * R = c->layout.get(rid, false);
  if (!R && c->layout.n == 1) R = &c->layout.r[0];
  if (R) { if (R->kb.valid) { handleKeyboard(c, d, len, R->kb); return; } if (R->ms.valid) { handleMouse(c, d, len, R->ms); return; } return; }
  if (len == 8 && d[1] == 0) onReport(c, rid, d, len, 1);
  else if (len >= 3 && len <= 5) onReport(c, rid, d, len, 2);
}

class ClientCB : public NimBLEClientCallbacks {
  void onDisconnect(NimBLEClient * client) override { std::lock_guard<std::mutex> lk(s_lock); for (auto c : s_conns) if (c->client == client) c->dead = true; }
  bool onConnParamsUpdateRequest(NimBLEClient *, const ble_gap_upd_params *) override { return true; }
};
static ClientCB s_clientCB;

static void connectTo(NimBLEAddress addr, std::string name)
{
  status("Connecting to " + (name.empty() ? addr.toString() : name) + "...");
  NimBLEClient * cl = NimBLEDevice::createClient();
  if (!cl) { status("Too many Bluetooth devices"); return; }
  cl->setClientCallbacks(&s_clientCB, false);
  cl->setConnectionParams(6, 12, 0, 400);
  cl->setConnectTimeout(8);
  if (!cl->connect(addr)) { NimBLEDevice::deleteClient(cl); status("Couldn't connect - in pairing mode?"); return; }
  cl->secureConnection();
  NimBLERemoteService * svc = cl->getService(NimBLEUUID((uint16_t)0x1812));
  if (!svc) { cl->disconnect(); NimBLEDevice::deleteClient(cl); status("That's not a keyboard or mouse"); return; }
  Conn * c = new Conn; c->client = cl; c->name = name;
  NimBLERemoteCharacteristic * rmap = svc->getCharacteristic(NimBLEUUID((uint16_t)0x2A4B));
  if (rmap) { NimBLEAttValue v = rmap->readValue(); if (v.length()) hidParse(v.data(), v.length(), c->layout); }
  bool any = false;
  auto chars = svc->getCharacteristics(true);
  if (chars) for (auto ch : *chars) {
    if (!(ch->getUUID() == NimBLEUUID((uint16_t)0x2A4D)) || !ch->canNotify()) continue;
    uint8_t rid = 0, rtype = 1;
    NimBLERemoteDescriptor * ref = ch->getDescriptor(NimBLEUUID((uint16_t)0x2908));
    if (ref) { NimBLEAttValue dv = ref->readValue(); if (dv.length() >= 2) { rid = dv.data()[0]; rtype = dv.data()[1]; } }
    if (rtype != 1) continue;
    ReportFmt * R = c->layout.get(rid, false);
    if (!R && c->layout.n == 1) R = &c->layout.r[0];
    if (R && !R->kb.valid && !R->ms.valid) continue;
    if (R && R->kb.valid) c->kbd = true;
    if (R && R->ms.valid) c->mouse = true;
    if (ch->subscribe(true, [c, rid](NimBLERemoteCharacteristic *, uint8_t * d, size_t l, bool) { onReport(c, rid, d, l, 0); }, true)) any = true;
  }
  if (!any) {
    NimBLERemoteCharacteristic * pm = svc->getCharacteristic(NimBLEUUID((uint16_t)0x2A4E));
    if (pm) { uint8_t zero = 0; pm->writeValue(&zero, 1, false); }
    NimBLERemoteCharacteristic * bk = svc->getCharacteristic(NimBLEUUID((uint16_t)0x2A22));
    NimBLERemoteCharacteristic * bm = svc->getCharacteristic(NimBLEUUID((uint16_t)0x2A33));
    if (bk && bk->canNotify() && bk->subscribe(true, [c](NimBLERemoteCharacteristic *, uint8_t * d, size_t l, bool) { onReport(c, 0, d, l, 1); }, true)) { any = true; c->kbd = true; }
    if (bm && bm->canNotify() && bm->subscribe(true, [c](NimBLERemoteCharacteristic *, uint8_t * d, size_t l, bool) { onReport(c, 0, d, l, 2); }, true)) { any = true; c->mouse = true; }
  }
  if (!any) { cl->disconnect(); NimBLEDevice::deleteClient(cl); delete c; status("Connected, but it sends no keys"); return; }
  if (!c->kbd && !c->mouse) c->kbd = true;
  { std::lock_guard<std::mutex> lk(s_lock); s_conns.push_back(c); }
  rememberName(name);
  s_pairUntil = 0;
  status("Paired: " + (name.empty() ? std::string(c->kbd ? "keyboard" : "mouse") : name));
  counts();
  audioSfx(SND_START);
}

class ScanCB : public NimBLEAdvertisedDeviceCallbacks {
  void onResult(NimBLEAdvertisedDevice * dev) override {
    bool hidSvc = dev->isAdvertisingService(NimBLEUUID((uint16_t)0x1812));
    uint16_t ap = dev->haveAppearance() ? dev->getAppearance() : 0;
    bool hidAp = ap >= 0x03C0 && ap <= 0x03CF;
    NimBLEAddress a = dev->getAddress();
    bool bonded = NimBLEDevice::isBonded(a);
    std::string name = dev->haveName() ? dev->getName() : std::string();
    if (!hidSvc && !hidAp && !bonded) return;
    bool kbd = ap == 0x03C1 || name.find("eyboard") != std::string::npos || name.find("Keys") != std::string::npos;
    bool mouse = ap == 0x03C2 || name.find("ouse") != std::string::npos;
    {
      std::lock_guard<std::mutex> lk(s_lock);
      bool found = false;
      for (auto & f : s_found) if (f.addr == a) { if (!name.empty()) f.name = name; found = true; }
      if (!found && s_found.size() < 16) s_found.push_back({ a, name, kbd, mouse, bonded });
    }
    bool want = bonded || knownName(name) || ((hidSvc || hidAp) && autoAcceptNew());
    if (!s_havePending && want && !isConnectedTo(a)) { s_pendingAddr = a; s_havePending = true; NimBLEDevice::getScan()->stop(); }
  }
};
static ScanCB s_scanCB;
static void scanEnded(NimBLEScanResults)
{
  s_scanning = false; s_pairMode = false; s_lastScanEndUS = esp_timer_get_time();
  lockData(); S.btScanning = false; unlockData();
}
static void startScan(int seconds, bool pair)
{
  NimBLEScan * sc = NimBLEDevice::getScan();
  if (sc->isScanning()) sc->stop();
  sc->clearResults();
  s_pairMode = pair; s_scanning = true;
  if (pair) { lockData(); S.btScanning = true; unlockData(); }
  if (!sc->start(seconds, scanEnded, false)) { s_scanning = false; s_pairMode = false; lockData(); S.btScanning = false; unlockData(); }
}

static void cleanupDead()
{
  std::vector<Conn *> dead;
  { std::lock_guard<std::mutex> lk(s_lock); for (auto it = s_conns.begin(); it != s_conns.end();) { if ((*it)->dead) { dead.push_back(*it); it = s_conns.erase(it); } else ++it; } }
  for (auto c : dead) {
    s_repUsage = 0;
    NimBLEDevice::deleteClient(c->client);
    status("Disconnected: " + (c->name.empty() ? std::string("device") : c->name));
    delete c;
  }
  if (!dead.empty()) counts();
}
static int knownDevices()
{
  int names = 0;
  if (gSet.btNames.length()) { names = 1; for (int i = 0; i < (int)gSet.btNames.length(); ++i) if (gSet.btNames[i] == ';') ++names; }
  int b = NimBLEDevice::getNumBonds();
  return names > b ? names : b;
}

static void bleTask(void *)
{
  vTaskDelay(pdMS_TO_TICKS(2500));
  for (;;) {
    cleanupDead();
    if (s_pendingIdx >= 0) {
      int idx = s_pendingIdx; s_pendingIdx = -1;
      NimBLEAddress a; std::string n; bool ok = false;
      { std::lock_guard<std::mutex> lk(s_lock); if (idx < (int)s_found.size()) { a = s_found[idx].addr; n = s_found[idx].name; ok = true; } }
      if (ok && !isConnectedTo(a)) { NimBLEDevice::getScan()->stop(); connectTo(a, n); }
    }
    if (s_havePending) {
      NimBLEAddress a = s_pendingAddr; std::string n;
      { std::lock_guard<std::mutex> lk(s_lock); for (auto & f : s_found) if (f.addr == a) n = f.name; }
      s_havePending = false;
      vTaskDelay(pdMS_TO_TICKS(150));
      if (!isConnectedTo(a)) connectTo(a, n);
    }
    int connected; { std::lock_guard<std::mutex> lk(s_lock); connected = s_conns.size(); }
    // look again now and then for the ones we know (they come back after being switched off)
    if (!s_scanning && connected < knownDevices() && connected < 3 && esp_timer_get_time() - s_lastScanEndUS > 8000000LL) startScan(4, false);
    vTaskDelay(pdMS_TO_TICKS(200));
  }
}
static void repeatTask(void *)
{
  for (;;) {
    uint8_t u = s_repUsage;
    if (u && (int32_t)(millis() - s_repAt) >= 0) { s_repAt = millis() + 70; Key k = usageKey(u); if (k != K_NONE) pushKey(k); }
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

void bleBegin()
{
  NimBLEDevice::init("Tidbit");
  NimBLEDevice::setSecurityAuth(true, false, true);
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_NO_INPUT_OUTPUT);
  NimBLEScan * sc = NimBLEDevice::getScan();
  sc->setAdvertisedDeviceCallbacks(&s_scanCB, true);
  sc->setActiveScan(true);
  sc->setInterval(100);
  sc->setWindow(60);
  status(knownDevices() ? "Looking for your keyboard..." : "No keyboard paired yet");
  xTaskCreatePinnedToCore(bleTask, "ble", 6144, nullptr, 3, nullptr, 0);
  xTaskCreatePinnedToCore(repeatTask, "keyrep", 2048, nullptr, 3, nullptr, 1);
}
void blePairScan(int seconds)
{
  { std::lock_guard<std::mutex> lk(s_lock); s_found.clear(); }
  s_pairUntil = millis() + seconds * 1000;
  status("Looking for keyboards and mice...");
  startScan(seconds, true);
}
void blePairIndex(int i) { s_pendingIdx = i; }
void bleForget()
{
  { std::lock_guard<std::mutex> lk(s_lock); for (auto c : s_conns) if (c->client) c->client->disconnect(); }
  NimBLEDevice::deleteAllBonds();
  gSet.btNames = ""; settingsSave();
  status("Forgot all keyboards and mice");
}
int bleFoundCount() { std::lock_guard<std::mutex> lk(s_lock); return s_found.size(); }
bool bleFoundGet(int i, String & name, String & addr, bool & kbd, bool & mouse, bool & bonded)
{
  std::lock_guard<std::mutex> lk(s_lock);
  if (i < 0 || i >= (int)s_found.size()) return false;
  auto & f = s_found[i];
  name = f.name.empty() ? String(f.addr.toString().c_str()) : String(f.name.c_str());
  addr = f.addr.toString().c_str(); kbd = f.kbd; mouse = f.mouse; bonded = f.bonded;
  return true;
}
