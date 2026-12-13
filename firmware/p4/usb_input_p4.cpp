// Tidbit 2: keyboards and mice in the board's USB-A socket (USB 2.0 host), in place of Tidbit's Bluetooth LE.
// A small HID "boot protocol" driver (every keyboard and mouse speaks it, wireless dongles too), the same as
// TidyOS Pro's on this board. It answers the same calls as ble_kbd.cpp, so the menu and the web page work as before.
#include <Arduino.h>
#include <vector>
#include <string.h>
#include "usb/usb_host.h"
#include "hw.h"

// the keys Tidbit understands (the same as with a Bluetooth keyboard)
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
static void repeatTask(void *)
{
  for (;;) {
    uint8_t u = s_repUsage;
    if (u && (int32_t)(millis() - s_repAt) >= 0) { s_repAt = millis() + 70; Key k = usageKey(u); if (k != K_NONE) pushKey(k); }
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

struct HidIf { uint8_t num = 0, ep = 0, proto = 0; uint16_t mps = 8; usb_transfer_t * xfer = nullptr; volatile bool busy = false;
               uint8_t prev[8] = { 0 }; uint8_t btn = 0; int accX = 0, accY = 0; };
struct HidDev { usb_device_handle_t dev = nullptr; uint8_t addr = 0; HidIf ifs[3]; int n = 0; volatile bool gone = false; };
static usb_host_client_handle_t s_client = nullptr;
static std::vector<HidDev *> s_devs;
static std::vector<uint8_t> s_newAddrs;

static void status(const char * s) { lockData(); strlcpy(S.btStatus, s, sizeof S.btStatus); unlockData(); }
static void recount()
{
  int k = 0, m = 0;
  for (auto d : s_devs) if (!d->gone) for (int i = 0; i < d->n; ++i) { if (d->ifs[i].proto == 1) ++k; else if (d->ifs[i].proto == 2) ++m; }
  lockData(); S.kbds = k; S.mice = m; unlockData();
  status(k || m ? "Plugged in and working" : "Plug a keyboard or mouse into the USB-A socket");
}

static void keyReport(HidIf & f, const uint8_t * r, int len)
{
  if (len < 8) return;
  for (int i = 2; i < 8; ++i) { uint8_t u = r[i]; if (u == 1) return; }        // too many keys at once
  for (int i = 2; i < 8; ++i) {                                              // let go
    uint8_t u = f.prev[i]; if (u < 4) continue;
    bool still = false; for (int j = 2; j < 8; ++j) if (r[j] == u) still = true;
    if (!still) pressUsage(u, false);
  }
  for (int i = 2; i < 8; ++i) {                                              // pressed
    uint8_t u = r[i]; if (u < 4) continue;
    bool was = false; for (int j = 2; j < 8; ++j) if (f.prev[j] == u) was = true;
    if (!was) pressUsage(u, true);
  }
  memcpy(f.prev, r, 8);
}
// a mouse: click = OK, right click = back, middle = space, the wheel and moving it = the arrows
static void mouseReport(HidIf & f, const uint8_t * r, int len)
{
  if (len < 3) return;
  uint8_t btn = r[0] & 7, pressed = btn & ~f.btn; f.btn = btn;
  int w = len >= 4 ? (int8_t)r[3] : 0;
  if (pressed & 1) pushKey(K_OK);
  if (pressed & 2) pushKey(K_BACK);
  if (pressed & 4) pushKey(K_SPACE);
  if (w > 0) pushKey(K_UP); else if (w < 0) pushKey(K_DOWN);
  f.accX += (int8_t)r[1]; f.accY += (int8_t)r[2];
  if (f.accX > 40) { pushKey(K_RIGHT); f.accX = f.accY = 0; }
  else if (f.accX < -40) { pushKey(K_LEFT); f.accX = f.accY = 0; }
  else if (f.accY > 40) { pushKey(K_DOWN); f.accX = f.accY = 0; }
  else if (f.accY < -40) { pushKey(K_UP); f.accX = f.accY = 0; }
}

static void intrDone(usb_transfer_t * t)
{
  HidDev * d = (HidDev *)t->context;
  HidIf * f = nullptr;
  for (int i = 0; i < d->n; ++i) if (d->ifs[i].xfer == t) f = &d->ifs[i];
  if (!f) return;
  if (t->status == USB_TRANSFER_STATUS_COMPLETED && !d->gone) {
    if (f->proto == 1) keyReport(*f, t->data_buffer, t->actual_num_bytes);
    else mouseReport(*f, t->data_buffer, t->actual_num_bytes);
  }
  if (!d->gone && (t->status == USB_TRANSFER_STATUS_COMPLETED || t->status == USB_TRANSFER_STATUS_TIMED_OUT)) {
    if (usb_host_transfer_submit(t) == ESP_OK) return;
  }
  f->busy = false;
}

static volatile bool s_ctrlDone = false;
static void ctrlDone(usb_transfer_t *) { s_ctrlDone = true; }
static void hidRequest(usb_device_handle_t dev, uint8_t req, uint16_t value, uint16_t intf)
{
  usb_transfer_t * t = nullptr;
  if (usb_host_transfer_alloc(64, 0, &t) != ESP_OK) return;
  usb_setup_packet_t * s = (usb_setup_packet_t *)t->data_buffer;
  s->bmRequestType = 0x21; s->bRequest = req; s->wValue = value; s->wIndex = intf; s->wLength = 0;
  t->num_bytes = sizeof(usb_setup_packet_t);
  t->device_handle = dev; t->bEndpointAddress = 0; t->callback = ctrlDone; t->context = nullptr;
  s_ctrlDone = false;
  if (usb_host_transfer_submit_control(s_client, t) == ESP_OK)
    for (int i = 0; i < 50 && !s_ctrlDone; ++i) usb_host_client_handle_events(s_client, pdMS_TO_TICKS(10));
  if (s_ctrlDone) usb_host_transfer_free(t);
}

static void openDevice(uint8_t addr)
{
  HidDev * d = new HidDev();
  d->addr = addr;
  if (usb_host_device_open(s_client, addr, &d->dev) != ESP_OK) { delete d; return; }
  const usb_config_desc_t * cfg = nullptr;
  if (usb_host_get_active_config_descriptor(d->dev, &cfg) != ESP_OK || !cfg) { usb_host_device_close(s_client, d->dev); delete d; return; }
  const uint8_t * p = (const uint8_t *)cfg;
  int total = cfg->wTotalLength, off = 0, curNum = -1, curProto = 0; bool curBoot = false;
  while (off + 2 <= total && d->n < 3) {
    int len = p[off], type = p[off + 1];
    if (len < 2) break;
    if (type == USB_B_DESCRIPTOR_TYPE_INTERFACE && len >= 9) {
      curNum = p[off + 2];
      curBoot = p[off + 5] == 3 && p[off + 6] == 1 && (p[off + 7] == 1 || p[off + 7] == 2) && p[off + 3] == 0;
      curProto = p[off + 7];
    } else if (type == USB_B_DESCRIPTOR_TYPE_ENDPOINT && len >= 7 && curBoot) {
      uint8_t ep = p[off + 2], attr = p[off + 3];
      uint16_t mps = p[off + 4] | p[off + 5] << 8;
      if ((ep & 0x80) && (attr & 3) == 3) {
        HidIf & f = d->ifs[d->n++];
        f.num = curNum; f.ep = ep; f.proto = curProto; f.mps = (mps & 0x7FF) ? (mps & 0x7FF) : 8;
        curBoot = false;
      }
    }
    off += len;
  }
  if (!d->n) { usb_host_device_close(s_client, d->dev); delete d; return; }
  for (int i = 0; i < d->n; ++i) {
    HidIf & f = d->ifs[i];
    if (usb_host_interface_claim(s_client, d->dev, f.num, 0) != ESP_OK) { f.proto = 0; continue; }
    hidRequest(d->dev, 0x0B, 0, f.num);                   // SET_PROTOCOL: boot
    if (f.proto == 1) hidRequest(d->dev, 0x0A, 0, f.num); // SET_IDLE: only report changes
    if (usb_host_transfer_alloc(f.mps < 8 ? 8 : f.mps, 0, &f.xfer) != ESP_OK) continue;
    f.xfer->device_handle = d->dev; f.xfer->bEndpointAddress = f.ep;
    f.xfer->callback = intrDone; f.xfer->context = d; f.xfer->num_bytes = f.mps;
    f.busy = usb_host_transfer_submit(f.xfer) == ESP_OK;
  }
  s_devs.push_back(d);
  recount();
  Serial.printf("[Tidbit 2] USB device %d: %d keyboard / mouse part(s)\n", addr, d->n);
}

static void clientEvent(const usb_host_client_event_msg_t * m, void *)
{
  if (m->event == USB_HOST_CLIENT_EVENT_NEW_DEV) s_newAddrs.push_back(m->new_dev.address);
  else if (m->event == USB_HOST_CLIENT_EVENT_DEV_GONE) {
    for (auto d : s_devs) if (d->dev == m->dev_gone.dev_hdl && !d->gone) {
      d->gone = true;
      for (int i = 0; i < d->n; ++i) if (d->ifs[i].xfer) { usb_host_endpoint_halt(d->dev, d->ifs[i].ep); usb_host_endpoint_flush(d->dev, d->ifs[i].ep); }
    }
    recount();
  }
}
static void usbLibTask(void *) { for (;;) { uint32_t flags = 0; usb_host_lib_handle_events(portMAX_DELAY, &flags); } }
static void usbClientTask(void *)
{
  usb_host_client_config_t cc = {};
  cc.is_synchronous = false; cc.max_num_event_msg = 8;
  cc.async.client_event_callback = clientEvent; cc.async.callback_arg = nullptr;
  if (usb_host_client_register(&cc, &s_client) != ESP_OK) { status("USB didn't start"); vTaskDelete(nullptr); return; }
  for (;;) {
    usb_host_client_handle_events(s_client, pdMS_TO_TICKS(50));
    while (!s_newAddrs.empty()) { uint8_t a = s_newAddrs.front(); s_newAddrs.erase(s_newAddrs.begin()); openDevice(a); }
    for (size_t i = 0; i < s_devs.size(); ++i) {              // unplugged: once its transfers have stopped, tidy up
      HidDev * d = s_devs[i];
      if (!d->gone) continue;
      bool busy = false;
      for (int k = 0; k < d->n; ++k) if (d->ifs[k].busy) busy = true;
      if (busy) continue;
      for (int k = 0; k < d->n; ++k) {
        if (d->ifs[k].xfer) usb_host_transfer_free(d->ifs[k].xfer);
        if (d->ifs[k].proto) usb_host_interface_release(s_client, d->dev, d->ifs[k].num);
      }
      usb_host_device_close(s_client, d->dev);
      delete d;
      s_devs.erase(s_devs.begin() + i); --i;
      recount();
    }
  }
}

// ---- the calls ble_kbd.cpp answers on Tidbit
void bleBegin()
{
  usb_host_config_t hc = {};
  hc.skip_phy_setup = false;
  hc.intr_flags = ESP_INTR_FLAG_LEVEL1;
  hc.peripheral_map = 0;                                   // the high-speed port (the USB-A socket)
  esp_err_t e = usb_host_install(&hc);
  if (e != ESP_OK) { Serial.printf("[Tidbit 2] USB host didn't start (%s)\n", esp_err_to_name(e)); status("USB didn't start"); return; }
  xTaskCreatePinnedToCore(usbLibTask, "usbhost", 4096, nullptr, 5, nullptr, 0);
  xTaskCreatePinnedToCore(usbClientTask, "usbhid", 5120, nullptr, 4, nullptr, 0);
  xTaskCreatePinnedToCore(repeatTask, "keyrep", 2048, nullptr, 3, nullptr, 1);
  status("Plug a keyboard or mouse into the USB-A socket");
}
void blePairScan(int) { recount(); }                       // nothing to pair: plugging in is enough
void blePairIndex(int) {}
void bleForget() {}
int bleFoundCount() { return 0; }
bool bleFoundGet(int, String &, String &, bool &, bool &, bool &) { return false; }
