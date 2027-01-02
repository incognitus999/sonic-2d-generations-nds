#!/usr/bin/env python3
"""Pantalla de resultados (Results y rango arriba, el resto abajo) con los graficos y sonidos del .gmk.
   Uso (desde la raiz): python3 tools/gen_results.py juego.gmk"""
import sys, re
from PIL import Image, ImageDraw
G_ = open('tools/gen_tricks.py').read()
exec(G_.split('# ---- Sonic:')[0])
a = min(G_.index('def adpcm'), G_.index('def wav('))
exec(G_[G_.rfind('\n# ----', 0, a):G_.index("src = open('assets/sfx")])

K = 0.6                              # interfaz rediseñada para 256x192 (el original es 480x272)
def scale(im, ox=0, oy=0, K=K):
    return (im.resize((max(1, round(im.width*K)), max(1, round(im.height*K))), Image.LANCZOS),
            round(ox*K), round(oy*K))
def res(n, f=0):
    ox, oy, fr = sprite(n); return scale(fr[f], ox, oy)
items = []                           # (nombre, [(imagen, ox, oy)])
def add(n, l): items.append((n, l))
# pantalla de ARRIBA: titulo, adorno y rango (el rango a tamano original)
add('title', [res('sprite353')]); add('deco', [res('sprite352')])
def big(n, f=0, K=1.0):
    ox, oy, fr = sprite(n); return scale(fr[f], ox, oy, K)
add('badge', [big('sprite356', i) for i in range(7)])
add('ring', [big('sprite363', i) for i in range(3)])
# pantalla de ABAJO: todo lo demas, mas grande
B = 0.85
bottom = len(items)
add('labels', [big('sprite357')])          # tamano original: se lee nitido
add('board', [big('sprite358', i, B) for i in range(5)])
add('bar_a', [big('sprite373', 0, B)]); add('bar_b', [big('sprite372', 0, B)]); add('bar_c', [big('sprite359', 0, B)])
add('best', [big('sprite354', i, B) for i in range(2)])
add('next', [big('sprite360', 0, B)]); add('perfect', [big('sprite371', 0, B)])
for n, s in (('dtime', 'sprite361'), ('drings', 'sprite362'), ('dscore', 'sprite242_hudfont')):
    fr = sprite(s)[2]
    add(n, [scale(fr[i], 0, 8, 1.0) for i in range(min(len(fr), 12))])
def text(t):
    im = Image.new('RGBA', (len(t)*7+4, 13)); q = ImageDraw.Draw(im); q.fontmode = '1'
    for dx in (0, 1, 2):
        for dy in (0, 1, 2): q.text((dx, dy), t, fill=(0, 0, 40, 255))
    q.text((1, 1), t, fill=(255, 255, 255, 255))
    return (im.crop(im.getbbox()), 0, 0)
add('hint', [text('START: jugar de nuevo')])
add('score', [text('SCORE')]); add('pts', [text('PT(S)')])
# anillo de meta a tamano original (se escala segun el zoom)
gx, gy, gf = sprite('sprGoalRing')
add('goal', [(f, gx, gy) for f in gf])
# dos paletas: arriba (color directo) y abajo (8 bits, compartida con el fondo)
def words(txt, name):
    return [int(v, 0) for v in re.search(name + r'\[\d*\][^{=]*=\s*\{([^}]*)\}', txt).group(1).split(',') if v.strip()]
bsrc = open('assets/bottom_bg.c').read()
bpal = words(bsrc, 'bottom_bg_pal'); bdat = words(bsrc, 'bottom_bg_data')
if len(bdat) < 49152: bdat = list(b''.join(v.to_bytes(4 if max(bdat) > 65535 else 2, 'little') for v in bdat))
bg = [((c & 31) << 3, (c >> 5 & 31) << 3, (c >> 10 & 31) << 3, 255) for c in (bpal[i] for i in bdat[:49152])]
white = bg[100 * 256 + 128]
for y in range(24, 130):                  # se quita la barra de progreso: queda el panel blanco limpio
    for x in range(256):
        if 32 <= y < 112 or (y < 32 and 90 <= x < 170): bg[y * 256 + x] = white
def palette(px):
    s = Image.new('RGB', (len(px), 1)); s.putdata(px); P = s.quantize(252, dither=0).getpalette()[:756]
    cols = [tuple(P[i:i+3]) for i in range(0, len(P), 3)]   # 253..255: colores fijos de results.c
    return cols + [(0, 0, 0)] * (252 - len(cols))
def opaque(l): return [p[:3] for _, v in l for im, _x, _y in v for p in im.getdata() if p[3] > 110]
# el bono perfecto se dibuja arriba: necesita copias con la paleta de arriba
for n, src in (('tscore', 'score'), ('tpts', 'pts'), ('tdigits', 'dscore')):
    add(n, dict(items)[src])
# letrero "Perfect Bonus": la letra a 1.3 y el fondo de alrededor aparte, mas pequeno
def perfectSign(KB=0.95, KT=1.3):
    ox, oy, fr = sprite('sprite371'); src = fr[0].convert('RGBA'); red = (255, 0, 0, 255)
    box = (29, 17, 107, 33)                              # zona de las letras en el original
    txt = src.crop(box)
    splash = src.copy(); splash.paste(red, box)          # el fondo, sin las letras
    base, bx, by = scale(splash, ox, oy, KB)
    big_ = scale(txt, 0, 0, KT)[0]
    px = round((box[0] + box[2]) / 2 * KB - big_.width / 2); py = round((box[1] + box[3]) / 2 * KB - big_.height / 2)
    for y in range(big_.height):
        for x in range(big_.width):
            c = big_.getpixel((x, y))
            if c[3] > 110 and not (c[0] > 180 and c[1] < 90 and c[2] < 90):   # solo letras, sin el rojo
                base.putpixel((px + x, py + y), c)
    return base, bx, by
add('tperfect', [perfectSign()])
tops = [it for i, it in enumerate(items) if i < bottom or it[0] in ('goal', 'tperfect', 'tscore', 'tpts', 'tdigits')]
lows = [it for it in items if it not in tops]
Pt = palette(opaque(tops)); Pb = palette(opaque(lows) * 3 + [p[:3] for p in bg])
def indexer(cols):
    cache = {}
    def f(p):
        if p[3] <= 110: return 0
        c = p[:3]
        if c not in cache: cache[c] = 1 + min(range(252), key=lambda k: sum((a-b)**2 for a, b in zip(c, cols[k])))
        return cache[c]
    return f
it_, ib_ = indexer(Pt), indexer(Pb)
def arr(v): return ','.join(map(str, v))
fixed = [rgb15((24, 96, 216)) | 0x8000, rgb15((8, 16, 64)) | 0x8000, 0xFFFF]      # 253 azul, 254 borde, 255 blanco
c = '/* generado por tools/gen_results.py */\n#include "results_data.h"\n'
h = '#pragma once\ntypedef struct { short w, h, ox, oy; const unsigned char *px; } RImg;\n'
c += 'const unsigned short res_pal[256] = {%s};\n' % arr([rgb15(x) | 0x8000 for x in [(0, 0, 0)] + Pt] + fixed)
c += 'const unsigned short res_subpal[256] __attribute__((aligned(4))) = {%s};\n' % arr([rgb15(white) | 0x8000] + [rgb15(x) | 0x8000 for x in Pb] + fixed)
c += 'const unsigned char res_subbg[49152] __attribute__((aligned(4))) = {%s};\n' % arr(ib_(p) for p in bg)
h += 'extern const unsigned short res_pal[256], res_subpal[256];\nextern const unsigned char res_subbg[49152];\n'
for it in items:
    n, l = it; f = it_ if it in tops else ib_
    rows = []
    for i, (im, ox, oy) in enumerate(l):
        c += 'static const unsigned char %s_%d[] = {%s};\n' % (n, i, arr(f(p) for p in im.getdata()))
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
# sonidos 16 (anillo girando, en bucle) y 17 (anillo detenido)
src = open('assets/sfx_data.c').read()
if 'sfx_16' not in src:
    head, table = src.split('const SfxInfo sfx_table[16] = {'); rows = ''
    for n, name, loop in ((16, 'sndGoalLoop', 1), (17, 'sndGoalRing', 0)):
        b = adpcm(wav(name))
        head += 'const unsigned char sfx_%d[%d] __attribute__((aligned(4))) = {\n%s\n};\n' % (n, len(b), ','.join(map(str, b)))
        rows += '  { sfx_%d, %d, 11025, %d },\n' % (n, len(b), loop)
    open('assets/sfx_data.c', 'w').write(head + 'const SfxInfo sfx_table[18] = {' + table.replace('};', rows + '};'))
