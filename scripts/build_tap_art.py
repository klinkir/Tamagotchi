"""Make the Pour Time beer tap follow the dial, keeping the original tap art.

The tap is the flat cream engraving from the scene (taken from the committed
include/barscene.h, 35 px higher there). Two parts of it move:
  * the ribbed grip on the left: its dark grooves roll over the barrel;
  * the three knobs on top of the valve: a four-armed handle turning round the
    stem (side knobs and middle knob are the original knob drawings).
The frames go to include/pour_tap_art.h; frame 0 of each part is put back into
include/barscene.h so the scene at rest looks like the original.

Usage: python scripts/build_tap_art.py [preview.png]
Needs git (reads HEAD:include/barscene.h). Safe to run again.
"""
from pathlib import Path
import math
import re
import subprocess
import sys
from PIL import Image

root = Path(__file__).resolve().parents[1]
scene_path = root / 'include/barscene.h'
SHIFT = 35            # The scene was moved down by this much after HEAD's version.
WALL = 0x18e3
TAP = (150, 64, 281, 109)   # x0, y0, x1, y1 (exclusive): the whole tap.


def parse(text):
    start = text.index('{', text.index('barScene')) + 1
    end = text.index('};', start)
    vals = [int(v, 16) for v in re.findall(r'0x([0-9a-fA-F]{4})', text[start:end])]
    assert len(vals) == 320 * 240
    return start, end, vals


head = subprocess.run(['git', 'show', 'HEAD:include/barscene.h'], cwd=root, capture_output=True, check=True).stdout.decode('utf-8')
_, _, original = parse(head)
# The header uses CRLF line ends; keep them (read without newline translation).
text = scene_path.read_bytes().decode('utf-8').replace('\r\n', '\n').replace('\n', '\r\n')
start, end, vals = parse(text)


def old(x, y):
    return original[(y - SHIFT) * 320 + x]


# Put the original tap back.
for y in range(TAP[1], TAP[3]):
    for x in range(TAP[0], TAP[2]):
        vals[y * 320 + x] = old(x, y)

CREAM, BRIGHT, GREY = 0xf73a, 0xfffd, 0xb553

# ---------------------------------------------------------------- the grip
GRIP_BOX = (150, 83, 187, 100)     # Pipe starts at x 187.
GRIP_GROOVES = 8
GRIP_FRAMES = 6                    # Frames per groove step (45 degrees).
# Two ribbed sections: x range, centre row, radius.
SECTIONS = ((152, 170, 91.0, 7.4), (171, 186, 91.0, 5.4))

# Silhouette: per column, everything between the original top and bottom rows.
grip_mask = set()
for x in range(GRIP_BOX[0], GRIP_BOX[2]):
    ys = [y for y in range(GRIP_BOX[1], GRIP_BOX[3]) if old(x, y) != WALL]
    if ys:
        grip_mask.update((x, y) for y in range(min(ys), max(ys) + 1))


def grip_frame(phase):
    img = {}
    for x0, x1, cy, r in SECTIONS:
        grooves = set()
        for k in range(GRIP_GROOVES):
            a = phase + k * 2 * math.pi / GRIP_GROOVES
            if math.cos(a) > 0.15:
                grooves.add(round(cy + r * math.sin(a)))
        for x in range(x0, x1 + 1):
            rows = sorted(y for (mx, y) in grip_mask if mx == x)
            if not rows:
                continue
            top, bottom = rows[0], rows[-1]
            for y in rows:
                if y in grooves and top < y < bottom:
                    c = WALL
                elif y == bottom:
                    c = GREY
                elif y - 1 in grooves or y == top:
                    c = BRIGHT
                else:
                    c = CREAM
                img[(x, y)] = c
    return img


# ---------------------------------------------------------------- the knobs
CROSS_BOX = (208, 66, 246, 78)
CROSS_FRAMES = 12                  # Frames per quarter turn.
KNOB_ROWS = range(69, 77)
HUB, REACH = 226.0, 9.0


def knob(x0, x1):
    pix = {(x - x0, y): old(x, y) for y in KNOB_ROWS for x in range(x0, x1 + 1) if old(x, y) != WALL}
    return pix, (x1 - x0 + 1) / 2


SIDE_L, SIDE_R, MIDDLE = knob(213, 221), knob(230, 240), knob(222, 229)


def cross_frame(phase):
    img = {}
    arms = sorted((math.sin(phase + k * math.pi / 2), math.cos(phase + k * math.pi / 2)) for k in range(4))
    for z, c in arms:   # Back arms first.
        cx = HUB + REACH * c
        sprite, half = MIDDLE if abs(c) < 0.7 else SIDE_L if c < 0 else SIDE_R
        ox = round(cx - half)
        for (dx, y), v in sprite.items():
            img[(ox + dx, y)] = v
    return img


# The scene without the moving parts.
bare = vals[:]
for (x, y) in grip_mask:
    bare[y * 320 + x] = WALL
for y in KNOB_ROWS:
    for x in range(CROSS_BOX[0], CROSS_BOX[2]):
        bare[y * 320 + x] = WALL


def frames_of(fn, count, period, box):
    x0, y0, x1, y1 = box
    out = []
    for f in range(count):
        img = fn(f * period / count)
        for (x, y) in img:
            assert x0 <= x < x1 and y0 <= y < y1, ('outside box', x, y, box)
        # Frames are opaque: the bare scene under the moving part.
        out.append([img.get((x, y), bare[y * 320 + x]) for y in range(y0, y1) for x in range(x0, x1)])
    return out


grip = frames_of(grip_frame, GRIP_FRAMES, 2 * math.pi / GRIP_GROOVES, GRIP_BOX)
cross = frames_of(cross_frame, CROSS_FRAMES, math.pi / 2, CROSS_BOX)
# The scene shows the dial at rest: frame 0 of both parts goes into the scene.
for fr, box in ((grip[0], GRIP_BOX), (cross[0], CROSS_BOX)):
    w = box[2] - box[0]
    for i, v in enumerate(fr):
        vals[(box[1] + i // w) * 320 + box[0] + i % w] = v

rows = [', '.join(f'0x{v:04x}' for v in vals[i:i + 16]) + ',' for i in range(0, len(vals), 16)]
scene_path.write_text(text[:start] + '\r\n' + '\r\n'.join(rows) + '\r\n' + text[end:], encoding='utf-8', newline='')


def array(name, frames, w):
    lines = [f'static const uint16_t {name}[{len(frames)}][{len(frames[0])}] PROGMEM = {{']
    for fr in frames:
        lines.append('{')
        for k in range(0, len(fr), w):
            lines.append(','.join(f'0x{v:04x}' for v in fr[k:k + w]) + ',')
        lines.append('},')
    lines.append('};')
    return lines


gw, gh = GRIP_BOX[2] - GRIP_BOX[0], GRIP_BOX[3] - GRIP_BOX[1]
cw, ch = CROSS_BOX[2] - CROSS_BOX[0], CROSS_BOX[3] - CROSS_BOX[1]
lines = ['#pragma once', '#include <Arduino.h>',
         '// Generated by scripts/build_tap_art.py. Frames are opaque boxes; frame 0 is in barScene.',
         '// The grip turns one groove (1/8 turn) per gripFrames frames; the knobs',
         '// a quarter turn per crossFrames frames.',
         'namespace TapArt {',
         f'constexpr int gripX = {GRIP_BOX[0]}, gripY = {GRIP_BOX[1]}, gripW = {gw}, gripH = {gh};',
         f'constexpr int gripFrames = {GRIP_FRAMES}, gripGrooves = {GRIP_GROOVES};',
         f'constexpr int crossX = {CROSS_BOX[0]}, crossY = {CROSS_BOX[1]}, crossW = {cw}, crossH = {ch};',
         f'constexpr int crossFrames = {CROSS_FRAMES};']
lines += array('grip', grip, gw) + array('cross', cross, cw) + ['}', '']
(root / 'include/pour_tap_art.h').write_text('\n'.join(lines), encoding='utf-8', newline='\n')
print('scene updated; grip', GRIP_FRAMES, 'frames', gw, 'x', gh, '; knobs', CROSS_FRAMES, 'frames', cw, 'x', ch)

if len(sys.argv) > 1:
    def rgb(v):
        return (((v >> 11) & 31) * 255 // 31, ((v >> 5) & 63) * 255 // 63, (v & 31) * 255 // 31)
    shots = []
    orig = Image.new('RGB', (320, 240))
    orig.putdata([rgb(original[(y - SHIFT) * 320 + x]) if y >= SHIFT else rgb(WALL) for y in range(240) for x in range(320)])
    shots.append(orig)
    for f in range(4):
        im = Image.new('RGB', (320, 240))
        im.putdata([rgb(v) for v in vals])
        for fr, box, w in ((grip[f * GRIP_FRAMES // 4], GRIP_BOX, gw), (cross[f * CROSS_FRAMES // 4], CROSS_BOX, cw)):
            for i, v in enumerate(fr):
                im.putpixel((box[0] + i % w, box[1] + i // w), rgb(v))
        shots.append(im)
    sheet = Image.new('RGB', (130 * 6, 46 * 6 * len(shots)))
    for k, s in enumerate(shots):
        sheet.paste(s.crop((150, 64, 280, 110)).resize((130 * 6, 46 * 6), Image.NEAREST), (0, 46 * 6 * k))
    sheet.save(sys.argv[1])
