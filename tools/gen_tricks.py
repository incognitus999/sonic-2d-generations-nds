#!/usr/bin/env python3
"""Acrobacias: saca del .gmk los cuadros de Sonic, los textos y los sonidos.
   Uso (desde la raiz del proyecto): python3 tools/gen_tricks.py juego.gmk"""
import sys, zlib, struct, re, io, wave
from PIL import Image, ImageDraw, ImageFont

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
                l = struct.unpack_from('<i', u, p)[0]; p += 4
                fr.append(Image.frombytes('RGBA', (w, h), u[p:p+l], 'raw', 'BGRA')); p += l
            return ox, oy, fr
    raise SystemExit('falta el sprite ' + name)

def tiles(px, w, h):
    return bytes(px[y][x] for ty in range(0, h, 8) for tx in range(0, w, 8)
                 for y in range(ty, ty+8) for x in range(tx, tx+8))

def rgb15(c): return (c[0] >> 3) | (c[1] >> 3) << 5 | (c[2] >> 3) << 10

# ---- Sonic: mismos colores que la paleta de sprites de cada zoom ----
IDS = list(range(127, 135)) + list(range(115, 126)) + [113, 114] + list(range(98, 103))
ox, oy, son = sprite('sprPlayerSonic')
for k, (q, size, bx, by) in enumerate([(4, 64, -32, -36), (3, 64, -32, -32), (2, 32, -16, -18)]):
    src = open('assets/level_s%d.c' % k).read()
    pal = [int(v, 0) for v in re.search(r's%d_spal\[256\][^{]*\{([^}]*)\}' % k, src).group(1).split(',') if v.strip()]
    rgb = [((c & 31) * 8, (c >> 5 & 31) * 8, (c >> 10 & 31) * 8) for c in pal]
    cache = {}
    def near(c):
        if c not in cache:
            cache[c] = min(range(1, 256), key=lambda n: sum((a-b)**2 for a, b in zip(rgb[n], c)))
        return cache[c]
    out = b''
    for f in IDS:
        cv = Image.new('RGBA', (128, 128)); cv.paste(son[f], (64-ox, 64-oy))
        if q != 4: cv = cv.resize((32*q, 32*q), Image.NEAREST)
        c = 16*q
        cr = cv.crop((c+bx, c+by, c+bx+size, c+by+size))
        px = [[near(cr.getpixel((x, y))[:3]) if cr.getpixel((x, y))[3] > 127 else 0
               for x in range(size)] for y in range(size)]
        out += tiles(px, size, size)
    open('nitrofiles/trick%d.bin' % k, 'wb').write(out)

# ---- textos de la pantalla de arriba ----
_, _, words = sprite('wordsTricks')
_, _, nums = sprite('counterTricks')

def fit(im, w, h):
    im = im.crop(im.getchannel('A').getbbox())
    r = min(w / im.width, h / im.height, 1)
    im = im.resize((max(1, int(im.width*r)), max(1, int(im.height*r))), Image.LANCZOS)
    cv = Image.new('RGBA', (w, h)); cv.paste(im, ((w-im.width)//2, (h-im.height)//2))
    return cv

# aviso de botones: teclas L + R (dibujadas) y las flechas del original
hint = Image.new('RGBA', (128, 32)); g = ImageDraw.Draw(hint)
def key(x, t):
    g.rectangle((x, 7, x+19, 25), fill=(92, 92, 40, 255), outline=(20, 20, 10, 255))
    g.rectangle((x+2, 9, x+17, 22), outline=(190, 190, 110, 255))
    gl = {'L': ['X....', 'X....', 'X....', 'X....', 'XXXXX'],
          'R': ['XXXX.', 'X...X', 'XXXX.', 'X..X.', 'X...X']}[t]
    for y, row in enumerate(gl):
        for i_, ch in enumerate(row):
            if ch == 'X': g.rectangle((x+5+i_*2, 11+y*2, x+6+i_*2, 12+y*2), fill=(255, 255, 255, 255))
key(4, 'L'); g.rectangle((27, 15, 33, 17), fill=(255, 210, 0, 255)); g.rectangle((29, 13, 31, 19), fill=(255, 210, 0, 255)); key(37, 'R')
arrows = words[2].crop((int(words[2].width * 0.46), 0, words[2].width, words[2].height))
hint.alpha_composite(fit(arrows, 48, 32), (70, 0))

imgs = [fit(words[0], 128, 32), fit(words[1], 128, 32), hint]
digits = [fit(nums[n], 32, 32) for n in range(31)]
atlas = Image.new('RGB', (128, 32*(3+31)))
for n, im in enumerate(imgs): atlas.paste(im, (0, 32*n), im)
for n, im in enumerate(digits): atlas.paste(im, (0, 32*(3+n)), im)
q = atlas.quantize(255, dither=Image.NONE)
p = q.getpalette()
pal = [0] + [rgb15(p[n*3:n*3+3]) for n in range(len(p)//3)][:255]

def block(im, x0, w):
    y0 = atlas_y
    return tiles([[q.getpixel((x, y0+y)) + 1 if im.getpixel((x, y))[3] > 110 else 0
                   for x in range(x0, x0+w)] for y in range(32)], w, 32)

wb = b''; nb = b''
for n, im in enumerate(imgs):
    atlas_y = 32*n; wb += block(im, 0, 64) + block(im, 64, 64)
for n, im in enumerate(digits):
    atlas_y = 32*(3+n); nb += block(im, 0, 32)
open('nitrofiles/trickhud.bin', 'wb').write(struct.pack('<256H', *(pal + [0]*(256-len(pal)))) + wb + nb)

# ---- sonidos (IMA ADPCM, 11025 Hz mono, como los demas) ----
STEPS = [7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767]
def adpcm(s):
    pred, idx, nib = s[0], 0, []
    for v in s:
        st = STEPS[idx]; df = v - pred; c = 8 if df < 0 else 0; df = abs(df); acc = st >> 3
        for bit, part in ((4, st), (2, st >> 1), (1, st >> 2)):
            if df >= part: c |= bit; df -= part; acc += part
        pred = max(-32768, min(32767, pred - acc if c & 8 else pred + acc))
        idx = max(0, min(88, idx + [-1,-1,-1,-1,2,4,6,8][c & 7])); nib.append(c)
    while len(nib) % 8: nib.append(0)
    return struct.pack('<hBB', s[0], 0, 0) + bytes(nib[n] | nib[n+1] << 4 for n in range(0, len(nib), 2))

def wav(name):
    for u in S:
        if u[8:8+len(name)] == name.encode() and struct.unpack_from('<ii', u) == (1, len(name)):
            p = u.find(b'RIFF')
            w = wave.open(io.BytesIO(u[p:p+8+struct.unpack_from('<I', u, p+4)[0]]))
            ch, sw, rate, n = w.getnchannels(), w.getsampwidth(), w.getframerate(), w.getnframes()
            raw = w.readframes(n); assert sw == 2
            a = struct.unpack('<%dh' % (len(raw)//2), raw)
            mono = [sum(a[j:j+ch])//ch for j in range(0, len(a), ch)]
            step = rate / 11025
            return [sum(mono[int(j*step):int((j+1)*step)]) // max(1, int((j+1)*step)-int(j*step))
                    for j in range(int(len(mono)/step))]
    raise SystemExit('falta el sonido ' + name)

src = open('assets/sfx_data.c').read()
if 'sfx_10' not in src:
    head, table = src.split('const SfxInfo sfx_table[10] = {')
    rows = ''
    for n, name in enumerate(['sndActionTrick', 'sndActionTrick2', 'sndTrickFinal'], 10):
        b = adpcm(wav(name))
        head += 'const unsigned char sfx_%d[%d] __attribute__((aligned(4))) = {\n%s\n};\n' % (n, len(b), ','.join(map(str, b)))
        rows += '  { sfx_%d, %d, 11025, 0 },\n' % (n, len(b))
    open('assets/sfx_data.c', 'w').write(head + 'const SfxInfo sfx_table[13] = {' + table.replace('};', rows + '};'))
