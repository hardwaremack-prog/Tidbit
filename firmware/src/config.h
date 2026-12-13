// Tidbit - a tiny Tidy gadget: NodeMCU ESP32 + the two-colour 0.96" OLED
// Pins, version and the little constants everything shares.
#pragma once

#define TIDBIT_VERSION "1.0.0"
#define TIDBIT2_VERSION "2.0.0"      // Tidbit 2: the Waveshare ESP32-P4 7" touch board (firmware/p4, -DTIDBIT_P4)
#ifdef TIDBIT_P4
#undef TIDBIT_VERSION
#define TIDBIT_VERSION TIDBIT2_VERSION
#define TIDBIT_MODEL "Tidbit 2"
#define TIDBIT_RAM_K 32768           // 32 MB of PSRAM in the P4's package
#define TIDBIT_KBD_MENU "USB keyboard / mouse"
#else
#define TIDBIT_MODEL "Tidbit"
#define TIDBIT_RAM_K 300             // what's free on a NodeMCU with Wi-Fi + Bluetooth running
#define TIDBIT_KBD_MENU "Bluetooth keyboard"
#endif

#ifndef TIDBIT_P4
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

#else
// ---- Tidbit 2: Waveshare ESP32-P4-WIFI6-Touch-LCD-7B. The 7" screen, touch, microSD and codec are on the board
// (firmware/p4); only the amplifier pin is used by the shared code. Keyboards and mice plug into its USB-A socket.
#define PIN_AMP_ENABLE    53
#endif

// ---- the hotspot (same address as TidyOS's)
#define AP_PASSWORD       "tidbit123"
#define AP_IP_1 10
#define AP_IP_2 1
#define AP_IP_3 1
#define AP_IP_4 250

#define SCREEN_W 128
#define SCREEN_H 64
#define YELLOW_Y 48          // the yellow strip starts here
