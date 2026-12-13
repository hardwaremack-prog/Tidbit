// The microSD card: an SPI card reader on Tidbit, the board's own 4-bit SD/MMC slot on Tidbit 2 (ESP32-P4).
// Everything else just says SD.
#pragma once
#ifdef TIDBIT_P4
#include <SD_MMC.h>
#define SD SD_MMC
#else
#include <SD.h>
#endif
