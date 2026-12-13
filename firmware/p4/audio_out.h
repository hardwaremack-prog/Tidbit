// Tidbit 2: where audio.cpp's synthesiser sends its sound (the board's ES8311 codec, firmware/p4/audio_out_p4.cpp)
#pragma once
#include <stddef.h>
bool audioOutBegin(int rate);                   // I2S + codec; false if the codec doesn't answer
void audioOutWrite(const void * stereo16, size_t bytes);   // signed 16-bit, left/right (waits for room)
