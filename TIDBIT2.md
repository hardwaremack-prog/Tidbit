# Tidbit 2

<p align="center"><img src="docs/tidbit2-front.png" alt="Tidbit 2" width="70%"></p>

**Tidbit, grown up.** The same little classic-computer case and the same pages, games and music, built around the
**Waveshare ESP32-P4-WIFI6-Touch-LCD-7B**: a 7" 1024 × 600 touch screen, a 400 MHz dual-core ESP32-P4 with
**32 MB of RAM** (Tidbit had 520 KB, hence "512K" on its back; this one says **32MB**), Wi-Fi 6 through its ESP32-C6,
a speaker, a microSD slot and a USB-A socket.

| | Tidbit | Tidbit 2 |
|---|---|---|
| Board | NodeMCU ESP32 | Waveshare ESP32-P4-WIFI6-Touch-LCD-7B |
| RAM | 520 KB | 32 MB PSRAM (+ 768 KB) |
| Screen | 0.96" OLED, 128 × 64 | 7" IPS touch, 1024 × 600 |
| Buttons | three on top | three big touch buttons on the screen |
| Keyboard / mouse | Bluetooth LE | USB (the USB-A socket; wireless ones with a dongle too) |
| Case | 61 × 69 × 72 mm | 176 × 98 × 172 mm |
| Back label | Tidbit Computer 512K | Tidbit Computer 32MB |

## What's on the screen

Tidbit's pages are still drawn by Tidbit's own code (`firmware/src/ui.cpp` and `games.cpp`, the same files as the
little one), then shown 7 times bigger as a glowing dot-matrix OLED, blue with the yellow strip, like the real one.
Under it are three touch buttons that work like the case buttons on Tidbit:

![Tidbit 2's screen](docs/tidbit2-pages.png)

| | On the pages | In the menu | In games |
|---|---|---|---|
| ◀ / ▶ (touch) | page before / after | up / down | left / right (hold to repeat) |
| ● tap | open the menu | open | turn, serve, jump, start |
| ● hold | hold this page | back | pause / back |
| swipe the picture left / right | next / last page | | |
| swipe up / down | | up / down | up / down |
| tap the picture | same as ● | | |

A **USB keyboard** works like a Bluetooth one on Tidbit (arrows, Enter, Esc, Space, F6 / F7 music and the rest), and a
**USB mouse** moves through the pages and menus (click = ●, right click = back, wheel = up / down).
The **brightness** setting on the web page sets the backlight, and it dims after the same quiet time.

The web page, files on the microSD card, MIDI music, the games, the weather, news and stocks all work as on Tidbit.

## Parts

| Qty | Part | About |
|---|---|---|
| 1 | **Waveshare ESP32-P4-WIFI6-Touch-LCD-7B** (comes with its speaker) | $47 |
| 1 | microSD card, FAT32 | $5 |
| 1 | *Optional:* **microSD extension cable** ("TF to micro SD extension", 15–25 cm flat cable) so the card goes in the front "floppy slot" | $3–6 |
| 4 | M3 × 30 mm countersunk screws | 50¢ |
| 4 | 1–2 mm foam pads (or double-sided foam tape) for the ends of the board posts | |
| | About 300 g of PLA or PETG | $6 |
| | *Optional:* a USB keyboard and mouse | |

Without the extension cable, the card goes straight in the board's own slot before you close the case.

## The case: yes, it prints on the A1 mini

Every part fits the Bambu Lab A1 mini's 180 × 180 × 180 mm bed with no supports. The front is the biggest at
176 × 173 mm, so leave the brim off and put it in the middle of the plate.

| File | Size on the plate | Print it |
|---|---|---|
| [`tidbit2_front.stl`](case/stl/tidbit2_front.stl) | 176 × 173 × 70 mm | screen side down, 0.2 mm layers, 3 walls, 15% infill, **no brim** |
| [`tidbit2_back.stl`](case/stl/tidbit2_back.stl) | 176 × 171 × 91 mm | back down (the four board posts stand up) |
| [`tidbit2_sd_holder.stl`](case/stl/tidbit2_sd_holder.stl) | 32 × 22 × 4 mm | flat (only with the extension cable) |

Each shell is a long print, roughly an overnight job. PLA is fine. There are vents low on both sides, on the sloped top
and across the back.

<p align="center">
  <img src="docs/tidbit2-straight.png" alt="From the front" width="32%">
  <img src="docs/tidbit2-side.png" alt="The left side: the USB ports and power switch" width="32%">
  <img src="docs/tidbit2-back.png" alt="The back: Tidbit Computer 32MB" width="32%">
</p>

**Measure before you print the back.** Waveshare's drawings give every size except how thick the screen is. In
[`case/tidbit2_case.scad`](case/tidbit2_case.scad), `stack` is the distance from the front of the glass to the back
of the circuit board (7.6 mm is set). Measure the board with a ruler or calipers, change `stack`, and export
the back again (OpenSCAD: `-D part="back"`). The front shell doesn't depend on it.

What's where (seen from the front):

- **Left side:** one slot for the USB-A (keyboard / mouse), USB-C and USB-C **UART** ports, and a slot above it for the **ON / OFF** switch.
- **Right side:** the speaker grille, and two pin holes up high for **BOOT** and **RESET**.
- **Front:** the screen, Tidbit's face with a **2**, and the floppy slot.
- **Back:** **Tidbit Computer 32MB** in a maker's-plate frame.

### Putting it together

1. **Screen:** lay the front shell face down on a towel and drop the board in, glass first. The four corner guides
   hold it square behind the window. The USB ports go to the left.
2. **Speaker:** stick it in the cradle low on the right, behind the grille, and plug it into the board's speaker socket.
3. **microSD:** either push the card into the board's own slot (bottom edge), or plug the extension cable into it,
   lay the cable's socket board on the ledge behind the floppy slot and clip it down with the SD holder.
4. **Back:** stick a foam pad on the end of each of the back's four posts. They press on the board's four mounting holes
   (the little pins go into the holes) and hold the screen against the front.
5. Slide the back on and fit the four M3 screws.

## Install the firmware

**From the browser:** open **[hardwaremack-prog.github.io/Tidbit](https://hardwaremack-prog.github.io/Tidbit/#tidbit2)** in Chrome or Edge,
plug the board's **UART** USB-C port in, and press **Install Tidbit 2**.

This writes the whole board, so it replaces TidyOS Pro and The Shelf if they're on it. They go back on from the
Tidy Pro Plus flasher at any time. Leave **Erase** off and the touch set-up from TidyOS Pro stays. Join Wi-Fi on Tidbit 2's own web page, as on Tidbit.

**Updates:** [`flash/tidbit2-update.bin`](flash/tidbit2-update.bin) with **Update firmware** on Tidbit 2's web page.

**Build it yourself:** `firmware/tools/build_p4.sh` (arduino-cli with arduino-esp32 core 3.3.x and U8g2). The ESP32-P4
is only in core 3.x, so Tidbit 2 doesn't use Tidbit's PlatformIO build. It uses Tidbit's `firmware/src/` as it is,
except `main.cpp` and `ble_kbd.cpp`, which `firmware/p4/` replaces:

| `firmware/p4/` | What it does |
|---|---|
| `main_p4.cpp` | start-up, settings, the touch buttons, the SD/MMC card |
| `tidbit_screen.h` | the 7" panel (EK79007, MIPI-DSI), the big dot-matrix OLED, the GT911 touch screen |
| `usb_input_p4.cpp` | USB keyboards and mice (HID boot protocol), in place of Bluetooth |
| `audio_out_p4.cpp` | sound through the ES8311 codec and amplifier |

The panel, touch and codec start-up come from TidyOS Pro's port to this board, which runs on it already.

## With TidyOS Pro and The Shelf (triple boot)

Tidbit 2 can share the board with TidyOS Pro and The Shelf, like Wayne's board: on the
**[Tidy Pro Plus flasher](https://hardwaremack-prog.github.io/Tidy-Pro-Plus/)**, pick **ESP32-P4 7" touch** and
**Triple boot**. After every restart the touch boot menu comes up with three tiles: **TidyOS Pro**, **The Shelf** and
**Tidbit 2**. It starts the one used last after its countdown. Tidbit 2's **Restart** (in its menu) goes back to the boot menu.

In the triple boot, update Tidbit 2 by installing the triple boot again (leave Erase off). Its own **Update firmware**
button is turned off there, because the update would land on TidyOS Pro's slot.

## Not tried on the real board yet

It builds, but nobody has run it on the board yet. Tidbit 2's screen, touch and speaker use the same start-up code as TidyOS Pro's boot menu and The Shelf on this board.
The case is printed from Waveshare's drawings and hasn't been test-fitted. If something's off, the serial port (the UART USB-C,
115200 baud) says what started and what didn't, lines starting `[Tidbit 2]`.
