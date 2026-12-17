"""Build registered 1-bit expression patches and voice envelopes for Night Visitors."""

from pathlib import Path
import re

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter


ROOT = Path(__file__).resolve().parents[1]
ART = ROOT / 'game_ready/night_visitors'

# Left, top, right, bottom in the shipped portrait's coordinates. Each eye
# uses its own lid region. The empty helmet uses a reflection on the visor.
EYES = [
    [(63, 48, 91, 73), (38, 87, 64, 105), (53, 117, 73, 131)],
    [(18, 76, 38, 94), (156, 73, 177, 91)],
    [(36, 76, 127, 125)],
    [(60, 79, 78, 97), (82, 69, 105, 91), (111, 76, 132, 96), (138, 88, 157, 105)],
    [(91, 28, 126, 60), (89, 71, 125, 105)],
    [(19, 53, 41, 68), (155, 48, 176, 62)],
    [(66, 60, 86, 78), (103, 59, 123, 77)],
    [(58, 74, 99, 88), (122, 75, 162, 89)],
    [(56, 103, 75, 125), (154, 103, 172, 125)],
    [(15, 45, 43, 72), (152, 45, 180, 72)],
    [(45, 79, 84, 101), (112, 93, 150, 113)],
    [(63, 95, 94, 111), (98, 95, 125, 111)],
    [(27, 78, 48, 101), (65, 63, 93, 86), (115, 51, 139, 79), (149, 61, 174, 92)],
    [(72, 115, 88, 134), (102, 115, 118, 134)],
    [(63, 100, 90, 117), (105, 96, 134, 114)],
    [(57, 81, 85, 103), (116, 71, 145, 92)],
    [(25, 21, 46, 36), (79, 19, 101, 35)],
    [(59, 122, 84, 146), (117, 123, 141, 145)],
    [(36, 104, 72, 122), (103, 69, 133, 93)],
    [(63, 103, 120, 143)],
    [(34, 81, 63, 98), (134, 76, 162, 92)],
    [],
    [(32, 56, 65, 85), (84, 51, 113, 83), (125, 117, 141, 130), (149, 116, 166, 130)],
    [(37, 108, 59, 126), (76, 90, 116, 118), (133, 106, 150, 123), (79, 45, 101, 63)],
    [(40, 55, 70, 81), (106, 55, 130, 80)],
]
MOUTHS = [
    [(111, 133, 15, 9)], [(96, 125, 35, 14)], [(158, 134, 28, 12)],
    [(107, 123, 42, 14)], [(105, 119, 12, 9)], [(169, 111, 20, 9)],
    [(98, 108, 32, 12)], [(112, 121, 32, 8)], [(113, 123, 18, 13)],
    [(98, 133, 32, 12)], [(95, 138, 38, 12)], [(94, 122, 25, 10)],
    [(71, 108, 12, 10), (135, 98, 23, 12)], [(94, 141, 13, 9)],
    [(96, 129, 13, 10)], [(100, 149, 20, 9)], [(57, 124, 35, 16)],
    [(100, 69, 23, 13)], [(93, 122, 22, 12)], [(92, 150, 32, 9)],
    [(101, 99, 23, 10)], [], [(78, 138, 16, 10), (145, 144, 11, 7)],
    [(92, 143, 25, 12)], [(141, 120, 17, 7)],
]
SAMPLE_RATE = 16000
VOICE_FRAME_MS = 50
CYCLOPS_EYE = [(35, 104), (52, 96), (88, 84), (111, 76), (128, 76),
               (129, 89), (124, 105), (112, 117), (99, 123),
               (77, 125), (57, 120), (44, 112)]


def half_lid(image, visitor, l, t, r, b):
    draw = ImageDraw.Draw(image)
    if visitor == 8:  # A shutter travels inside each mechanical eye frame.
        edge = (t + b) // 2 + 1
        draw.rectangle((l + 1, t + 3, r - 1, edge), fill=0)
        draw.line((l + 3, edge, r - 3, edge), fill=1)
        return

    eye = Image.new('L', image.size)
    shape = ImageDraw.Draw(eye)
    if visitor == 3:
        shape.polygon(CYCLOPS_EYE, fill=255)
        edge = [(35, 107), (55, 107), (80, 102), (104, 96), (129, 88)]
    else:
        shape.ellipse((l, t, r, b), fill=255)
        edge = [(l + round((r-l) * x), t + round((b-t) * y))
                for x, y in [(0, .39), (.2, .54), (.4, .61), (.6, .61), (.8, .54), (1, .39)]]

    upper = Image.new('L', image.size)
    ImageDraw.Draw(upper).polygon([*edge, (edge[-1][0], t), (edge[0][0], t)], fill=255)
    stroke = Image.new('L', image.size)
    ImageDraw.Draw(stroke).line(edge, fill=255, width=2)
    lid = 0 if visitor == 20 else 1  # The lid is dark inside the mouth.
    image.paste(lid, mask=ImageChops.multiply(eye, upper))
    image.paste(1 - lid, mask=ImageChops.multiply(eye, stroke))


def eye_lids(image, visitor, half=False):
    draw = ImageDraw.Draw(image)
    for l, t, r, b in EYES[visitor - 1]:
        if half:
            half_lid(image, visitor, l, t, r, b)
            continue
        if visitor == 8:  # Both mechanical shutters close within their frames.
            draw.rectangle((l + 1, t + 3, r - 1, b - 1), fill=0)
            draw.line((l + 3, t + 4, r - 3, t + 4), fill=1)
        elif visitor == 3:  # Follow the slanted upper lid across the whole iris.
            draw.polygon(CYCLOPS_EYE, fill=1)
            draw.arc((35, 80, 128, 124), 15, 164, fill=0, width=2)
        elif visitor == 20:  # The eye sits inside the open mouth.
            draw.ellipse((l, t, r, b), fill=0)
            draw.arc((l + 3, t + 4, r - 3, b - 4), 15, 165, fill=1, width=2)
        else:
            draw.ellipse((l, t, r, b), fill=1)
            draw.arc((l + 1, t + 1, r - 1, b - 3), 17, 163, fill=0, width=2)


def speech(image, visitor, half=False):
    draw = ImageDraw.Draw(image)
    for x, y, w, h in MOUTHS[visitor - 1]:
        if half:
            w, h = round(w * .78), round(h * .48)
            if visitor == 20:  # Start at the lower teeth, away from the eye.
                y -= 2
        draw.ellipse((x - w // 2, y - h // 2, x + w // 2, y + h // 2), fill=0)
        if not half and w > 19 and h >= 10:
            draw.arc((x - w // 3, y - h // 4, x + w // 3, y + h // 3), 35, 145, fill=1)
    if visitor == 22:  # Speech makes the existing visor reflection flare.
        if half:
            draw.line((40, 66, 47, 57), fill=1, width=3)
        else:
            draw.line((38, 67, 49, 54), fill=1, width=4)


# The mouth at rest is redrawn now and then, like a hand-drawn cartoon: the same mouth
# bent three ways (a wider smile, pressed and drooping, one corner up). Each variant moves
# the pixels round the mouth by a smooth field that fades to nothing at the box's edge.
IDLE_MOUTHS = 3


def idle_mouth(gray, visitor, variant):
    h_img, w_img = gray.shape
    ys, xs = np.mgrid[0:h_img, 0:w_img].astype(np.float64)
    dx = np.zeros_like(xs)
    dy = np.zeros_like(ys)
    for cx, cy, w, h in MOUTHS[visitor - 1]:
        hw, hh = w / 2 + 7, h / 2 + 8
        rx, ry = (xs - cx) / hw, (ys - cy) / hh
        win = np.clip(1 - np.abs(rx) ** 4, 0, 1) * np.clip(1 - ry ** 2, 0, 1)
        u = np.clip((xs - cx) / (w / 2), -1.3, 1.3)
        a = max(2.0, h * .26)
        if variant == 0:      # Corners up, a touch wider.
            dy += -a * u * u * win
            dx += .1 * (xs - cx) * win
        elif variant == 1:    # Lips pressed: narrower, corners down.
            dy += .7 * a * u * u * win
            dx += -.12 * (xs - cx) * win
        else:                 # A smirk: one corner up, the mouth pulled to that side.
            dy += -1.3 * a * np.maximum(u, 0) ** 2 * win
            dx += 1.2 * win
    # Inverse mapping with bilinear sampling of the grey picture, then the same threshold.
    sx = np.clip(xs - dx, 0, w_img - 1.001)
    sy = np.clip(ys - dy, 0, h_img - 1.001)
    x0, y0 = sx.astype(int), sy.astype(int)
    fx, fy = sx - x0, sy - y0
    g = (gray[y0, x0] * (1 - fx) * (1 - fy) + gray[y0, x0 + 1] * fx * (1 - fy)
         + gray[y0 + 1, x0] * (1 - fx) * fy + gray[y0 + 1, x0 + 1] * fx * fy)
    return g >= 128


MOUTH_ART = ROOT / 'assets/night/mouths'


# A mouth drawn in ChatGPT (assets/night_mouth_prompts.md): the whole portrait x4 with only the
# mouth changed, saved as mouthN_V.png. Shrunk back to the portrait, nudged to sit on it, and
# only the room round the mouth is taken. None when there is no such picture.
def drawn_mouth(base, opaque, visitor, variant):
    path = MOUTH_ART / f'mouth{visitor}_{variant + 1}.png'
    if not path.exists():
        return None
    h_img, w_img = base.shape
    picture = Image.open(path).convert('L').resize((w_img, h_img), Image.BOX)
    pixels = np.asarray(picture) >= 128
    room = np.zeros_like(base)
    for cx, cy, w, h in MOUTHS[visitor - 1]:
        hw, hh = int(w / 2 + 8), int(h / 2 + 10)
        room[max(0, cy - hh):cy + hh + 1, max(0, cx - hw):cx + hw + 1] = True
    best, shift = -1, (0, 0)
    for dy in range(-4, 5):
        for dx in range(-4, 5):
            moved = np.roll(np.roll(pixels, dy, 0), dx, 1)
            score = ((moved == base) & opaque & ~room).sum()
            if score > best:
                best, shift = score, (dy, dx)
    moved = np.roll(np.roll(pixels, shift[0], 0), shift[1], 1)
    print(f'  drawn mouth {visitor}.{variant + 1}: shift {shift}, '
          f'match {best / max(1, (opaque & ~room).sum()):.2f}')
    return np.where(room, moved, base)


def idle_patches(out):
    rows = []
    for visitor in range(1, 26):
        rgba = Image.open(ART / f'portrait{visitor}.png').convert('RGBA')
        gray = np.asarray(rgba.convert('L'), dtype=np.float64)
        base = gray >= 128
        opaque = np.asarray(rgba.getchannel('A')) >= 128
        patches = []
        for variant in range(IDLE_MOUTHS):
            drawn = drawn_mouth(base, opaque, visitor, variant)
            mouth = drawn if drawn is not None else idle_mouth(gray, visitor, variant)
            delta = (mouth ^ base) & opaque
            ys, xs = np.nonzero(delta)
            if not len(xs):
                patches.append('{}')
                continue
            x, y, r, b = xs.min(), ys.min(), xs.max() + 1, ys.max() + 1
            symbol = f'idle{variant}_{visitor}'
            packed_rows(out, symbol, delta[y:b, x:r])
            patches.append(f'{{{x},{y},{r-x},{b-y},{symbol}}}')
        rows.append(' {' + ','.join(patches) + '},\n')
    out.write(f'static constexpr uint8_t idleMouths = {IDLE_MOUTHS};\n')
    out.write(f'static constexpr Patch idlePatches[25][{IDLE_MOUTHS}] = {{\n' + ''.join(rows) + '};\n')


# The face as its own layer, like the cut-out parts in the owner's sample video: the eyes and
# the mouth (with room for the redrawn mouths) lifted off the head, and the head under them
# filled with the skin round each hole. The game slides the face over the head as it sways.
def face_layer(visitor, base, opaque):
    size = (base.shape[1], base.shape[0])
    shapes = []
    for l, t, r, b in EYES[visitor - 1]:
        shape = Image.new('L', size)
        if visitor == 3:
            ImageDraw.Draw(shape).polygon(CYCLOPS_EYE, fill=255)
        ImageDraw.Draw(shape).ellipse((l - 2, t - 2, r + 2, b + 2), fill=255)
        shapes.append(shape)
    for cx, cy, w, h in MOUTHS[visitor - 1]:
        shape = Image.new('L', size)
        ImageDraw.Draw(shape).rectangle((cx - w / 2 - 7, cy - h / 2 - 8, cx + w / 2 + 7, cy + h / 2 + 8), fill=255)
        shapes.append(shape)
    face = np.zeros(base.shape, bool)
    for shape in shapes:
        face |= np.asarray(shape) >= 128
    face &= opaque
    # Fill each hole with the commoner colour in a ring round it.
    filled = base.copy()
    for shape in shapes:
        part = (np.asarray(shape) >= 128) & opaque
        grown = np.asarray(shape.filter(ImageFilter.MaxFilter(9))) >= 128
        ring = grown & ~face & opaque
        filled[part] = base[ring].mean() >= .5 if ring.any() else True
    return face, filled


def face_layers(out):
    masks, holes = [], []
    for visitor in range(1, 26):
        rgba = Image.open(ART / f'portrait{visitor}.png').convert('RGBA')
        base = np.asarray(rgba.convert('L')) >= 128
        opaque = np.asarray(rgba.getchannel('A')) >= 128
        face, filled = face_layer(visitor, base, opaque)
        for name, pixels, rows in [('face', face, masks), ('hole', base ^ filled, holes)]:
            ys, xs = np.nonzero(pixels)
            if not len(xs):
                rows.append('{}')
                continue
            x, y, r, b = xs.min(), ys.min(), xs.max() + 1, ys.max() + 1
            symbol = f'{name}Layer{visitor}'
            packed_rows(out, symbol, pixels[y:b, x:r])
            rows.append(f'{{{x},{y},{r-x},{b-y},{symbol}}}')
    out.write('static constexpr Patch faceLayers[25] = {\n ' + ','.join(masks) + '\n};\n')
    out.write('static constexpr Patch faceHoles[25] = {\n ' + ','.join(holes) + '\n};\n')


def packed_rows(out, symbol, pixels):
    out.write(f'static const uint8_t {symbol}[] = {{\n')
    for line in np.packbits(pixels, axis=1):
        out.write(' ' + ','.join(map(str, line)) + ',\n')
    out.write('};\n')


def facial_patches(out):
    rows = {False: [], True: []}
    table_masks = []
    for visitor in range(1, 26):
        rgba = Image.open(ART / f'portrait{visitor}.png').convert('RGBA')
        base = np.asarray(rgba.convert('L')) >= 128
        opaque = np.asarray(rgba.getchannel('A')) >= 128
        # Remove the doorway's black background for the view across the table.
        # Fill bounded dark areas so the eyes and mouth remain opaque.
        outline = Image.fromarray((base & opaque).astype('uint8')).filter(ImageFilter.MaxFilter(5))
        padded = Image.new('L', (rgba.width + 2, rgba.height + 2))
        padded.paste(outline, (1, 1))
        ImageDraw.floodfill(padded, (0, 0), 2)
        table_mask = (np.asarray(padded)[1:-1, 1:-1] != 2) & opaque
        table_masks.append(f'table{visitor}')
        packed_rows(out, table_masks[-1], table_mask)
        for half, group in rows.items():
            patches = []
            for name, edit in [('blink', eye_lids), ('talk', speech)]:
                frame = Image.fromarray(base.astype('uint8'))
                edit(frame, visitor, half)
                delta = (base ^ (np.asarray(frame) != 0)) & opaque
                ys, xs = np.nonzero(delta)
                if not len(xs):
                    assert visitor == 22 and name == 'blink', (visitor, name, half)
                    patches.append('{}')
                    continue
                x, y, r, b = xs.min(), ys.min(), xs.max() + 1, ys.max() + 1
                symbol = f'{name}{"Half" if half else ""}{visitor}'
                packed_rows(out, symbol, delta[y:b, x:r])
                patches.append(f'{{{x},{y},{r-x},{b-y},{symbol}}}')
            group.append(' {' + ','.join(patches) + '},\n')
    out.write('static constexpr Patch patches[25][2] = {\n' + ''.join(rows[False]) + '};\n')
    out.write('static constexpr Patch partialPatches[25][2] = {\n' + ''.join(rows[True]) + '};\n')
    out.write('static const uint8_t* const tableMasks[25] = {\n ' + ','.join(table_masks) + '\n};\n')


def voice_envelopes(out):
    # Quantize short RMS windows with thresholds relative to each recording's
    # loud syllables. Leave low-energy windows closed, including short pauses.
    pcm = (ROOT / 'include/night_audio.h').read_text(encoding='utf-8')
    clips = dict(re.findall(r'(v\d+_\w+)\[\] PROGMEM=\{([^}]+)\}', pcm))
    assert len(clips) == 75
    window = SAMPLE_RATE * VOICE_FRAME_MS // 1000
    packed = []
    rows = []
    for visitor in range(1, 26):
        entries = []
        for kind in ['greeting', 'mutter', 'refusal']:
            samples = np.fromstring(clips[f'v{visitor}_{kind}'].strip().rstrip(','), sep=',', dtype=np.float64)
            rms = [np.sqrt(np.mean(samples[i:i + window] ** 2)) for i in range(0, len(samples), window)]
            loud = np.quantile(rms, .9)
            levels = [0 if level < max(200, loud * .16) else 1 if level < loud * .68 else 2
                      for level in rms]
            duration = (len(samples) * 1000 + SAMPLE_RATE - 1) // SAMPLE_RATE
            assert 0 < duration <= 65535 and len(packed) <= 65535 and any(levels)
            entries.append(f'{{{duration},{len(packed)}}}')
            for start in range(0, len(levels), 4):
                packed.append(sum(level << (2*i) for i, level in enumerate(levels[start:start + 4])))
        rows.append(' {' + ','.join(entries) + '},\n')
    out.write(f'static constexpr uint32_t mouthFrameMs = {VOICE_FRAME_MS};\n')
    out.write('static const uint8_t voiceMouthLevels[] = {\n')
    for start in range(0, len(packed), 16):
        out.write(' ' + ','.join(map(str, packed[start:start + 16])) + ',\n')
    out.write('};\n')
    out.write('static constexpr Envelope voices[25][3] = {\n' + ''.join(rows) + '};\n')


if __name__ == '__main__':
    with (ROOT / 'include/night_face_data.h').open('w', encoding='utf-8', newline='\n') as out:
        out.write('// Generated by scripts/build_night_faces.py.\n#pragma once\n')
        out.write('namespace NightFace {\n')
        facial_patches(out)
        idle_patches(out)
        face_layers(out)
        voice_envelopes(out)
        out.write('}\n')
