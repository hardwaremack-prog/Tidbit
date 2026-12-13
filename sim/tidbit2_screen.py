# Draws what Tidbit 2's 7" screen shows for a simulator picture (sim/out/*.png, 128x64): the same layout and
# colours as firmware/p4/tidbit_screen.h (7x dots, blue with the yellow strip, three touch buttons under it).
#   python3 sim/tidbit2_screen.py sim/out/01-face.png docs/tidbit2-screen.png
import sys
from PIL import Image, ImageDraw
W, H, SCALE, Y0 = 1024, 600, 7, 14
X0 = (W - 128 * SCALE) // 2
def c565(r, g, b): return (r & 0xF8, g & 0xFC, b & 0xF8)
BLUE, YELLOW = c565(70, 190, 255), c565(255, 214, 40)
BLUE_DIM, YELLOW_DIM = c565(10, 22, 32), c565(24, 20, 6)
GAP, PANEL = c565(4, 6, 9), c565(10, 12, 15)
FACE, EDGE, INK = c565(46, 50, 58), c565(84, 90, 102), c565(225, 230, 238)
BTN_Y = Y0 + 64 * SCALE + 14; BTN_H = H - BTN_Y - 12; BTN_W = 220; GAPB = 26

def render(src):
    o = Image.open(src).convert('L').resize((128, 64), Image.NEAREST)
    img = Image.new('RGB', (W, H), PANEL)
    d = ImageDraw.Draw(img)
    d.rectangle([X0 - 8, Y0 - 8, X0 + 128 * SCALE + 7, Y0 + 64 * SCALE + 7], fill=GAP)
    px = o.load()
    for y in range(64):
        on, off = (YELLOW, YELLOW_DIM) if y >= 48 else (BLUE, BLUE_DIM)
        for x in range(128):
            c = on if px[x, y] > 100 else off
            d.rectangle([X0 + x * SCALE, Y0 + y * SCALE, X0 + x * SCALE + SCALE - 2, Y0 + y * SCALE + SCALE - 2], fill=c)
    xs = [W // 2 - BTN_W * 3 // 2 - GAPB, W // 2 - BTN_W // 2, W // 2 + BTN_W // 2 + GAPB]
    for i, bx in enumerate(xs):
        d.rounded_rectangle([bx, BTN_Y, bx + BTN_W - 1, BTN_Y + BTN_H - 1], radius=18, fill=FACE, outline=EDGE, width=3)
        cx, cy, s = bx + BTN_W // 2, BTN_Y + BTN_H // 2, 22
        if i == 1: r = s * 2 // 3; d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=INK)
        elif i == 0: d.polygon([(cx - 17, cy), (cx + 16, cy - s), (cx + 16, cy + s)], fill=INK)
        else: d.polygon([(cx + 17, cy), (cx - 16, cy - s), (cx - 16, cy + s)], fill=INK)
    return img

if __name__ == '__main__':
    render(sys.argv[1]).save(sys.argv[2])
