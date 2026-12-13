"""Build the chapter I resource pack for the robot game (lib/robots).

Usage: python scripts/robots/build_pack.py [--art DIR] [--out FILE]
  default art: assets/robots/art   (copied from the design folder's art/)
  default out: sdcard/tamagotchi/robots/ch1.pak

The PNGs are game-ready pixel art at 1:1. Every visible pixel is mapped to one chapter palette
(RGB565, index 0 = transparent / black). Images keep 1 byte per pixel, an optional 1-bit emissive
mask (pixels that do not darken), sounds are raw 16-bit mono 16 kHz, and the hero atlas carries its
frame table (rect, offset, anchors). The same file is read by the PC build and by the console.
"""
from pathlib import Path
import argparse, json, struct, wave
import numpy as np
from PIL import Image

root = Path(__file__).resolve().parents[2]
ap = argparse.ArgumentParser()
ap.add_argument('--art', default=str(root / 'assets/robots/art'))
ap.add_argument('--out', default=str(root / 'sdcard/tamagotchi/robots/ch1.pak'))
args = ap.parse_args()
ART = Path(args.art)

# name in pack -> file under art/
IMAGES = {
    'c1/back': 'scenes/ch1_01_cradle/dark/bg_back.png',
    'c1/play': ('scenes/ch1_01_cradle/dark/bg_play.png', 'scenes/ch1_01_cradle/dark/bg_play_emit.png'),
    'c1/front': 'scenes/ch1_01_cradle/dark/bg_front.png',
    'c1/handle': 'scenes/ch1_01_cradle/dark/prop_handle.png',
    'c1/cart': 'scenes/ch1_01_cradle/dark/prop_cart.png',
    'c1/wheel': 'scenes/ch1_01_cradle/dark/prop_cart_wheel.png',
    'c1/braid_end': 'scenes/ch1_01_cradle/ch1_01_cradle_prop_braid_end.png',
    'c2/back': 'scenes/ch1_02_counterweights/bg_back.png',
    'c2/play': 'scenes/ch1_02_counterweights/bg_play.png',
    'c2/front': 'scenes/ch1_02_counterweights/bg_front.png',
    'c2/cart': 'scenes/ch1_02_counterweights/cart.png',
    'c2/wheel': 'scenes/ch1_02_counterweights/wheel.png',
    'c2/chain': 'scenes/ch1_02_counterweights/chain.png',
    'c2/loop': 'scenes/ch1_02_counterweights/loop.png',
    'c2/gate': 'scenes/ch1_02_counterweights/gate.png',
    'c2/plate': 'scenes/ch1_02_counterweights/plate.png',
    'c3/back': 'scenes/ch1_03_lift/bg_back.png',
    'c3/play': 'scenes/ch1_03_lift/bg_play.png',
    'c3/front': 'scenes/ch1_03_lift/bg_front.png',
    'c3/cab': 'scenes/ch1_03_lift/cab.png',
    'c3/weight': 'scenes/ch1_03_lift/weight.png',
    'c3/crank': 'scenes/ch1_03_lift/crank.png',
    'c3/post': 'scenes/ch1_03_lift/post.png',
    'c3/cable': 'scenes/ch1_03_lift/cable.png',
    'c3/lights': 'scenes/ch1_03_lift/lights.png',
    'c4/sky': 'scenes/ch1_04_stairs/sky.png',
    'c4/joint': 'scenes/ch1_04_stairs/joint.png',
    'c4/mid': 'scenes/ch1_04_stairs/mid.png',
    'c4/play': 'scenes/ch1_04_stairs/bg_play.png',
    'c4/front': 'scenes/ch1_04_stairs/bg_front.png',
    'c4/step': 'scenes/ch1_04_stairs/step.png',
}
BOY = 'characters/boy_07/boy_07'
# Colours the engine draws itself (cable, thread, sparks): taken from the reference sheet.
EXTRA_COLOUR_SOURCES = ['shared/ref_cable_thread_spark.png']
SOUNDS = sorted(p.stem for p in (ART / 'audio/ch1').glob('*.wav'))


def rgba(path):
    a = np.asarray(Image.open(ART / path).convert('RGBA'))
    if not set(np.unique(a[..., 3]).tolist()) <= {0, 255}:
        print('warning: semi-transparent pixels in', path, '(thresholded at 128)')
    return a


def to565(rgb):
    rgb = rgb.astype(np.uint32)
    return ((rgb[..., 0] >> 3) << 11) | ((rgb[..., 1] >> 2) << 5) | (rgb[..., 2] >> 3)


# ---- palette -----------------------------------------------------------------------------
sources = {}
for name, f in IMAGES.items():
    sources[name] = rgba(f[0] if isinstance(f, tuple) else f)
boy = rgba(BOY + '.png')
colours = {}
for a in list(sources.values()) + [boy] + [rgba(p) for p in EXTRA_COLOUR_SOURCES]:
    m = a[..., 3] >= 128
    for c, rgb in zip(to565(a[..., :3])[m].tolist(), a[..., :3][m].tolist()):
        colours.setdefault(c, rgb)
colours.pop(0, None)          # pure black would collide with "transparent"; it maps to index 0 anyway
pal = [(0, 0, 0)] + [tuple(colours[c]) for c in sorted(colours)]
assert len(pal) <= 256, f'palette has {len(pal)} colours'
lookup = {c: i + 1 for i, c in enumerate(sorted(colours))}
lookup[0] = 0
print('palette colours:', len(pal))


def indexed(a):
    m = a[..., 3] >= 128
    c = to565(a[..., :3])
    out = np.zeros(c.shape, np.uint8)
    for v in np.unique(c[m]):
        out[(c == v) & m] = lookup[int(v)]
    # opaque pure black pixels must stay visible: give them the darkest non-zero colour
    out[m & (out == 0)] = min(range(1, len(pal)), key=lambda i: sum(pal[i]))
    return out


def image_blob(px, emit=None):
    h, w = px.shape
    flags = 1 if emit is not None else 0
    b = struct.pack('<HHHH', w, h, flags, 0) + px.tobytes()
    if emit is not None:
        b += np.packbits(emit.astype(np.uint8).ravel(), bitorder='little').tobytes()
    return b


entries = []
for name, f in IMAGES.items():
    px = indexed(sources[name])
    emit = None
    if isinstance(f, tuple):
        e = rgba(f[1])
        assert e.shape[:2] == px.shape, f'emit size differs for {name}'
        emit = (e[..., 3] >= 128) & (px != 0)
    entries.append((name, 1, image_blob(px, emit)))

# ---- hero atlas ------------------------------------------------------------------------------
meta = json.loads((ART / (BOY + '.json')).read_text(encoding='utf-8'))
px = indexed(boy)
emit = np.zeros(px.shape, bool)
ANCH = ['grip_l', 'grip_r', 'nape', 'eye', 'eye_dim', 'feet']
frames = b''
names = list(meta['frames'])
for n in names:
    fr = meta['frames'][n]
    x, y, w, h = fr['rect']
    # eyes glow: bright cyan/white pixels close to the eye anchors
    for key in ('eye', 'eye_dim'):
        ex, ey = fr['anchors'][key]
        for yy in range(max(0, ey - 3), min(h, ey + 4)):
            for xx in range(max(0, ex - 3), min(w, ex + 4)):
                r, g, b, al = boy[y + yy, x + xx]
                if al >= 128 and g > 170 and b > 170 and (r < 200 or g > 230):
                    emit[y + yy, x + xx] = True
    an = [v for k in ANCH for v in fr['anchors'][k]]
    frames += struct.pack('<16s18h', n.encode()[:15], x, y, w, h, fr['offset'][0], fr['offset'][1], *an)
entries.append(('boy', 1, image_blob(px, emit)))
entries.append(('boy/frames', 3, struct.pack('<I', len(names)) + frames))
print('hero frames:', len(names), ' eye pixels:', int(emit.sum()))

# ---- sounds ----------------------------------------------------------------------------------
for s in SOUNDS:
    w = wave.open(str(ART / 'audio/ch1' / (s + '.wav')))
    assert (w.getnchannels(), w.getsampwidth(), w.getframerate()) == (1, 2, 16000), s
    data = w.readframes(w.getnframes())
    entries.append(('snd/' + s, 2, struct.pack('<II', len(data) // 2, 0) + data))

# ---- write -----------------------------------------------------------------------------------
head = b'RBP1' + struct.pack('<II', len(entries), len(pal)) + bytes(v for c in pal for v in c)
head += b'\0' * (-len(head) % 4)
table_size = len(entries) * 52
off = len(head) + table_size
table, blobs = b'', b''
for name, typ, blob in entries:
    assert len(name) < 40
    table += struct.pack('<40sIII', name.encode(), typ, off + len(blobs), len(blob))
    blobs += blob + b'\0' * (-len(blob) % 4)
out = Path(args.out)
out.parent.mkdir(parents=True, exist_ok=True)
out.write_bytes(head + table + blobs)
print(f'{out}  {out.stat().st_size / 1024:.0f} KB, {len(entries)} entries')
