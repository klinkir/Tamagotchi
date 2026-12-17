# Night Visitors: листок с правилами смены

У окошка короткое нажатие A достаёт листок с правилами: кого впускать в эту смену.
Листок рисует ChatGPT пустым (без текста), а игра сама пишет на нём правило смены значками
и строки про бухгалтера, злых гостей и двойников.

Готовую картинку сохранить как `assets/night/rules_sheet.png` (готова, 17.12.2026) и запустить
`scripts/build_night_rules.py`. Белый фон вокруг планшета скрипт отрезает сам.

## Промт

Приложить для стиля `game_ready/night_visitors/portrait4.png` (и, если хочется, `assets/night/album_room.jpg`).

```
Draw a background for a 1-bit pixel-art game, in the style of the attached images: pure black and
pure white only, no grey, no anti-aliasing, chunky pixels, shading done only with black dot
stippling (denser dots = darker).

Scene: seen straight from above, a single sheet of old paper on a clipboard, lying on a dark
wooden desk at night. The clipboard and sheet are perfectly upright (not rotated, no perspective)
and centred, filling about 70% of the picture's height and about 55% of its width.

The clipboard: dark board with a big metal clip at the top centre holding the sheet.
The sheet: off-white old paper, a little worn: one dog-eared corner at the bottom right, a faint
coffee-cup ring near a corner, a few tiny dotted stains along the edges, slightly darker
dotted edges. The middle of the sheet must stay EMPTY and clean, almost pure white, with no
text, no letters, no numbers, no lines, no boxes, no drawings: the game writes on it.

The desk around it is dark, almost black, with only faint stippled wood grain, so the sheet
stands out clearly. Nothing else on the desk.

Composition: landscape 4:3, 1280 x 960 pixels, drawn on a grid of 4 x 4 pixel blocks so it scales
down cleanly to 320 x 240.
```
