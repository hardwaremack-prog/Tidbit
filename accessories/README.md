# Tidbit Keyboard and Tidbit Mouse

A real, full-size keyboard and a one-button mouse to match Tidbit, in the style of the old 128K ones. Both are **Bluetooth LE**, so Tidbit pairs with them like any other keyboard (menu → Bluetooth keyboard → Pair), and so do phones, tablets and computers.

![Tidbit Keyboard](../docs/keyboard.png)

![Tidbit Mouse](../docs/mouse.png)

Install the firmware from the [web flasher](https://hardwaremack-prog.github.io/Tidbit/) (it has a button for each), or build it with PlatformIO from `keyboard/firmware` and `mouse/firmware`.

---

## Tidbit Keyboard

65 keys: a normal typing layout plus arrow keys, with **Fn** for F1–F12 (Fn + the number row), Delete (Fn + del), ` (Fn + esc), Home / Page Up / Page Down / End (Fn + the arrows) and volume (Fn + M , .). Esc, F6–F9, Tab and the arrows are exactly what Tidbit uses.

It's 285 × 133 mm, about the size of a compact keyboard, and uses ordinary **MX-style switches** on standard 19.05 mm spacing, so any MX keycaps fit.

### Parts (about $40–55)

| Qty | Part | About |
|---|---|---|
| 1 | NodeMCU ESP32 (the same board as Tidbit), **without pin headers** if you can, or remove them | $4–7 |
| 65 | MX-style switches (Gateron, Outemu or similar, any feel you like) | $12–25 |
| 65 | 1N4148 diodes | $2 |
| | Keycaps: a blank **XDA or DSA** set with 1u, 1.5u and 2u keys, or print them (`cap_1u`, `cap_1_5u`, `cap_2u`): 59 × 1u, 2 × 1.5u, 4 × 2u | $10–20 |
| 1 | 10 kΩ resistor (pull-up for column 14 on GPIO 35) | |
| 1 | LiPo 1000–2000 mAh, flat (e.g. 103450 or 104050) | $6–9 |
| 1 | TP4056 **USB-C** charger with protection | $1 |
| 1 | MT3608 boost, **set to 5.0 V before connecting** | $1 |
| 1 | SS12D00 slide switch | 20¢ |
| 2 | 100 kΩ resistors (battery level, GPIO 34) | |
| 8 | M3 × 8 mm countersunk screws | |
| | 26–28 AWG wire, ~350 g of filament | |

### Printing

Too wide for most printers in one piece, so the top comes in two halves that meet along the gaps between the keys, and the bottom plate is split somewhere else so it ties the halves together.

| File | Print it |
|---|---|
| `tidbit_keyboard_top_left.stl`, `tidbit_keyboard_top_right.stl` | as they are (switch plate down), 0.2 mm, 4 walls |
| `tidbit_keyboard_bottom_left.stl`, `tidbit_keyboard_bottom_right.stl` | flat |
| `tidbit_keyboard_bezel_left.stl`, `tidbit_keyboard_bezel_right.stl` | flat: the raised frame round the keys |
| `tidbit_keyboard_feet.stl` | two back feet that tilt it up |
| `tidbit_keyboard_cap_*.stl` (optional) | top down, 0.12 mm layers |

Glue the two top halves together (they key into each other along the zig-zag), then screw on both bottom halves. Glue the bezel on top.

### Wiring (hand-wired matrix)

5 rows × 14 columns. Every switch gets a **1N4148 diode** from one pin to its **row** wire, the black band toward the row. The other switch pin goes to its **column** wire.

| | ESP32 pins |
|---|---|
| Rows 1–5 (top row first) | **4, 5, 13, 15, 16** |
| Columns 1–14 (left first) | **12, 14, 17, 18, 19, 21, 22, 23, 25, 26, 27, 32, 33, 35** (add a 10 kΩ from 35 to 3V3) |
| Battery level | switched battery + → 100 kΩ → **34** → 100 kΩ → GND |
| Power | LiPo → TP4056 → switch → MT3608 (5.0 V) → **VIN**, grounds together |

Columns go by position in the row: in the bottom row, ctrl is column 1, fn 2, opt 3, cmd 4, the three space keys 5–7 (all three are Space), opt 8, ← 9, ↓ 10, → 11.

**Hold BOOT for 3 seconds** to forget old pairings.

---

## Tidbit Mouse

One big button like the old mouse (the left button, OK on Tidbit), plus an optional little side button (the right button, back on Tidbit). It uses a **PixArt PMW3610** optical sensor, the low-power one that ZMK keyboard builders use, so there's no sensor firmware to upload.

![Inside the mouse](../docs/mouse-inside.png)

### Parts (about $25–40)

| Qty | Part | About |
|---|---|---|
| 1 | ESP32-C3 SuperMini | $2–3 |
| 1 | PMW3610 sensor module **with its lens** (sold for DIY mice and ZMK trackballs) | $8–25 |
| 1 | Microswitch, Omron D2F-01F or similar (12.8 × 5.8 × 6.5 mm) | $1 |
| 1 | Optional small side switch (6 × 6 tactile) | |
| 1 | LiPo 500 mAh, 30 × 20 × 6 mm (602030) | $4 |
| 1 | TP4056 **USB-C** charger with protection | $1 |
| 1 | SS12D00 slide switch | 20¢ |
| 2 | 100 kΩ resistors | |
| 4 | M2.5 × 8 countersunk screws, 2 × M2 × 6 for the sensor | |
| | Stick-on PTFE mouse feet (or felt pads) | $3 |

### Printing

| File | Print it |
|---|---|
| `tidbit_mouse_top.stl` | top face down. The big button is a flap in the top that flexes at the back: PLA or PETG both work. |
| `tidbit_mouse_base.stl` | flat |

### Wiring

| From | To ESP32-C3 SuperMini |
|---|---|
| PMW3610 VDD · GND · SCLK · SDIO · NCS | **3V3** · GND · **GPIO 4** · **GPIO 6** · **GPIO 7** |
| Big button (other leg to GND) | **GPIO 10** |
| Side button (other leg to GND) | **GPIO 20** |
| Battery level: switched battery + → 100 kΩ → GPIO 3 → 100 kΩ → GND | **GPIO 3** |
| Power: LiPo → TP4056 → switch → **5V** pin (its regulator makes 3.3 V) | |

The USB-C to charge it comes out of the front, where the old mouse's cord was.

**Lens height:** the sensor's lens should sit about 2.4 mm above the desk. Mount the module on the two posts with its lens through the window; if it doesn't track well, change `sensor_post_h` in `tidbit_mouse.scad` (or add a washer) and try again. If the pointer moves the wrong way, change `INVERT_X`, `INVERT_Y` or `SWAP_XY` at the top of `mouse/firmware/src/main.cpp`.

**Hold BOOT for 3 seconds** to forget old pairings.
