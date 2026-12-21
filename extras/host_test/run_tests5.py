#!/usr/bin/env python3
"""CasioPng (1.8.0): exact pixel conversion for every color type / depth / filter / compression / chunking, drawAt blending, error handling, speed.
The reference is the library's own fromGray() path: the expected luma image is computed here from the raw samples, so only PNG decoding is under test."""
import os, struct, subprocess, sys, zlib, random, time
HERE = os.path.dirname(os.path.abspath(__file__)); TOOL = os.path.join(HERE, 'pngtool'); TMP = '/tmp/png5'; os.makedirs(TMP, exist_ok=True)
fails = 0
def check(c, msg):
    global fails
    if not c: print('FAIL:', msg); fails += 1

def chunk(t, d): return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xFFFFFFFF)

def paeth(a, b, c):
    p = a + b - c; pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
    return a if pa <= pb and pa <= pc else (b if pb <= pc else c)

def filt(row, prev, ft, bpp):
    out = bytearray([ft])
    for i, x in enumerate(row):
        a = row[i - bpp] if i >= bpp else 0; b = prev[i]; c = prev[i - bpp] if i >= bpp else 0
        out.append((x - (0 if ft == 0 else a if ft == 1 else b if ft == 2 else (a + b) // 2 if ft == 3 else paeth(a, b, c))) & 255)
    return bytes(out)

def mkpng(w, h, rows, ctype, depth, level=6, split=0, pal=None, trns=None, interlace=0, filters=(0, 1, 2, 3, 4), strategy=None):
    ch = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[ctype]; bpp = max(1, ch * depth // 8); raw = bytearray(); prev = bytes(len(rows[0]))
    for y, r in enumerate(rows): raw += filt(r, prev, filters[y % len(filters)], bpp); prev = r
    z = zlib.compressobj(level) if strategy is None else zlib.compressobj(level, zlib.DEFLATED, 15, 8, strategy)
    comp = z.compress(bytes(raw)) + z.flush()
    out = b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, depth, ctype, 0, 0, interlace))
    if pal: out += chunk(b'PLTE', bytes(v for c in pal for v in c))
    if trns is not None: out += chunk(b'tRNS', trns)
    if split:
        for i in range(0, len(comp), split): out += chunk(b'IDAT', comp[i:i + split])
    else: out += chunk(b'IDAT', comp)
    return out + chunk(b'IEND', b'')

def pack_bits(vals, depth):
    out = bytearray(); acc = 0; n = 0
    for v in vals:
        acc = (acc << depth) | v; n += depth
        while n >= 8: out.append((acc >> (n - 8)) & 255); n -= 8
        acc &= (1 << n) - 1
    if n: out.append((acc << (8 - n)) & 255)
    return bytes(out)

def luma(r, g, b): return (77 * r + 150 * g + 29 * b) >> 8
def comp(l, a, bg=255): return l if a == 255 else (l * a + bg * (255 - a) + 127) // 255

def make_image(rnd, w, h, ctype, depth, key=False):
    """returns (rows as bytes, expected (luma, alpha) list per pixel, pal, trns)"""
    mx = (1 << depth) - 1; rows = []; px = []; pal = None; trns = None
    if ctype == 3:
        pal = [(rnd.randrange(256), rnd.randrange(256), rnd.randrange(256)) for _ in range(1 << depth)]
        alphas = [rnd.choice([255, 255, 0, 128, 40]) for _ in pal]; trns = bytes(alphas)
    if ctype == 0 and key: kv = rnd.randrange(mx + 1); trns = struct.pack('>H', kv)
    if ctype == 2 and key: kv = tuple(rnd.randrange(1 << depth) for _ in range(3)); trns = struct.pack('>HHH', *kv)
    for y in range(h):
        vals = []
        for x in range(w):
            base = (x * 3 + y * 5) % (mx + 1)
            s = lambda: (base + rnd.randrange(-2, 3)) % (mx + 1) if rnd.random() < 0.7 else rnd.randrange(mx + 1)
            if ctype == 0:
                v = s(); vals.append(v); l = v * 255 // mx if depth < 8 else (v >> 8 if depth == 16 else v)
                a = 0 if (key and v == kv) else 255; px.append((l, a))
            elif ctype == 3:
                i = rnd.randrange(1 << depth) if rnd.random() < 0.5 else (x + y) % (1 << depth); vals.append(i); r, g, b = pal[i]; px.append((luma(r, g, b), alphas[i]))
            elif ctype == 2:
                t = (s(), s(), s())
                if key and rnd.random() < 0.2: t = kv
                vals += list(t); hi = (lambda v: v >> 8) if depth == 16 else (lambda v: v)
                px.append((luma(hi(t[0]), hi(t[1]), hi(t[2])), 0 if key and t == kv else 255))
            elif ctype == 4:
                g, a = s(), (rnd.choice([255, 255, 0, 100, 200]) if depth == 8 else rnd.choice([65535, 0, 25600]))
                vals += [g, a]; px.append(((g >> 8) if depth == 16 else g, a >> 8 if depth == 16 else a))
            elif ctype == 6:
                t = (s(), s(), s()); a = rnd.choice([255, 255, 0, 90, 200]) if depth == 8 else rnd.choice([65535, 0, 23000])
                vals += list(t) + [a]; hi = (lambda v: v >> 8) if depth == 16 else (lambda v: v)
                px.append((luma(hi(t[0]), hi(t[1]), hi(t[2])), hi(a)))
        if ctype in (0, 3) and depth < 8: rows.append(pack_bits(vals, depth))
        elif depth == 16: rows.append(b''.join(struct.pack('>H', v) for v in vals))
        else: rows.append(bytes(vals))
    return rows, px, pal, trns

def run(args):
    r = subprocess.run([TOOL] + [str(a) for a in args], capture_output=True, text=True); return r.returncode, r.stdout.strip()

def expected_levels(px, w, h, bg=255, dither=0, fit=0):
    p = os.path.join(TMP, 'ref.raw'); open(p, 'wb').write(bytes(comp(l, a, bg) for l, a in px))
    code, out = run(['gray', p, w, h, os.path.join(TMP, 'ref.bin'), dither, fit]); assert code == 0, out
    return open(os.path.join(TMP, 'ref.bin'), 'rb').read()

rnd = random.Random(7)
combos = [(0, 1), (0, 2), (0, 4), (0, 8), (0, 16), (2, 8), (2, 16), (3, 1), (3, 2), (3, 4), (3, 8), (4, 8), (4, 16), (6, 8), (6, 16)]
n = 0
for ctype, depth in combos:
    for (w, h) in ((33, 17), (200, 90), (1, 1), (192, 63), (7, 130)):
        for key in ((False, True) if ctype in (0, 2) else (False,)):
            rows, px, pal, trns = make_image(rnd, w, h, ctype, depth, key)
            level = rnd.choice([0, 1, 6, 9]); split = rnd.choice([0, 0, 5, 64])
            png = mkpng(w, h, rows, ctype, depth, level, split, pal, trns, filters=rnd.choice([(0, 1, 2, 3, 4), (4,), (3, 2, 1), (0,)]))
            p = os.path.join(TMP, 'a.png'); open(p, 'wb').write(png)
            code, out = run(['png', p, os.path.join(TMP, 'a.bin'), 0, 0]); n += 1
            check(code == 0, f'ctype {ctype} depth {depth} {w}x{h} key={key}: {out}')
            if code == 0: check(open(os.path.join(TMP, 'a.bin'), 'rb').read() == expected_levels(px, w, h), f'ctype {ctype} depth {depth} {w}x{h} key={key} level {level} split {split}: pixels differ')
print(f'{n} PNG files, every color type and depth, all filters, stored / fixed / dynamic blocks, split IDAT chunks')

# bigger images: reduction by 2, 4, 8 inside the pipeline (needs the exact same maths as fromGray: it is the same code, so exact)
for (w, h) in ((800, 500), (1920, 1080), (2600, 1300)):
    rows, px, pal, trns = make_image(rnd, w, h, 2, 8) if w < 1000 else (None, None, None, None)
    if rows is None:
        rows = []; px = []
        for y in range(h):
            r = bytearray()
            for x in range(w): t = ((x * 255) // w, (y * 255) // h, (x ^ y) & 255); r += bytes(t); px.append((luma(*t), 255))
            rows.append(bytes(r))
    png = mkpng(w, h, rows, 2, 8, 6, 0); p = os.path.join(TMP, 'big.png'); open(p, 'wb').write(png)
    t0 = time.time(); code, out = run(['png', p, os.path.join(TMP, 'big.bin'), 0, 0]); dt = time.time() - t0
    check(code == 0, f'{w}x{h}: {out}')
    if code == 0:
        check(open(os.path.join(TMP, 'big.bin'), 'rb').read() == expected_levels(px, w, h), f'{w}x{h} pixels differ')
        print(f'  {w}x{h} RGB: {out.split()[-1]} decode on this PC, file {len(png)//1024} KB')

# dither and fit settings are the CasioJpeg ones
rows, px, pal, trns = make_image(rnd, 120, 80, 6, 8); png = mkpng(120, 80, rows, 6, 8); open(os.path.join(TMP, 'd.png'), 'wb').write(png)
for dith in (0, 1, 2, 3, 4, 5):
    for fit in (0, 1, 2):
        code, out = run(['png', os.path.join(TMP, 'd.png'), os.path.join(TMP, 'd.bin'), dith, fit]); check(code == 0, 'dither/fit ' + out)
        if code == 0: check(open(os.path.join(TMP, 'd.bin'), 'rb').read() == expected_levels(px, 120, 80, 255, dith, fit), f'dither {dith} fit {fit}')

# drawAt: native size with alpha blending, on a gray background, clipped at the edges
def cdiv(a, b): return int(a / b)
def blend(base, color, cov):
    if cov == 0: return base
    if cov == 255: return color
    d = color - base; r = base + cdiv(d * cov + (127 if d >= 0 else -127), 255); return max(0, min(3, r))
for (x0, y0) in ((5, 3), (-4, -2), (185, 58), (0, 0)):
    rows, px, pal, trns = make_image(rnd, 20, 12, 6, 8); png = mkpng(20, 12, rows, 6, 8); p = os.path.join(TMP, 'n.png'); open(p, 'wb').write(png)
    code, out = run(['native', p, os.path.join(TMP, 'n.bin'), x0, y0, 1]); check(code == 0, out)
    got = open(os.path.join(TMP, 'n.bin'), 'rb').read(); want = bytearray([1] * (192 * 63)); bad = 0
    for j in range(12):
        for i in range(20):
            X, Y = x0 + i, y0 + j
            if 0 <= X < 192 and 0 <= Y < 63:
                l, a = px[j * 20 + i]; lvl = ((255 - l) * 3 + 127) // 255; want[Y * 192 + X] = blend(1, lvl, a)
    check(bytes(got) == bytes(want), f'drawAt at ({x0},{y0}) differs')

# errors
good = mkpng(40, 20, make_image(rnd, 40, 20, 2, 8)[0], 2, 8)
def expect_err(data, why):
    p = os.path.join(TMP, 'e.png'); open(p, 'wb').write(data); code, out = run(['png', p, os.path.join(TMP, 'e.bin')]); check(code == 1 and out.startswith('err'), f'{why}: expected an error, got {out!r}')
expect_err(b'', 'empty'); expect_err(b'not a png at all, just text........................', 'text'); expect_err(good[:60], 'cut inside the headers'); expect_err(good[:len(good) // 2], 'truncated data')
expect_err(mkpng(40, 20, make_image(rnd, 40, 20, 2, 8)[0], 2, 8, interlace=1), 'interlaced')
bad = bytearray(good); bad[8 + 8 + 8] = 7; expect_err(bytes(bad), 'bad bit depth')
corrupt = bytearray(good); idx = corrupt.index(b'IDAT') + 12
for k in range(idx, min(idx + 40, len(corrupt) - 16)): corrupt[k] ^= 0x5A
p = os.path.join(TMP, 'e.png'); open(p, 'wb').write(bytes(corrupt)); code, out = run(['png', p, os.path.join(TMP, 'e.bin')]); check(code in (0, 1), 'corrupt data must not crash')
rr = random.Random(3)
for t in range(300):                                    # fuzz: random damage must never crash (ASan build is run by build.sh)
    d = bytearray(good)
    for _ in range(rr.randrange(1, 6)): d[rr.randrange(len(d))] = rr.randrange(256)
    open(p, 'wb').write(bytes(d)); code, out = run(['png', p, os.path.join(TMP, 'e.bin')]); check(code in (0, 1), 'fuzz crash: ' + out)
print('errors and fuzz ok')
print('ALL OK (5)' if not fails else f'{fails} FAILED'); sys.exit(1 if fails else 0)
