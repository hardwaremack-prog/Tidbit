# Tidbit

<p align="center"><img src="docs/brand/logo.png" alt="Tidbit logo" width="180"></p>

**A tiny Tidy gadget: small, but every bit useful.** Tidbit is a little classic-computer-shaped box with a cheap NodeMCU ESP32 and the $2 yellow-and-blue OLED inside. It turns the same pages Tidy OLED shows on the Pi 400 (weather, news, stocks, the sunlit earth, the clocks), plays five games and MIDI music on its own speaker, and keeps your files on a microSD card that goes in the front, where the floppy drive would be. Pair a Bluetooth keyboard, or just use the three buttons on top. Join its Wi-Fi and its web page opens with your **Files** at the top.

<p align="center">
  <img src="docs/case-front.png" alt="The Tidbit case from the front" width="48%">
  <img src="docs/case-back.png" alt="The back: USB-C charging, the power switch and vents" width="48%">
</p>

![Tidbit's faces](docs/faces.png)

<p align="center">
  <img src="docs/brand/poster.png" alt="Inside Tidbit: a see-through poster of every part" width="49%">
  <img src="docs/brand/ad.png" alt="A retro newspaper ad: The right size at the right price, only $195.00" width="49%">
</p>

**[Install it from your browser →](https://hardwaremack-prog.github.io/Tidbit/)** (Chrome or Edge on a computer)

> **New: [Tidbit 2](TIDBIT2.md)**, the big one. The same pages, games and music on the Waveshare ESP32-P4 7" touch board
> (32 MB of RAM), in a 7" version of the case that prints on a Bambu A1 mini, with **Tidbit Computer 32MB** on the back.
>
> <img src="docs/tidbit2-straight.png" alt="Tidbit 2" width="300">

## What it does

- **Turns pages, like Tidy OLED.** Its face, status, a big clock, a watch face, the weather with a little moving picture, the last 4 days of outside temperatures, news headlines (NPR, BBC or the New York Times), stocks, the sunlit earth, world time, today's affirmation, the color of the day, the board's own health, and the song that's playing. The hints sit in the yellow strip, the content in the blue part.
- **Has a face.** It smiles when all's well, gets sleepy late at night, sings along when music plays, and looks worried when the battery is low or there's no Wi-Fi.
- **Plays five games**: Snake, Blocks, Bricks, 2048 and Hop (Tidbit jumps the boxes). Each keeps its best score.
- **Plays music.** MIDI songs from the card's `/music` folder, one after another or shuffled, on an 8-voice chiptune synth through the speaker. F6 play/pause and F7 next work everywhere, like on Tidy OLED.
- **Has a stopwatch** with laps.
- **Pairs a Bluetooth keyboard or mouse**, from its own menu or from the web page. A mouse works too: move to change page, scroll, click.
- **Has a web page.** Files on the SD card (upload by dragging, download, rename, delete, new folder, play a song), a live copy of the screen with its buttons, music, Bluetooth pairing, Wi-Fi, settings and firmware updates.
- **Runs on a battery** and charges over USB-C, with the battery level on screen.

![The pages](docs/pages.png)

![The menu, games and tools](docs/apps.png)

![More pages](docs/more-pages.png)

*These pictures come from the real screen code running in the [simulator](#the-simulator).*

## The keyboard and mouse to match

![Tidbit Keyboard](docs/keyboard.png)

A full-size **Tidbit Keyboard** (65 MX-style keys, hand-wired, on a NodeMCU ESP32) and a one-button **Tidbit Mouse** (ESP32-C3 + PMW3610 optical sensor), both Bluetooth LE and both 3D-printed in the old 128K style. Parts, printing and wiring: **[accessories/](accessories/README.md)**.

<img src="docs/mouse.png" alt="Tidbit Mouse" width="60%">

## Parts (about $25–35)

| Qty | Part | Look for | About |
|---|---|---|---|
| 1 | **ESP32 NodeMCU** | NodeMCU-32S or ESP32 DevKit V1, 55 mm long or less, an original ESP32 (not S2 / S3 / C3) | $4–7 |
| 1 | **OLED** | 0.96" SSD1306 128×64 **I2C**, yellow/blue two-colour, 4 pins | $2–3 |
| 1 | **microSD module** | SPI micro SD adapter, 6 pins, about 42 × 24 mm | $1–2 |
| 1 | microSD card | any size, FAT32 | $4–6 |
| 1 | **Amp** | PAM8302 2.5 W mono amp board | $1–4 |
| 1 | **Speaker** | 28 mm round, 8 Ω, 0.5–1 W | $1–2 |
| 3 | **Buttons** | 6 × 6 × **13 mm** tactile switches (tall stem) | 30¢ |
| 1 | **LiPo battery** | 1S 3.7 V, 1000–1200 mAh, no bigger than **50 × 34 × 6 mm** (603450 / 503450), with protection | $5–8 |
| 1 | **Charger** | TP4056 **USB-C** with protection (6 pins: B+ B− OUT+ OUT− IN+ IN−) | $1 |
| 1 | **Boost** | MT3608 step-up module | $1 |
| 1 | **Switch** | SS12D00 mini slide switch | 20¢ |
| 2 | Resistors | 100 kΩ | 5¢ |
| 4 | Screws | **#6 × 1" drywall screws**, fine thread. ⚠️ **No longer than 1"**: the lower two point at the battery | 50¢ |
| | Wire, heat-shrink, foam tape, ~60 g of filament | | $3 |

Optional: a **Bluetooth LE** keyboard (a mini one with a touchpad is handy) or a BLE mouse. The same list as a spreadsheet: [BOM.csv](BOM.csv).

> **About Bluetooth keyboards:** Tidbit uses Bluetooth LE (it's the same code as TidyOS's VGA edition). Most keyboards sold as "Bluetooth 4.0 / 5.0" or "BLE" work. Some very cheap keyboards only speak the older "Classic" Bluetooth and won't show up. The three buttons and the web page always work.

## Wiring

![Wiring](docs/wiring.svg)

| From | To ESP32 |
|---|---|
| OLED VCC · GND · SDA · SCL | **3V3** · GND · **GPIO 21** · **GPIO 22** |
| microSD VCC · GND · CS · SCK · MISO · MOSI | **5V (VIN)** · GND · **GPIO 5** · **GPIO 18** · **GPIO 19** · **GPIO 23** |
| PAM8302 VIN · GND · A+ · A− · SD | 5V · GND · **GPIO 25** · GND · **GPIO 26** (speaker on its + / −) |
| Buttons ◀ · ● · ▶ (other legs to GND) | **GPIO 32** · **GPIO 33** · **GPIO 4** (BOOT works as ● too) |
| Battery level: switched battery + → 100 kΩ → **GPIO 34** → 100 kΩ → GND | |

**Power:** LiPo → TP4056 **B+ / B−**. TP4056 **OUT+** → switch → MT3608 **VIN+**; TP4056 **OUT−** → MT3608 **VIN−**. MT3608 **VOUT+** → ESP32 **VIN (5V)**, **VOUT−** → GND.

> ⚠️ **Set the MT3608 to 5.0 V before you connect it.** They often come set to 12 V or more. Power it from the battery, put a meter on VOUT, and turn the little brass screw until it reads 5.0 V.
>
> Switch Tidbit off before plugging the ESP32's own USB into a computer.

**Already have your OLED wired in line for The Shelf / TidyOS** (straight onto 27 · 14 · 12 · GND)? That works too: Tidbit looks there if there's no screen on 21 / 22.

## The case

Three printed parts, no supports. **v1.4 (not test printed yet):** bigger, deeper name on the back, and holes countersunk for #6 × 1" drywall screws. From v1.3: the top corners now have a full 2 mm wall and the back is full width. From v1.2: the screen surround now sits flat on the plate instead of printing in mid-air, and the front and back have a tear-off brim (same names without `_brim` for the plain parts). Open [`case/tidbit_case.scad`](case/tidbit_case.scad) in OpenSCAD to change sizes; the STL files are ready to print:

| File | Print it |
|---|---|
| [`tidbit_front_brim.stl`](case/stl/tidbit_front_brim.stl) | front face down, 0.2 mm layers, 3 walls, 15% infill |
| [`tidbit_back_brim.stl`](case/stl/tidbit_back_brim.stl) | back face down |
| [`tidbit_button_bar.stl`](case/stl/tidbit_button_bar.stl) | flat |

It's 61 × 69 × 72 mm, shaped like the old 128K: a stepped-in base with a shadow line across the front, cooling vents low on both sides, a sloped back with vents, and **Tidbit Computer 512K** pressed into the back. The microSD card goes in the front slot (contacts down, like a floppy). The battery's charging USB-C and the power switch are on the back, and the ESP32's own USB is on the left side for updates. The speaker sits behind the grille on the right.

![Where everything goes](docs/case-inside.png)

![The name on the back](docs/case-label.png)

### Putting it together

1. **Screen:** push the OLED into the frame behind the window, pins on top, and dab hot glue at the sides.
2. **Buttons:** press the three tactile switches into the button bar, bend their legs flat and solder a wire to one leg of each and a shared ground to the others. The bar rests on the two ledges under the top with the stems through the holes.
3. **microSD:** lay the module on the shelf between the little fences, socket forward, right behind the slot. A dot of glue holds it.
4. **Speaker:** glue it into the ring behind the right-side grille. The PAM8302 and the MT3608 sit on the shelf beside the SD module (foam tape).
5. **Battery:** slide it in under the shelf.
6. **Back cap:** the TP4056 goes between the rails on its floor, USB-C into the hole. Glue the slide switch behind its slot. Stick the ESP32 to the back with foam tape, chip side to the back, standing on the ledge, its USB end against the left wall at the side hole.
7. Check the wiring and the 5 V, push the battery all the way forward, slide the cap on, and turn the four #6 × 1" drywall screws in from the back **by hand** until snug.

> ⚠️ **Never use screws longer than 1" (25 mm).** The two lower ones point at the LiPo battery. A 1¼" screw would go into it, and a punctured LiPo can catch fire. The old M3 × 25 mm screws sink too deep in this back (v1.4 and up), so don't use those either.

## Install the firmware

**The easy way:** open **[hardwaremack-prog.github.io/Tidbit](https://hardwaremack-prog.github.io/Tidbit/)** in Chrome or Edge, plug the ESP32 in, and press **Install**.

**Updates:** download [`flash/tidbit-update.bin`](flash/tidbit-update.bin) and use **Update firmware** on Tidbit's web page, or run the web flasher again (it keeps your settings if you don't erase).

**Build it yourself:** `pio run -d firmware -e tidbit -t upload` (PlatformIO). GitHub Actions builds every change and puts the result in [`flash/`](flash/).

## Using it

**The three buttons on top:**

| | On the pages | In the menu | In games |
|---|---|---|---|
| ◀ / ▶ | page before / after | up / down | left / right (hold to repeat) |
| ● tap | open the menu | open | turn, serve, jump, start |
| ● hold | hold this page (or let it turn) | back | pause / back |
| ◀ + ▶ together | | | down (drop in Blocks, slide down in 2048) |

**A keyboard (Bluetooth, or your computer's on the web page):** arrows or W A S D, **Enter** = ●, **Esc** = back, **Space** holds the page / fires / jumps, **Tab** swaps news and stocks, **M** menu, **F6** play / pause, **F7** next song, **F8** pause (or screen off on the pages), **F9** back to the menu, **+ / −** volume, **R** reset and **L** lap on the stopwatch.

**The menu:** Back to the pages · Games · Music · Stopwatch · Go to a page · Bluetooth keyboard · Wi-Fi & web page · Volume · Screen off · Restart.

### The web page

Join **Tidbit-XXXX** (password `tidbit123`) and the page opens by itself, or go to **http://10.1.1.250**. Once Tidbit is on your home Wi-Fi you can also use **http://tidbit-xxxx.local** (the name is on the Status page).

![The web page](docs/web-page.png)

- **Files** (at the top): the SD card's folders. Drag files in to upload, click to open, ⬇ to download, ✎ to rename, 🗑 to delete, ▶ to play a song.
- **The screen:** a live copy of the OLED with the three buttons. Click it and your computer's keyboard works too.
- **Music**, **Bluetooth keyboard**, **Wi-Fi**, **Settings** (town, time zone, news source, stocks on/off, °F/°C, seconds per page, which pages turn, brightness, dim time, screen upside down, keep the hotspot on, the network name) and **Update firmware**.

The weather finds your town from your internet address. If it's wrong, type your town in Settings.

### Music

Put `.mid` files in the card's `/music` folder (sub-folders work too). Play them from the menu, the web page, or F6. Free MIDI files are everywhere: search for a song's name plus "MIDI".

## The simulator

`sim/run.sh` builds the real screen code (`firmware/src/ui.cpp` and `games.cpp`) on a PC, presses the keys, and saves a picture of every screen in `sim/out/`. It needs g++ and Python with Pillow. That's how the pictures above were made, and it's a quick way to try a change to a page or a game before flashing.

## Troubleshooting

- **Blank screen:** check VCC is on **3V3** and SDA / SCL aren't swapped. Upside down? Tick "Screen upside down" in Settings.
- **"No SD card in the slot":** the card must be FAT32. Try pushing it in until it clicks, or another card.
- **No sound:** turn the volume up (menu → Volume, or +). Check the PAM8302's SD pin goes to GPIO 26. A hum? Put a 1 µF capacitor in series with A+.
- **Keyboard doesn't show up:** put it in pairing mode right before you press Look, and keep it close. It needs to be a Bluetooth LE keyboard.
- **No weather or news:** join your home Wi-Fi on the web page. The hotspot alone has no internet.
- **Battery says "not wired":** add the two 100 kΩ resistors to GPIO 34.
- **It keeps restarting with an in-line OLED:** that's GPIO 12; wire the screen to 21 / 22 instead.

## Made from

Tidbit's pages are drawn the same way as [Tidy OLED](https://github.com/hardwaremack-prog/tidy-oled-pi), and its Bluetooth keyboard code, fonts, world map and color list come from [TidyOS](https://github.com/hardwaremack-prog/TidyOS-ESP32). It uses [U8g2](https://github.com/olikraus/u8g2) and [NimBLE-Arduino](https://github.com/h2zero/NimBLE-Arduino). Weather from [Open-Meteo](https://open-meteo.com).
