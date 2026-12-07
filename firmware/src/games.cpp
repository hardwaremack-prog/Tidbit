// Tidbit's games: Snake, Blocks, Bricks, 2048 and Hop. Each plays with the three buttons on the case,
// a Bluetooth keyboard, or the web page's pad. The playfield is the blue part; scores sit in the yellow strip.
#include "ui_internal.h"

static uint32_t s_now = 0;
static void strip(const char * left, int score)
{
  g.setFont(u8g2_font_5x7_tr);
  g.drawStr(0, 62, left);
  char b[16]; snprintf(b, sizeof b, "%d", score);
  g.drawStr(128 - g.getStrWidth(b), 62, b);
}

// ================================================================ Snake
namespace snake {
static const int W = 32, H = 12, C = 4;            // 4-pixel cells over the blue part
static uint16_t body[W * H]; static int len, head, dir, nextDir, score; static bool dead;
static int food; static uint32_t last;
static int cellAt(int i) { return body[(head - i + W * H) % (W * H)]; }
static bool onSnake(int c) { for (int i = 0; i < len; ++i) if (cellAt(i) == c) return true; return false; }
static void placeFood() { do food = (int)(rnd() % (W * H)); while (onSnake(food)); }
static void start()
{
  len = 4; head = 3; dir = nextDir = 1; score = 0; dead = false;
  for (int i = 0; i < 4; ++i) body[i] = (uint16_t)(6 * W + 4 + i);
  placeFood(); last = s_now;
}
static void key(Key k)
{
  static const int DX[4] = { 0, 1, 0, -1 }, DY[4] = { -1, 0, 1, 0 };
  (void)DX; (void)DY;
  if (s_fromBtn && (k == K_LEFT || k == K_RIGHT)) {        // the buttons turn: left / right of where it's going
    nextDir = (dir + (k == K_LEFT ? 3 : 1)) % 4; return;
  }
  int want = k == K_UP ? 0 : k == K_RIGHT ? 1 : k == K_DOWN ? 2 : k == K_LEFT ? 3 : -1;
  if (want >= 0 && want != (dir + 2) % 4) nextDir = want;
}
static bool tick(uint32_t now)
{
  uint32_t step = (uint32_t)(len > 40 ? 70 : 160 - len * 2);
  if (now - last < step) return false;
  last = now;
  dir = nextDir;
  int c = cellAt(0), x = c % W, y = c / W;
  x += dir == 1 ? 1 : dir == 3 ? -1 : 0; y += dir == 2 ? 1 : dir == 0 ? -1 : 0;
  if (x < 0 || y < 0 || x >= W || y >= H) { dead = true; return true; }
  int nc = y * W + x;
  bool eat = nc == food;
  if (!eat) --len;                                // the tail moves on (it's not "in" the snake for the check)
  if (onSnake(nc)) { dead = true; ++len; return true; }
  head = (head + 1) % (W * H); body[head] = (uint16_t)nc; ++len;
  if (eat) { score += 10; hwSound(SND_EAT); placeFood(); }
  return true;
}
static void draw()
{
  g.drawFrame(0, 0, 128, 48);
  for (int i = 0; i < len; ++i) {
    int c = cellAt(i), x = (c % W) * C, y = (c / W) * C;
    if (i == 0) { g.drawBox(x, y, C, C); g.setDrawColor(0); g.drawPixel(x + 1, y + 1); g.drawPixel(x + 2, y + 1); g.setDrawColor(1); }
    else g.drawBox(x, y, C - 1, C - 1);
  }
  int fx = (food % W) * C, fy = (food / W) * C;
  g.drawPixel(fx + 1, fy); g.drawPixel(fx + 2, fy); g.drawBox(fx, fy + 1, 4, 2); g.drawPixel(fx + 1, fy + 3); g.drawPixel(fx + 2, fy + 3);
  strip("SNAKE", score);
  hint(55, "\x01 \x03 turn   arrows steer   F8 pause");
}
static int sc() { return score; }
static bool over() { return dead; }
}

// ================================================================ Blocks (falling blocks)
namespace blocks {
static const int BW = 10, BH = 16, C = 3, X0 = 49;
static uint8_t board[BH][BW];
static const uint16_t SHAPES[7][4] = {               // 4x4 bit pictures, four turns each
  { 0x0F00, 0x2222, 0x00F0, 0x4444 },  // I
  { 0x8E00, 0x6440, 0x0E20, 0x44C0 },  // J
  { 0x2E00, 0x4460, 0x0E80, 0xC440 },  // L
  { 0x6600, 0x6600, 0x6600, 0x6600 },  // O
  { 0x6C00, 0x4620, 0x06C0, 0x8C40 },  // S
  { 0x4E00, 0x4640, 0x0E40, 0x4C40 },  // T
  { 0xC600, 0x2640, 0x0C60, 0x4C80 },  // Z
};
static int cur, rot, px, py, nxt, score, lines, level; static bool dead; static uint32_t last;
static bool cell(int shape, int r, int x, int y) { return (SHAPES[shape][r] >> (15 - (y * 4 + x))) & 1; }
static bool fits(int shape, int r, int ox, int oy)
{
  for (int y = 0; y < 4; ++y) for (int x = 0; x < 4; ++x) if (cell(shape, r, x, y)) {
    int bx = ox + x, by = oy + y;
    if (bx < 0 || bx >= BW || by >= BH) return false;
    if (by >= 0 && board[by][bx]) return false;
  }
  return true;
}
static void spawn()
{
  cur = nxt; nxt = (int)(rnd() % 7); rot = 0; px = 3; py = -1;
  if (!fits(cur, rot, px, py)) dead = true;
}
static void start() { memset(board, 0, sizeof board); score = lines = 0; level = 1; dead = false; nxt = (int)(rnd() % 7); spawn(); last = s_now; }
static void lockPiece()
{
  for (int y = 0; y < 4; ++y) for (int x = 0; x < 4; ++x) if (cell(cur, rot, x, y)) { int by = py + y; if (by < 0) { dead = true; return; } board[by][px + x] = 1; }
  int cleared = 0;
  for (int y = BH - 1; y >= 0; --y) {
    bool full = true; for (int x = 0; x < BW; ++x) if (!board[y][x]) full = false;
    if (full) { ++cleared; for (int yy = y; yy > 0; --yy) memcpy(board[yy], board[yy - 1], BW); memset(board[0], 0, BW); ++y; }
  }
  static const int PTS[5] = { 0, 100, 300, 500, 800 };
  if (cleared) { score += PTS[cleared] * level; lines += cleared; level = 1 + lines / 8; hwSound(SND_LINE); } else hwSound(SND_HIT);
  spawn();
}
static void key(Key k)
{
  if (k == K_LEFT && fits(cur, rot, px - 1, py)) --px;
  else if (k == K_RIGHT && fits(cur, rot, px + 1, py)) ++px;
  else if (k == K_OK || k == K_UP) { int r = (rot + 1) % 4; for (int kick : { 0, -1, 1, -2, 2 }) if (fits(cur, r, px + kick, py)) { rot = r; px += kick; break; } }
  else if (k == K_DOWN && !s_fromBtn) { if (fits(cur, rot, px, py + 1)) { ++py; ++score; } }
  else if (k == K_SPACE || (k == K_DOWN && s_fromBtn)) { while (fits(cur, rot, px, py + 1)) { ++py; score += 2; } lockPiece(); }
}
static bool tick(uint32_t now)
{
  uint32_t step = (uint32_t)(level >= 10 ? 100 : 650 - level * 55);
  if (now - last < step) return false;
  last = now;
  if (fits(cur, rot, px, py + 1)) ++py; else lockPiece();
  return true;
}
static void draw()
{
  g.drawFrame(X0 - 2, 0, BW * C + 3, BH * C + 1);
  for (int y = 0; y < BH; ++y) for (int x = 0; x < BW; ++x) if (board[y][x]) g.drawBox(X0 + x * C, y * C, C - 1, C - 1);
  for (int y = 0; y < 4; ++y) for (int x = 0; x < 4; ++x) if (cell(cur, rot, x, y) && py + y >= 0) g.drawBox(X0 + (px + x) * C, (py + y) * C, C - 1, C - 1);
  g.setFont(u8g2_font_5x7_tr);
  g.drawStr(0, 8, "BLOCKS");
  char b[16];
  snprintf(b, sizeof b, "Lines %d", lines); g.drawStr(0, 24, b);
  snprintf(b, sizeof b, "Level %d", level); g.drawStr(0, 34, b);
  g.drawStr(90, 8, "Next");
  for (int y = 0; y < 4; ++y) for (int x = 0; x < 4; ++x) if (cell(nxt, 0, x, y)) g.drawBox(92 + x * 4, 12 + y * 4, 3, 3);
  strip("Score", score);
  hint(55, s_fromBtn ? "\x01\x03 move  \x02 turn  \x01+\x03 drop" : "arrows  Up turn  Space drop");
}
static int sc() { return score; }
static bool over() { return dead; }
}

// ================================================================ Bricks
namespace bricks {
static const int COLS = 8, ROWS = 4, BWID = 15, BHT = 4, BY0 = 6;
static uint8_t br[ROWS][COLS]; static int left, score, lives, level;
static float bx, by, vx, vy; static int pad; static bool stuck, dead; static uint32_t last;
static const int PADW = 20, PADY = 58;
static void newLevel() { memset(br, 1, sizeof br); left = ROWS * COLS; }
static void serve() { stuck = true; bx = pad + PADW / 2; by = PADY - 3; vx = 0.9f; vy = -1.3f - level * 0.12f; }
static void start() { score = 0; lives = 3; level = 1; pad = 54; dead = false; newLevel(); serve(); last = s_now; }
static void key(Key k)
{
  if (k == K_LEFT) pad -= 6; else if (k == K_RIGHT) pad += 6;
  if (pad < 0) pad = 0;
  if (pad > 128 - PADW) pad = 128 - PADW;
  if (stuck && (k == K_OK || k == K_SPACE || k == K_UP)) { stuck = false; hwSound(SND_JUMP); }
}
static bool tick(uint32_t now)
{
  if (now - last < 16) return false;
  int steps = (int)((now - last) / 16); if (steps > 4) steps = 4;
  last = now;
  for (int s = 0; s < steps; ++s) {
    if (stuck) { bx = pad + PADW / 2; by = PADY - 3; continue; }
    bx += vx; by += vy;
    if (bx < 1) { bx = 1; vx = -vx; } if (bx > 126) { bx = 126; vx = -vx; }
    if (by < 1) { by = 1; vy = -vy; }
    if (vy > 0 && by >= PADY - 2 && by <= PADY + 1 && bx >= pad - 1 && bx <= pad + PADW + 1) {
      float hit = (bx - (pad + PADW / 2.0f)) / (PADW / 2.0f);          // where on the paddle: steers the ball
      float sp = sqrtf(vx * vx + vy * vy);
      vx = hit * sp * 0.8f; vy = -sqrtf(fmaxf(sp * sp - vx * vx, 0.5f));
      by = PADY - 2; hwSound(SND_HIT);
    }
    if (by > 64) { if (--lives <= 0) { dead = true; return true; } serve(); hwSound(SND_OVER); return true; }
    int cx = (int)bx / (BWID + 1), cy = ((int)by - BY0) / (BHT + 1);
    if (by >= BY0 && cy >= 0 && cy < ROWS && cx >= 0 && cx < COLS && br[cy][cx]) {
      br[cy][cx] = 0; --left; score += 10 * (ROWS - cy); vy = -vy; hwSound(SND_EAT);
      if (!left) { ++level; newLevel(); serve(); hwSound(SND_LINE); }
    }
  }
  return true;
}
static void draw()
{
  for (int r = 0; r < ROWS; ++r) for (int c = 0; c < COLS; ++c) if (br[r][c]) {
    int x = c * (BWID + 1), y = BY0 + r * (BHT + 1);
    if (r % 2) g.drawBox(x, y, BWID, BHT); else g.drawFrame(x, y, BWID, BHT);
  }
  g.drawBox((int)bx - 1, (int)by - 1, 2, 2);
  g.drawRBox(pad, PADY, PADW, 3, 1);
  g.setFont(u8g2_font_4x6_tr);
  char b[24]; snprintf(b, sizeof b, "%d", score); g.drawStr(0, 54, b);
  g.drawHLine(0, 47, 2); g.drawHLine(126, 47, 2);
  for (int i = 0; i < lives; ++i) g.drawDisc(124 - i * 6, 51, 2);
  if (stuck) hint(40, "\x02 / Space serves");
  snprintf(b, sizeof b, "Level %d", level); g.drawStr(52, 54, b);
}
static int sc() { return score; }
static bool over() { return dead; }
}

// ================================================================ 2048
namespace twenty48 {
static int t[4][4]; static int score; static bool dead, won; static uint32_t mergeAt;
static void addTile()
{
  int free[16], n = 0;
  for (int i = 0; i < 16; ++i) if (!t[i / 4][i % 4]) free[n++] = i;
  if (!n) return;
  int i = free[rnd() % n]; t[i / 4][i % 4] = rnd() % 10 ? 2 : 4;
}
static void start() { memset(t, 0, sizeof t); score = 0; dead = won = false; addTile(); addTile(); }
static bool slideRow(int * r[4])
{
  int v[4], n = 0; bool moved = false;
  for (int i = 0; i < 4; ++i) if (*r[i]) v[n++] = *r[i];
  int out[4] = { 0, 0, 0, 0 }, o = 0;
  for (int i = 0; i < n; ++i) {
    if (i + 1 < n && v[i] == v[i + 1]) { out[o++] = v[i] * 2; score += v[i] * 2; if (v[i] * 2 == 2048) won = true; ++i; mergeAt = s_now; }
    else out[o++] = v[i];
  }
  for (int i = 0; i < 4; ++i) { if (*r[i] != out[i]) moved = true; *r[i] = out[i]; }
  return moved;
}
static bool move(int dir)   // 0 up 1 right 2 down 3 left
{
  bool moved = false;
  for (int k = 0; k < 4; ++k) {
    int * r[4];
    for (int i = 0; i < 4; ++i) {
      switch (dir) {
        case 0: r[i] = &t[i][k]; break;
        case 2: r[i] = &t[3 - i][k]; break;
        case 3: r[i] = &t[k][i]; break;
        default: r[i] = &t[k][3 - i]; break;
      }
    }
    if (slideRow(r)) moved = true;
  }
  return moved;
}
static bool canMove()
{
  for (int y = 0; y < 4; ++y) for (int x = 0; x < 4; ++x) {
    if (!t[y][x]) return true;
    if (x < 3 && t[y][x] == t[y][x + 1]) return true;
    if (y < 3 && t[y][x] == t[y + 1][x]) return true;
  }
  return false;
}
static void key(Key k)
{
  int dir = k == K_UP || (k == K_OK && s_fromBtn) ? 0 : k == K_RIGHT ? 1 : k == K_DOWN ? 2 : k == K_LEFT ? 3 : -1;
  if (dir < 0) return;
  int before = score;
  if (move(dir)) { addTile(); hwSound(score > before ? SND_MERGE : SND_CLICK); }
  if (!canMove()) dead = true;
}
static bool tick(uint32_t) { return false; }
static void draw()
{
  const int CW = 22, CH = 12;
  g.setFont(u8g2_font_5x7_tr);
  for (int y = 0; y < 4; ++y) for (int x = 0; x < 4; ++x) {
    int v = t[y][x], px = x * CW, py = y * CH;
    if (!v) { g.drawPixel(px + CW / 2, py + CH / 2); continue; }
    char b[8]; snprintf(b, sizeof b, "%d", v);
    if (v >= 128) g.setFont(u8g2_font_4x6_tr); else g.setFont(u8g2_font_5x7_tr);
    if (v >= 16) { g.drawRBox(px + 1, py + 1, CW - 2, CH - 2, 2); g.setDrawColor(0); }
    else g.drawRFrame(px + 1, py + 1, CW - 2, CH - 2, 2);
    g.drawStr(px + (CW - g.getStrWidth(b)) / 2, py + 9, b);
    g.setDrawColor(1);
  }
  g.setFont(u8g2_font_5x7_tr);
  g.drawStr(92, 8, "2048");
  char b[16]; snprintf(b, sizeof b, "%d", score);
  g.drawStr(92, 20, "Score"); g.drawStr(92, 29, b);
  if (won) g.drawStr(92, 44, "2048!");
  strip("2048", score);
  hint(55, s_fromBtn ? "\x01\x03 left right \x02 up  \x01+\x03 down" : "arrows slide the tiles");
}
static int sc() { return score; }
static bool over() { return dead; }
}

// ================================================================ Hop (Tidbit jumps the boxes)
namespace hop {
static const int GROUND = 46;
static float y, vy; static int score; static bool dead; static uint32_t last;
static int ox[3], ow[3], oh[3]; static float speed, dist;
static void reset(int i, int fromX) { ox[i] = fromX + 50 + (int)(rnd() % 60); ow[i] = 4 + (int)(rnd() % 5); oh[i] = 5 + (int)(rnd() % 8); }
static void start() { y = GROUND; vy = 0; score = 0; dead = false; speed = 1.6f; dist = 0; int x = 128; for (int i = 0; i < 3; ++i) { reset(i, x); x = ox[i]; } last = s_now; }
static void key(Key k) { if ((k == K_OK || k == K_SPACE || k == K_UP) && y >= GROUND - 0.1f) { vy = -3.7f; hwSound(SND_JUMP); } }
static bool tick(uint32_t now)
{
  if (now - last < 16) return false;
  int steps = (int)((now - last) / 16); if (steps > 4) steps = 4;
  last = now;
  for (int s = 0; s < steps; ++s) {
    vy += 0.28f; y += vy; if (y > GROUND) { y = GROUND; vy = 0; }
    dist += speed; speed += 0.0009f;
    score = (int)(dist / 10);
    int far = 0; for (int i = 0; i < 3; ++i) if (ox[i] > far) far = ox[i];
    for (int i = 0; i < 3; ++i) {
      ox[i] -= (int)lroundf(speed);
      if (ox[i] + ow[i] < 0) { reset(i, far < 128 ? 128 : far); far = ox[i]; }
      if (ox[i] < 20 && ox[i] + ow[i] > 12 && y > GROUND - oh[i]) { dead = true; return true; }
    }
  }
  return true;
}
static void draw()
{
  g.drawHLine(0, GROUND + 1, 128);
  int off = (int)dist;
  for (int x = -(off % 7); x < 128; x += 7) g.drawPixel(x, GROUND + 3);
  for (int i = 0; i < 2; ++i) { int cx = 128 - ((off / 3 + i * 70) % 170); g.drawRFrame(cx, 6 + i * 9, 16, 5, 2); }   // clouds
  int ty = (int)y;
  // Tidbit: a little computer with a face, legs moving
  g.drawRFrame(12, ty - 10, 9, 9, 2);
  g.drawPixel(14, ty - 7); g.drawPixel(18, ty - 7); g.drawHLine(15, ty - 4, 3);
  bool step = ((int)(dist / 6)) % 2;
  if (ty >= GROUND) { g.drawVLine(step ? 14 : 15, ty - 1, 2); g.drawVLine(step ? 18 : 17, ty - 1, 2); }
  else { g.drawPixel(14, ty); g.drawPixel(18, ty); }
  for (int i = 0; i < 3; ++i) if (ox[i] < 128) g.drawBox(ox[i], GROUND + 1 - oh[i], ow[i], oh[i]);
  strip("HOP", score);
  hint(55, "\x02 / Space / Up jump");
}
static int sc() { return score; }
static bool over() { return dead; }
}

static void startSnake() { s_now = hwMillis(); snake::start(); }
static void startBlocks() { s_now = hwMillis(); blocks::start(); }
static void startBricks() { s_now = hwMillis(); bricks::start(); }
static void start2048() { s_now = hwMillis(); twenty48::start(); }
static void startHop() { s_now = hwMillis(); hop::start(); }
static bool tSnake(uint32_t n) { s_now = n; return snake::tick(n); }
static bool tBlocks(uint32_t n) { s_now = n; return blocks::tick(n); }
static bool tBricks(uint32_t n) { s_now = n; return bricks::tick(n); }
static bool t2048(uint32_t n) { s_now = n; return twenty48::tick(n); }
static bool tHop(uint32_t n) { s_now = n; return hop::tick(n); }

const GameDef GAMES[] = {
  { "Snake", "snake", startSnake, snake::key, tSnake, snake::draw, snake::sc, snake::over,
    "Eat the apples, don't bite yourself.", "Buttons turn left/right. Arrows steer." },
  { "Blocks", "blocks", startBlocks, blocks::key, tBlocks, blocks::draw, blocks::sc, blocks::over,
    "Fill whole rows to clear them.", "\x01\x03 move, \x02 turn, both = drop." },
  { "Bricks", "bricks", startBricks, bricks::key, tBricks, bricks::draw, bricks::sc, bricks::over,
    "Bounce the ball, break every brick.", "\x01\x03 move the paddle, \x02 serve." },
  { "2048", "2048", start2048, twenty48::key, t2048, twenty48::draw, twenty48::sc, twenty48::over,
    "Slide matching tiles together.", "Arrows, or \x01\x03 \x02=up, both=down." },
  { "Hop", "hop", startHop, hop::key, tHop, hop::draw, hop::sc, hop::over,
    "Tidbit runs. Jump the boxes!", "\x02, Space or Up to jump." },
};
const int NGAMES = sizeof(GAMES) / sizeof(GAMES[0]);
