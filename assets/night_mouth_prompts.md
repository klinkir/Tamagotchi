# Night Visitors: нарисованные рты гостей (промты для ChatGPT)

Зачем: пока гость молчит, его рот «перерисовывается», как в мультике: 3 варианта сменяют друг друга.
Сейчас эти варианты делает программа: она изгибает нарисованный рот (шире и уголки вверх; поджат;
ухмылка). Если ChatGPT нарисует настоящие рты, гость будет живее. Начинаем с главных гостей:
2, 4, 17, 19, 23. Остальным можно потом, способ тот же.

Как устроен образец: однобитный пиксель-арт, только белое и чёрное, тени — шашкой. В приложенной
картинке `assets/night/bodies/ref/guestN.png` (800×800) каждый пиксель игры — квадрат 4×4.
Рот должен поменяться, а всё остальное остаться на месте до пикселя: игра берёт из ответа только
место вокруг рта.

## Что делать

1. В новом чате ChatGPT приложить `assets/night/bodies/ref/guestN.png` (N — номер гостя).
2. Вставить промт ниже. В ответ ChatGPT пришлёт 3 картинки (если одну — напиши «next» дважды).
3. Сохранить их как `assets/night/mouths/mouthN_1.png`, `mouthN_2.png`, `mouthN_3.png`.
4. Сказать Claude «рты готовы»: он запустит `scripts/build_night_faces.py` и пересоберёт эмулятор.

Если какого-то файла нет, игра для этого варианта оставит изгиб рта, сделанный программой.

## Промт

```
Make three edits of the attached picture. In each edit change ONLY the character's mouth;
everything else stays exactly the same, pixel for pixel: same size (800x800), same position,
same eyes, same outline, same background, same dithering.

Edit 1: a wider, happier mouth, corners turned up, like a pleased half smile.
Edit 2: lips pressed together, narrower, corners turned down, a sceptical look.
Edit 3: a lopsided smirk, one corner pulled up and to the side.
The mouth stays closed or barely open in all three (they are idle faces, not speech),
and roughly the same size as the original mouth, so it fits the same face.

Style, strictly the same as the attached image:
- 1-bit pixel art: only pure black and pure white, no grey, no colour, no anti-aliasing, no blur.
- Big square pixels on the same grid as the original (each pixel is a 4x4 block).
- Black ink lines, shading only with dot / checker dithering.

Give the three edits as three separate images, one after another.
```

## Подсказки по гостям (дописать в конец промта)

- 2: `The mouth is the wide lipless grin with the two big square teeth; keep both teeth visible.`
- 4: `The mouth is the big thick-lipped mouth under the three noses.`
- 17: `The mouth is the snail's wide frowning mouth under the eye stalks.`
- 19: `The mouth is the melting, drooping mouth; let it keep dripping at the corners.`
- 23: `The mouth is the tired old man's thin mouth with deep lines beside it.`
