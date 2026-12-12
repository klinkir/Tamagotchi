"""Build the little felt fish (Lift Rush) into include/lift_fish_art.h.

Usage: python scripts/build_lift_fish.py  -> include/lift_fish_art.h, tmp/lift_fish_preview.png

assets/lift/fish.webp: seven frames on magenta, four on top (held upright x3, flying sideways)
and three below (upside down, squashed on the glass, dizzy). The small ones are made at the
size the otter holds them; the glass ones much bigger. At these sizes a plain resize smudges
the outline into the body, so every frame is rebuilt: the shape (alpha) is resized, its rim
becomes outline, dark marks inside (eye, smile) stay dark, cheeks stay cheek-blue.
"""
from pathlib import Path
import numpy as np
from PIL import Image

root = Path(__file__).resolve().parents[1]
a = np.asarray(Image.open(root / 'assets/lift/fish.webp').convert('RGB')).astype(int)
r, g, b = a[..., 0], a[..., 1], a[..., 2]
fg = ~((r > 170) & (b > 170) & (g < 120))

wins = {'hold0': (60, 20, 380, 440), 'hold1': (500, 20, 820, 440), 'hold2': (950, 20, 1260, 440),
        'fly': (1330, 80, 1774, 360), 'flip': (60, 450, 380, 870), 'splat': (460, 520, 880, 870),
        'dizzy': (900, 540, 1320, 870)}
heights = {'hold0': 11, 'hold1': 11, 'hold2': 11, 'fly': 7, 'flip': 11, 'splat': 0, 'dizzy': 0}
CELL = 12.3   # Source pixels per art pixel: the glass frames (height 0) are taken 1:1 from the art.

OUT, BODY, CHEEK = 1, 2, 3
pal = [(0, 0, 0), (70, 24, 28), (178, 212, 232), (120, 164, 216)]

def frame(name):
    x0, y0, x1, y1 = wins[name]
    m = fg[y0:y1, x0:x1]
    ys, xs = np.where(m)
    m = m[ys.min():ys.max() + 1, xs.min():xs.max() + 1]
    src = a[y0 + ys.min():y0 + ys.max() + 1, x0 + xs.min():x0 + xs.max() + 1]
    H = heights[name] or round(m.shape[0] / CELL)
    W = max(3, round(m.shape[1] * H / m.shape[0])) if heights[name] else round(m.shape[1] / CELL)
    native = not heights[name]
    out = np.zeros((H, W), np.uint8)
    darks = np.zeros((H, W))
    sy, sx = m.shape[0] / H, m.shape[1] / W
    for y in range(H):
        for x in range(W):
            ya, yb, xa, xb = int(y * sy), int((y + 1) * sy), int(x * sx), int((x + 1) * sx)
            if native:   # The middle of the art pixel only.
                ya, yb, xa, xb = int((y + .3) * sy), int((y + .7) * sy) + 1, int((x + .3) * sx), int((x + .7) * sx) + 1
            cell = m[ya:yb, xa:xb]
            if cell.mean() < 0.45:
                continue
            px = src[ya:yb, xa:xb][cell]
            lum = px.mean(1)
            dark = (lum < 90).mean()
            cheek = ((px[:, 2] > 180) & (px[:, 0] < 150)).mean()
            out[y, x] = OUT if dark > (0.5 if native else 0.38) else CHEEK if cheek > 0.4 else BODY
            darks[y, x] = dark
    # The rim is outline.
    pad = np.pad(out, 1)
    rim = (out > 0) & ((pad[:-2, 1:-1] == 0) | (pad[2:, 1:-1] == 0) | (pad[1:-1, :-2] == 0) | (pad[1:-1, 2:] == 0))
    out[rim] = OUT
    if not native:
        # Too small for the face to survive: a dot eye where the art has it.
        inner = (out > 0) & ~rim
        out[inner & (out == OUT)] = BODY
        ex, ey = eyeAt[name]
        y, x = min(H - 2, max(1, round(ey * (H - 1)))), min(W - 2, max(1, round(ex * (W - 1))))
        out[y, x] = OUT
    return out

eyeAt = {'hold0': (.55, .27), 'hold1': (.55, .27), 'hold2': (.55, .27), 'fly': (.78, .4), 'flip': (.55, .73)}

frames = {k: frame(k) for k in wins}

# The glass faces are stamped by hand at the places they have in the art: the art's pixel grid
# is not even, so its little eyes and mouth come out broken when taken over.
def face(f, eyes, mouth, cheeks, dizzy):
    H, W = f.shape
    pad = np.pad(f, 1)
    rim = (f > 0) & ((pad[:-2, 1:-1] == 0) | (pad[2:, 1:-1] == 0) | (pad[1:-1, :-2] == 0) | (pad[1:-1, 2:] == 0))
    inner = (f > 0) & ~rim
    f[inner] = BODY
    # Where the head ends and the tail starts the art has a dark line: keep it.
    widths = (f > 0).sum(1)
    for y in range(H - 1):
        if widths[y + 1] and widths[y + 1] < 0.6 * widths[y]:
            xs = np.where(f[y + 1] > 0)[0]
            f[y, xs.min():xs.max() + 1] = OUT
            break
    # The tail's join stays outlined: rows where the shape narrows sharply keep their dark line.
    def stamp(cx, cy, art, col):
        h, w = len(art), len(art[0])
        for y in range(h):
            for x in range(w):
                if art[y][x] == '#':
                    yy, xx = round(cy * H) - h // 2 + y, round(cx * W) - w // 2 + x
                    if 0 <= yy < H and 0 <= xx < W and inner[yy, xx]:
                        f[yy, xx] = col
    for cx in cheeks:
        stamp(cx, cheeks[cx], ['###', '###'], CHEEK)
    eye = ['#####', '#...#', '#.#.#', '#...#', '#####'] if dizzy else ['##', '##']
    for cx in eyes:
        stamp(cx, eyes[cx], eye, OUT)
    stamp(mouth[0], mouth[1], ['.#.', '#.#', '.#.'], OUT)
    return f

frames['splat'] = face(frames['splat'], {.32: .29, .68: .29}, (.49, .45), {.18: .45, .80: .45}, False)
frames['dizzy'] = face(frames['dizzy'], {.31: .30, .70: .30}, (.51, .47), {.19: .47, .80: .47}, True)

lines = ['// Generated by scripts/build_lift_fish.py from assets/lift/fish.webp. Do not edit.',
         '#pragma once', '#include <stdint.h>', 'namespace LiftFishArt {',
         'static const uint8_t palette[4][3]={' + ','.join('{%d,%d,%d}' % c for c in pal) + '};   // 0 clear, outline, body, cheek']
for k, f in frames.items():
    lines.append(f'constexpr int {k}W={f.shape[1]}, {k}H={f.shape[0]};')
    lines.append(f'static const uint8_t {k}[{f.shape[0]}][{f.shape[1]}]={{' + ','.join('{' + ','.join(map(str, r)) + '}' for r in f) + '};')
lines.append('}')
(root / 'include/lift_fish_art.h').write_text('\n'.join(lines) + '\n', encoding='utf-8')

prev = Image.new('RGB', (260, 40), (255, 0, 255))
x = 2
for k, f in frames.items():
    im = Image.fromarray(np.array([[pal[v] if v else (255, 0, 255) for v in row] for row in f], np.uint8))
    prev.paste(im, (x, 2)); x += f.shape[1] + 4
prev.resize((prev.width * 6, prev.height * 6), Image.NEAREST).save(root / 'tmp/lift_fish_preview.png')
print({k: f.shape for k, f in frames.items()})
