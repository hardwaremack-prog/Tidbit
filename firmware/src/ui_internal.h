// Shared between ui.cpp (pages, menu, tools) and games.cpp
#pragma once
#include <U8g2lib.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <initializer_list>
#include "tidbit.h"

extern U8G2 * G;
#define g (*G)

extern bool s_moving;        // this frame moves: draw again soon
extern bool s_fromBtn;       // the key being handled came from the case's buttons (not a keyboard)

void centre(int y, const char * t);
void fitStr(int x, int y, const char * t, int maxW = 128);
void hint(int y, const char * t);          // a line of hints; \x01 = left button, \x02 = middle, \x03 = right
void yellowHints(const char * t);          // hints in the yellow strip, with the time
void localNow(struct tm * t);
uint32_t rnd();

struct GameDef {
  const char * name, * id;
  void (*start)();
  void (*key)(Key k);
  bool (*tick)(uint32_t now);     // true = changed
  void (*draw)();
  int  (*score)();
  bool (*over)();
  const char * help1, * help2;    // how to play (buttons / keyboard)
};
extern const GameDef GAMES[];
extern const int NGAMES;
