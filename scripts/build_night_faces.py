"""Build registered 1-bit expression patches and voice envelopes for Night Visitors."""

from pathlib import Path
import re

import numpy as np
from PIL import Image, ImageDraw, ImageFilter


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
    [(95, 90, 26, 12)], [(112, 121, 32, 8)], [(113, 123, 18, 13)],
    [(98, 133, 32, 12)], [(95, 138, 38, 12)], [(94, 122, 25, 10)],
    [(71, 108, 12, 10), (135, 98, 23, 12)], [(94, 141, 13, 9)],
    [(96, 129, 13, 10)], [(100, 149, 20, 9)], [(57, 124, 35, 16)],
    [(100, 69, 23, 13)], [(93, 122, 22, 12)], [(92, 146, 32, 9)],
    [(101, 99, 23, 10)], [], [(78, 138, 16, 10), (145, 144, 11, 7)],
    [(92, 143, 25, 12)], [(141, 120, 17, 7)],
]


def eye_lids(image, visitor):
    draw = ImageDraw.Draw(image)
    for l, t, r, b in EYES[visitor - 1]:
        if visitor == 8:  # Both mechanical shutters close within their frames.
            draw.rectangle((l + 1, t + 3, r - 1, b - 1), fill=0)
            draw.line((l + 3, t + 4, r - 3, t + 4), fill=1)
        elif visitor == 3:  # Follow the slanted upper lid across the whole iris.
            draw.polygon([(35, 104), (52, 96), (88, 84), (111, 76), (128, 76),
                          (129, 89), (124, 105), (112, 117), (99, 123),
                          (77, 125), (57, 120), (44, 112)], fill=1)
            draw.arc((35, 80, 128, 124), 15, 164, fill=0, width=2)
        elif visitor == 20:  # The eye sits inside the open mouth.
            draw.ellipse((l, t, r, b), fill=0)
            draw.arc((l + 3, t + 4, r - 3, b - 4), 15, 165, fill=1, width=2)
        else:
            draw.ellipse((l, t, r, b), fill=1)
            draw.arc((l + 1, t + 1, r - 1, b - 3), 17, 163, fill=0, width=2)


def speech(image, visitor):
    draw = ImageDraw.Draw(image)
    for x, y, w, h in MOUTHS[visitor - 1]:
        draw.ellipse((x - w // 2, y - h // 2, x + w // 2, y + h // 2), fill=0)
        if w > 19 and h >= 10:
            draw.arc((x - w // 3, y - h // 4, x + w // 3, y + h // 3), 35, 145, fill=1)
    if visitor == 22:
        draw.line((42, 65, 47, 58), fill=1, width=2)


def packed_rows(out, symbol, pixels):
    out.write(f'static const uint8_t {symbol}[] = {{\n')
    for line in np.packbits(pixels, axis=1):
        out.write(' ' + ','.join(map(str, line)) + ',\n')
    out.write('};\n')


def facial_patches(out):
    rows = []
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
        patches = []
        for name, edit in [('blink', eye_lids), ('talk', speech)]:
            frame = Image.fromarray(base.astype('uint8'))
            edit(frame, visitor)
            delta = (base ^ (np.asarray(frame) != 0)) & opaque
            ys, xs = np.nonzero(delta)
            if not len(xs):
                assert visitor == 22 and name == 'blink'
                patches.append('{}')
                continue
            x, y, r, b = xs.min(), ys.min(), xs.max() + 1, ys.max() + 1
            symbol = f'{name}{visitor}'
            packed_rows(out, symbol, delta[y:b, x:r])
            patches.append(f'{{{x},{y},{r-x},{b-y},{symbol}}}')
        rows.append(' {' + ','.join(patches) + '},\n')
    out.write('static constexpr Patch patches[25][2] = {\n' + ''.join(rows) + '};\n')
    out.write('static const uint8_t* const tableMasks[25] = {\n ' + ','.join(table_masks) + '\n};\n')


def voice_envelopes(out):
    # The P4 playback rate is 16 kHz. One envelope bit covers 100 ms.
    pcm = (ROOT / 'include/night_audio.h').read_text(encoding='utf-8')
    clips = dict(re.findall(r'(v\d+_\w+)\[\] PROGMEM=\{([^}]+)\}', pcm))
    assert len(clips) == 75
    out.write('static constexpr Envelope voices[25][3] = {\n')
    for visitor in range(1, 26):
        entries = []
        for kind in ['greeting', 'mutter', 'refusal']:
            samples = np.fromstring(clips[f'v{visitor}_{kind}'].strip().rstrip(','), sep=',', dtype=np.float64)
            rms = [np.sqrt(np.mean(samples[i:i + 1600] ** 2)) for i in range(0, len(samples), 1600)]
            threshold = max(200, max(rms) * 0.22)
            mask = sum(1 << i for i, level in enumerate(rms) if level >= threshold)
            assert 0 < len(rms) <= 32 and mask
            entries.append(f'{{{(len(samples)+15)//16},0x{mask:x}u}}')
        out.write(' {' + ','.join(entries) + '},\n')
    out.write('};\n')


if __name__ == '__main__':
    with (ROOT / 'include/night_face_data.h').open('w', encoding='utf-8', newline='\n') as out:
        out.write('// Generated by scripts/build_night_faces.py.\n#pragma once\n')
        out.write('namespace NightFace {\n')
        facial_patches(out)
        voice_envelopes(out)
        out.write('}\n')
