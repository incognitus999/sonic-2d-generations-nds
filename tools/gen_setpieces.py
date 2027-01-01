#!/usr/bin/env python3
"""Pez gigante y gruas: saca los sprites del .gmk.  Uso: python3 tools/gen_setpieces.py juego.gmk"""
import sys, zlib, struct
from PIL import Image

d = open(sys.argv[1], 'rb').read()
S = []; i = 0
while i < len(d) - 2:
    if d[i] == 0x78 and d[i+1] in (1, 0x5e, 0x9c, 0xda):
        o = zlib.decompressobj()
        try:
            u = o.decompress(d[i:])
            if o.eof:
                S.append(u); i = len(d) - len(o.unused_data); continue
        except zlib.error:
            pass
    i += 1

def sprite(name):
    for u in S:
        if u[8:8+len(name)] == name.encode() and struct.unpack_from('<ii', u) == (1, len(name)):
            p = 8 + len(name) + 8
            _, ox, oy, cnt = struct.unpack_from('<4i', u, p); p += 16
            fr = []
            for _k in range(cnt):
                _, w, h = struct.unpack_from('<3i', u, p); p += 12
                n = struct.unpack_from('<i', u, p)[0]; p += 4
                fr.append(Image.frombytes('RGBA', (w, h), u[p:p+n], 'raw', 'BGRA')); p += n
            return ox, oy, fr
    raise SystemExit('falta el sprite ' + name)

def canvas(im, size, pos):
    cv = Image.new('RGBA', size); cv.paste(im, pos); return cv

# pez: lienzo de 128x96 (6 piezas de 64x32), origen en (88,56); 3 inclinaciones x 4 cuadros
fish = []
for name, half in (('sprMegaChopper', True), ('sprMegaChopperForeground', False)):
    ox, oy, fr = sprite(name)
    if half:
        ox, oy = ox // 2, oy // 2
        fr = [f.resize((f.width // 2, f.height // 2), Image.NEAREST) for f in fr]
    for ang in (30, 0, -30):
        for f in fr[:4]:
            big = canvas(f, (384, 384), (192 - ox, 192 - oy)).rotate(ang, Image.NEAREST, center=(192, 192))
            fish.append(big.crop((192 - 88, 192 - 56, 192 + 40, 192 + 40)))

_, _, base = sprite('sprCraneBase')
_, _, handle = sprite('sprCraneHandle')
link = Image.new('RGBA', (8, 8)); link.paste((16, 16, 16, 255), (3, 0, 5, 8))
crane = [base[0], handle[0], link]

# paleta propia (ranura 4 de las paletas extendidas)
px = [p[:3] for im in fish + crane for p in im.getdata() if p[3] > 127]
strip = Image.new('RGB', (len(px), 1)); strip.putdata(px)
q = strip.quantize(255, method=Image.MEDIANCUT)
pal = q.getpalette()[:255 * 3]
cols = [tuple(pal[i:i+3]) for i in range(0, len(pal), 3)]
cache = {}
def idx(p):
    if p[3] <= 127: return 0
    c = p[:3]
    if c not in cache:
        cache[c] = 1 + min(range(len(cols)), key=lambda n: sum((a-b)**2 for a, b in zip(cols[n], c)))
    return cache[c]

def tiles(im, x0, y0, w, h):
    return [idx(im.getpixel((x0+tx+x, y0+ty+y))) for ty in range(0, h, 8) for tx in range(0, w, 8)
            for y in range(8) for x in range(8)]

def arr(name, data):
    return 'const unsigned char %s[%d] __attribute__((aligned(4))) = {%s};\n' % (name, len(data), ','.join(map(str, data)))

fd = []
for im in fish:
    for r in range(3):
        for c in range(2):
            fd += tiles(im, c*64, r*32, 64, 32)
words = [0] + [(c[0] >> 3) | (c[1] >> 3) << 5 | (c[2] >> 3) << 10 for c in cols]
words += [0] * (256 - len(words))
with open('assets/setpieces_data.c', 'w') as f:
    f.write('/* generado por tools/gen_setpieces.py */\n')
    f.write('const unsigned short sp_pal[256] = {%s};\n' % ','.join(map(str, words)))
    f.write(arr('sp_fish', fd))
    f.write(arr('sp_base', tiles(crane[0], 0, 0, 64, 32)))
    f.write(arr('sp_handle', tiles(crane[1], 0, 0, 32, 32)))
    f.write(arr('sp_link', tiles(crane[2], 0, 0, 8, 8)))
prev = Image.new('RGBA', (512, 576), (90, 160, 230, 255))
for n, im in enumerate(fish):
    prev.alpha_composite(im, ((n % 4) * 128, (n // 4) * 96))
prev.save('/tmp/fish_preview.png')
