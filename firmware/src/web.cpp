// Tidbit's web page (join the Tidbit-XXXX hotspot and open 10.1.1.250, or tidbit-xxxx.local at home):
// Files on the SD card at the top, then the live screen with its buttons, music, Bluetooth pairing,
// Wi-Fi, settings and updates. The page itself is web/index.html, packed into web_page.h.
#include <Arduino.h>
#include <WebServer.h>
#include <DNSServer.h>
#include "sdfs.h"
#include <Update.h>
#include <WiFi.h>
#include "hw.h"
#include "web_page.h"

static WebServer srv(80);
static DNSServer dns;
static File s_up;
static String s_upErr;

static String jsonEsc(const String & in)
{
  String o; o.reserve(in.length() + 8);
  for (size_t i = 0; i < in.length(); ++i) {
    char c = in[i];
    if (c == '"' || c == '\\') { o += '\\'; o += c; }
    else if ((uint8_t)c < 0x20) { char b[8]; snprintf(b, sizeof b, "\\u%04x", c); o += b; }
    else o += c;
  }
  return o;
}
// a path on the card: always starts with '/', no '..'
static String cleanPath(String p)
{
  p.trim();
  if (!p.startsWith("/")) p = "/" + p;
  while (p.indexOf("..") >= 0) p.replace("..", "");
  while (p.indexOf("//") >= 0) p.replace("//", "/");
  if (p.length() > 1 && p.endsWith("/")) p.remove(p.length() - 1);
  return p;
}
static void ok(const String & msg = "ok") { srv.send(200, "application/json", "{\"ok\":true,\"msg\":\"" + jsonEsc(msg) + "\"}"); }
static void fail(const String & msg, int code = 400) { srv.send(code, "application/json", "{\"ok\":false,\"msg\":\"" + jsonEsc(msg) + "\"}"); }

static void page()
{
  srv.sendHeader("Content-Encoding", "gzip");
  srv.sendHeader("Cache-Control", "no-cache");
  srv.send_P(200, "text/html", (const char *)WEB_PAGE_GZ, WEB_PAGE_GZ_LEN);
}

// ---------------------------------------------------------------- files
static void apiLs()
{
  String dir = cleanPath(srv.arg("path"));
  lockSD();
  if (!S.sd) { unlockSD(); fail("No SD card in the slot"); return; }
  File d = SD.open(dir);
  if (!d || !d.isDirectory()) { if (d) d.close(); unlockSD(); fail("No such folder"); return; }
  String j = "{\"ok\":true,\"path\":\"" + jsonEsc(dir) + "\",\"total\":" + String((double)S.sdTotal, 0) + ",\"used\":" + String((double)S.sdUsed, 0) + ",\"items\":[";
  bool first = true; int n = 0;
  for (File f = d.openNextFile(); f && n < 400; f = d.openNextFile(), ++n) {
    String name = f.name(); int sl = name.lastIndexOf('/'); if (sl >= 0) name = name.substring(sl + 1);
    if (!first) j += ",";
    first = false;
    j += "{\"n\":\"" + jsonEsc(name) + "\",\"d\":" + (f.isDirectory() ? "true" : "false") + ",\"s\":" + String((uint32_t)f.size()) + ",\"t\":" + String((uint32_t)f.getLastWrite()) + "}";
    f.close();
  }
  d.close();
  unlockSD();
  j += "]}";
  srv.send(200, "application/json", j);
}
static String mimeFor(const String & p)
{
  String l = p; l.toLowerCase();
  if (l.endsWith(".htm") || l.endsWith(".html")) return "text/html";
  if (l.endsWith(".txt") || l.endsWith(".md") || l.endsWith(".csv") || l.endsWith(".ini")) return "text/plain";
  if (l.endsWith(".png")) return "image/png";
  if (l.endsWith(".jpg") || l.endsWith(".jpeg")) return "image/jpeg";
  if (l.endsWith(".gif")) return "image/gif";
  if (l.endsWith(".mp3")) return "audio/mpeg";
  if (l.endsWith(".mid") || l.endsWith(".midi")) return "audio/midi";
  if (l.endsWith(".pdf")) return "application/pdf";
  if (l.endsWith(".json")) return "application/json";
  return "application/octet-stream";
}
static void apiGet()
{
  String p = cleanPath(srv.arg("path"));
  lockSD();
  File f = S.sd ? SD.open(p) : File();
  if (!f || f.isDirectory()) { if (f) f.close(); unlockSD(); fail("No such file", 404); return; }
  size_t size = f.size();
  unlockSD();
  String name = p.substring(p.lastIndexOf('/') + 1);
  if (srv.hasArg("dl")) srv.sendHeader("Content-Disposition", "attachment; filename=\"" + name + "\"");
  srv.setContentLength(size);
  srv.send(200, mimeFor(p), "");
  static uint8_t buf[2048];
  size_t sent = 0;
  while (sent < size) {                              // a bit at a time, so the music keeps reading the card too
    lockSD(); int n = f.read(buf, sizeof buf); unlockSD();
    if (n <= 0) break;
    if (srv.client().write(buf, n) != (size_t)n) break;
    sent += n;
  }
  lockSD(); f.close(); unlockSD();
}
static void apiUploadData()
{
  HTTPUpload & up = srv.upload();
  if (up.status == UPLOAD_FILE_START) {
    s_upErr = "";
    String dir = cleanPath(srv.arg("path"));
    String name = up.filename; name.replace("/", "_"); name.replace("\\", "_");
    String full = dir == "/" ? "/" + name : dir + "/" + name;
    lockSD();
    if (!S.sd) s_upErr = "No SD card";
    else { if (SD.exists(full)) SD.remove(full); s_up = SD.open(full, FILE_WRITE); if (!s_up) s_upErr = "Couldn't make " + full; }
    unlockSD();
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (s_up) { lockSD(); if (s_up.write(up.buf, up.currentSize) != up.currentSize) s_upErr = "The card is full?"; unlockSD(); }
  } else if (up.status == UPLOAD_FILE_END || up.status == UPLOAD_FILE_ABORTED) {
    if (s_up) { lockSD(); s_up.close(); unlockSD(); }
    if (up.status == UPLOAD_FILE_ABORTED) s_upErr = "Upload stopped";
  }
}
static void apiUploadDone() { if (s_upErr.length()) fail(s_upErr); else { ok("Uploaded"); sdRefresh(); } }
static bool rmTree(const String & p)
{
  File f = SD.open(p);
  if (!f) return false;
  if (!f.isDirectory()) { f.close(); return SD.remove(p); }
  for (File c = f.openNextFile(); c; c = f.openNextFile()) {
    String cp = c.path(); c.close();
    rmTree(cp);
  }
  f.close();
  return SD.rmdir(p);
}
static void apiRm()
{
  String p = cleanPath(srv.arg("path"));
  if (p == "/") { fail("Not the whole card"); return; }
  lockSD(); bool r = S.sd && rmTree(p); unlockSD();
  if (r) { ok("Deleted"); sdRefresh(); } else fail("Couldn't delete it");
}
static void apiMkdir()
{
  String p = cleanPath(srv.arg("path"));
  lockSD(); bool r = S.sd && SD.mkdir(p); unlockSD();
  if (r) ok("Folder made"); else fail("Couldn't make the folder");
}
static void apiMv()
{
  String a = cleanPath(srv.arg("from")), b = cleanPath(srv.arg("to"));
  lockSD(); bool r = S.sd && SD.rename(a, b); unlockSD();
  if (r) ok("Renamed"); else fail("Couldn't rename it");
}

// ---------------------------------------------------------------- the screen and its buttons
static void apiScreen()
{
  static uint8_t copy[1024];
  memcpy(copy, g_frame, 1024);
  srv.sendHeader("Cache-Control", "no-store");
  srv.sendHeader("X-Frame", String((uint32_t)g_frameN));
  srv.setContentLength(1024);
  srv.send(200, "application/octet-stream", "");
  srv.client().write(copy, 1024);
}
static void apiKey()
{
  static const struct { const char * n; Key k; } K[] = {
    { "left", K_LEFT }, { "right", K_RIGHT }, { "up", K_UP }, { "down", K_DOWN }, { "ok", K_OK }, { "back", K_BACK },
    { "space", K_SPACE }, { "menu", K_MENU }, { "f6", K_F6 }, { "f7", K_F7 }, { "f8", K_F8 }, { "f9", K_F9 },
    { "volup", K_VOLUP }, { "voldn", K_VOLDN }, { "flip", K_FLIP }, { "reset", K_RESET }, { "lap", K_LAP } };
  String n = srv.arg("k"); bool btn = srv.arg("btn") == "1";
  for (auto & e : K) if (n == e.n) { pushKey((Key)(e.k | (btn ? 0x80 : 0))); ok(); return; }
  fail("Unknown key");
}

// ---------------------------------------------------------------- the state of everything (the page asks every few seconds)
static void apiState()
{
  lockData();
  String j = "{";
  j += "\"model\":\"" TIDBIT_MODEL "\",\"version\":\"" TIDBIT_VERSION "\",\"host\":\"" + jsonEsc(S.host) + "\",\"mode\":\"" + jsonEsc(uiModeName()) + "\"";
  j += ",\"batt\":{\"mv\":" + String(S.battMv) + ",\"pct\":" + String(S.battPct) + ",\"usb\":" + (S.battUsb ? "true" : "false") + "}";
  j += ",\"wifi\":{\"home\":" + String(S.staOk ? "true" : "false") + ",\"ssid\":\"" + jsonEsc(S.ssid) + "\",\"ip\":\"" + S.ip + "\",\"rssi\":" + String(S.rssi) +
       ",\"ap\":" + (S.apOn ? "true" : "false") + ",\"apName\":\"" + jsonEsc(S.apName) + "\",\"apClients\":" + String(S.apClients) + ",\"saved\":\"" + jsonEsc(gSet.ssid) + "\"}";
  j += ",\"sd\":{\"in\":" + String(S.sd ? "true" : "false") + ",\"total\":" + String((double)S.sdTotal, 0) + ",\"used\":" + String((double)S.sdUsed, 0) + "}";
  j += ",\"bt\":{\"kbds\":" + String(S.kbds) + ",\"mice\":" + String(S.mice) + ",\"scanning\":" + (S.btScanning ? "true" : "false") + ",\"status\":\"" + jsonEsc(S.btStatus) + "\"}";
  j += ",\"music\":{\"song\":\"" + jsonEsc(S.song) + "\",\"playing\":" + (S.playing ? "true" : "false") + ",\"paused\":" + (S.paused ? "true" : "false") + ",\"vol\":" + String(S.vol) + "}";
  j += ",\"weather\":{\"have\":" + String(S.wx.have ? "true" : "false") + ",\"temp\":" + String(S.wx.temp) + ",\"city\":\"" + jsonEsc(S.wx.city) + "\"}";
  j += ",\"time\":" + String((uint32_t)time(nullptr)) + ",\"tz\":\"" + jsonEsc(S.tz) + "\"";
  j += ",\"heapK\":" + String(S.freeK) + ",\"minHeapK\":" + String(S.minFreeK) + ",\"up\":" + String(millis() / 1000);
  unlockData();
  j += ",\"set\":{\"city\":\"" + jsonEsc(gSet.city) + "\",\"lat\":" + String(gSet.lat, 4) + ",\"lon\":" + String(gSet.lon, 4) + ",\"tz\":\"" + jsonEsc(gSet.tz) + "\"";
  j += ",\"fahrenheit\":" + String(gSet.fahrenheit ? "true" : "false") + ",\"pages\":" + String(gSet.pageMask) + ",\"pageSecs\":" + String(gSet.pageSecs);
  j += ",\"contrast\":" + String(gSet.contrast) + ",\"flip\":" + (gSet.flip ? "true" : "false") + ",\"dimMins\":" + String(gSet.dimMins);
  j += ",\"apAlways\":" + String(gSet.apAlways ? "true" : "false") + ",\"news\":\"" + gSet.newsFeed + "\",\"stocks\":" + (gSet.stocks ? "true" : "false");
  j += ",\"host\":\"" + jsonEsc(gSet.host) + "\",\"pageNames\":[";
  for (int i = 0; i < uiPageCount(); ++i) { if (i) j += ","; j += "\"" + String(uiPageName(i)) + "\""; }
  j += "]}}";
  srv.send(200, "application/json", j);
}

// ---------------------------------------------------------------- Bluetooth
static void apiBtList()
{
  String j = "{\"scanning\":" + String(S.btScanning ? "true" : "false") + ",\"status\":\"" + jsonEsc(S.btStatus) + "\",\"kbds\":" + String(S.kbds) + ",\"mice\":" + String(S.mice) + ",\"found\":[";
  int n = bleFoundCount();
  for (int i = 0; i < n; ++i) {
    String name, addr; bool kbd, mouse, bonded;
    if (!bleFoundGet(i, name, addr, kbd, mouse, bonded)) break;
    if (i) j += ",";
    j += "{\"i\":" + String(i) + ",\"name\":\"" + jsonEsc(name) + "\",\"addr\":\"" + addr + "\",\"kbd\":" + (kbd ? "true" : "false") + ",\"mouse\":" + (mouse ? "true" : "false") + ",\"bonded\":" + (bonded ? "true" : "false") + "}";
  }
  srv.send(200, "application/json", j + "]}");
}

// ---------------------------------------------------------------- settings
static void apiSet()
{
  bool place = false, screen = false;
  if (srv.hasArg("city")) { String c = srv.arg("city"); c.trim(); if (c != gSet.city) { gSet.city = c; gSet.lat = gSet.lon = 0; place = true; } }
  if (srv.hasArg("lat") && srv.hasArg("lon") && srv.arg("lat").length()) { float la = srv.arg("lat").toFloat(), lo = srv.arg("lon").toFloat(); if (la != gSet.lat || lo != gSet.lon) { gSet.lat = la; gSet.lon = lo; place = true; } }
  if (srv.hasArg("tz")) { String t = srv.arg("tz"); t.trim(); if (t != gSet.tz) { gSet.tz = t; place = true; if (t.length()) { lockData(); strlcpy(S.tz, t.c_str(), sizeof S.tz); unlockData(); } } }
  if (srv.hasArg("fahrenheit")) gSet.fahrenheit = srv.arg("fahrenheit") == "1";
  if (srv.hasArg("pages")) gSet.pageMask = (uint32_t)strtoul(srv.arg("pages").c_str(), nullptr, 10);
  if (srv.hasArg("pageSecs")) gSet.pageSecs = constrain(srv.arg("pageSecs").toInt(), 3, 120);
  if (srv.hasArg("contrast")) { gSet.contrast = constrain(srv.arg("contrast").toInt(), 1, 255); screen = true; }
  if (srv.hasArg("flip")) { gSet.flip = srv.arg("flip") == "1"; screen = true; }
  if (srv.hasArg("dimMins")) gSet.dimMins = constrain(srv.arg("dimMins").toInt(), 0, 600);
  if (srv.hasArg("apAlways")) gSet.apAlways = srv.arg("apAlways") == "1";
  if (srv.hasArg("news")) { String n = srv.arg("news"); if (n == "npr" || n == "bbc" || n == "nyt") { if (n != gSet.newsFeed) place = true; gSet.newsFeed = n; } }
  if (srv.hasArg("stocks")) gSet.stocks = srv.arg("stocks") == "1";
  if (srv.hasArg("host")) { String h = srv.arg("host"); h.trim(); h.toLowerCase(); if (h.length() >= 2 && h.length() < 30) gSet.host = h; }
  settingsSave();
  lockData();
  S.fahrenheit = gSet.fahrenheit; S.pageMask = gSet.pageMask; S.pageSecs = gSet.pageSecs;
  if (place) S.wx.have = false;
  unlockData();
  if (screen) applyScreenSettings();
  if (place) netRefreshSoon();
  ok("Saved");
}

// ---------------------------------------------------------------- over-the-air update (a firmware .bin from the releases)
static void apiUpdateData()
{
  HTTPUpload & up = srv.upload();
#ifdef TIDBIT_P4
  // Tidbit 2 started from TidyOS Pro's boot menu runs in its "extra" slot: an update here would land on TidyOS Pro
  if (up.status == UPLOAD_FILE_START && hwInBootMenuSlot()) { s_upErr = "Tidbit 2 is in TidyOS Pro's boot menu: update it from the Tidy Pro Plus flasher (or put the .bin in the Boot folder on the card)"; return; }
  if (hwInBootMenuSlot()) return;
#endif
  if (up.status == UPLOAD_FILE_START) { s_upErr = ""; uiSplash("Updating...", "don't switch off"); if (!Update.begin(UPDATE_SIZE_UNKNOWN)) s_upErr = Update.errorString(); }
  else if (up.status == UPLOAD_FILE_WRITE) { if (!s_upErr.length() && Update.write(up.buf, up.currentSize) != up.currentSize) s_upErr = Update.errorString(); }
  else if (up.status == UPLOAD_FILE_END) { if (!s_upErr.length() && !Update.end(true)) s_upErr = Update.errorString(); }
  else if (up.status == UPLOAD_FILE_ABORTED) { Update.abort(); s_upErr = "Upload stopped"; }
}
static void apiUpdateDone()
{
  if (s_upErr.length()) { uiSplash("", ""); fail("Update failed: " + s_upErr); return; }
  ok("Updated - restarting");
  delay(500);
  hwRestart();
}

void webBegin()
{
  srv.on("/", HTTP_GET, page);
  srv.on("/index.html", HTTP_GET, page);
  srv.on("/api/ls", HTTP_GET, apiLs);
  srv.on("/api/get", HTTP_GET, apiGet);
  srv.on("/api/up", HTTP_POST, apiUploadDone, apiUploadData);
  srv.on("/api/rm", HTTP_POST, apiRm);
  srv.on("/api/mkdir", HTTP_POST, apiMkdir);
  srv.on("/api/mv", HTTP_POST, apiMv);
  srv.on("/api/screen", HTTP_GET, apiScreen);
  srv.on("/api/key", HTTP_POST, apiKey);
  srv.on("/api/state", HTTP_GET, apiState);
  srv.on("/api/bt/scan", HTTP_POST, []() { blePairScan(20); ok("Looking for 20 seconds"); });
  srv.on("/api/bt/list", HTTP_GET, apiBtList);
  srv.on("/api/bt/pair", HTTP_POST, []() { blePairIndex(srv.arg("i").toInt()); ok("Connecting..."); });
  srv.on("/api/bt/forget", HTTP_POST, []() { bleForget(); ok("Forgot them all"); });
  srv.on("/api/wifi/scan", HTTP_GET, []() { srv.send(200, "application/json", netScanJson()); });
  srv.on("/api/wifi/join", HTTP_POST, []() { netJoin(srv.arg("ssid"), srv.arg("pass")); ok("Joining " + srv.arg("ssid") + "..."); });
  srv.on("/api/wifi/forget", HTTP_POST, []() { netForget(); ok("Forgot the home Wi-Fi"); });
  srv.on("/api/music/list", HTTP_GET, []() {
    static char names[64][40]; static char paths[64][96];
    int n = audioList(names, paths, 64);
    String j = "[";
    for (int i = 0; i < n; ++i) { if (i) j += ","; j += "{\"name\":\"" + jsonEsc(names[i]) + "\",\"path\":\"" + jsonEsc(paths[i]) + "\"}"; }
    srv.send(200, "application/json", j + "]");
  });
  srv.on("/api/music/play", HTTP_POST, []() { audioPlayFile(cleanPath(srv.arg("path")).c_str()); ok(); });
  srv.on("/api/music/toggle", HTTP_POST, []() { audioToggle(); ok(); });
  srv.on("/api/music/next", HTTP_POST, []() { audioNext(); ok(); });
  srv.on("/api/music/stop", HTTP_POST, []() { audioStop(); ok(); });
  srv.on("/api/vol", HTTP_POST, []() { hwSetVolume(srv.arg("v").toInt()); ok(); });
  srv.on("/api/update", HTTP_POST, apiUpdateDone, apiUpdateData);
  srv.on("/api/restart", HTTP_POST, []() { ok("Restarting"); delay(300); hwRestart(); });
  srv.onNotFound([]() {
    // phones check a web page when they join a hotspot: send them to Tidbit's page
    String host = srv.hostHeader();
    if (host.length() && host != WiFi.softAPIP().toString() && host != WiFi.localIP().toString() && !host.startsWith(gSet.host)) {
      srv.sendHeader("Location", "http://10.1.1.250/", true);
      srv.send(302, "text/plain", "");
      return;
    }
    fail("Not found", 404);
  });
  srv.begin();
  dns.setErrorReplyCode(DNSReplyCode::NoError);
  dns.start(53, "*", IPAddress(AP_IP_1, AP_IP_2, AP_IP_3, AP_IP_4));
}

void webLoop()
{
  dns.processNextRequest();
  srv.handleClient();
}
