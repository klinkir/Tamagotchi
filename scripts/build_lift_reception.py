"""Build the Lift Rush menu (a hotel reception) into include/lift_reception_art.h.

Usage: python scripts/build_lift_reception.py  -> include/lift_reception_art.h, tmp/lift_reception_preview.png

  assets/lift/menu_bg.png           the reception, 320 x 240: sign, wall, counter, bottom bar
  assets/lift/menu_reception.webp   on magenta: key rack, padlock, bell (still and ringing),
                                    five keys with tags, a glowing key, the otter at the desk
                                    (smile, blink, look left, happy)

The rack is rebuilt at the width the menu needs: its two ends, a plain board between, and
one hook for every key. Sprites are shrunk with a premultiplied box filter, made solid where
most of a pixel was art and share one palette (index 0 transparent). The background keeps its
own palette.
"""
from pathlib import Path
import numpy as np
from PIL import Image

root = Path(__file__).resolve().parents[1]
sheet = Image.open(root / 'assets/lift/menu_reception.webp').convert('RGB')
KEYS = 5
RACK_W, HOOK_GAP = 216, 40


def keyed(box):
    im = sheet.crop(box)
    a = np.asarray(im).astype(int)
    bg = (a[..., 0] > 170) & (a[..., 2] > 170) & (a[..., 1] < 120)
    return Image.fromarray(np.dstack([a.astype(np.uint8), np.where(bg, 0, 255).astype(np.uint8)]), 'RGBA')


def shrink(img, scale=None, size=None):
    size = size or (max(1, round(img.width * scale)), max(1, round(img.height * scale)))
    p = np.asarray(img.resize(size, Image.BOX)).copy()
    p[..., 3] = np.where(p[..., 3] >= 128, 255, 0)
    return p


pieces = {}
KS = 0.112
for i, x in enumerate((104, 380, 652, 928, 1204)):
    pieces[f'key{i}'] = shrink(keyed((x, 288, x + 184, 560)), KS)
pieces['lock'] = shrink(keyed((960, 52, 1072, 212)), 0.1)
pieces['bell'] = shrink(keyed((1188, 72, 1372, 208)), 0.15)
pieces['bellRing'] = shrink(keyed((1472, 44, 1684, 212)), 0.15)

# The receptionist, from the waist up (assets/lift/otter_desk.webp, 3 x 2 frames: idle, blink,
# breathe in / look left, look right, happy). All six are shrunk by one scale and put on frames
# of one size with the waist line on the bottom row and the body centred, so they swap in place.
desk = Image.open(root / 'assets/lift/otter_desk.webp').convert('RGB')
_a = np.asarray(desk).astype(int)
_m = ~((_a[..., 0] > 170) & (_a[..., 2] > 170) & (_a[..., 1] < 120))
DH, DW = _m.shape
boxes = []
for (y0, y1) in ((0, DH // 2), (DH // 2, DH)):
    for (x0, x1) in ((0, DW // 3), (DW // 3, 2 * DW // 3), (2 * DW // 3, DW)):
        ys, xs = np.where(_m[y0:y1, x0:x1])
        boxes.append((x0 + int(xs.min()), y0 + int(ys.min()), x0 + int(xs.max()) + 1, y0 + int(ys.max()) + 1))
OTTER_H = 37
scale = OTTER_H / max(b[3] - b[1] for b in boxes)
FW = FH = OTTER_H + 1
_sheet = sheet
sheet = desk
for name, box in zip(('otterIdle', 'otterBlink', 'otterBreathe', 'otterLeft', 'otterRight', 'otterHappy'), boxes):
    sp = shrink(keyed(box), scale)
    bottom = np.where(sp[-1, :, 3] > 0)[0]
    mid = (int(bottom.min()) + int(bottom.max())) // 2
    fr = np.zeros((FH, FW, 4), np.uint8)
    x0 = FW // 2 - mid
    y0 = FH - sp.shape[0]
    for yy in range(sp.shape[0]):
        for xx in range(sp.shape[1]):
            if sp[yy, xx, 3] and 0 <= x0 + xx < FW and 0 <= y0 + yy < FH:
                fr[y0 + yy, x0 + xx] = sp[yy, xx]
    pieces[name] = fr
sheet = _sheet

# Rack: ends and a hook-free board, then hooks where the keys hang.
RS = 0.1
rack = keyed((92, 40, 868, 236))
left = shrink(rack.crop((0, 0, 70, 196)), RS)
right = shrink(rack.crop((706, 0, 776, 196)), RS)
board = shrink(rack.crop((150, 0, 200, 196)), RS)
hook = shrink(rack.crop((70, 40, 135, 160)), RS)
h = left.shape[0]
out = np.zeros((h, RACK_W, 4), np.uint8)
x = 0
out[:, :left.shape[1]] = left
x = left.shape[1]
while x < RACK_W - right.shape[1]:
    w = min(board.shape[1], RACK_W - right.shape[1] - x)
    out[:, x:x + w] = board[:, :w]
    x += w
out[:, RACK_W - right.shape[1]:] = right
first = (RACK_W - (KEYS - 1) * HOOK_GAP) // 2
hooks = []
for k in range(KEYS):
    cx = first + k * HOOK_GAP
    hx = cx - hook.shape[1] // 2
    hy = 4 * h // 10 - hook.shape[0] // 2
    region = out[hy:hy + hook.shape[0], hx:hx + hook.shape[1]]
    m = hook[..., 3] > 0
    region[m] = hook[m]
    hooks.append(cx)
pieces['rack'] = out
hook_y = 4 * h // 10 + hook.shape[0] // 2
# The lowest point of the hook's curl, where a ring hangs, relative to the key's centre line.
hrows = np.where(hook[..., 3].any(axis=1))[0]
tip_row = hrows[-1]
tip_cols = np.where(hook[tip_row, :, 3] > 0)[0]
hook_tip_y = 4 * h // 10 - hook.shape[0] // 2 + int(tip_row)
hook_tip_dx = int(round(tip_cols.mean())) - hook.shape[1] // 2
hook_rows = int(min(3, len(hrows)))   # Bottom rows of the hook drawn again over a ring.

solid = np.concatenate([p[p[..., 3] > 0][:, :3] for p in pieces.values()])
q = Image.fromarray(solid.reshape(1, -1, 3).astype(np.uint8), 'RGB').quantize(
    colors=127, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
pal = q.getpalette()[:127 * 3]


def index(p):
    idx = np.asarray(Image.fromarray(p[..., :3].astype(np.uint8), 'RGB').quantize(palette=q, dither=Image.Dither.NONE)).astype(int) + 1
    idx[p[..., 3] == 0] = 0
    return idx


bg = Image.open(root / 'assets/lift/menu_bg.png').convert('RGB')
bq = bg.quantize(colors=255, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
bn = len(bq.getcolors())
bpal = bq.getpalette()[:3 * 255]

lines = ['// Generated by scripts/build_lift_reception.py. Do not edit.', '#pragma once', '#include <stdint.h>',
         'namespace LiftReceptionArt {',
         f'constexpr int keys={KEYS}, hookGap={HOOK_GAP}, hookFirst={first}, hookY={hook_y};',
         f'constexpr int hookTipDx={hook_tip_dx}, hookTipY={hook_tip_y};   // Where a ring hangs, from the rack top.',
         f'constexpr int hookW={hook.shape[1]}, hookH={hook.shape[0]}, hookTop={4 * h // 10 - hook.shape[0] // 2};',
         'static const uint8_t palette[128][3]={{0,0,0},' + ','.join('{%d,%d,%d}' % tuple(pal[i * 3:i * 3 + 3]) for i in range(127)) + '};',
         f'static const uint8_t bgPalette[256][3]={{' + ','.join('{%d,%d,%d}' % tuple(bpal[i * 3:i * 3 + 3]) if i * 3 + 2 < len(bpal) else '{0,0,0}' for i in range(256)) + '};',
         'static const uint8_t bg[240][320]={' + ','.join('{' + ','.join(map(str, r)) + '}' for r in np.asarray(bq)) + '};']
prev = []
for name, p in pieces.items():
    idx = index(p)
    hh, ww = idx.shape
    lines.append(f'constexpr int {name}W={ww}, {name}H={hh};')
    if name.startswith('key') or name == 'lock':
        # Top of the ring (or shackle): the first solid row, the middle of its span.
        r0 = int(np.where((idx > 0).any(axis=1))[0][0])
        cols = np.where(idx[r0] > 0)[0]
        if len(cols) < 2:
            cols = np.where(idx[r0 + 1] > 0)[0]
        lines.append(f'constexpr int {name}RingX={int(round(cols.mean()))}, {name}RingY={r0};')
    lines.append(f'static const uint8_t {name}[{hh}][{ww}]={{' + ','.join('{' + ','.join(map(str, r)) + '}' for r in idx) + '};')
    print(f'{name:10s} {ww}x{hh}')
    img = Image.new('RGB', (ww, hh), (255, 0, 255))
    ip = img.load()
    for y in range(hh):
        for x2 in range(ww):
            if idx[y, x2]:
                ip[x2, y] = tuple(pal[(idx[y, x2] - 1) * 3:(idx[y, x2] - 1) * 3 + 3])
    prev.append(img)
lines.append('}')
(root / 'include/lift_reception_art.h').write_text('\n'.join(lines) + '\n', encoding='utf-8')
W = 400
sh = Image.new('RGB', (W, 200), (40, 30, 50))
x = y = rh = 0
for img in prev:
    if x + img.width > W:
        x = 0; y += rh + 4; rh = 0
    sh.paste(img, (x, y)); x += img.width + 4; rh = max(rh, img.height)
sh.crop((0, 0, W, y + rh)).resize((W * 3, (y + rh) * 3), Image.NEAREST).save(root / 'tmp/lift_reception_preview.png')
print('hooks', hooks, 'hookY', hook_y, 'bg colours', bn)
