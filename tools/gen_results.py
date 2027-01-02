#!/usr/bin/env python3
"""Pantalla de resultados (pantalla de abajo) con los graficos y sonidos del .gmk.
   Uso (desde la raiz): python3 tools/gen_results.py juego.gmk"""
import sys
from PIL import Image, ImageDraw
G_ = open('tools/gen_tricks.py').read()
exec(G_.split('# ---- Sonic:')[0])
a = min(G_.index('def adpcm'), G_.index('def wav('))
exec(G_[G_.rfind('\n# ----', 0, a):G_.index("src = open('assets/sfx")])

K = 256 / 480                       # el original es de 480x272
def scale(im, ox=0, oy=0):
    return (im.resize((max(1, round(im.width*K)), max(1, round(im.height*K))), Image.LANCZOS),
            round(ox*K), round(oy*K))
def res(n, f=0):
    ox, oy, fr = sprite(n); return scale(fr[f], ox, oy)
items = []                           # (nombre, [(imagen, ox, oy)])
def add(n, l): items.append((n, l))
add('title', [res('sprite353')]); add('deco', [res('sprite352')]); add('labels', [res('sprite357')])
add('board', [res('sprite358', i) for i in range(5)])
add('bar_a', [res('sprite373')]); add('bar_b', [res('sprite372')]); add('bar_c', [res('sprite359')])
add('badge', [res('sprite356', i) for i in range(7)])
add('ring', [res('sprite363', i) for i in range(3)])
add('best', [res('sprite354', i) for i in range(2)])
add('next', [res('sprite360')]); add('perfect', [res('sprite371')])
for n, s in (('dtime', 'sprite361'), ('drings', 'sprite362'), ('dscore', 'sprite242_hudfont')):
    fr = sprite(s)[2]
    add(n, [scale(fr[i]) for i in range(min(len(fr), 12))])
def text(t):
    im = Image.new('RGBA', (len(t)*7+4, 13)); q = ImageDraw.Draw(im); q.fontmode = '1'
    for dx in (0, 1, 2):
        for dy in (0, 1, 2): q.text((dx, dy), t, fill=(0, 0, 40, 255))
    q.text((1, 1), t, fill=(255, 255, 255, 255))
    return (im.crop(im.getbbox()), 0, 0)
add('hint', [text('START: jugar de nuevo')])
# fondo: cielo en degradado con franjas diagonales
bg = Image.new('RGBA', (256, 192)); q = ImageDraw.Draw(bg)
for y in range(192): q.line((0, y, 255, y), fill=(20, 60+y//2, 130+y//3, 255))
for x in range(-192, 256, 40): q.polygon([(x, 192), (x+192, 0), (x+206, 0), (x+14, 192)], fill=(30, 100, 180, 255))
add('bg', [(bg, 0, 0)])
# paleta comun
pix = [p[:3] for _, l in items for im, _x, _y in l for p in im.getdata() if p[3] > 110]
s = Image.new('RGB', (len(pix), 1)); s.putdata(pix); P = s.quantize(255, dither=0).getpalette()[:765]
cols = [tuple(P[i:i+3]) for i in range(0, len(P), 3)]
cache = {}
def idx(p):
    if p[3] <= 110: return 0
    c = p[:3]
    if c not in cache: cache[c] = 1 + min(range(len(cols)), key=lambda k: sum((a-b)**2 for a, b in zip(c, cols[k])))
    return cache[c]
c = '/* generado por tools/gen_results.py */\n#include "results_data.h"\n'
h = '#pragma once\ntypedef struct { short w, h, ox, oy; const unsigned char *px; } RImg;\n'
c += 'const unsigned short res_pal[256] = {%s};\n' % ','.join(str(rgb15(x) | 0x8000) for x in [(0, 0, 0)] + cols)
h += 'extern const unsigned short res_pal[256];\n'
for n, l in items:
    rows = []
    for i, (im, ox, oy) in enumerate(l):
        c += 'static const unsigned char %s_%d[] = {%s};\n' % (n, i, ','.join(str(idx(p)) for p in im.getdata()))
        rows.append('{%d,%d,%d,%d,%s_%d}' % (im.width, im.height, ox, oy, n, i))
    c += 'const RImg res_%s[%d] = {%s};\n' % (n, len(l), ','.join(rows)); h += 'extern const RImg res_%s[%d];\n' % (n, len(l))
    print(n, len(l), l[0][0].size)
open('assets/results_data.c', 'w').write(c); open('assets/results_data.h', 'w').write(h)
# sonidos 13..15
src = open('assets/sfx_data.c').read()
if 'sfx_13' not in src:
    head, table = src.split('const SfxInfo sfx_table[13] = {'); rows = ''
    for n, name in enumerate(['sndResultCount', 'sndResultTotal', 'sndResultTotal2'], 13):
        b = adpcm(wav(name))
        head += 'const unsigned char sfx_%d[%d] __attribute__((aligned(4))) = {\n%s\n};\n' % (n, len(b), ','.join(map(str, b)))
        rows += '  { sfx_%d, %d, 11025, 0 },\n' % (n, len(b))
    open('assets/sfx_data.c', 'w').write(head + 'const SfxInfo sfx_table[16] = {' + table.replace('};', rows + '};'))
