#!/bin/bash
# Builds the desktop simulator and saves a picture of every screen in sim/out/ (PNG).
# Needs g++ and Python 3 with Pillow, and the U8g2 Arduino library (cloned into sim/U8g2 if missing).
set -e
cd "$(dirname "$0")"
[ -d U8g2 ] || git clone -q --depth 1 --branch 2.35.30 https://github.com/olikraus/U8g2_Arduino U8g2
mkdir -p build out
if [ ! -f build/libu8g2.a ]; then
  for f in U8g2/src/clib/*.c; do gcc -O2 -c "$f" -IU8g2/src/clib -o build/$(basename "$f" .c).o; done
  ar rcs build/libu8g2.a build/*.o
fi
g++ -O1 -g -std=c++17 -Wall -Wno-unused-function -IU8g2/src -IU8g2/src/clib \
    sim.cpp ../firmware/src/ui.cpp ../firmware/src/games.cpp U8g2/src/U8g2lib.cpp build/libu8g2.a -lm -o build/tidbit-sim
python3 -c "import glob,os; [os.remove(p) for p in glob.glob('out/*.png')]"
OUT=out ./build/tidbit-sim
python3 - <<'PY'
import glob, os
from PIL import Image
for p in sorted(glob.glob('out/*.ppm')):
    Image.open(p).save(p[:-4] + '.png'); os.remove(p)
PY
