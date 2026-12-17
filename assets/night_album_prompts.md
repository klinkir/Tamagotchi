# Night Visitors: комната-архив с фотографиями гостей

Готовая стена: `assets/night/album_room.jpg` (ChatGPT, 17.12.2026). `scripts/build_night_album.py` уменьшает её
до 320×240, переводит в точки и сам находит 25 чёрных окошек снимков: туда игра вставляет фото гостей.
Если перегенерировать стену, снимков должно остаться ровно 25, сеткой 5×5, с пустым чёрным окошком.

## Промт

Приложить для стиля `game_ready/night_visitors/portrait4.png`.

```
Draw a background for a 1-bit pixel-art game, in the style of the attached images: pure black and
pure white only, no grey, no anti-aliasing, chunky pixels, shading done only with black dot
stippling (denser dots = darker).

Scene: a plain, bright, white wall of a small room, seen straight on, flat, no perspective.
The wall is almost pure white, with only a few faint dots of texture and a soft darker vignette
toward the corners.

At the very top centre of the wall hangs a simple old lamp (a metal shade on a short rod or cord),
switched on, throwing a soft pool of light down onto the wall.

On the wall hang 25 printed photographs in a neat 5 x 5 grid, like ordinary photo prints from the
2000s: each one a small square print with a thick white paper border and a thin black outline,
held on the wall by a small piece of tape or a pin, some very slightly crooked, each casting a tiny
dotted shadow down and to the right. The picture area inside every print is EMPTY and solid black:
no faces, no people, no images, no text, no numbers. (The game draws the guests into them.)

Keep the grid evenly spaced and centred, with free white wall between the prints, under the lamp.
Nothing else in the room.

Composition: landscape 4:3, 1280 x 960 pixels, drawn on a grid of 4 x 4 pixel blocks so it scales
down cleanly to 320 x 240.
```
