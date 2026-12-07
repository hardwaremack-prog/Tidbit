import glob, sys
from PIL import Image, ImageDraw
files = sorted(glob.glob('out/*.png'))
sel = [f for f in files if any(f.split('/')[-1].startswith(p) for p in sys.argv[2:])] if len(sys.argv) > 2 else files
cols = 3; w, h = 512 // 2, 256 // 2 + 14
im = Image.new('RGB', (cols * (w + 6), ((len(sel) + cols - 1) // cols) * (h + 6)), (40, 40, 40))
d = ImageDraw.Draw(im)
for i, f in enumerate(sel):
    x, y = (i % cols) * (w + 6), (i // cols) * (h + 6)
    im.paste(Image.open(f).resize((w, h - 14), Image.NEAREST), (x, y + 14))
    d.text((x + 2, y + 1), f.split('/')[-1], fill=(255, 255, 255))
im.save(sys.argv[1])
