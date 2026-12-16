"""Fit ChatGPT body pictures onto the Night Visitors portraits (assets/night/bodies/bodyN.png).

ChatGPT rarely keeps the attached portrait pixel-exact: it redraws the head a little larger or
smaller and moves it. build_night_bodies.py needs the head exactly where the portrait is (top
800x800 of an 800x1200 picture), so this finds, for every picture given, which guest it is and the
scale and shift that lay its head over that guest's portrait, and saves the picture resampled that
way as assets/night/bodies/bodyN.png.

    python scripts/align_night_bodies.py picture.webp [more pictures...] [--only 4,8,...]

Guests that already have a body are matched too; their file is replaced only if listed in --only
(or if no --only is given and they had none).
"""

import argparse
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageFilter

ROOT = Path(__file__).resolve().parents[1]
ART = ROOT / 'game_ready/night_visitors'
OUT = ROOT / 'assets/night/bodies'
GRID = 200          # Portrait pixels across.


def portrait(visitor):
    rgba = Image.open(ART / f'portrait{visitor}.png').convert('RGBA')
    grey = np.asarray(rgba.convert('L'), np.float64) / 255
    grey *= np.asarray(rgba.getchannel('A'), np.float64) / 255
    return grey


def soft(a, radius=1.5):
    return np.asarray(Image.fromarray((a * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(radius)),
                      np.float64) / 255


def fit(picture, target, steps=49):
    """Best (score, k, dx, dy): picture pixels per portrait pixel and the portrait's top-left in
    picture pixels."""
    w, h = picture.size
    t = soft(target)
    t = t - t.mean()
    tn = np.sqrt((t * t).sum())
    best = (-1, 0, 0, 0)
    for k in np.linspace(w / GRID * 0.55, w / GRID * 1.15, steps):
        sw, sh = int(round(w / k)), int(round(h / k))
        g = soft(np.asarray(picture.convert('L').resize((sw, sh), Image.BOX), np.float64) / 255)
        # The head sits in the upper part; the portrait may stick out past the picture's sides.
        pad = 60
        gp = np.zeros((sh + 2 * pad, sw + 2 * pad))
        gp[pad:pad + sh, pad:pad + sw] = g
        H, W = gp.shape
        F = np.fft.rfft2(gp)
        T = np.fft.rfft2(t, s=(H, W))
        corr = np.fft.irfft2(F * np.conj(T), s=(H, W))
        # Local norm of the picture under the template, for a normalised correlation.
        ones = np.fft.rfft2(np.ones_like(t), s=(H, W))
        s1 = np.fft.irfft2(np.fft.rfft2(gp) * np.conj(ones), s=(H, W))
        s2 = np.fft.irfft2(np.fft.rfft2(gp * gp) * np.conj(ones), s=(H, W))
        n = GRID * GRID
        var = np.maximum(s2 - s1 * s1 / n, 1e-6)
        score = corr / (np.sqrt(var) * tn)
        valid = np.zeros_like(score, bool)
        valid[:H - GRID + 1, :W - GRID + 1] = True
        valid[int(sh * 0.45) + pad:, :] = False   # the head is in the top half
        score[~valid] = -1
        y, x = np.unravel_index(np.argmax(score), score.shape)
        if score[y, x] > best[0]:
            best = (float(score[y, x]), k, (x - pad) * k, (y - pad) * k)
    return best


def resample(picture, k, dx, dy):
    """The picture as 800x1200 with the head laid exactly over the portrait (4 picture px each)."""
    s = 4 / k
    big = picture.convert('L').resize((int(round(picture.width * s)), int(round(picture.height * s))),
                                      Image.LANCZOS)
    out = Image.new('L', (800, 1200), 0)
    out.paste(big, (int(round(-dx * s)), int(round(-dy * s))))
    # Back onto the 4x4 grid in pure black and white, as the portraits are.
    grid = out.resize((200, 300), Image.BOX).point(lambda v: 255 if v >= 128 else 0)
    return grid.resize((800, 1200), Image.NEAREST)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('pictures', nargs='+')
    ap.add_argument('--only', default='')
    args = ap.parse_args()
    only = {int(v) for v in args.only.split(',') if v}
    targets = {v: portrait(v) for v in range(1, 26)}
    for path in args.pictures:
        picture = Image.open(path)
        # Which guest: the best fit over all portraits at a coarse pass.
        scores = sorted(((fit(picture, targets[v], 9), v) for v in targets), key=lambda r: -r[0][0])
        visitor = scores[0][1]
        runner = scores[1][0][0]
        score, k, dx, dy = fit(picture, targets[visitor])
        dest = OUT / f'body{visitor}.png'
        note = ''
        if dest.exists() and visitor not in only:
            note = ' (already has a body: kept, pass --only to replace)'
        elif score - runner < 0.05:
            note = f' (unsure: next best guest {scores[1][1]} at {runner:.2f}; not saved)'
        else:
            resample(picture, k, dx, dy).save(dest)
        print(f'{Path(path).name}: guest {visitor}, match {score:.2f}, head scale {4 / k:.2f}{note}')


if __name__ == '__main__':
    sys.exit(main())
