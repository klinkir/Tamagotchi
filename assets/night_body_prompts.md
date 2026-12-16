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

Пробные 1, 7 и 13 готовы. Для остальных гостей промты с описанием тела — в разделе «Промты для каждого гостя» ниже.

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

## Быстрый способ: один чат на всех

Первым сообщением отправить в новый чат промт ниже (без картинки). Дальше только прикладывать
`guestN.png` по одной, без текста, и сохранять каждый ответ как `bodyN.png`. Если ChatGPT начнёт
путать гостей или менять стиль, открыть новый чат и снова отправить этот промт.

```
I will send you character pictures one at a time. For EVERY picture I send, without asking questions,
make one new picture like this:

Extend the character downward into a taller picture. Keep the attached image EXACTLY as it is,
unchanged, at the top of the new canvas: same head, same size, same position, same pixels.
Only add what is below it.

Canvas: portrait 2:3 (for example 1024x1536). The attached picture fills the full width of the top
square; below it, draw the rest of the body down to the hips: shoulders, chest, belly, arms, hands
if they fit. Continue exactly what is visible at the bottom of the picture (the same clothes,
straps, buttons, fur, skin, slime, stones, metal or crystal), so there is no seam where the
original ends. If the character has no clothes, continue its own body. Keep anything that sits
on the shoulder or is raised (a hand, a small creature) exactly as it is.
The character stands facing the viewer, straight on, as if seen through a small window.

Style, strictly the same as the attached image:
- 1-bit pixel art: only pure black and pure white, no grey, no colour, no anti-aliasing, no blur.
- Big square pixels on the same grid as the original (each pixel is a 4x4 block in the attachment).
- White figure, black ink outlines and folds, shading done with dot / checker dithering only.
- Plain solid black background, nothing else: no floor, no props, no text, no frame, no shadow.
- The body is a bit simpler and darker than the face (more dithering), so the face stays the focus.

Each new picture is a different character: never reuse the previous body.
Reply only with the image. Ready? Answer "ready" now, then wait for the first picture.
```

## Промты для каждого гостя

Тела готовы у гостей 1, 7, 13 (по общему промту выше). Для остальных ниже промт целиком, уже с описанием
тела именно этого гостя: в чат прикладывать `assets/night/bodies/ref/guestN.png`, копировать блок с тем же
номером, ответ сохранять как `assets/night/bodies/bodyN.png`. Один гость — один новый чат.

### Гость 2: коренастый, комбинезон на лямках

```
Extend this character downward into a taller picture. Keep the attached image EXACTLY as it is,
unchanged, at the top of the new canvas: same head, same size, same position, same pixels.
Only add what is below it.

Canvas: portrait 2:3 (for example 1024x1536). The attached picture fills the full width of the top
square; below it, draw the rest of the body down to the hips. The character stands facing the viewer,
straight on, as if seen through a small window. No seam where the original ends.

This character: A stout, heavy body with a round belly. Continue the work shirt and the overall straps visible at the bottom: a bib overall with buckles and a front pocket, rolled sleeves, short thick arms, chunky hands.

Style, strictly the same as the attached image:
- 1-bit pixel art: only pure black and pure white, no grey, no colour, no anti-aliasing, no blur.
- Big square pixels on the same grid as the original (each pixel is a 4x4 block in the attachment).
- White figure, black ink outlines and folds, shading done with dot / checker dithering only.
- Plain solid black background, nothing else: no floor, no props, no text, no frame, no shadow.
- The body is a bit simpler and darker than the face (more dithering), so the face stays the focus.
```

### Гость 3: круглый, мятая куртка с воротником

```
Extend this character downward into a taller picture. Keep the attached image EXACTLY as it is,
unchanged, at the top of the new canvas: same head, same size, same position, same pixels.
Only add what is below it.

Canvas: portrait 2:3 (for example 1024x1536). The attached picture fills the full width of the top
square; below it, draw the rest of the body down to the hips. The character stands facing the viewer,
straight on, as if seen through a small window. No seam where the original ends.

This character: A short, round torso. Continue the rumpled collared work jacket from the bottom of the picture: open collar, a couple of buttons, creased sleeves, small hands with stubby fingers.

Style, strictly the same as the attached image:
- 1-bit pixel art: only pure black and pure white, no grey, no colour, no anti-aliasing, no blur.
- Big square pixels on the same grid as the original (each pixel is a 4x4 block in the attachment).
- White figure, black ink outlines and folds, shading done with dot / checker dithering only.
- Plain solid black background, nothing else: no floor, no props, no text, no frame, no shadow.
- The body is a bit simpler and darker than the face (more dithering), so the face stays the focus.
```

### Гость 4: пухлая бабушка-гриб, комбинезон с пряжками

```
Extend this character downward into a taller picture. Keep the attached image EXACTLY as it is,
unchanged, at the top of the new canvas: same head, same size, same position, same pixels.
Only add what is below it.

Canvas: portrait 2:3 (for example 1024x1536). The attached picture fills the full width of the top
square; below it, draw the rest of the body down to the hips. The character stands facing the viewer,
straight on, as if seen through a small window. No seam where the original ends.

This character: A plump, soft body. Continue the bib overall with the buckled straps over a shirt: bib pocket, buttons at the sides, short arms with the hands folded on the belly.

Style, strictly the same as the attached image:
- 1-bit pixel art: only pure black and pure white, no grey, no colour, no anti-aliasing, no blur.
- Big square pixels on the same grid as the original (each pixel is a 4x4 block in the attachment).
- White figure, black ink outlines and folds, shading done with dot / checker dithering only.
- Plain solid black background, nothing else: no floor, no props, no text, no frame, no shadow.
- The body is a bit simpler and darker than the face (more dithering), so the face stays the focus.
```

### Гость 5: худой, длинный плащ и тёмный галстук

```
Extend this character downward into a taller picture. Keep the attached image EXACTLY as it is,
unchanged, at the top of the new canvas: same head, same size, same position, same pixels.
Only add what is below it.

Canvas: portrait 2:3 (for example 1024x1536). The attached picture fills the full width of the top
square; below it, draw the rest of the body down to the hips. The character stands facing the viewer,
straight on, as if seen through a small window. No seam where the original ends.

This character: A thin, narrow body. Continue the long trench coat with wide lapels and the dark tie: buttoned coat, belt at the waist, long thin arms, hands in the coat pockets.

Style, strictly the same as the attached image:
- 1-bit pixel art: only pure black and pure white, no grey, no colour, no anti-aliasing, no blur.
- Big square pixels on the same grid as the original (each pixel is a 4x4 block in the attachment).
- White figure, black ink outlines and folds, shading done with dot / checker dithering only.
- Plain solid black background, nothing else: no floor, no props, no text, no frame, no shadow.
- The body is a bit simpler and darker than the face (more dithering), so the face stays the focus.
```

### Гость 6: сутулый, куртка с лямками

```
Extend this character downward into a taller picture. Keep the attached image EXACTLY as it is,
unchanged, at the top of the new canvas: same head, same size, same position, same pixels.
Only add what is below it.

Canvas: portrait 2:3 (for example 1024x1536). The attached picture fills the full width of the top
square; below it, draw the rest of the body down to the hips. The character stands facing the viewer,
straight on, as if seen through a small window. No seam where the original ends.

This character: Heavy, hunched shoulders and a broad back. Continue the padded jacket with the straps across the shoulders (like backpack straps): thick quilted sleeves, big wrinkled hands with thick fingers.

Style, strictly the same as the attached image:
- 1-bit pixel art: only pure black and pure white, no grey, no colour, no anti-aliasing, no blur.
- Big square pixels on the same grid as the original (each pixel is a 4x4 block in the attachment).
- White figure, black ink outlines and folds, shading done with dot / checker dithering only.
- Plain solid black background, nothing else: no floor, no props, no text, no frame, no shadow.
- The body is a bit simpler and darker than the face (more dithering), so the face stays the focus.
```

### Гость 8: робот: металлический корпус

```
Extend this character downward into a taller picture. Keep the attached image EXACTLY as it is,
unchanged, at the top of the new canvas: same head, same size, same position, same pixels.
Only add what is below it.

Canvas: portrait 2:3 (for example 1024x1536). The attached picture fills the full width of the top
square; below it, draw the rest of the body down to the hips. The character stands facing the viewer,
straight on, as if seen through a small window. No seam where the original ends.

This character: A boxy metal robot body. Continue the riveted chest panel and shoulder pads: a rectangular chest plate with a small screen and buttons, rivets along the edges, segmented tube arms, simple two-finger clamp hands.

Style, strictly the same as the attached image:
- 1-bit pixel art: only pure black and pure white, no grey, no colour, no anti-aliasing, no blur.
- Big square pixels on the same grid as the original (each pixel is a 4x4 block in the attachment).
- White figure, black ink outlines and folds, shading done with dot / checker dithering only.
- Plain solid black background, nothing else: no floor, no props, no text, no frame, no shadow.
- The body is a bit simpler and darker than the face (more dithering), so the face stays the focus.
```

### Гость 9: гладкий белый призрак-зайчик, без одежды

```
Extend this character downward into a taller picture. Keep the attached image EXACTLY as it is,
unchanged, at the top of the new canvas: same head, same size, same position, same pixels.
Only add what is below it.

Canvas: portrait 2:3 (for example 1024x1536). The attached picture fills the full width of the top
square; below it, draw the rest of the body down to the hips. The character stands facing the viewer,
straight on, as if seen through a small window. No seam where the original ends.

This character: No clothes. Continue the same smooth plain white shape, widening slightly toward the bottom like a soft ghost or a bean, with two tiny stubby arms. Keep it as simple as the head: clean outline, almost no detail, only a little dithering along the right edge.

Style, strictly the same as the attached image:
- 1-bit pixel art: only pure black and pure white, no grey, no colour, no anti-aliasing, no blur.
- Big square pixels on the same grid as the original (each pixel is a 4x4 block in the attachment).
- White figure, black ink outlines and folds, shading done with dot / checker dithering only.
- Plain solid black background, nothing else: no floor, no props, no text, no frame, no shadow.
- The body is a bit simpler and darker than the face (more dithering), so the face stays the focus.
```

### Гость 10: лягушка на стебельках, вязаный свитер

```
Extend this character downward into a taller picture. Keep the attached image EXACTLY as it is,
unchanged, at the top of the new canvas: same head, same size, same position, same pixels.
Only add what is below it.

Canvas: portrait 2:3 (for example 1024x1536). The attached picture fills the full width of the top
square; below it, draw the rest of the body down to the hips. The character stands facing the viewer,
straight on, as if seen through a small window. No seam where the original ends.

This character: A slim body in the knitted ribbed sweater that is visible at the bottom: dithered knit texture, ribbed cuffs, thin arms with small three-fingered hands.

Style, strictly the same as the attached image:
- 1-bit pixel art: only pure black and pure white, no grey, no colour, no anti-aliasing, no blur.
- Big square pixels on the same grid as the original (each pixel is a 4x4 block in the attachment).
- White figure, black ink outlines and folds, shading done with dot / checker dithering only.
- Plain solid black background, nothing else: no floor, no props, no text, no frame, no shadow.
- The body is a bit simpler and darker than the face (more dithering), so the face stays the focus.
```

### Гость 11: каменный: тело из валунов

```
Extend this character downward into a taller picture. Keep the attached image EXACTLY as it is,
unchanged, at the top of the new canvas: same head, same size, same position, same pixels.
Only add what is below it.

Canvas: portrait 2:3 (for example 1024x1536). The attached picture fills the full width of the top
square; below it, draw the rest of the body down to the hips. The character stands facing the viewer,
straight on, as if seen through a small window. No seam where the original ends.

This character: A body made of piled stones and boulders, the same lumpy rocks as at the bottom of the picture, with cracks and dithered shadows between them. Big heavy arms made of rocks, blocky stone hands.

Style, strictly the same as the attached image:
- 1-bit pixel art: only pure black and pure white, no grey, no colour, no anti-aliasing, no blur.
- Big square pixels on the same grid as the original (each pixel is a 4x4 block in the attachment).
- White figure, black ink outlines and folds, shading done with dot / checker dithering only.
- Plain solid black background, nothing else: no floor, no props, no text, no frame, no shadow.
- The body is a bit simpler and darker than the face (more dithering), so the face stays the focus.
```

### Гость 12: банка вместо головы, тело в пиджаке

```
Extend this character downward into a taller picture. Keep the attached image EXACTLY as it is,
unchanged, at the top of the new canvas: same head, same size, same position, same pixels.
Only add what is below it.

Canvas: portrait 2:3 (for example 1024x1536). The attached picture fills the full width of the top
square; below it, draw the rest of the body down to the hips. The character stands facing the viewer,
straight on, as if seen through a small window. No seam where the original ends.

This character: The jar is the head. Below the jar, a person-like body in a plain dark suit jacket (the dithered cloth visible at the bottom), a metal collar ring that holds the jar on the shoulders, stiff arms, gloved hands.

Style, strictly the same as the attached image:
- 1-bit pixel art: only pure black and pure white, no grey, no colour, no anti-aliasing, no blur.
- Big square pixels on the same grid as the original (each pixel is a 4x4 block in the attachment).
- White figure, black ink outlines and folds, shading done with dot / checker dithering only.
- Plain solid black background, nothing else: no floor, no props, no text, no frame, no shadow.
- The body is a bit simpler and darker than the face (more dithering), so the face stays the focus.
```

### Гость 14: ушастый, свитер с V-вырезом

```
Extend this character downward into a taller picture. Keep the attached image EXACTLY as it is,
unchanged, at the top of the new canvas: same head, same size, same position, same pixels.
Only add what is below it.

Canvas: portrait 2:3 (for example 1024x1536). The attached picture fills the full width of the top
square; below it, draw the rest of the body down to the hips. The character stands facing the viewer,
straight on, as if seen through a small window. No seam where the original ends.

This character: A slim body in an oversized dithered sweater with a V-neck, as at the bottom of the picture. Sleeves a bit too long, only the fingertips peek out.

Style, strictly the same as the attached image:
- 1-bit pixel art: only pure black and pure white, no grey, no colour, no anti-aliasing, no blur.
- Big square pixels on the same grid as the original (each pixel is a 4x4 block in the attachment).
- White figure, black ink outlines and folds, shading done with dot / checker dithering only.
- Plain solid black background, nothing else: no floor, no props, no text, no frame, no shadow.
- The body is a bit simpler and darker than the face (more dithering), so the face stays the focus.
```

### Гость 15: гриб: ножка переходит в кружевное тело

```
Extend this character downward into a taller picture. Keep the attached image EXACTLY as it is,
unchanged, at the top of the new canvas: same head, same size, same position, same pixels.
Only add what is below it.

Canvas: portrait 2:3 (for example 1024x1536). The attached picture fills the full width of the top
square; below it, draw the rest of the body down to the hips. The character stands facing the viewer,
straight on, as if seen through a small window. No seam where the original ends.

This character: The thin mushroom stalk widens into the lumpy ruffled frill visible at the bottom, then into a stem-like torso covered with ruffles like mushroom gills or lace. Thin root-like arms with twig fingers.

Style, strictly the same as the attached image:
- 1-bit pixel art: only pure black and pure white, no grey, no colour, no anti-aliasing, no blur.
- Big square pixels on the same grid as the original (each pixel is a 4x4 block in the attachment).
- White figure, black ink outlines and folds, shading done with dot / checker dithering only.
- Plain solid black background, nothing else: no floor, no props, no text, no frame, no shadow.
- The body is a bit simpler and darker than the face (more dithering), so the face stays the focus.
```

### Гость 16: лохматый, весь в длинной шерсти

```
Extend this character downward into a taller picture. Keep the attached image EXACTLY as it is,
unchanged, at the top of the new canvas: same head, same size, same position, same pixels.
Only add what is below it.

Canvas: portrait 2:3 (for example 1024x1536). The attached picture fills the full width of the top
square; below it, draw the rest of the body down to the hips. The character stands facing the viewer,
straight on, as if seen through a small window. No seam where the original ends.

This character: The whole body is covered with the same long shaggy hair as the head, hanging down in strands. Hairy arms, the hands barely show out of the fur.

Style, strictly the same as the attached image:
- 1-bit pixel art: only pure black and pure white, no grey, no colour, no anti-aliasing, no blur.
- Big square pixels on the same grid as the original (each pixel is a 4x4 block in the attachment).
- White figure, black ink outlines and folds, shading done with dot / checker dithering only.
- Plain solid black background, nothing else: no floor, no props, no text, no frame, no shadow.
- The body is a bit simpler and darker than the face (more dithering), so the face stays the focus.
```

### Гость 17: улитка: мягкое тело, раковина на спине

```
Extend this character downward into a taller picture. Keep the attached image EXACTLY as it is,
unchanged, at the top of the new canvas: same head, same size, same position, same pixels.
Only add what is below it.

Canvas: portrait 2:3 (for example 1024x1536). The attached picture fills the full width of the top
square; below it, draw the rest of the body down to the hips. The character stands facing the viewer,
straight on, as if seen through a small window. No seam where the original ends.

This character: A soft slimy snail body with folds of skin, wearing the loose dithered jacket visible at the bottom. The spiral shell continues on the back over the right shoulder. Small soft hands.

Style, strictly the same as the attached image:
- 1-bit pixel art: only pure black and pure white, no grey, no colour, no anti-aliasing, no blur.
- Big square pixels on the same grid as the original (each pixel is a 4x4 block in the attachment).
- White figure, black ink outlines and folds, shading done with dot / checker dithering only.
- Plain solid black background, nothing else: no floor, no props, no text, no frame, no shadow.
- The body is a bit simpler and darker than the face (more dithering), so the face stays the focus.
```

### Гость 18: голова-груша, вязаный свитер

```
Extend this character downward into a taller picture. Keep the attached image EXACTLY as it is,
unchanged, at the top of the new canvas: same head, same size, same position, same pixels.
Only add what is below it.

Canvas: portrait 2:3 (for example 1024x1536). The attached picture fills the full width of the top
square; below it, draw the rest of the body down to the hips. The character stands facing the viewer,
straight on, as if seen through a small window. No seam where the original ends.

This character: A thin body on the thin neck, wearing a chunky knitted crew-neck sweater (dithered knit, as at the bottom). Skinny arms, small hands.

Style, strictly the same as the attached image:
- 1-bit pixel art: only pure black and pure white, no grey, no colour, no anti-aliasing, no blur.
- Big square pixels on the same grid as the original (each pixel is a 4x4 block in the attachment).
- White figure, black ink outlines and folds, shading done with dot / checker dithering only.
- Plain solid black background, nothing else: no floor, no props, no text, no frame, no shadow.
- The body is a bit simpler and darker than the face (more dithering), so the face stays the focus.
```

### Гость 19: тающая слизь, рука у щеки

```
Extend this character downward into a taller picture. Keep the attached image EXACTLY as it is,
unchanged, at the top of the new canvas: same head, same size, same position, same pixels.
Only add what is below it.

Canvas: portrait 2:3 (for example 1024x1536). The attached picture fills the full width of the top
square; below it, draw the rest of the body down to the hips. The character stands facing the viewer,
straight on, as if seen through a small window. No seam where the original ends.

This character: A melting goo body: the same slime keeps dripping down the chest and belly in drops and streaks. One arm is raised to the cheek exactly as in the picture; the other arm droops down and melts.

Style, strictly the same as the attached image:
- 1-bit pixel art: only pure black and pure white, no grey, no colour, no anti-aliasing, no blur.
- Big square pixels on the same grid as the original (each pixel is a 4x4 block in the attachment).
- White figure, black ink outlines and folds, shading done with dot / checker dithering only.
- Plain solid black background, nothing else: no floor, no props, no text, no frame, no shadow.
- The body is a bit simpler and darker than the face (more dithering), so the face stays the focus.
```

### Гость 20: капюшон с ртом-глазом, худи

```
Extend this character downward into a taller picture. Keep the attached image EXACTLY as it is,
unchanged, at the top of the new canvas: same head, same size, same position, same pixels.
Only add what is below it.

Canvas: portrait 2:3 (for example 1024x1536). The attached picture fills the full width of the top
square; below it, draw the rest of the body down to the hips. The character stands facing the viewer,
straight on, as if seen through a small window. No seam where the original ends.

This character: A body in a baggy hooded sweatshirt, the same as at the bottom of the picture: front kangaroo pocket, drawstrings, both hands tucked into the pocket.

Style, strictly the same as the attached image:
- 1-bit pixel art: only pure black and pure white, no grey, no colour, no anti-aliasing, no blur.
- Big square pixels on the same grid as the original (each pixel is a 4x4 block in the attachment).
- White figure, black ink outlines and folds, shading done with dot / checker dithering only.
- Plain solid black background, nothing else: no floor, no props, no text, no frame, no shadow.
- The body is a bit simpler and darker than the face (more dithering), so the face stays the focus.
```

### Гость 21: плоская голова-диск на ножке, блузка в горошек

```
Extend this character downward into a taller picture. Keep the attached image EXACTLY as it is,
unchanged, at the top of the new canvas: same head, same size, same position, same pixels.
Only add what is below it.

Canvas: portrait 2:3 (for example 1024x1536). The attached picture fills the full width of the top
square; below it, draw the rest of the body down to the hips. The character stands facing the viewer,
straight on, as if seen through a small window. No seam where the original ends.

This character: A body in a polka-dot blouse continuing the one at the bottom: big dots, a ruffled collar around the thin neck stalk, puffy short sleeves, thin arms.

Style, strictly the same as the attached image:
- 1-bit pixel art: only pure black and pure white, no grey, no colour, no anti-aliasing, no blur.
- Big square pixels on the same grid as the original (each pixel is a 4x4 block in the attachment).
- White figure, black ink outlines and folds, shading done with dot / checker dithering only.
- Plain solid black background, nothing else: no floor, no props, no text, no frame, no shadow.
- The body is a bit simpler and darker than the face (more dithering), so the face stays the focus.
```

### Гость 22: космонавт машет рукой

```
Extend this character downward into a taller picture. Keep the attached image EXACTLY as it is,
unchanged, at the top of the new canvas: same head, same size, same position, same pixels.
Only add what is below it.

Canvas: portrait 2:3 (for example 1024x1536). The attached picture fills the full width of the top
square; below it, draw the rest of the body down to the hips. The character stands facing the viewer,
straight on, as if seen through a small window. No seam where the original ends.

This character: A bulky space suit: continue the chest control box with round buttons, add a belt with pouches and a hose from the chest to the side. The raised waving right hand stays exactly as in the picture; the other arm hangs down in a thick glove.

Style, strictly the same as the attached image:
- 1-bit pixel art: only pure black and pure white, no grey, no colour, no anti-aliasing, no blur.
- Big square pixels on the same grid as the original (each pixel is a 4x4 block in the attachment).
- White figure, black ink outlines and folds, shading done with dot / checker dithering only.
- Plain solid black background, nothing else: no floor, no props, no text, no frame, no shadow.
- The body is a bit simpler and darker than the face (more dithering), so the face stays the focus.
```

### Гость 23: старик с малышом на плече

```
Extend this character downward into a taller picture. Keep the attached image EXACTLY as it is,
unchanged, at the top of the new canvas: same head, same size, same position, same pixels.
Only add what is below it.

Canvas: portrait 2:3 (for example 1024x1536). The attached picture fills the full width of the top
square; below it, draw the rest of the body down to the hips. The character stands facing the viewer,
straight on, as if seen through a small window. No seam where the original ends.

This character: A thin, hunched old body in a draped robe or shawl with deep folds (dithered cloth). The small creature stays on the shoulder exactly as in the picture, holding on. Bony hands with long fingers.

Style, strictly the same as the attached image:
- 1-bit pixel art: only pure black and pure white, no grey, no colour, no anti-aliasing, no blur.
- Big square pixels on the same grid as the original (each pixel is a 4x4 block in the attachment).
- White figure, black ink outlines and folds, shading done with dot / checker dithering only.
- Plain solid black background, nothing else: no floor, no props, no text, no frame, no shadow.
- The body is a bit simpler and darker than the face (more dithering), so the face stays the focus.
```

### Гость 24: кристалл: тело из граней

```
Extend this character downward into a taller picture. Keep the attached image EXACTLY as it is,
unchanged, at the top of the new canvas: same head, same size, same position, same pixels.
Only add what is below it.

Canvas: portrait 2:3 (for example 1024x1536). The attached picture fills the full width of the top
square; below it, draw the rest of the body down to the hips. The character stands facing the viewer,
straight on, as if seen through a small window. No seam where the original ends.

This character: A body made of crystal: faceted geometric chest built from the same sharp shards as at the bottom, straight outlines, dithered facets. Angular arms made of crystal pieces.

Style, strictly the same as the attached image:
- 1-bit pixel art: only pure black and pure white, no grey, no colour, no anti-aliasing, no blur.
- Big square pixels on the same grid as the original (each pixel is a 4x4 block in the attachment).
- White figure, black ink outlines and folds, shading done with dot / checker dithering only.
- Plain solid black background, nothing else: no floor, no props, no text, no frame, no shadow.
- The body is a bit simpler and darker than the face (more dithering), so the face stays the focus.
```

### Гость 25: пятнистый с хоботом, шарф в горошек

```
Extend this character downward into a taller picture. Keep the attached image EXACTLY as it is,
unchanged, at the top of the new canvas: same head, same size, same position, same pixels.
Only add what is below it.

Canvas: portrait 2:3 (for example 1024x1536). The attached picture fills the full width of the top
square; below it, draw the rest of the body down to the hips. The character stands facing the viewer,
straight on, as if seen through a small window. No seam where the original ends.

This character: A spotted body with the same dark spots on the skin. The long thick polka-dot scarf wraps the neck and hangs down the front to the belly. The trunk curls as in the picture.

Style, strictly the same as the attached image:
- 1-bit pixel art: only pure black and pure white, no grey, no colour, no anti-aliasing, no blur.
- Big square pixels on the same grid as the original (each pixel is a 4x4 block in the attachment).
- White figure, black ink outlines and folds, shading done with dot / checker dithering only.
- Plain solid black background, nothing else: no floor, no props, no text, no frame, no shadow.
- The body is a bit simpler and darker than the face (more dithering), so the face stays the focus.
```
