# Draws docs/wiring.svg: every wire from the parts to the ESP32 board.
W, H = 1000, 760
out = []
def t(x, y, s, size=14, anchor='start', weight='normal', fill='#2b2a33'):
    out.append(f'<text x="{x}" y="{y}" font-size="{size}" text-anchor="{anchor}" font-weight="{weight}" fill="{fill}">{s}</text>')
def box(x, y, w, h, title, fill, sub=''):
    out.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="12" fill="{fill}" stroke="#2b2a33" stroke-width="1.5"/>')
    t(x + w / 2, y + 22, title, 15, 'middle', 'bold')
    if sub: t(x + w / 2, y + 40, sub, 12, 'middle', fill='#55525f')
def wire(pts, color):
    d = 'M' + ' L'.join(f'{x},{y}' for x, y in pts)
    out.append(f'<path d="{d}" fill="none" stroke="{color}" stroke-width="3" stroke-linejoin="round" stroke-linecap="round"/>')
    for x, y in (pts[0], pts[-1]): out.append(f'<circle cx="{x}" cy="{y}" r="4" fill="{color}"/>')
RED, BLK, BLU, GRN, ORG, PUR, YEL, GRY = '#d7263d', '#2b2a33', '#1b75bb', '#2e9e5b', '#f08a24', '#7b4fc9', '#e0b000', '#8a8794'

# the ESP32 board
ex, ey, ew, eh = 400, 90, 200, 470
box(ex, ey, ew, eh, 'ESP32 NodeMCU', '#f3d7d2', 'chip side down, pins toward you')
L = {'3V3': 150, 'GND ': 180, 'GPIO 21': 230, 'GPIO 22': 260, 'GPIO 25': 340, 'GPIO 26': 370, 'GPIO 34': 470}
R = {'VIN / 5V': 150, 'GND': 180, 'GPIO 5': 230, 'GPIO 18': 260, 'GPIO 19': 290, 'GPIO 23': 320, 'GPIO 32': 380, 'GPIO 33': 410, 'GPIO 4': 440}
for n, y in L.items(): t(ex + 10, y + 5, n.strip(), 13); out.append(f'<circle cx="{ex}" cy="{y}" r="5" fill="#fff" stroke="#2b2a33"/>')
for n, y in R.items(): t(ex + ew - 10, y + 5, n, 13, 'end'); out.append(f'<circle cx="{ex+ew}" cy="{y}" r="5" fill="#fff" stroke="#2b2a33"/>')

# OLED
box(60, 70, 190, 220, 'OLED 0.96"', '#d6e8f7')
for i, (n, y, c, pin) in enumerate([('VCC', 150, RED, '3V3'), ('GND', 180, BLK, 'GND '), ('SDA', 230, BLU, 'GPIO 21'), ('SCL', 260, GRN, 'GPIO 22')]):
    t(240, y + 5, n, 13, 'end'); wire([(250, y), (ex, L[pin])], c)
t(155, 112, 'yellow / blue, I2C', 12, 'middle', fill='#55525f'); t(155, 128, 'pins on top, the yellow', 12, 'middle', fill='#55525f'); t(155, 144, 'strip at the bottom', 12, 'middle', fill='#55525f')

# amp + speaker
box(60, 315, 190, 150, 'PAM8302 amp', '#efe1f7', '+ 28 mm speaker')
for n, y, c, to in [('A+', 340, PUR, L['GPIO 25']), ('SD', 370, ORG, L['GPIO 26'])]:
    t(240, y + 5, n, 13, 'end'); wire([(250, y), (ex, to)], c)
t(70, 400, 'A-  and GND  → GND', 12); t(70, 418, 'VIN  → 5V (after the boost)', 12); t(70, 436, '+ / -  → the speaker', 12)

# SD module
box(750, 190, 200, 160, 'microSD module', '#e5def7', 'the "floppy slot"')
for n, y, c, pin in [('CS', 230, ORG, 'GPIO 5'), ('SCK', 260, GRN, 'GPIO 18'), ('MISO', 290, BLU, 'GPIO 19'), ('MOSI', 320, PUR, 'GPIO 23')]:
    t(760, y + 5, n, 13); wire([(ex + ew, R[pin]), (750, y)], c)
t(850, 345, 'VCC → 5V,  GND → GND', 12, 'middle', fill='#55525f')

# buttons
box(750, 365, 200, 130, 'Buttons on top', '#fdf1c7', 'other leg of each → GND')
for n, y, c, pin in [('◀  left', 425, YEL, 'GPIO 32'), ('●  middle', 450, YEL, 'GPIO 33'), ('▶  right', 475, YEL, 'GPIO 4')]:
    t(760, y + 5, n, 13); wire([(ex + ew, R[pin]), (720 - (pin == 'GPIO 33') * 15 - (pin == 'GPIO 4') * 30, R[pin]), (720 - (pin == 'GPIO 33') * 15 - (pin == 'GPIO 4') * 30, y), (750, y)], c)

# power
py = 610
box(40, py, 150, 90, 'LiPo 1S', '#d9f0df', '1000-1200 mAh')
box(230, py, 160, 90, 'TP4056 USB-C', '#fbe3c4', 'charger, on the back')
box(430, py, 120, 90, 'Switch', '#eee', 'on the back')
box(590, py, 160, 90, 'MT3608 boost', '#fbe3c4', 'set to 5.0 V first!')
wire([(190, py + 35), (230, py + 35)], RED); t(210, py + 28, 'B+', 11, 'middle')
wire([(190, py + 60), (230, py + 60)], BLK); t(210, py + 75, 'B-', 11, 'middle')
wire([(390, py + 35), (430, py + 35)], RED); t(410, py + 28, 'OUT+', 11, 'middle')
wire([(550, py + 35), (590, py + 35)], RED)
wire([(750, py + 35), (970, py + 35), (970, 120), (640, 120), (640, R['VIN / 5V']), (ex + ew, R['VIN / 5V'])], RED); t(960, py + 28, 'OUT+ → VIN / 5V', 12, 'end')
wire([(750, py + 60), (988, py + 60), (988, 100), (660, 100), (660, R['GND']), (ex + ew, R['GND'])], BLK); t(960, py + 78, 'OUT- → GND', 12, 'end')
wire([(390, py + 60), (410, py + 60), (410, 728), (570, 728), (570, py + 60), (590, py + 60)], BLK); t(490, 746, 'OUT- → VIN-  (ground)', 11, 'middle')
# battery divider
wire([(490, py), (490, 585), (330, 585), (330, L['GPIO 34']), (ex, L['GPIO 34'])], GRY)
t(505, 595, 'battery level: switched + → 100k → GPIO 34 → 100k → GND', 12, fill='#55525f')

t(W / 2, 40, 'Tidbit wiring', 22, 'middle', 'bold')
t(W / 2, 62, 'Every GND goes to GND. The OLED can also plug straight onto 27 · 14 · 12 · GND, like on The Shelf.', 13, 'middle', fill='#55525f')
svg = f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}" width="{W}" height="{H}" font-family="system-ui, -apple-system, Segoe UI, Roboto, sans-serif"><rect width="{W}" height="{H}" fill="#fbf9f5"/>' + ''.join(out) + '</svg>'
open('docs/wiring.svg', 'w').write(svg)
print('wrote docs/wiring.svg')
