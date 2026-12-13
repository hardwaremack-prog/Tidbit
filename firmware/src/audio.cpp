// Tidbit's sound: a little 8-voice synthesizer on the ESP32's own DAC (GPIO 25 -> PAM8302 amp -> speaker).
// It plays MIDI songs from the SD card's /music folder (one after another, or shuffled) and the games'
// beeps. Square waves for tunes, triangle for bass, noise for drums: a cheerful chiptune sound.
#include <Arduino.h>
#include "sdfs.h"
#ifdef TIDBIT_P4
#include "audio_out.h"          // Tidbit 2: the board's ES8311 codec and amplifier (firmware/p4/audio_out_p4.cpp)
#else
#include "driver/i2s.h"
#endif
#include "hw.h"

static const int RATE = 22050, BLOCK = 128, VOICES = 8;

// ---------------------------------------------------------------- voices
struct Voice { uint32_t phase, inc; int32_t amp; uint8_t note, ch, wave; bool on; uint32_t age; };
static Voice s_v[VOICES];
static uint32_t s_noteInc[128];
static uint8_t s_prog[16], s_chVol[16];
static uint32_t s_age = 0, s_noise = 22222;
static int s_master = 6;

// game sounds: a sweep from f0 to f1 over ms
struct Sfx { uint32_t phase; float inc, dinc; int left, total; };
static Sfx s_sfx = { 0, 0, 0, 0, 0 };
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;

static void noteOn(uint8_t ch, uint8_t n, uint8_t vel)
{
  int best = -1; uint32_t oldest = UINT32_MAX;
  for (int i = 0; i < VOICES; ++i) if (!s_v[i].on && s_v[i].amp == 0) { best = i; break; }
  if (best < 0) for (int i = 0; i < VOICES; ++i) if (s_v[i].age < oldest) { oldest = s_v[i].age; best = i; }
  Voice & v = s_v[best];
  v.ch = ch; v.note = n; v.on = true; v.age = ++s_age; v.phase = 0;
  v.inc = s_noteInc[n & 127];
  uint8_t p = s_prog[ch];
  v.wave = ch == 9 ? 2 : (p >= 32 && p <= 39) ? 1 : 0;           // drums: noise; bass: triangle; else square
  int a = vel * s_chVol[ch] / 127;
  v.amp = (ch == 9 ? a * 3 / 4 : a) << 8;                       // 8.8 fixed point
}
static void noteOff(uint8_t ch, uint8_t n) { for (auto & v : s_v) if (v.on && v.ch == ch && v.note == n) v.on = false; }
static void allOff() { for (auto & v : s_v) { v.on = false; v.amp = 0; } }

// ---------------------------------------------------------------- the MIDI file player (streams from the card)
struct Track { uint32_t pos, end; uint32_t next; uint8_t run; bool done; uint8_t buf[64]; uint8_t bpos, blen; };
static Track s_tr[16]; static int s_ntr = 0;
static File s_file;
static uint16_t s_div = 96; static uint32_t s_tempo = 500000;
static double s_tick = 0;
static bool s_playing = false, s_paused = false;

static int trByte(Track & t)
{
  if (t.pos >= t.end) return -1;
  if (t.bpos >= t.blen) {
    uint32_t n = t.end - t.pos; if (n > sizeof t.buf) n = sizeof t.buf;
    lockSD();
    bool ok = s_file && s_file.seek(t.pos) && s_file.read(t.buf, n) == (int)n;
    unlockSD();
    if (!ok) { t.done = true; return -1; }
    t.bpos = 0; t.blen = (uint8_t)n;
  }
  ++t.pos;
  return t.buf[t.bpos++];
}
static uint32_t trVar(Track & t)
{
  uint32_t v = 0;
  for (int i = 0; i < 4; ++i) { int b = trByte(t); if (b < 0) { t.done = true; return 0; } v = (v << 7) | (b & 0x7F); if (!(b & 0x80)) break; }
  return v;
}
static void trSkip(Track & t, uint32_t n) { while (n-- && !t.done) if (trByte(t) < 0) t.done = true; }
static uint32_t rd32(File & f) { uint8_t b[4]; f.read(b, 4); return (uint32_t)b[0] << 24 | b[1] << 16 | b[2] << 8 | b[3]; }
static uint16_t rd16(File & f) { uint8_t b[2]; f.read(b, 2); return (uint16_t)(b[0] << 8 | b[1]); }

static bool midiOpen(const char * path)
{
  lockSD();
  if (s_file) s_file.close();
  s_ntr = 0;
  bool ok = false;
  if (S.sd) s_file = SD.open(path);
  if (s_file) {
    char id[4];
    if (s_file.read((uint8_t *)id, 4) == 4 && !memcmp(id, "MThd", 4)) {
      uint32_t hl = rd32(s_file); rd16(s_file); uint16_t ntr = rd16(s_file); s_div = rd16(s_file);
      if (s_div & 0x8000) s_div = 96;                  // (SMPTE timing: rare, play it at a guess)
      uint32_t p = 8 + hl;
      for (int i = 0; i < ntr && s_ntr < 16; ++i) {
        if (!s_file.seek(p) || s_file.read((uint8_t *)id, 4) != 4) break;
        uint32_t len = rd32(s_file);
        if (!memcmp(id, "MTrk", 4)) { Track & t = s_tr[s_ntr++]; memset(&t, 0, sizeof t); t.pos = p + 8; t.end = p + 8 + len; }
        p += 8 + len;
      }
      ok = s_ntr > 0;
    }
  }
  unlockSD();
  if (!ok) return false;
  for (int i = 0; i < s_ntr; ++i) s_tr[i].next = trVar(s_tr[i]);
  s_tempo = 500000; s_tick = 0;
  for (int c = 0; c < 16; ++c) { s_prog[c] = 0; s_chVol[c] = 100; }
  allOff();
  return true;
}
static void trEvent(Track & t)
{
  int b = trByte(t); if (b < 0) { t.done = true; return; }
  uint8_t st;
  if (b & 0x80) { st = (uint8_t)b; if (st < 0xF0) t.run = st; b = -1; }
  else st = t.run;
  if (st >= 0xF0) {
    if (st == 0xFF) {
      int type = trByte(t); uint32_t len = trVar(t);
      if (type == 0x51 && len == 3) { uint32_t a = trByte(t), c = trByte(t), d = trByte(t); s_tempo = a << 16 | c << 8 | d; if (!s_tempo) s_tempo = 500000; }
      else if (type == 0x2F) { t.done = true; }
      else trSkip(t, len);
    } else if (st == 0xF0 || st == 0xF7) trSkip(t, trVar(t));
    return;
  }
  int d1 = b >= 0 ? b : trByte(t);
  uint8_t ch = st & 15;
  switch (st & 0xF0) {
    case 0x80: trByte(t); noteOff(ch, d1); break;
    case 0x90: { int vel = trByte(t); if (vel > 0) noteOn(ch, d1, vel); else noteOff(ch, d1); break; }
    case 0xA0: trByte(t); break;
    case 0xB0: { int v = trByte(t); if (d1 == 7) s_chVol[ch] = v; else if (d1 == 120 || d1 == 123) for (auto & vo : s_v) if (vo.ch == ch) vo.on = false; break; }
    case 0xC0: s_prog[ch] = d1; break;
    case 0xD0: break;
    case 0xE0: trByte(t); break;
  }
}
// move the song on by n samples; false = it's over
static bool midiAdvance(int n)
{
  s_tick += (double)n * s_div * 1e6 / ((double)s_tempo * RATE);
  bool any = false;
  for (int i = 0; i < s_ntr; ++i) {
    Track & t = s_tr[i];
    int guard = 0;
    while (!t.done && t.next <= s_tick && guard++ < 64) { trEvent(t); if (!t.done) t.next += trVar(t); }
    if (!t.done) any = true;
  }
  return any;
}

// ---------------------------------------------------------------- the playlist
static char s_list[64][96]; static int s_nList = 0, s_cur = -1;
static bool s_shuffle = true;
static void scanDir(File dir, int depth)
{
  for (File f = dir.openNextFile(); f && s_nList < 64; f = dir.openNextFile()) {
    String n = f.path();
    if (f.isDirectory()) { if (depth < 1) scanDir(f, depth + 1); }
    else { String l = n; l.toLowerCase(); if (l.endsWith(".mid") || l.endsWith(".midi") || l.endsWith(".kar")) strlcpy(s_list[s_nList++], n.c_str(), 96); }
    f.close();
  }
}
static void refreshList()
{
  lockSD();
  s_nList = 0;
  if (S.sd) { File d = SD.open("/music"); if (d) { scanDir(d, 0); d.close(); } }
  unlockSD();
  // A to Z
  for (int i = 1; i < s_nList; ++i) for (int j = i; j > 0 && strcasecmp(s_list[j - 1], s_list[j]) > 0; --j) { char tmp[96]; memcpy(tmp, s_list[j], 96); memcpy(s_list[j], s_list[j - 1], 96); memcpy(s_list[j - 1], tmp, 96); }
}
static void niceName(char * out, size_t n, const char * path)
{
  const char * b = strrchr(path, '/'); b = b ? b + 1 : path;
  strlcpy(out, b, n);
  char * dot = strrchr(out, '.'); if (dot) *dot = 0;
  for (char * q = out; *q; ++q) if (*q == '_') *q = ' ';
}
int audioList(char (*names)[40], char (*paths)[96], int max)
{
  refreshList();
  int n = s_nList < max ? s_nList : max;
  for (int i = 0; i < n; ++i) { niceName(names[i], 40, s_list[i]); strlcpy(paths[i], s_list[i], 96); }
  return n;
}

// ---------------------------------------------------------------- commands from the other tasks
static volatile int s_cmd = 0;          // 1 play s_cmdPath, 2 stop, 3 next
static char s_cmdPath[96];
static void setSong(const char * path)
{
  lockData();
  if (path) { const char * b = strrchr(path, '/'); strlcpy(S.song, b ? b + 1 : path, sizeof S.song); S.playing = true; S.paused = false; }
  else { S.song[0] = 0; S.playing = false; S.paused = false; }
  unlockData();
}
static bool startIndex(int i)
{
  if (i < 0 || i >= s_nList) return false;
  s_cur = i;
  if (!midiOpen(s_list[i])) return false;
  s_playing = true; s_paused = false; setSong(s_list[i]);
  return true;
}
static void nextSong()
{
  if (!s_nList) refreshList();
  if (!s_nList) { s_playing = false; setSong(nullptr); return; }
  for (int tries = 0; tries < 4; ++tries) {
    int i = s_shuffle && s_nList > 1 ? (int)(esp_random() % s_nList) : (s_cur + 1) % s_nList;
    if (s_shuffle && i == s_cur && s_nList > 1) i = (i + 1) % s_nList;
    if (startIndex(i)) return;
  }
  s_playing = false; setSong(nullptr);
}

void audioPlayFile(const char * path) { strlcpy(s_cmdPath, path, sizeof s_cmdPath); s_cmd = 1; }
void audioStop() { s_cmd = 2; }
void audioNext() { s_cmd = 3; }
void audioToggle()
{
  if (!s_playing) { s_shuffle = true; s_cmd = 3; return; }
  s_paused = !s_paused;
  if (s_paused) for (auto & v : s_v) v.on = false;
  lockData(); S.paused = s_paused; unlockData();
}
void audioSetVolume(int v) { s_master = v < 0 ? 0 : v > 10 ? 10 : v; lockData(); S.vol = s_master; unlockData(); }
void audioSfx(int kind)
{
  float f0 = 880, f1 = 880; int ms = 30;
  switch (kind) {
    case SND_CLICK: f0 = f1 = 1800; ms = 12; break;
    case SND_EAT: f0 = 660; f1 = 1320; ms = 60; break;
    case SND_HIT: f0 = f1 = 440; ms = 25; break;
    case SND_LINE: f0 = 520; f1 = 1560; ms = 160; break;
    case SND_OVER: f0 = 600; f1 = 120; ms = 450; break;
    case SND_JUMP: f0 = 400; f1 = 900; ms = 90; break;
    case SND_START: f0 = 523; f1 = 1046; ms = 140; break;
    case SND_MERGE: f0 = 784; f1 = 1175; ms = 50; break;
  }
  int n = RATE * ms / 1000;
  portENTER_CRITICAL(&s_mux);
  s_sfx.phase = 0; s_sfx.inc = f0 * 4294967296.0f / RATE; s_sfx.dinc = (f1 - f0) * 4294967296.0f / RATE / n; s_sfx.left = n; s_sfx.total = n;
  portEXIT_CRITICAL(&s_mux);
}

// ---------------------------------------------------------------- the task
static void audioTask(void *)
{
  static uint16_t out[BLOCK * 2];
  uint32_t quietSince = millis();
  bool ampOn = false;
  for (;;) {
    int cmd = s_cmd;
    if (cmd) {
      s_cmd = 0;
      if (cmd == 1) { refreshList(); int idx = -1; for (int i = 0; i < s_nList; ++i) if (!strcmp(s_list[i], s_cmdPath)) idx = i;
                      s_shuffle = false;
                      if (idx >= 0) startIndex(idx); else if (midiOpen(s_cmdPath)) { s_playing = true; s_paused = false; setSong(s_cmdPath); } }
      else if (cmd == 2) { s_playing = false; allOff(); setSong(nullptr); lockSD(); if (s_file) s_file.close(); unlockSD(); }
      else if (cmd == 3) { allOff(); nextSong(); }
    }
    if (s_playing && !s_paused && !midiAdvance(BLOCK)) {        // the end of the song: the next one
      allOff(); nextSong();
    }
    // mix
    bool sound = false;
    int vol = s_master;
    for (int i = 0; i < BLOCK; ++i) {
      int32_t acc = 0;
      for (auto & v : s_v) {
        if (v.amp <= 0) continue;
        int32_t a = v.amp >> 8, sm;
        v.phase += v.inc;
        if (v.wave == 0) sm = (v.phase & 0x80000000) ? a : -a;
        else if (v.wave == 1) { int32_t p = (int32_t)(v.phase >> 16) - 32768; sm = (int32_t)(((p < 0 ? -p : p) - 16384) * a / 16384); }
        else { s_noise ^= s_noise << 13; s_noise ^= s_noise >> 17; s_noise ^= s_noise << 5; sm = (s_noise & 1) ? a : -a; }
        acc += sm;
        // a little envelope: tunes fade slowly while held, faster when let go; drums are short
        if (v.wave == 2) v.amp -= 90; else if (v.on) v.amp -= 2; else v.amp -= 40;
        if (v.amp < 0) v.amp = 0;
      }
      portENTER_CRITICAL(&s_mux);
      if (s_sfx.left > 0) {
        s_sfx.phase += (uint32_t)s_sfx.inc; s_sfx.inc += s_sfx.dinc;
        int a = 70 * s_sfx.left / s_sfx.total + 20;
        acc += (s_sfx.phase & 0x80000000) ? a * 2 : -a * 2;
        --s_sfx.left;
      }
      portEXIT_CRITICAL(&s_mux);
      if (acc) sound = true;
      int32_t sm = acc * vol / 40;                       // 8 voices at full: about +-127 at volume 10
      if (sm > 127) sm = 127; if (sm < -127) sm = -127;
#ifdef TIDBIT_P4
      uint16_t d = (uint16_t)(int16_t)(sm << 8);         // signed 16-bit for the codec
#else
      uint16_t d = (uint16_t)((sm + 128) << 8);          // the DAC wants it offset (0x8000 = silence)
#endif
      out[i * 2] = d; out[i * 2 + 1] = d;
    }
    if (sound) quietSince = millis();
    bool want = sound || millis() - quietSince < 1500;
    if (want && !ampOn && vol > 0) { digitalWrite(PIN_AMP_ENABLE, HIGH); ampOn = true; }
    if ((!want || vol == 0) && ampOn) { digitalWrite(PIN_AMP_ENABLE, LOW); ampOn = false; }
#ifdef TIDBIT_P4
    if (!want && !s_playing) {                           // nothing to play: rest
      for (int i = 0; i < BLOCK * 2; ++i) out[i] = 0;
      audioOutWrite(out, sizeof out);
      vTaskDelay(pdMS_TO_TICKS(20));
      continue;
    }
    audioOutWrite(out, sizeof out);
#else
    if (!want && !s_playing) {                           // nothing to play: rest, keep the DAC at the middle
      for (int i = 0; i < BLOCK * 2; ++i) out[i] = 0x8000;
      size_t w; i2s_write(I2S_NUM_0, out, sizeof out, &w, portMAX_DELAY);
      vTaskDelay(pdMS_TO_TICKS(20));
      continue;
    }
    size_t w; i2s_write(I2S_NUM_0, out, sizeof out, &w, portMAX_DELAY);
#endif
  }
}

void audioBegin()
{
  for (int n = 0; n < 128; ++n) s_noteInc[n] = (uint32_t)(440.0 * pow(2.0, (n - 69) / 12.0) * 4294967296.0 / RATE);
  for (int c = 0; c < 16; ++c) { s_prog[c] = 0; s_chVol[c] = 100; }
  memset(s_v, 0, sizeof s_v);
  s_master = S.vol;
#ifdef TIDBIT_P4
  if (!audioOutBegin(RATE)) { Serial.println("[Tidbit] no sound (the codec didn't start)"); return; }
#else
  i2s_config_t cfg;
  memset(&cfg, 0, sizeof cfg);
  cfg.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX | I2S_MODE_DAC_BUILT_IN);
  cfg.sample_rate = RATE;
  cfg.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
  cfg.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
  cfg.communication_format = I2S_COMM_FORMAT_STAND_MSB;
  cfg.intr_alloc_flags = 0;
  cfg.dma_buf_count = 4;
  cfg.dma_buf_len = BLOCK;
  cfg.use_apll = false;
  cfg.tx_desc_auto_clear = true;
  if (i2s_driver_install(I2S_NUM_0, &cfg, 0, nullptr) != ESP_OK) { Serial.println("[Tidbit] no sound (I2S)"); return; }
  i2s_set_pin(I2S_NUM_0, nullptr);
  i2s_set_dac_mode(I2S_DAC_CHANNEL_RIGHT_EN);           // right channel = GPIO 25
#endif
  xTaskCreatePinnedToCore(audioTask, "audio", 4096, nullptr, 4, nullptr, 1);
}
