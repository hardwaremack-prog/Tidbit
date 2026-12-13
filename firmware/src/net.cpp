// Wi-Fi (its own hotspot + your home network), the time, and what the pages show from the internet:
// the weather and the last 4 days of temperatures (Open-Meteo), news headlines (NPR, BBC or the New York
// Times) and stocks (the same list as TidyOS). All of it is optional: without Wi-Fi the pages just skip.
#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ESPmDNS.h>
#include "hw.h"

static volatile bool s_refresh = true;
static volatile bool s_joinReq = false;
static uint32_t s_wxAt = 0, s_newsAt = 0, s_stAt = 0, s_locAt = 0, s_sdAt = 0;
static bool s_mdns = false;

void netRefreshSoon() { s_refresh = true; s_wxAt = s_newsAt = s_stAt = 0; s_locAt = 0; }

// ---------------------------------------------------------------- time zones: the common ones as POSIX strings
static const char * posixFor(const String & iana)
{
  static const char * const T[][2] = {
    { "America/New_York", "EST5EDT,M3.2.0,M11.1.0" }, { "America/Detroit", "EST5EDT,M3.2.0,M11.1.0" },
    { "America/Toronto", "EST5EDT,M3.2.0,M11.1.0" }, { "America/Indiana/Indianapolis", "EST5EDT,M3.2.0,M11.1.0" },
    { "America/Kentucky/Louisville", "EST5EDT,M3.2.0,M11.1.0" },
    { "America/Chicago", "CST6CDT,M3.2.0,M11.1.0" }, { "America/Winnipeg", "CST6CDT,M3.2.0,M11.1.0" },
    { "America/Denver", "MST7MDT,M3.2.0,M11.1.0" }, { "America/Edmonton", "MST7MDT,M3.2.0,M11.1.0" },
    { "America/Boise", "MST7MDT,M3.2.0,M11.1.0" }, { "America/Phoenix", "MST7" },
    { "America/Los_Angeles", "PST8PDT,M3.2.0,M11.1.0" }, { "America/Vancouver", "PST8PDT,M3.2.0,M11.1.0" },
    { "America/Anchorage", "AKST9AKDT,M3.2.0,M11.1.0" }, { "Pacific/Honolulu", "HST10" },
    { "America/Halifax", "AST4ADT,M3.2.0,M11.1.0" }, { "America/Puerto_Rico", "AST4" },
    { "Europe/London", "GMT0BST,M3.5.0/1,M10.5.0" }, { "Europe/Dublin", "IST-1GMT0,M10.5.0,M3.5.0/1" },
    { "Europe/Lisbon", "WET0WEST,M3.5.0/1,M10.5.0" },
    { "Europe/Paris", "CET-1CEST,M3.5.0,M10.5.0/3" }, { "Europe/Berlin", "CET-1CEST,M3.5.0,M10.5.0/3" },
    { "Europe/Rome", "CET-1CEST,M3.5.0,M10.5.0/3" }, { "Europe/Madrid", "CET-1CEST,M3.5.0,M10.5.0/3" },
    { "Europe/Amsterdam", "CET-1CEST,M3.5.0,M10.5.0/3" }, { "Europe/Athens", "EET-2EEST,M3.5.0/3,M10.5.0/4" },
    { "Asia/Tokyo", "JST-9" }, { "Asia/Kolkata", "IST-5:30" }, { "Asia/Shanghai", "CST-8" },
    { "Australia/Sydney", "AEST-10AEDT,M10.1.0,M4.1.0/3" },
  };
  for (auto & r : T) if (iana == r[0]) return r[1];
  return nullptr;
}
static void setZone(const String & iana, long offsetSec)
{
  if (gSet.tz.length()) return;                          // set by hand on the web page
  const char * p = posixFor(iana);
  char b[48];
  if (!p) {                                              // unknown: a fixed offset (POSIX is west-positive)
    long h = -offsetSec / 3600, m = labs(offsetSec / 60) % 60;
    if (m) snprintf(b, sizeof b, "UTC%ld:%02ld", h, m); else snprintf(b, sizeof b, "UTC%ld", h);
    p = b;
  }
  lockData(); strlcpy(S.tz, p, sizeof S.tz); unlockData();
}

// ---------------------------------------------------------------- tiny JSON helpers (enough for these answers)
static bool numAfter(const String & s, const char * key, int from, float & out, int * at = nullptr)
{
  int i = s.indexOf(key, from); if (i < 0) return false;
  i += strlen(key);
  while (i < (int)s.length() && (s[i] == ':' || s[i] == ' ' || s[i] == '"')) ++i;
  out = atof(s.c_str() + i);
  if (at) *at = i;
  return true;
}
static String strAfter(const String & s, const char * key, int from = 0)
{
  int i = s.indexOf(key, from); if (i < 0) return "";
  i = s.indexOf('"', i + strlen(key) + 1); if (i < 0) return "";
  int j = s.indexOf('"', i + 1); if (j < 0) return "";
  return s.substring(i + 1, j);
}
static int floatArray(const String & s, int at, float * out, int max)        // at: the '['
{
  int n = 0, i = at + 1;
  while (i < (int)s.length() && s[i] != ']' && n < max) {
    if (s.startsWith("null", i)) { out[n++] = NAN; i += 4; }
    else { char * e; out[n++] = strtof(s.c_str() + i, &e); i = e - s.c_str(); }
    while (i < (int)s.length() && (s[i] == ',' || s[i] == ' ')) ++i;
  }
  return n;
}

static bool httpGet(const String & url, String & body, bool tls)
{
  HTTPClient http;
  WiFiClientSecure sec;
  WiFiClient plain;
  http.setTimeout(12000);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  bool ok;
  if (tls) { sec.setInsecure(); ok = http.begin(sec, url); } else ok = http.begin(plain, url);
  if (!ok) return false;
  http.addHeader("User-Agent", "Tidbit/" TIDBIT_VERSION " (ESP32)");
  int code = http.GET();
  if (code == 200) body = http.getString();
  http.end();
  return code == 200;
}

// ---------------------------------------------------------------- where we are
static void findPlace()
{
  String body;
  if (gSet.city.length() && gSet.lat == 0 && gSet.lon == 0) {          // a town typed on the web page: look it up
    String q = gSet.city; q.replace(" ", "%20");
    if (httpGet("https://geocoding-api.open-meteo.com/v1/search?count=1&name=" + q, body, true)) {
      float la, lo;
      if (numAfter(body, "\"latitude\"", 0, la) && numAfter(body, "\"longitude\"", 0, lo)) {
        gSet.lat = la; gSet.lon = lo; settingsSave();
        setZone(strAfter(body, "\"timezone\""), 0);
      }
    }
  }
  if (gSet.lat != 0 || gSet.lon != 0) {
    lockData();
    S.wx.lat = gSet.lat; S.wx.lon = gSet.lon; S.wx.haveLoc = true;
    strlcpy(S.wx.city, gSet.city.length() ? gSet.city.c_str() : "Weather", sizeof S.wx.city);
    unlockData();
    if (!gSet.tz.length() && body.length() == 0 &&            // the zone for a saved place: ask Open-Meteo once
        httpGet("http://api.open-meteo.com/v1/forecast?latitude=" + String(gSet.lat, 3) + "&longitude=" + String(gSet.lon, 3) + "&timezone=auto&forecast_days=1&daily=sunrise", body, false)) {
      float off = 0; numAfter(body, "\"utc_offset_seconds\"", 0, off);
      setZone(strAfter(body, "\"timezone\""), (long)off);
    }
    return;
  }
  if (httpGet("http://ip-api.com/json/?fields=status,city,lat,lon,timezone,offset", body, false) && body.indexOf("success") >= 0) {
    float la = 0, lo = 0, off = 0;
    numAfter(body, "\"lat\"", 0, la); numAfter(body, "\"lon\"", 0, lo); numAfter(body, "\"offset\"", 0, off);
    String city = strAfter(body, "\"city\"");
    lockData();
    S.wx.lat = la; S.wx.lon = lo; S.wx.haveLoc = true;
    strlcpy(S.wx.city, city.c_str(), sizeof S.wx.city);
    unlockData();
    setZone(strAfter(body, "\"timezone\""), (long)off);
  }
}

// ---------------------------------------------------------------- the weather
static void fetchWeather()
{
  if (!S.wx.haveLoc) return;
  String url = "http://api.open-meteo.com/v1/forecast?latitude=" + String(S.wx.lat, 3) + "&longitude=" + String(S.wx.lon, 3) +
               "&current=temperature_2m,weather_code&daily=temperature_2m_max,temperature_2m_min&hourly=temperature_2m"
               "&past_days=3&forecast_days=1&temperature_unit=fahrenheit&timezone=auto";
  String b;
  if (!httpGet(url, b, false)) return;
  int cur = b.indexOf("\"current\":{");
  if (cur < 0) return;
  float t = 0, code = -1;
  numAfter(b, "\"temperature_2m\"", cur, t);
  numAfter(b, "\"weather_code\"", cur, code);
  String ct = strAfter(b, "\"time\"", cur);                  // "2026-12-06T18:45"
  int hour = ct.length() >= 13 ? ct.substring(11, 13).toInt() : 12;
  float hi[6], lo[6]; int nh = 0, nl = 0;
  int d = b.indexOf("\"daily\":{");
  if (d >= 0) {
    int a = b.indexOf("\"temperature_2m_max\":[", d); if (a >= 0) nh = floatArray(b, b.indexOf('[', a), hi, 6);
    a = b.indexOf("\"temperature_2m_min\":[", d); if (a >= 0) nl = floatArray(b, b.indexOf('[', a), lo, 6);
  }
  static float hourly[100]; int n = 0;
  int h = b.indexOf("\"hourly\":{");
  if (h >= 0) { int a = b.indexOf("\"temperature_2m\":[", h); if (a >= 0) n = floatArray(b, b.indexOf('[', a), hourly, 100); }
  lockData();
  S.wx.temp = (int)lroundf(t); S.wx.code = (int)code; S.wx.have = true;
  if (nh) S.wx.hi = (int)lroundf(hi[nh - 1]);
  if (nl) S.wx.lo = (int)lroundf(lo[nl - 1]);
  int idx = 72 + hour, k = 0;                                // every 3 hours up to now, the last 4 days
  if (idx >= n) idx = n - 1;
  float pts[40];
  for (int i = idx; i >= 0 && k < 32; i -= 3) if (!isnan(hourly[i])) pts[k++] = hourly[i];
  for (int i = 0; i < k; ++i) S.wx.temps[i] = pts[k - 1 - i];
  S.wx.tempsN = k;
  unlockData();
  Serial.printf("[Tidbit] weather %.0fF code %d, %d points\n", t, (int)code, k);
}

// ---------------------------------------------------------------- news headlines (RSS, read as it arrives)
static void decodeEntities(char * s)
{
  struct { const char * e; char c; } E[] = { { "&amp;", '&' }, { "&quot;", '"' }, { "&#39;", '\'' }, { "&apos;", '\'' }, { "&lt;", '<' }, { "&gt;", '>' }, { "&#x27;", '\'' } };
  for (auto & x : E) { char * p; size_t l = strlen(x.e); while ((p = strstr(s, x.e))) { *p = x.c; memmove(p + 1, p + l, strlen(p + l) + 1); } }
  char * p; while ((p = strstr(s, "<![CDATA["))) memmove(p, p + 9, strlen(p + 9) + 1);
  while ((p = strstr(s, "]]>"))) memmove(p, p + 3, strlen(p + 3) + 1);
}
static void fetchNews()
{
  const char * url = "https://feeds.npr.org/1001/rss.xml", * src = "NPR";
  if (gSet.newsFeed == "bbc") { url = "https://feeds.bbci.co.uk/news/rss.xml"; src = "BBC"; }
  else if (gSet.newsFeed == "nyt") { url = "https://rss.nytimes.com/services/xml/rss/nyt/HomePage.xml"; src = "NYT"; }
  if (ESP.getMaxAllocHeap() < 40000) return;                // not enough room for a secure connection right now
  WiFiClientSecure c; c.setInsecure();
  HTTPClient http; http.useHTTP10(true); http.setTimeout(12000);
  if (!http.begin(c, url)) return;
  http.addHeader("User-Agent", "Tidbit/" TIDBIT_VERSION);
  if (http.GET() != 200) { http.end(); return; }
  WiFiClient * st = http.getStreamPtr();
  static char heads[8][120]; int n = 0;
  char win[10] = ""; bool inItem = false, inTitle = false; char cur[120]; int cl = 0;
  uint32_t t0 = millis();
  while ((st->connected() || st->available()) && millis() - t0 < 15000 && n < 8) {
    int ch = st->read();
    if (ch < 0) { delay(5); continue; }
    memmove(win, win + 1, 8); win[8] = (char)ch; win[9] = 0;
    if (inTitle) {
      if (cl < 119) cur[cl++] = (char)ch;
      if (!strcmp(win + 1, "</title>")) {
        cl -= 8; if (cl < 0) cl = 0; cur[cl] = 0;
        decodeEntities(cur);
        strlcpy(heads[n++], cur, 120);
        inTitle = false;
      }
    } else if (!strcmp(win + 3, "<item>") || !strncmp(win + 3, "<item ", 6)) inItem = true;
    else if (inItem && !strcmp(win + 2, "<title>")) { inTitle = true; cl = 0; inItem = false; }
  }
  http.end();
  if (!n) return;
  lockData();
  for (int i = 0; i < n; ++i) strlcpy(S.news[i], heads[i], sizeof S.news[0]);
  S.newsN = n; strlcpy(S.newsSrc, src, sizeof S.newsSrc);
  unlockData();
  Serial.printf("[Tidbit] %d headlines from %s\n", n, src);
}

// ---------------------------------------------------------------- stocks (CNBC's quote service, as TidyOS)
static void fetchStocks()
{
  static const char * SYM[][2] = { { "NVDA", "NVDA" }, { "AMD", "AMD" }, { "AAPL", "AAPL" }, { "MSFT", "MSFT" }, { "GOOGL", "GOOGL" },
                                   { "AMZN", "AMZN" }, { "META", "META" }, { "TSLA", "TSLA" }, { ".SPX", "S&P 500" }, { ".DJI", "Dow" } };
  const int NS = sizeof SYM / sizeof SYM[0];
  if (ESP.getMaxAllocHeap() < 40000) return;
  String url = "https://quote.cnbc.com/quote-html-webservice/restQuote/symbolType/symbol?symbols=";
  for (int i = 0; i < NS; ++i) { if (i) url += "%7C"; url += SYM[i][0]; }
  url += "&requestMethod=itv&noform=1&partnerId=2&fund=1&exthrs=1&output=json";
  WiFiClientSecure c; c.setInsecure();
  HTTPClient http; http.useHTTP10(true); http.setTimeout(12000);
  if (!http.begin(c, url)) return;
  if (http.GET() != 200) { http.end(); return; }
  WiFiClient * st = http.getStreamPtr();
  Stock got[12]; memset(got, 0, sizeof got);
  for (int i = 0; i < NS; ++i) { strlcpy(got[i].sym, SYM[i][0], sizeof got[i].sym); strlcpy(got[i].name, SYM[i][1], sizeof got[i].name); }
  char win[16] = ""; int which = -1; int capture = 0; char val[24]; int vl = 0;
  uint32_t t0 = millis();
  while ((st->connected() || st->available()) && millis() - t0 < 15000) {
    int ch = st->read();
    if (ch < 0) { delay(5); continue; }
    if (capture) {
      if (ch == '"' || vl >= 23) {
        val[vl] = 0;
        if (capture == 1) { which = -1; for (int i = 0; i < NS; ++i) if (!strcmp(val, SYM[i][0])) which = i; }
        else if (which >= 0) {
          char clean[24]; int k = 0; for (int i = 0; val[i] && k < 23; ++i) if (val[i] != ',' && val[i] != '%' && val[i] != '+') clean[k++] = val[i]; clean[k] = 0;
          if (capture == 2) { got[which].last = atof(clean); got[which].have = got[which].last > 0; }
          else got[which].pct = atof(clean);
        }
        capture = 0;
      } else val[vl++] = (char)ch;
      continue;
    }
    memmove(win, win + 1, 14); win[14] = (char)ch; win[15] = 0;
    if (!strcmp(win + 5, "\"symbol\":\"")) { capture = 1; vl = 0; }
    else if (!strcmp(win + 7, "\"last\":\"")) { capture = 2; vl = 0; }
    else if (!strcmp(win + 1, "\"change_pct\":\"")) { capture = 3; vl = 0; }
  }
  http.end();
  int have = 0; for (int i = 0; i < NS; ++i) if (got[i].have) ++have;
  if (!have) return;
  lockData();
  memcpy(S.st, got, sizeof(Stock) * NS); S.stN = NS; S.stAt = (uint32_t)time(nullptr);
  unlockData();
  Serial.printf("[Tidbit] %d stock prices\n", have);
}

// ---------------------------------------------------------------- Wi-Fi
static void startAP()
{
  uint64_t mac = ESP.getEfuseMac();
  char name[24]; snprintf(name, sizeof name, "Tidbit-%02X%02X", (unsigned)((mac >> 32) & 0xFF), (unsigned)((mac >> 40) & 0xFF));
  IPAddress ip(AP_IP_1, AP_IP_2, AP_IP_3, AP_IP_4), mask(255, 255, 255, 0);
  WiFi.softAPConfig(ip, ip, mask);
  WiFi.softAP(name, AP_PASSWORD, 6, 0, 4);
  lockData(); S.apOn = true; strlcpy(S.apName, name, sizeof S.apName); unlockData();
}
static void stopAP() { WiFi.softAPdisconnect(true); lockData(); S.apOn = false; unlockData(); }

void netJoin(const String & ssid, const String & pass)
{
  gSet.ssid = ssid; gSet.pass = pass; settingsSave();
  s_joinReq = true;
}
void netForget() { gSet.ssid = ""; gSet.pass = ""; settingsSave(); WiFi.disconnect(false, true); s_joinReq = true; }

String netScanJson()
{
  int n = WiFi.scanNetworks(false, false);
  String j = "[";
  for (int i = 0; i < n && i < 25; ++i) {
    String s = WiFi.SSID(i); if (!s.length()) continue;
    s.replace("\\", "\\\\"); s.replace("\"", "\\\"");
    if (j.length() > 1) j += ",";
    j += "{\"ssid\":\"" + s + "\",\"rssi\":" + String(WiFi.RSSI(i)) + ",\"lock\":" + (WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "false" : "true") + "}";
  }
  WiFi.scanDelete();
  return j + "]";
}

static void netTask(void *)
{
  uint32_t lostAt = 0, joinedAt = 0, tryAt = 0;
  bool wasOk = false;
  for (;;) {
    bool ok = WiFi.status() == WL_CONNECTED;
    if (s_joinReq) {
      s_joinReq = false;
      WiFi.disconnect(false, false);
      if (gSet.ssid.length()) { WiFi.begin(gSet.ssid.c_str(), gSet.pass.c_str()); tryAt = millis(); }
      if (!S.apOn) startAP();
    }
    if (ok && !wasOk) {
      joinedAt = millis();
      lockData(); S.staOk = true; strlcpy(S.ssid, WiFi.SSID().c_str(), sizeof S.ssid); strlcpy(S.ip, WiFi.localIP().toString().c_str(), sizeof S.ip); unlockData();
      configTime(0, 0, "pool.ntp.org", "time.nist.gov", "time.google.com");
      if (!s_mdns) { s_mdns = MDNS.begin(gSet.host.c_str()); if (s_mdns) MDNS.addService("http", "tcp", 80); }
      netRefreshSoon();
      Serial.printf("[Tidbit] on %s as %s (%s.local)\n", S.ssid, S.ip, gSet.host.c_str());
    }
    if (!ok && wasOk) { lostAt = millis(); lockData(); S.staOk = false; unlockData(); }
    wasOk = ok;
    if (ok) { lockData(); S.rssi = WiFi.RSSI(); unlockData(); }
    // the hotspot: always on, unless you've said otherwise and the home Wi-Fi works
    if (!gSet.apAlways && ok && S.apOn && millis() - joinedAt > 60000 && WiFi.softAPgetStationNum() == 0) stopAP();
    if (!S.apOn && (!ok && (!gSet.ssid.length() || millis() - lostAt > 30000))) startAP();
    if (S.apOn) { int c = WiFi.softAPgetStationNum(); lockData(); S.apClients = c; unlockData(); }
    // retry home Wi-Fi now and then
    if (!ok && gSet.ssid.length() && millis() - tryAt > 30000) { tryAt = millis(); WiFi.disconnect(false, false); WiFi.begin(gSet.ssid.c_str(), gSet.pass.c_str()); }
    bool tok = time(nullptr) > 1700000000;
    if (tok != S.timeOk) { lockData(); S.timeOk = tok; unlockData(); }

    if (ok) {
      uint32_t t = millis();
      if (!s_locAt || t - s_locAt > 6 * 3600000UL) { s_locAt = t | 1; findPlace(); }
      if (!s_wxAt || t - s_wxAt > 20 * 60000UL) { s_wxAt = t | 1; fetchWeather(); }
      if (!s_newsAt || t - s_newsAt > 15 * 60000UL) { s_newsAt = t | 1; fetchNews(); }
      if (gSet.stocks && (!s_stAt || t - s_stAt > 5 * 60000UL)) { s_stAt = t | 1; fetchStocks(); }
      if (!gSet.stocks && S.stN) { lockData(); S.stN = 0; unlockData(); }
    }
    if (!s_sdAt || millis() - s_sdAt > 120000) { s_sdAt = millis() | 1; sdRefresh(); }
    s_refresh = false;
    vTaskDelay(pdMS_TO_TICKS(1000));
  }
}

void netBegin()
{
  WiFi.persistent(false);
  WiFi.mode(WIFI_AP_STA);
  WiFi.setHostname(gSet.host.c_str());
#ifdef TIDBIT_P4
  WiFi.setSleep(false);                      // (Tidbit 2: Wi-Fi is the board's ESP32-C6, nothing else shares it)
#else
  WiFi.setSleep(true);                       // (Bluetooth shares the radio; modem sleep keeps both happy)
#endif
  startAP();
  if (gSet.ssid.length()) WiFi.begin(gSet.ssid.c_str(), gSet.pass.c_str());
  xTaskCreatePinnedToCore(netTask, "net", 10240, nullptr, 1, nullptr, 0);
}
