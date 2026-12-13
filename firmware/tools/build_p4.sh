#!/usr/bin/env bash
# Builds Tidbit 2 (Waveshare ESP32-P4-WIFI6-Touch-LCD-7B) with arduino-cli and arduino-esp32 core 3.3.x
# (the ESP32-P4 isn't in core 2.x, which Tidbit's PlatformIO build uses). Tidbit's own code from src/ is used
# as it is, except main.cpp and ble_kbd.cpp, which p4/ replaces (the 7" screen + touch, USB keyboards).
#
#   firmware/tools/build_p4.sh            -> firmware/.p4build/tidbit2.bin (whole flash) and tidbit2-update.bin
#
# Needs: arduino-cli, the esp32 core 3.3.x installed (Boards Manager, or set P4_USER_DIR to a sketchbook with it
# in hardware/espressif/esp32 with P4_VENDOR=espressif), and U8g2 2.35.x in the libraries.
set -euo pipefail
cd "$(dirname "$0")/.."
OUT=.p4build
rm -rf "$OUT/tidbit2"; mkdir -p "$OUT/tidbit2"
for f in src/*; do case "$(basename "$f")" in main.cpp|ble_kbd.cpp) ;; *) cp "$f" "$OUT/tidbit2/";; esac; done
cp p4/* "$OUT/tidbit2/"
FQBN="${P4_VENDOR:-esp32}:esp32:esp32p4:ChipVariant=postv3,PSRAM=enabled,FlashSize=32M,FlashMode=qio,USBMode=hwcdc,CDCOnBoot=default,PartitionScheme=custom"
EXTRA=()
[ -n "${P4_TOOLS_PROPS:-}" ] && read -r -a EXTRA <<< "$P4_TOOLS_PROPS"
arduino-cli compile --fqbn "$FQBN" "${EXTRA[@]}" \
  --build-property "compiler.cpp.extra_flags=-DTIDBIT_P4" \
  --build-property "compiler.c.extra_flags=-DTIDBIT_P4" \
  --build-property "upload.maximum_size=6291456" \
  --build-path "$OUT/build" "$OUT/tidbit2"
B=$OUT/build
APP0=$(find "${P4_CORE_DIR:-$HOME/.arduino15/packages/esp32/hardware/esp32}" -name boot_app0.bin | head -1)
ESPTOOL=${ESPTOOL:-esptool}                    # esptool 5 (pip install esptool, or the core's own copy)
"$ESPTOOL" --chip esp32p4 merge-bin -o "$OUT/tidbit2.bin" --flash-mode qio --flash-freq 80m --flash-size 32MB \
  0x2000 "$B/tidbit2.ino.bootloader.bin" 0x8000 "$B/tidbit2.ino.partitions.bin" 0xe000 "$APP0" 0x10000 "$B/tidbit2.ino.bin"
cp "$B/tidbit2.ino.bin" "$OUT/tidbit2-update.bin"
ls -la "$OUT"/*.bin
