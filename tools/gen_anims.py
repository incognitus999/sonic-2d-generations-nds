#!/usr/bin/env python3
"""Animaciones extra del Sonic moderno, sacadas del .gmk.
   Uso (desde la raiz): python3 tools/gen_anims.py juego.gmk"""
import sys, re
from PIL import Image
# reutiliza el lector de sprites de gen_tricks.py
src = open('tools/gen_tricks.py').read()
exec(src.split('# ---- Sonic:')[0])

# nombre, primer cuadro, ultimo, cuadro donde repite, velocidad (8.8)
ANIMS = [('WAIT',145,176,150,59), ('PUSH',35,42,35,51), ('AIRFALL',48,50,49,51), ('RISE',51,54,51,51),
  ('GRIND',82,83,82,51), ('WOBBLEA',66,73,66,77), ('WOBBLEB',74,81,74,77), ('DIE',193,193,193,0),
  ('FLIP',92,104,104,64), ('HANG',179,181,179,51), ('SPIN',392,395,392,46),
  ('RANKA',267,299,299,64), ('RANKB',300,325,325,64), ('RANKC',326,362,362,64), ('RANKD',363,383,383,64),
  ('RANKS',220,266,265,72),
  ('RANKWAIT',384,391,384,46),
  ('SHOOM',194,198,197,51)]
ox, oy, son = sprite('sprPlayerSonic')
ids = [f for a in ANIMS for f in range(a[1], a[2]+1)]
offs = []
for k, (q, size, bx, by) in enumerate([(4, 64, -32, -36), (3, 64, -32, -32), (2, 32, -16, -18)]):
    s = open('assets/level_s%d.c' % k).read()
    pal = [int(v, 0) for v in re.search(r's%d_spal\[256\][^{]*\{([^}]*)\}' % k, s).group(1).split(',') if v.strip()]
    rgb = [((c & 31)*8, (c >> 5 & 31)*8, (c >> 10 & 31)*8) for c in pal]
    cache = {}
    def near(c):
        if c not in cache:
            cache[c] = min(range(1, 256), key=lambda n: sum((a-b)**2 for a, b in zip(rgb[n], c)))
        return cache[c]
    out = b''; row = []; cut = 0
    for f in ids:
        cv = Image.new('RGBA', (128, 128)); cv.paste(son[f], (64-ox, 64-oy))
        if q != 4: cv = cv.resize((32*q, 32*q), Image.NEAREST)
        c = 16*q
        x0, y0, x1, y1 = cv.getchannel('A').getbbox()
        # mueve la ventana lo justo para que la pose entre completa
        fx = max(min(bx, x0-c), x1-c-size); fy = max(min(by, y0-c), y1-c-size)
        cut += (x1-x0 > size) or (y1-y0 > size)
        row.append((fx, fy))
        cr = cv.crop((c+fx, c+fy, c+fx+size, c+fy+size))
        px = [[near(cr.getpixel((x, y))[:3]) if cr.getpixel((x, y))[3] > 127 else 0
               for x in range(size)] for y in range(size)]
        out += tiles(px, size, size)
    open('nitrofiles/anim%d.bin' % k, 'wb').write(out); offs.append(row)
    print('zoom', k, len(ids), 'cuadros; recortados:', cut)

h = '/* generado por tools/gen_anims.py */\n'
base = 0
for i, (n, a, b, loop, spd) in enumerate(ANIMS):
    h += '#define X_%s_BASE %d\n#define X_%s_LEN %d\n#define X_%s_LOOP %d\n#define X_%s_SPD %d\n' % (n, base, n, b-a+1, n, loop-a, n, spd)
    base += b-a+1
h += '#define X_NFRAMES %d\n' % base
open('assets/anims_cfg.h', 'w').write(h)
open('assets/anims_off.h', 'w').write('static const signed char anim_off[3][%d][2] = {\n' % base +
    ',\n'.join('{' + ','.join('{%d,%d}' % p for p in r) + '}' for r in offs) + '\n};\n')
