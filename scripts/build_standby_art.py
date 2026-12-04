"""Pack the supplied standby reference into LCD-native art. Requires Pillow."""
from pathlib import Path


from PIL import Image, ImageChops, ImageDraw, ImageOps

root = Path(__file__).resolve().parents[1]
source = Image.open(root / "assets/standby_reference.png").convert("RGB")
panel = (7, 2, 233, 158)
display_width, display_height = 312, 215
display_x, display_y = 4, 12
dog = (82, 30, 228, 152)
menu = (19, 113, 56, 144)
sleep_marks = (81, 94, 102, 122)
ink = (8, 8, 8)
palette_size = 32


def native(image):
    # Keep the reference's near-black backdrop uniform under the changing numbers.
    image = image.point([8 if value < 16 else value for value in range(256)] * 3)
    return image.resize((display_width, display_height), Image.Resampling.NEAREST)


def native_box(box):
    return tuple(
        round((v - panel[i % 2]) * (display_width, display_height)[i % 2] /
              (panel[2] - panel[0], panel[3] - panel[1])[i % 2])
        for i, v in enumerate(box)
    )


def replace(base, graphic, box):
    frame = base.copy()
    frame.paste(graphic, (box[0] - panel[0], box[1] - panel[1]))
    return frame


def replace_dog(base, graphic):
    frame = replace(base, graphic, dog)
    # The patch starts to the left of the dog to include the rays and the old Zs.
    # Preserve the lettering above the rays from the first panel.
    lettering = (0, 0, 100 - panel[0], 76 - panel[1])
    frame.paste(base.crop(lettering), lettering[:2])
    return frame


base = source.crop(panel)
clean = ImageDraw.Draw(base)
for x0, y0, x1, y1 in [(16, 40, 96, 58), (19, 16, 89, 39), (19, 59, 71, 82), (19, 82, 83, 95),
                       (172, 6, 226, 23)]:
    clean.rectangle((x0 - panel[0], y0 - panel[1], x1 - panel[0], y1 - panel[1]), fill=ink)

right = source.crop((dog[0] + 248, dog[1], dog[2] + 248, dog[3]))
left_src = right.copy()
ImageDraw.Draw(left_src).rectangle((0, 0, 100 - dog[0], 76 - dog[1]), fill=ink)
left = ImageOps.mirror(left_src)
both = source.crop((dog[0], dog[1] + 172, dog[2], dog[3] + 172))
menu_icon = source.crop((menu[0] + 248, menu[1] + 172, menu[2] + 248, menu[3] + 172))
closed = native(base)
left_open = native(replace_dog(base, left))
right_open = native(replace_dog(base, right))
awake = native(replace_dog(base, both))
sheet = Image.new("RGB", (display_width * 2, display_height * 2))
for i, image in enumerate((closed, left_open, right_open, awake)):
    sheet.paste(image, ((i % 2) * display_width, (i // 2) * display_height))
palette = sheet.quantize(colors=palette_size, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)

steps = 18


def lcd_crop(image, box):
    return image.crop(tuple(v - (display_x, display_y)[i % 2] for i, v in enumerate(box)))


def polygon_mask(box, points):
    width, height = box[2] - box[0], box[3] - box[1]
    mask = Image.new("L", (width, height))
    ImageDraw.Draw(mask).polygon(
        [(x - box[0], y - box[1]) for x, y in points], fill=255
    )
    return mask


def eye_motion(box, eye_edge, closed_lid):
    sleeping = lcd_crop(closed, box)
    eye = lcd_crop(awake, box)
    eye_mask = polygon_mask(box, eye_edge)
    # Restore the fur under the closed lash before placing the rising pupil.
    # Only the small lash-shaped mask is touched. The head never moves.
    fur = Image.new("RGB", sleeping.size)
    for y in range(fur.height):
        blend = max(0, min(1, (box[1] + y - 150) / 18))
        for x in range(fur.width):
            crown = sleeping.getpixel((x, 140 - box[1]))
            cheek = sleeping.getpixel((x, 169 - box[1]))
            # At the outer corner the samples can include the head outline.
            if max(crown) < 155:
                crown = (227, 216, 207)
            if max(cheek) < 155:
                cheek = (237, 225, 215)
            fur.putpixel((x, y), tuple(round(a + (b - a) * blend) for a, b in zip(crown, cheek)))
    bare = Image.composite(fur, sleeping, polygon_mask(box, closed_lid))

    frames = [sleeping]
    for i in range(1, steps + 1):
        amount = i / steps
        # Reveal the original pupil between curved lids, keeping highlights fixed.
        frame = bare.copy()
        for x in range(eye.width):
            ys = [y for y in range(eye.height) if eye_mask.getpixel((x, y))]
            if not ys:
                continue
            u = (x - eye.width / 2) / (eye.width / 2)
            lash = 161 - box[1] - 11 * u * u
            top = round((lash - 2) * (1 - amount) + ys[0] * amount)
            bottom = round((lash + 2) * (1 - amount) + ys[-1] * amount)
            for y in range(top, bottom + 1):
                edge = min(y - top, bottom - y)
                color = eye.getpixel((x, y))
                if edge < round(3 * (1 - amount)) or not eye_mask.getpixel((x, y)):
                    color = ink
                frame.putpixel((x, y), color)
        frames.append(frame)
    return frames


def ray_motion(pose, box, direction, bands, origin_y):
    marks = lcd_crop(pose, box)
    strokes = []
    for top, bottom, delay in bands:
        rows = (0, top - box[1], marks.width, bottom - box[1])
        stroke = Image.new("RGB", marks.size, ink)
        stroke.paste(marks.crop(rows), rows[:2])
        bounds = stroke.convert("L").point(lambda shade: 255 if shade > 45 else 0).getbbox()
        if not bounds:
            raise ValueError(f"No ray in rows {top}–{bottom}")
        # Start each stroke beyond the cheek-side edge of its crop. The
        # fixed crop hides the part of the stroke still behind the dog.
        tucked_x = marks.width - bounds[0] + 2 if direction < 0 else -bounds[2] - 2
        tucked_y = origin_y - box[1] - (bounds[1] + bounds[3]) / 2
        strokes.append((stroke, tucked_x, tucked_y, delay))
    for i in range(steps + 1):
        frame = Image.new("RGB", marks.size, ink)
        for stroke, tucked_x, tucked_y, delay in strokes:
            phase = max(0, (i / steps - delay) / (1 - delay))
            remaining = (1 - phase) ** 2

            dx = round(tucked_x * remaining)
            dy = round(tucked_y * remaining)
            part = stroke.transform(marks.size, Image.Transform.AFFINE, (1, 0, -dx, 0, 1, -dy),
                                    resample=Image.Resampling.NEAREST, fillcolor=ink)
            frame = ImageChops.lighter(frame, part)
        yield frame


left_box = (151, 119, 205, 173)
right_box = (218, 119, 272, 173)
animations = [
    ("leftEye", left_box, eye_motion(
        left_box,
        [(153, 145), (156, 134), (162, 127), (171, 122), (181, 121), (190, 124),
         (197, 130), (201, 140), (201, 150), (197, 159), (189, 166), (179, 170),
         (169, 169), (160, 164), (155, 156)],
        [(157, 149), (164, 154), (175, 157), (185, 157), (193, 152), (200, 148),
         (201, 155), (197, 161), (188, 168), (172, 169), (163, 165), (156, 159)])),
    ("rightEye", right_box, eye_motion(
        right_box,
        [(220, 145), (223, 134), (229, 128), (238, 123), (248, 121), (258, 124),
         (265, 129), (270, 139), (271, 149), (266, 158), (258, 165), (248, 169),
         (237, 168), (228, 163), (222, 155)],
        [(221, 148), (229, 152), (237, 157), (249, 159), (258, 156), (265, 150),
         (267, 155), (263, 163), (254, 168), (239, 167), (229, 162), (221, 156)])),
    ("leftRays", (104, 120, 136, 168), ray_motion(
        awake, (104, 120, 136, 168), -1, [(120, 139, .09), (139, 151, 0), (151, 168, .17)], 144)),
    ("rightRays", (280, 114, 309, 150), ray_motion(
        right_open, (280, 114, 309, 150), 1, [(114, 134, .10), (134, 150, 0)], 137)),
]


def rgb565(r, g, b):
    return (r >> 3) << 11 | (g >> 2) << 5 | (b >> 3)


def encode(image):
    pixels = image.convert("L").point(lambda v: int(v >= 125))
    runs = []
    for y in range(pixels.height):
        x = 0
        while x < pixels.width:
            index = pixels.getpixel((x, y))
            count = 1
            while count < 4 and x + count < pixels.width and pixels.getpixel((x + count, y)) == index:
                count += 1
            runs.append((index << 2) | (count - 1))
            x += count
    return runs


colors = [0, 65535]
header = [
    "#pragma once", "#include <stdint.h>", "", "namespace StandbyArt {",
    "// Original reference, cropped and resampled once for the 320x240 LCD.",
    "// Each byte packs a 6-bit palette index and a run of 1–4 pixels within one row.",
    "struct Sprite { int x, y, width, height; const uint8_t* runs; };",
    f"static constexpr int width = {display_width};",
    f"static constexpr int steps = {steps};",
    "static constexpr uint16_t palette[] = {",
]
for start in range(0, len(colors), 8):
    header.append("  " + ", ".join(f"0x{value:04x}" for value in colors[start:start+8]) + ",")
header.append("};")


def emit(name, image, x, y):
    runs = encode(image)
    header.append(f"static const uint8_t {name}Runs[] = {{")
    for start in range(0, len(runs), 20):
        header.append("  " + ", ".join(f"0x{value:02x}" for value in runs[start:start+20]) + ",")
    header.append("};")
    return f"{{{x}, {y}, {image.width}, {image.height}, {name}Runs}}"


# Only the dog belongs in the backdrop. All typography is drawn on the LCD.
backdrop = Image.new("RGB", closed.size, ink)
box = (132,32,276,205)
backdrop.paste(closed.crop(box),box[:2])
header.append(f"static constexpr Sprite asleep{emit('asleep', backdrop, display_x, display_y)};")
for name, box, frames in animations:
    sprites = [emit(f"{name}{i}", image, box[0], box[1]) for i, image in enumerate(frames)]
    header.extend([f"static constexpr Sprite {name}[] = {{", *("  " + sprite + "," for sprite in sprites), "};"])
header.extend(["}", ""])
(root / "include/standby_art.h").write_text("\n".join(header), encoding="utf-8")
