// Tidbit 2: sound out through the Waveshare ESP32-P4-WIFI6-Touch-LCD-7B's ES8311 codec and its speaker amplifier
// (I2S: MCLK 13, BCLK 12, LRCK 10, DOUT 9; the amplifier's enable on GPIO 53 is switched by audio.cpp).
// The codec shares I2C bus 0 (SDA 7, SCL 8) with the touch screen. Same settings as TidyOS Pro on this board.
#include <Arduino.h>
#include <Wire.h>
#include <ESP_I2S.h>
#include "audio_out.h"
#include "tidbit_screen.h"
extern "C" {
#include "p4_es8311.h"
}

static I2SClass s_i2s;
static bool s_ok = false;

bool audioOutBegin(int rate)
{
  s_i2s.setPins(12, 10, 9, -1, 13);              // BCLK, LRCK (WS), DOUT, DIN, MCLK
  if (!s_i2s.begin(I2S_MODE_STD, rate, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO)) return false;
  tscreen::I2CGuard lk;
  es8311_handle_t c = es8311_create(0, ES8311_ADDRRES_0);
  if (!c) return false;
  es8311_clock_config_t ck = {};
  ck.mclk_inverted = false; ck.sclk_inverted = false; ck.mclk_from_mclk_pin = true;
  ck.mclk_frequency = rate * 256; ck.sample_frequency = rate;
  if (es8311_init(c, &ck, ES8311_RESOLUTION_16, ES8311_RESOLUTION_16) != ESP_OK) return false;
  es8311_sample_frequency_config(c, ck.mclk_frequency, ck.sample_frequency);
  es8311_microphone_config(c, false);
  es8311_voice_volume_set(c, 78, nullptr);       // Tidbit's own volume (0..10) does the rest
  s_ok = true;
  Serial.println("[Tidbit 2] speaker: ES8311 ready");
  return true;
}

void audioOutWrite(const void * buf, size_t bytes)
{
  if (s_ok) s_i2s.write((const uint8_t *)buf, bytes);
  else vTaskDelay(pdMS_TO_TICKS(10));
}
