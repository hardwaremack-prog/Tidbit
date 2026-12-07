# Packs web/index.html into src/web_page.h (gzipped bytes) so the board can serve it.
# PlatformIO runs this before every build (extra_scripts in platformio.ini); you can also run it by hand.
import gzip, os
here = os.path.dirname(os.path.abspath(__file__)) if '__file__' in globals() else os.path.join(os.getcwd(), 'tools')
root = os.path.dirname(here)
src = os.path.join(root, 'web', 'index.html')
dst = os.path.join(root, 'src', 'web_page.h')
data = gzip.compress(open(src, 'rb').read(), compresslevel=9, mtime=0)
lines = ['// Made by tools/embed_web.py from web/index.html - edit that, not this.', '#pragma once', '#include <Arduino.h>',
         'static const size_t WEB_PAGE_GZ_LEN = %d;' % len(data), 'static const uint8_t WEB_PAGE_GZ[] PROGMEM = {']
for i in range(0, len(data), 24):
    lines.append('  ' + ','.join('0x%02x' % b for b in data[i:i + 24]) + ',')
lines.append('};\n')
text = '\n'.join(lines)
if not os.path.exists(dst) or open(dst).read() != text:
    open(dst, 'w').write(text)
    print('web_page.h: %d bytes gzipped' % len(data))
