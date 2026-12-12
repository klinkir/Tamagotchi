"""Turn the otter sprite sheet into include/lift_otter_art.h.

Usage: python scripts/build_lift_otters.py

assets/lift/otter_sheet.webp is upscaled pixel art on magenta: 4 frames on the top row
(idle, walk 1, walk 2, blink) and 3 below (angry, happy, impatient). Each frame is sampled
back to its native pixel grid, the colours are reduced to one small shared palette, and all
frames are stored bottom-aligned at one size as palette indices (0 = transparent).
Also writes tmp/lift_otters_preview.png for a quick look.
"""
from pathlib import Path
import math
from PIL import Image

root = Path(__file__).resolve().parents[1]
sheet = Image.open(root / 'assets/lift/otter_sheet.webp').convert('RGB')
W, H = sheet.size
px = sheet.load()
names = ['idle', 'walk1', 'walk2', 'blink', 'angry', 'happy', 'impatient']


def is_bg(c):
    r, g, b = c
    # Magenta and its blend into the outline (purple fringe); the pink shell has more green.
    return (r > 170 and b > 170 and g < 120) or (b > 100 and g < 95 and r > 110 and b > g + 40)


def runs(flags):
    out, start = [], None
    for i, v in enumerate(flags):
        if v and start is None:
            start = i
        if not v and start is not None:
            out.append((start, i))
            start = None
    if start is not None:
        out.append((start, len(flags)))
    return out


def merge(rs, gap):
    out = []
    for r in rs:
        if out and r[0] - out[-1][1] < gap:
            out[-1] = (out[-1][0], r[1])
        else:
            out.append(r)
    return out


rows = merge(runs([any(not is_bg(px[x, y]) for x in range(W)) for y in range(H)]), 30)
assert len(rows) == 2, rows
boxes = []
for top, bottom in rows:
    cols = merge(runs([any(not is_bg(px[x, y]) for y in range(top, bottom)) for x in range(W)]), 30)
    for left, right in cols:
        boxes.append((left, top, right, bottom))
assert len(boxes) == 7, boxes


def sample(box, p, ox, oy):
    """Grid of (colour or None) using the centre of every cell; p = (px, py)."""
    l, t, r, b = box
    grid = []
    y = t - p[1] + oy
    while y < b + p[1]:
        row = []
        x = l - p[0] + ox
        while x < r + p[0]:
            cx, cy = int(x + p[0] / 2), int(y + p[1] / 2)
            row.append(None if not (0 <= cx < W and 0 <= cy < H) or is_bg(px[cx, cy]) else px[cx, cy])
            x += p[0]
        grid.append(row)
        y += p[1]
    return grid


def diff(a, b):
    return sum(abs(x - y) for x, y in zip(a, b))


def axis(edges, lo, hi):
    """Cell size and phase that line the grid up with the colour edges."""
    best = None
    for k in range(int(lo * 100), int(hi * 100) + 1, 2):
        p = k / 100
        c = sum(math.cos(2 * math.pi * v / p) for v in edges)
        s = sum(math.sin(2 * math.pi * v / p) for v in edges)
        score = math.hypot(c, s)
        if best is None or score > best[0]:
            best = (score, p, math.atan2(s, c))
    _, p, ang = best
    return p, (ang / (2 * math.pi) * p) % p   # Edges sit at phase + n*p.


def fit(box, rx=(10.9, 11.4), ry=(11.0, 11.5)):
    l, t, r, b = box
    ex = [x for y in range(t, b, 2) for x in range(l + 1, r) if diff(px[x - 1, y], px[x, y]) > 90]
    ey = [y for x in range(l, r, 2) for y in range(t + 1, b) if diff(px[x, y - 1], px[x, y]) > 90]
    pxs, phx = axis(ex, *rx)
    pys, phy = axis(ey, *ry)
    # sample() starts cells at l - p + ox; make cell borders land on the edges.
    return (pxs, pys), (phx - l) % pxs, (phy - t) % pys


frames = []
for box in boxes:
    p, ox, oy = fit(box)
    g = sample(box, p, ox, oy)
    # Trim empty border.
    ys = [i for i, row in enumerate(g) if any(row)]
    xs = [j for j in range(len(g[0])) if any(row[j] for row in g)]
    g = [row[xs[0]:xs[-1] + 1] for row in g[ys[0]:ys[-1] + 1]]
    frames.append(g)
    print(f'{names[len(frames) - 1]:10s} pixel {p[0]:.2f}x{p[1]:.2f}  size {len(g[0])}x{len(g)}')

# The house (assets/lift/house.png) is drawn at a smaller scale than the sheet: shrink every
# frame the way a pixel artist would, so it stays crisp instead of smudged:
#   1. the silhouette: a new pixel is solid when about half of it was covered;
#   2. its colour: the fill colour covering most of it, the dark outline left out;
#   3. a fresh one-pixel outline all around the silhouette;
#   4. inner dark details (eyes, mouth) kept wherever they touch a new pixel enough.
SCALE = 2 / 3


def dark(c):
    return c is not None and sum(c) < 200


def shrink(g, scale=SCALE):
    h, w = len(g), len(g[0])
    nh, nw = max(1, round(h * scale)), max(1, round(w * scale))
    counts = {}
    for row in g:
        for c in row:
            if dark(c):
                counts[c] = counts.get(c, 0) + 1
    outline = max(counts, key=counts.get)

    def at(x, y):
        return g[y][x] if 0 <= x < w and 0 <= y < h else None

    # Dark source pixels away from the silhouette edge: eyes, nose, mouth.
    inner = [[dark(g[y][x]) and all(at(x + dx, y + dy) is not None for dx in (-1, 0, 1) for dy in (-1, 0, 1))
              for x in range(w)] for y in range(h)]
    solid, fill, detail = [], [], []
    for ty in range(nh):
        srow, frow, drow = [], [], []
        y0, y1 = ty / scale, (ty + 1) / scale
        for tx in range(nw):
            x0, x1 = tx / scale, (tx + 1) / scale
            weights, empty, inner_dark, darks = {}, 0.0, 0.0, {}
            for sy in range(int(y0), min(h, int(math.ceil(y1)))):
                cy = min(y1, sy + 1) - max(y0, sy)
                for sx in range(int(x0), min(w, int(math.ceil(x1)))):
                    a = cy * (min(x1, sx + 1) - max(x0, sx))
                    c = g[sy][sx]
                    if c is None:
                        empty += a
                    elif dark(c):
                        darks[c] = darks.get(c, 0) + a
                        if inner[sy][sx]:
                            inner_dark += a
                    else:
                        weights[c] = weights.get(c, 0) + a
            total = (x1 - x0) * (y1 - y0)
            srow.append(empty < 0.5 * total)
            frow.append(max(weights, key=weights.get) if weights else (max(darks, key=darks.get) if darks else None))
            drow.append(max(darks, key=darks.get) if inner_dark >= 0.3 * total else None)
        solid.append(srow); fill.append(frow); detail.append(drow)
    out = []
    for y in range(nh):
        row = []
        for x in range(nw):
            if not solid[y][x]:
                row.append(None)
                continue
            edge = any(not (0 <= x + dx < nw and 0 <= y + dy < nh and solid[y + dy][x + dx])
                       for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)))
            row.append(outline if edge else detail[y][x] or fill[y][x] or outline)
        out.append(row)
    return out


frames = [shrink(g) for g in frames]
for n, g in zip(names, frames):
    print(f'{n:10s} shrunk to {len(g[0])}x{len(g)}')

# Shared palette: quantize every opaque pixel together.
opaque = [c for g in frames for row in g for c in row if c]
# Greedy palette: the most common colours first, but any colour far from all picked
# ones gets its own slot, so small details (eye shine, sweat drop) survive.
counts = {}
for c in opaque:
    k = (c[0] // 12, c[1] // 12, c[2] // 12)
    counts.setdefault(k, []).append(c)
buckets = sorted(counts.values(), key=len, reverse=True)
palette = []
for limit in (70, 55, 45, 36):
    palette = []
    for group in buckets:
        if len(group) < 4:
            continue
        c = tuple(sum(v[i] for v in group) // len(group) for i in range(3))
        if all(sum((a - b) ** 2 for a, b in zip(c, q)) > limit * limit for q in palette):
            palette.append(c)
    if len(palette) <= 15:
        break
palette = palette[:15]
while len(palette) < 15:
    palette.append((0, 0, 0))


# Belly-slide sheet: one row of 4 frames (dive, slide, slide with speed lines, get up).
slide_names = ['dive', 'slide1', 'slide2', 'getup']
sheet = Image.open(root / 'assets/lift/otter_slide.jpg').convert('RGB')
W, H = sheet.size
px = sheet.load()
srow = merge(runs([any(not is_bg(px[x, y]) for x in range(W)) for y in range(H)]), 30)
assert len(srow) == 1, srow
st, sb = srow[0]
scols = merge(runs([any(not is_bg(px[x, y]) for y in range(st, sb)) for x in range(W)]), 30)
assert len(scols) == 4, scols
slides = []
for (l, r), name in zip(scols, slide_names):
    box = (l, st, r, sb)
    p, ox, oy = fit(box, (11.4, 12.0), (11.4, 12.0))
    g = sample(box, p, ox, oy)
    ys = [i for i, row in enumerate(g) if any(row)]
    xs = [j for j in range(len(g[0])) if any(row[j] for row in g)]
    g = [row[xs[0]:xs[-1] + 1] for row in g[ys[0]:ys[-1] + 1]]
    slides.append(g)
    print(f'{name:10s} pixel {p[0]:.2f}x{p[1]:.2f}  size {len(g[0])}x{len(g)}')
slides = [shrink(g) for g in slides]


def index(c):
    return 1 + min(range(15), key=lambda i: sum((a - b) ** 2 for a, b in zip(c, palette[i])))


# One canvas size for all frames, bottom-aligned. Horizontal anchor: the body column
# (the frame's right edge, where the snout is), so the tail swings freely to the left.
fw = max(len(g[0]) for g in frames)
fh = max(len(g) for g in frames)
data = []
for g in frames:
    h, w = len(g), len(g[0])
    out = [[0] * fw for _ in range(fh)]
    for y in range(h):
        for x in range(w):
            if g[y][x]:
                out[fh - h + y][fw - w + x] = index(g[y][x])
    data.append(out)

sw = max(len(g[0]) for g in slides)
sh = max(len(g) for g in slides)
sdata = []
for g in slides:
    h, w = len(g), len(g[0])
    out = [[0] * sw for _ in range(sh)]
    for y in range(h):
        for x in range(w):
            if g[y][x]:
                out[sh - h + y][sw - w + x] = index(g[y][x])
    sdata.append(out)

lines = ['#pragma once',
         '// Generated by scripts/build_lift_otters.py from assets/lift/otter_sheet.webp and otter_slide.jpg.',
         '// Side-view otter facing right; frames bottom-aligned, palette index 0 = transparent.',
         '#include <stdint.h>',
         'namespace LiftOtterArt {',
         f'constexpr int width={fw}, height={fh}, frameCount={len(data)};',
         'enum Frame : uint8_t { ' + ', '.join(n.capitalize() for n in names) + ' };',
         'static const uint8_t palette[16][3]={{0,0,0},' +
         ','.join('{%d,%d,%d}' % c for c in palette) + '};',
         f'static const uint8_t pixels[{len(data)}][{fh}][{fw}]={{']
for out in data:
    lines.append(' {' + ','.join('{' + ','.join(map(str, row)) + '}' for row in out) + '},')
lines += ['};',
          '// Belly slide, same palette, bottom-aligned with the snout at the right edge.',
          f'constexpr int slideWidth={sw}, slideHeight={sh};',
          'enum Slide : uint8_t { ' + ', '.join(n.capitalize() for n in slide_names) + ' };',
          f'static const uint8_t slidePixels[{len(sdata)}][{sh}][{sw}]={{']
for out in sdata:
    lines.append(' {' + ','.join('{' + ','.join(map(str, row)) + '}' for row in out) + '},')
lines += ['};', '}', '']
(root / 'include/lift_otter_art.h').write_text('\n'.join(lines), encoding='utf-8')

# Preview at 6x.
prev = Image.new('RGB', (len(data) * (fw + 2) * 6, (fh + 2) * 6), (60, 50, 70))
for k, out in enumerate(data):
    for y in range(fh):
        for x in range(fw):
            v = out[y][x]
            if v:
                for dy in range(6):
                    for dx in range(6):
                        prev.putpixel(((k * (fw + 2) + 1 + x) * 6 + dx, (1 + y) * 6 + dy), palette[v - 1])
(root / 'tmp').mkdir(exist_ok=True)
prev.save(root / 'tmp/lift_otters_preview.png')
sp = Image.new('RGB', (len(sdata) * (sw + 2) * 6, (sh + 2) * 6), (60, 50, 70))
for k, out in enumerate(sdata):
    for y in range(sh):
        for x in range(sw):
            v = out[y][x]
            if v:
                sp.paste(palette[v - 1], (((k * (sw + 2) + 1 + x) * 6), (1 + y) * 6, (k * (sw + 2) + 2 + x) * 6, (2 + y) * 6))
sp.save(root / 'tmp/lift_slide_preview.png')
print('frame', fw, 'x', fh, 'palette', len(palette))
