#!/usr/bin/env python3
"""PNG icon pipeline for CasioST75256 (new in 1.7.0).   Author: GrayKazu

The icons are PNG files you can edit in any pixel editor (Aseprite, GIMP, Photoshop ...). The library fonts are generated from them.

  icons/icons.txt            registry: NAME  CODEPOINT  GROUP   (a code point never changes, so adding icons never renumbers old ones)
  icons/12/WIFI.png          one PNG per icon and size, 12x12 (14 and 22 px have their own folders). 4 gray levels: white, light, dark, black.
  icons/14/WIFI.png          a size folder is its own artwork: redraw a small size by hand, it is used as it is
  icons/22/WIFI.png

  python tools/icons2c.py export            write the PNGs that are missing from the vector icons (never overwrites a PNG you edited)
  python tools/icons2c.py export --force    overwrite everything from the vector icons
  python tools/icons2c.py check             every registry entry has a valid PNG at every size
  python tools/icons2c.py build             regenerate src/CasioFont_SYM_15/16/26.h and src/CasioSymbols.h
  python tools/icons2c.py build --size 18 --cell 20 --top 1 --name UFONT_SYM_20 --out src/CasioFont_SYM_20.h --dir icons/18
  python tools/icons2c.py sheet             docs/symbols.png (numbered contact sheet) and docs/SYMBOLS.md (table)
  python tools/icons2c.py add NAME GROUP    add a registry entry (then drop NAME.png into the size folders, or add a vector function and export)

PNG rules: opaque pixels are read by brightness (white = 0, black = 3), partly transparent pixels count as coverage, so a PNG with an alpha channel works too.
Gray levels are rounded to the nearest of 4: 0 / 85 / 170 / 255.
"""
import argparse, os, sys
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.join(HERE, '..')
ICONS = os.path.join(ROOT, 'icons')
sys.path.insert(0, HERE)
# size -> (cell height, top offset, header name, font name)
SIZES = {12: (15, 1, 'CasioFont_SYM_15.h', 'UFONT_SYM_15'), 14: (16, 1, 'CasioFont_SYM_16.h', 'UFONT_SYM_16'), 22: (26, 2, 'CasioFont_SYM_26.h', 'UFONT_SYM_26')}

def registry():
    out = []
    with open(os.path.join(ICONS, 'icons.txt')) as f:
        for line in f:
            line = line.split('#')[0].strip()
            if not line: continue
            n, cp, g = (line.split() + ['misc'])[:3]
            out.append((n, int(cp, 16), g))
    return out

def read_png(path, size):
    im = Image.open(path).convert('RGBA')
    if im.size != (size, size): raise ValueError(f'{path}: {im.size[0]}x{im.size[1]}, expected {size}x{size}')
    px = []
    for y in range(size):
        row = []
        for x in range(size):
            r, g, b, a = im.getpixel((x, y))
            lum = (r * 299 + g * 587 + b * 114) / 1000.0
            dark = (255 - lum) * a / 255.0
            row.append(min(3, int(dark / 85.0 + 0.5)))
        px.append(row)
    return px

def write_png(path, px):
    n = len(px); im = Image.new('L', (n, n))
    im.putdata([255 - v * 85 for r in px for v in r]); os.makedirs(os.path.dirname(path), exist_ok=True); im.save(path)

def cmd_export(a):
    import make_symbols as ms
    import symbols_extra   # noqa: F401  (registers the 1.7.0 vector icons)
    vec = dict(ms.ICONS); reg = registry(); made = 0; kept = 0
    for size in SIZES:
        for n, cp, g in reg:
            p = os.path.join(ICONS, str(size), n + '.png')
            if os.path.exists(p) and not a.force: kept += 1; continue
            if n not in vec: print(f'no vector icon and no PNG for {n} ({size}px)'); continue
            c = ms.Canvas(size); vec[n](c); write_png(p, c.result()); made += 1
    print(f'exported {made} PNG, kept {kept} existing')

def cmd_check(a):
    bad = 0
    for size in SIZES:
        for n, cp, g in registry():
            p = os.path.join(ICONS, str(size), n + '.png')
            if not os.path.exists(p): print('missing', p); bad += 1; continue
            try:
                px = read_png(p, size)
                if not any(v for r in px for v in r): print('empty', p); bad += 1
            except ValueError as e: print(e); bad += 1
    names = [n for n, _, _ in registry()]; cps = [c for _, c, _ in registry()]
    if len(set(names)) != len(names): print('duplicate names'); bad += 1
    if len(set(cps)) != len(cps): print('duplicate code points'); bad += 1
    if any(c < 0xE000 or c > 0xF8FF for c in cps): print('code point outside the private use area'); bad += 1
    print('OK' if not bad else f'{bad} problem(s)'); return 1 if bad else 0

def build_font(size, cell, top, name, out, d, gap=1):
    reg = sorted(registry(), key=lambda e: e[1]); adv = size + gap; bpr = (size + 3) // 4; bmp = bytearray(); glyphs = []
    for n, cp, g in reg:
        px = read_png(os.path.join(d, n + '.png'), size)
        glyphs.append((cp, size, adv, len(bmp)))
        for y in range(cell):
            row = px[y - top] if 0 <= y - top < size else [0] * size
            for bx in range(bpr):
                b = 0
                for k in range(4):
                    x = bx * 4 + k; b = (b << 2) | (row[x] if x < size else 0)
                bmp.append(b)
    with open(out, 'w') as f:
        f.write(f'// Generated by tools/icons2c.py from icons/{os.path.basename(d)}/*.png: {len(glyphs)} icons, {size}px, cell height {cell}, {len(bmp)} bytes, 2-bit antialiased\n')
        f.write('// Original artwork of this library (MIT, see LICENSE). Add AFTER your text font; strings: CasioSymbols.h\n#pragma once\n#include "CasioUFont.h"\n\n')
        f.write(f'static const uint8_t {name}_BMP[] PROGMEM = {{\n')
        for i in range(0, len(bmp), 24): f.write('  ' + ','.join(f'0x{b:02X}' for b in bmp[i:i + 24]) + ',\n')
        f.write('};\n' + f'static const UGlyph {name}_GLYPHS[] PROGMEM = {{\n')
        for i in range(0, len(glyphs), 6): f.write('  ' + ' '.join(f'{{0x{c:04X},{ww},{ad},{o}}},' for c, ww, ad, o in glyphs[i:i + 6]) + '\n')
        f.write('};\n' + f'static const UFont {name} = {{ {name}_GLYPHS, {name}_BMP, {len(glyphs)}, {cell}, 2 }};\n')
    print('wrote', out, len(glyphs), 'icons')

def build_macros(out):
    reg = sorted(registry(), key=lambda e: e[1])
    with open(out, 'w') as f:
        f.write('// UTF-8 strings for the symbol font icons (generated by tools/icons2c.py from icons/icons.txt). Use together with a symbol font:\n')
        f.write('//   lcd.addUFont(&UFONT_VI_15); lcd.addUFont(&UFONT_SYM_15);  lcd.print(SYM_WIFI " Home");\n#pragma once\n')
        for n, cp, g in reg:
            b = [0xE0 | (cp >> 12), 0x80 | ((cp >> 6) & 0x3F), 0x80 | (cp & 0x3F)]
            f.write(f'#define SYM_{n:<14} "' + ''.join(f'\\x{x:02X}' for x in b) + f'"   // U+{cp:04X}\n')
    inc = os.path.join(ROOT, 'extras', 'host_test', 'symbols_list.inc')
    with open(inc, 'w') as f:
        for n, cp, g in reg: f.write(f'X({n})\n')
    print('wrote', out, 'and', inc)

def cmd_build(a):
    if a.out:
        build_font(a.size, a.cell, a.top, a.name, a.out, a.dir or os.path.join(ICONS, str(a.size))); return 0
    for size, (cell, top, hdr, name) in SIZES.items():
        build_font(size, cell, top, name, os.path.join(ROOT, 'src', hdr), os.path.join(ICONS, str(size)))
    build_macros(os.path.join(ROOT, 'src', 'CasioSymbols.h')); return 0

def cmd_sheet(a):
    reg = sorted(registry(), key=lambda e: e[1]); S = 5; cols = 12; size = 12; cell = size * S + 14
    rows = (len(reg) + cols - 1) // cols
    im = Image.new('L', (cols * cell + 8, rows * (cell + 12) + 8), 255); d = ImageDraw.Draw(im)
    for i, (n, cp, g) in enumerate(reg):
        px = read_png(os.path.join(ICONS, '12', n + '.png'), 12)
        big = Image.new('L', (12, 12)); big.putdata([255 - v * 85 for r in px for v in r])
        x0 = 8 + (i % cols) * cell; y0 = 8 + (i // cols) * (cell + 12)
        im.paste(big.resize((12 * S, 12 * S), Image.NEAREST), (x0 + 7, y0))
        d.text((x0 + 2, y0 + 12 * S + 1), f'{i + 1}', fill=120, font=ImageFont.load_default())
    out = os.path.join(ROOT, 'docs', 'symbols.png'); im.save(out); print('wrote', out, f'({len(reg)} icons)')
    groups = {}
    for n, cp, g in reg: groups.setdefault(g, []).append((n, cp))
    with open(os.path.join(ROOT, 'docs', 'SYMBOLS_TABLE.md'), 'w') as f:
        f.write('| # | Macro | Code point | Group |\n|---|---|---|---|\n')
        for i, (n, cp, g) in enumerate(reg): f.write(f'| {i + 1} | `SYM_{n}` | U+{cp:04X} | {g} |\n')
    print('wrote docs/SYMBOLS_TABLE.md'); return 0

def cmd_add(a):
    reg = registry(); used = {c for _, c, _ in reg}
    if a.name.upper() in {n for n, _, _ in reg}: sys.exit('already in the registry')
    cp = max(used) + 1 if used else 0xE000
    with open(os.path.join(ICONS, 'icons.txt'), 'a') as f: f.write(f'{a.name.upper():<16} {cp:04X}  {a.group}\n')
    print(f'added SYM_{a.name.upper()} = U+{cp:04X}; now add {a.name.upper()}.png to icons/12, icons/14, icons/22'); return 0

def main():
    ap = argparse.ArgumentParser(); sp = ap.add_subparsers(dest='cmd', required=True)
    e = sp.add_parser('export'); e.add_argument('--force', action='store_true')
    sp.add_parser('check')
    b = sp.add_parser('build'); b.add_argument('--size', type=int, default=12); b.add_argument('--cell', type=int, default=15); b.add_argument('--top', type=int, default=1)
    b.add_argument('--name', default='UFONT_SYM_15'); b.add_argument('--out'); b.add_argument('--dir')
    sp.add_parser('sheet')
    ad = sp.add_parser('add'); ad.add_argument('name'); ad.add_argument('group', nargs='?', default='misc')
    a = ap.parse_args()
    sys.exit({'export': cmd_export, 'check': cmd_check, 'build': cmd_build, 'sheet': cmd_sheet, 'add': cmd_add}[a.cmd](a) or 0)
if __name__ == '__main__': main()
