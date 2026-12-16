# Night Visitors: тела гостей (промты для ChatGPT)

Зачем: портреты гостей (`game_ready/night_visitors/portraitN.png`, 200×200) кончаются на груди, а ниже
игра сейчас дорисовывает тело сама, и выходят просто линии. Нужны настоящие тела, нарисованные в том же стиле.
Тело в игре станет отдельным спрайтом: голова качается сильнее, тело меньше.

Как устроен образец: однобитный пиксель-арт, только белое и чёрное. Фигура белая, контуры и складки
чёрные, тени сделаны точками (дизеринг, «шашка»), фон чисто чёрный. Пиксели крупные и квадратные:
в приложенной картинке `ref/guestN.png` (800×800) каждый пиксель игры — квадрат 4×4.

## Что делать

1. В новом чате ChatGPT приложить `assets/night/bodies/ref/guestN.png` (N — номер гостя, 1–25).
2. Вставить промт ниже.
3. Сохранить ответ как `assets/night/bodies/bodyN.png` (тот же номер).

Начать с трёх пробных: 1, 7 и 13. Если выйдет хорошо, делать остальных.

## Промт

```
Extend this character downward into a taller picture. Keep the attached image EXACTLY as it is,
unchanged, at the top of the new canvas: the same head, same size, same position, same pixels.
Only add what is below it.

Canvas: portrait 2:3 (for example 1024x1536). The attached picture fills the full width of the top
square; below it, draw the rest of the character's body down to the hips: shoulders, chest,
belly, arms hanging down or resting naturally at the sides, hands visible if they fit.
Continue exactly the clothes and body that are already visible at the bottom of the picture
(the same garment, straps, buttons, suit, fur or skin), so there is no seam where the original ends.
The character stands facing the viewer, straight on, as if seen through a small window.

Style, strictly the same as the attached image:
- 1-bit pixel art: only pure black and pure white, no grey, no colour, no anti-aliasing, no blur.
- Big square pixels on the same grid as the original (each pixel is a 4x4 block in the attachment).
- White figure, black ink outlines and folds, shading done with dot / checker dithering only.
- Plain solid black background, nothing else: no floor, no props, no text, no frame, no shadow.
- The body is a bit simpler and darker than the face (more dithering), so the face stays the focus.
```

Если ChatGPT поменял голову (сдвинул, перерисовал) — ничего страшного, скрипт подгонит по портрету,
но лучше попросить: `Keep the top part identical to the attachment, redraw only the body.`
