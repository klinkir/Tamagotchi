"""Build the beaver lodge (Lift Rush, second location) into include/lift_lodge_art.h.

Usage: python scripts/build_lift_lodge.py  -> include/lift_lodge_art.h, tmp/lift_lodge_preview.png

assets/lift/lodge.webp is generated pixel art at about 4.5 screen pixels per art pixel, drawn on
the same grid as assets/lift/house.png: floor surfaces on rows 99, 150, 201, the shaft in the
middle, the doors at x 60 and 260. It is brought down to 320 x 240 by taking, for every screen
pixel, the commonest colour in the middle of its block (no blending, so edges stay crisp), then
cut into the same pieces as the house (roof, three storeys, base). There is no cabin: the
house's one is used. Morning and night palettes are made from the day colours (warmer, and
darker and bluer with the lanterns still lit); the sky takes the house's sky colours.
"""
from pathlib import Path
import re
import numpy as np
from PIL import Image

root = Path(__file__).resolve().parents[1]
src = Image.open(root / 'assets/lift/lodge.webp').convert('RGB')
W, H = 320, 240
BAND = 51

# One palette for the whole picture first, then a crisp "majority" downscale.
q = src.quantize(colors=96, method=Image.Quantize.MAXCOVERAGE, dither=Image.Dither.NONE)
pal = q.getpalette()[:96 * 3]
qi = np.asarray(q)
# Merge near-identical colours (the quantizer splits flat areas like the shaft into several
# shades, which turns into speckle): each colour joins the first commoner one close to it.
_cnt = np.bincount(qi.ravel(), minlength=96)
_P0 = np.array(pal, np.int32).reshape(-1, 3)
_order = list(np.argsort(-_cnt))
_rep = list(range(96))
for i in _order:
    for j in _order:
        if j == i:
            break
        if _rep[j] == j and np.abs(_P0[i] - _P0[j]).sum() < 36:
            _rep[i] = j
            break
qi = np.array(_rep, np.uint8)[qi]
sx, sy = src.width / W, src.height / H
small = np.zeros((H, W), np.uint8)
for y in range(H):
    y0, y1 = int(y * sy + sy * 0.25), max(int(y * sy + sy * 0.75), int(y * sy + sy * 0.25) + 1)
    for x in range(W):
        x0, x1 = int(x * sx + sx * 0.25), max(int(x * sx + sx * 0.75), int(x * sx + sx * 0.25) + 1)
        small[y, x] = np.bincount(qi[y0:y1, x0:x1].ravel(), minlength=96).argmax()

# Same stray-pixel clean-up as the house.
P = np.array(pal, np.int32).reshape(-1, 3)
for _ in range(2):
    s0 = small.copy()
    for y in range(1, H - 1):
        for x in range(1, W - 1):
            k = s0[y, x]
            nb = np.delete(s0[y - 1:y + 2, x - 1:x + 2].ravel(), 4)
            if (nb == k).sum() > 1:
                continue
            v, c = np.unique(nb, return_counts=True)
            j = c.argmax()
            if c[j] >= 5 and np.abs(P[v[j]] - P[k]).sum() <= 90:
                small[y, x] = v[j]

# The lift shaft is one flat dark colour (generated noise there would show as speckle).
_sh = small[60:200, 149:171]
small[50:202, 148:172][(np.abs(P[small[50:202, 148:172]].astype(int) - P[np.bincount(_sh.ravel()).argmax()]).sum(-1) < 120)] = np.bincount(_sh.ravel()).argmax()

# Drop palette entries nobody uses and renumber.
used = sorted(set(small.ravel().tolist()))
remap = {o: i for i, o in enumerate(used)}
small = np.vectorize(remap.get)(small).astype(np.uint8)
pal = [tuple(P[o]) for o in used]
n = len(pal)

def rows(a, b):
    return small[a:b + 1].copy()

top = rows(49, 99)
top[0:8] = small[100:108]             # The top storey sits under the slab like the others.
bands = [rows(151, 201), rows(100, 150), top]
roof = rows(0, 55)
base = rows(202, 239)

# Palettes for the three times of day. Sky: the colours nearest the lodge picture's sky.
sky_c = np.array(src.getpixel((5, 5)))
sky_idx = {i for i, c in enumerate(pal) if np.abs(np.array(c) - sky_c).sum() < 40}
hh = (root / 'include/lift_house_art.h').read_text(encoding='utf-8')
hp = [tuple(map(int, t.split(','))) for t in re.findall(r'\{(\d+,\d+,\d+)\}', re.search(r'palette\[\d+\]\[3\]=\{(.*?)\};', hh, re.S).group(1))]
hm = re.search(r'moods\[3\]\[(\d+)\]\[3\]=\{(.*)\};', hh, re.S)
hn = int(hm.group(1))
mv = [tuple(map(int, t.split(','))) for t in re.findall(r'\{(\d+,\d+,\d+)\}', hm.group(2))]
house_sky = min(range(hn), key=lambda i: sum(abs(hp[i][j] - (128, 147, 169)[j]) for j in range(3)))
skies = [mv[m * hn + house_sky] for m in range(3)]

def lamp(c):
    r, g, b = c
    return r > 232 and g > 178 and b < 150 and r > b + 90

moods = []
for m in range(3):
    out = []
    for i, c in enumerate(pal):
        r, g, b = map(float, c)
        if i in sky_idx:
            v = skies[m]
        elif m == 1:
            v = c
        elif m == 0:      # Morning: a touch warmer and pinker.
            v = (r * 1.03 + 8, g * 0.96 + 2, b * 0.92 + 6)
        else:             # Night: dark and blue, lanterns and their glow stay warm.
            v = (r * 1.05, g * 1.0, b * 0.9) if lamp(c) else (r * 0.52 + 8, g * 0.50 + 12, b * 0.62 + 30)
        out.append(tuple(int(min(255, max(0, round(t)))) for t in v))
    moods.append(out)

# Water: the commonest colour on the bottom row (the pond), for the renderer.
water = int(np.bincount(base[-1].ravel()).argmax())

def arr(name, a):
    return f'static const uint8_t {name}[{a.shape[0]}][{a.shape[1]}]={{' + ','.join('{' + ','.join(map(str, r)) + '}' for r in a) + '};'

lines = ['// Generated by scripts/build_lift_lodge.py from assets/lift/lodge.webp. Do not edit.',
         '#pragma once', '#include <stdint.h>', 'namespace LiftLodgeArt {',
         f'constexpr int width={W}, bandH={BAND}, roofH={roof.shape[0]}, baseH={base.shape[0]};',
         f'constexpr int colours={n}, water={water};',
         f'static const uint8_t palette[{n}][3]={{' + ','.join('{%d,%d,%d}' % c for c in pal) + '};',
         arr('roof', roof), arr('band0', bands[0]), arr('band1', bands[1]), arr('band2', bands[2]), arr('base', base),
         f'static const uint8_t moods[3][{n}][3]={{' + ','.join('{' + ','.join('{%d,%d,%d}' % c for c in mm) + '}' for mm in moods) + '};',
         '}']
(root / 'include/lift_lodge_art.h').write_text('\n'.join(lines) + '\n', encoding='utf-8')

# Preview: five storeys stacked like the game, in the three palettes.
stack = np.concatenate([roof[:-7]] + [bands[b] for b in (2, 1, 0, 2, 1)][::-1][::-1] + [base])
order = [bands[1], bands[2], bands[1], bands[0]]
stack = np.concatenate([roof[:49]] + [bands[2], bands[1], bands[2], bands[1], bands[0]] + [base])
row = Image.new('RGB', (W * 3 + 8, stack.shape[0]))
for m in range(3):
    img = Image.fromarray(np.array(moods[m], np.uint8)[stack], 'RGB')
    row.paste(img, (m * (W + 4), 0))
row.resize((row.width * 2, row.height * 2), Image.NEAREST).save(root / 'tmp/lift_lodge_preview.png')
print('colours', n, 'water', water, 'sky', sorted(sky_idx))
