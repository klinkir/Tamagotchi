# Промты: улица за окошком Night Visitors

Сейчас улица — одна картинка (`assets/night_street_src.webp`). Я уже отодвинул её за гостя и добавил прохожего и свет фар кодом, но настоящую глубину дают **слои**: дальний план почти не двигается, ближний сдвигается сильнее, когда смотришь по сторонам. Для этого нужны три картинки-слоя и лист с прохожими.

Как генерировать:
- приложи как образец стиля `assets/night_street_src.webp` и скриншот окошка из эмулятора (F12 сохраняет снимок в `desktop\console\build\shots\`);
- формат **3:2**, покрупнее (например, 1536×1024);
- у второго, третьего и четвёртого промтов фон должен быть **ровно пурпурным (#FF00FF)**: из него я сделаю прозрачность. Если генератор добавил тени или градиент на пурпурный фон, перегенерируй.

Сохрани так: `assets/night/street_far.png`, `assets/night/street_mid.png`, `assets/night/street_near.png`, `assets/night/passers.png`.

---

## 0. Вся улица одной картинкой (`street_full.png`)

Как устроен фон в образце: обычная **серая картинка** (похоже на простой 3D-рендер города), переведённая
в 1 бит **горизонтальными строками через одну**: тёмное чёрное, полутона — пунктирные строки, светлое — сплошные
строки. Эту обработку делаю я скриптом, поэтому от ChatGPT нужна именно серая картинка правильной композиции,
а не пиксель-арт и не контуры. Формат **6:5** (например, 1536×1280), образец можно не прикладывать.
Не подошли: кирпичная улица с деталями, мультяшная улица с грибами, фото одной стены, контурный рисунок.

```
A simple grayscale 3D render of an ordinary city street at night, low-poly, smooth flat surfaces, no textures, 6:5 aspect ratio. The camera stands on the pavement at eye level, close to a wall, looking across and slightly down a street. Big ordinary apartment buildings fill the left and the right sides of the frame, close to the camera and cut off by the edges: plain concrete facades with rows of simple rectangular windows, balconies, a shop awning on the ground floor, an air conditioner box, a drainpipe. Between them, in the middle, the street goes away into the distance with smaller buildings, and it is the darkest, emptiest part of the image. A few windows are lit (soft white), most are dark, one street lamp casts a pool of light on the pavement. The sky is black with a couple of stars. Strong contrast: mostly deep black and dark gray, light only on lit windows, the lamp light and the edges of the buildings facing it. Clean, simple shapes, nothing small or busy. No people, no cars, no text, no signs with letters, no color, no watermark, no frame.
```

## 1. Дальний план — ночное небо и крыши (`street_far.png`)

```
A wide night city backdrop, 3:2 aspect ratio, seen straight on at eye level, flat frontal view with no perspective tilt. Style: 1-bit pixel art, pure black and pure white only, gray made with simple checker and ordered dithering, crisp hard pixels, no anti-aliasing, matching the attached street picture. The upper two thirds: a dark night sky with a few small stars and a thin crescent moon, distant rooftops along the middle: water tanks on legs, chimneys, TV antennas, a radio mast with a small light, tangled wires between roofs, a few tiny lit windows far away. The lower third is plain black (it will be hidden behind the nearer layers). Calm, quiet, slightly eerie mood. No people, no text, no signs, no watermark, no signature, no frame.
```

## 2. Средний план — дом через дорогу (`street_mid.png`)

```
A wide night street facade on a plain flat magenta background (#FF00FF), 3:2 aspect ratio, seen straight on from across a narrow street at eye level, flat frontal view. Style: 1-bit pixel art, pure black and pure white only, gray made with checker and ordered dithering, crisp hard pixels, no anti-aliasing, matching the attached street picture. A row of old brick and concrete buildings across the street filling the lower two thirds of the image, their rooftops forming an uneven skyline; above the rooftops only the flat magenta background. In the middle a heavy metal door with a small caged lamp above it, to the left a drain pipe and a small barred window, to the right a narrow alley opening going into darkness, a fire escape ladder, several windows: some lit with curtains, some dark, one with the flicker of a TV. A pavement runs along the bottom edge. Leave the area right in front of the door clear. No people, no cars, no text except tiny unreadable signs, no watermark, no signature.
```

## 3. Ближний план — край тротуара под окошком (`street_near.png`)

```
A wide foreground strip on a plain flat magenta background (#FF00FF), 3:2 aspect ratio, seen straight on at eye level, flat frontal view. Style: 1-bit pixel art, pure black and pure white only, gray made with checker and ordered dithering, crisp hard pixels, no anti-aliasing, matching the attached street picture. Only the bottom quarter of the image has content: the near edge of a wet cobbled road and the kerb right under the viewer, a puddle reflecting a little light, a manhole cover, scattered litter, a few weeds in cracks. On the far left a thin dark lamp post rising to the top edge, on the far right the corner of a dark wall. Everything else is plain magenta. No people, no text, no watermark, no signature.
```

## 4. Прохожие (`passers.png`)

```
A sprite sheet of 12 equal cells in a 4 by 3 grid on a plain flat magenta background (#FF00FF), no grid lines, 4:3 aspect ratio. Style: 1-bit pixel art, pure black and pure white only, crisp hard pixels, no anti-aliasing, matching the attached street picture. Small night-time passers-by seen from the side, walking to the right, all the same height and standing on the same baseline in every cell, so the cells line up as animation frames. Row 1: a man in a long coat and a hat, a 4-frame walk cycle. Row 2: a woman holding an umbrella over her head, a 4-frame walk cycle. Row 3: cells 1-2 a stray cat trotting, 2 frames; cells 3-4 a hunched old man with a cane, 2 frames. The figures are mostly black silhouettes with thin white edge highlights, like people lit from behind by a street lamp. No text, no watermark, no signature, no ground, no shadows on the background.
```
