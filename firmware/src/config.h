// Tidbit - a tiny Tidy gadget: NodeMCU ESP32 + the two-colour 0.96" OLED
// Pins, version and the little constants everything shares.
#pragma once

#define TIDBIT_VERSION "1.0.0"

// ---- the screen: SSD1306 128x64 (yellow strip = the bottom 16 rows, pins on top, as on TidyOS)
#define PIN_OLED_SDA      21
#define PIN_OLED_SCL      22
// ...or plugged straight onto the board in line, as on The Shelf / TidyOS: SDA 27, SCL 14, power from 12
#define PIN_INLINE_SDA    27
#define PIN_INLINE_SCL    14
#define PIN_INLINE_PWR    12

// ---- the three buttons on top (to ground, internal pull-ups).  BOOT works as the middle one too.
#define PIN_BTN_LEFT      32
#define PIN_BTN_OK        33
#define PIN_BTN_RIGHT     4
#define PIN_BTN_BOOT      0

// ---- microSD (the "floppy slot"), VSPI
#define PIN_SD_CS         5
#define PIN_SD_SCK        18
#define PIN_SD_MISO       19
#define PIN_SD_MOSI       23

// ---- sound: the ESP32's own DAC on GPIO 25 into a PAM8302 amp; GPIO 26 switches the amp on (no hiss when quiet)
#define PIN_AUDIO_DAC     25
#define PIN_AMP_ENABLE    26

// ---- battery: 100k / 100k divider from the cell's + to GPIO 34 (input only, ADC1)
#define PIN_BATT_SENSE    34
#define BATT_DIVIDER      2.0f

// ---- the hotspot (same address as TidyOS's)
#define AP_PASSWORD       "tidbit123"
#define AP_IP_1 10
#define AP_IP_2 1
#define AP_IP_3 1
#define AP_IP_4 250

#define SCREEN_W 128
#define SCREEN_H 64
#define YELLOW_Y 48          // the yellow strip starts here
