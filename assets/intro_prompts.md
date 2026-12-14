# Промты для заставок игр

По одному промту на игру. Каждый даёт **один лист 2×2**: четыре панели со всем, что нужно для заставки. Я разрежу лист, уменьшу панели до 320×240, переведу в палитру приставки и анимирую переходы в коде.

Как генерировать:
- формат **4:3**, лучше покрупнее (например, 2048×1536);
- **приложи обложку игры** как образец стиля (файл указан у каждой игры);
- если генератор слепил панели или добавил лишнего, перегенерируй: панели должны быть ровной сеткой 2×2 с тонкими чёрными разделителями.

Готовый лист сохрани как `assets/intros/<игра>.png`.

---

## 1. Pour Time — «гусь открывает бар»
Приложи оба образца: `assets/goose/goose_sheet.png` (стиль гуся) и `assets/goose/goose_scene_ref.png` (сцена игры).

Сцена в коде: чёрный бар, гусь выныривает из-под стойки (стойка его обрезает, это делает код), со скрипом протирает кружку, хмуро смотрит в камеру, тянется к табличке и переворачивает CLOSED → OPEN. Фон, стойку и кран беру из игры, от генератора нужны только гусь и табличка.

```
A sprite sheet of 8 equal cells in a 4 by 2 grid on a plain flat magenta background (#FF00FF), no grid lines, 2:1 aspect ratio. The character is the SAME goose as in the attached sprite sheet: cream-beige body, thick black pixel outline, diagonal hatching for shading on the lower body, small black eye, pale beak, short stubby wings, slightly grumpy deadpan character, facing right. In every goose cell the goose is the same size and stands on the same baseline at the same spot in its cell, so the cells line up as animation frames; only the bottom of the body is visible down to the hips, like it stands behind a bar counter. Cell 1: goose neutral, wings down, half-lidded bored eyes. Cell 2: goose holds an empty glass beer mug with a handle in one wing and wipes it with a small white cloth in the other wing, cloth on the left side of the mug. Cell 3: same as cell 2 but the cloth has moved to the right side of the mug, the mug tilted a little, two small squeak lines next to it. Cell 4: goose has put the mug away, the cloth hangs over its shoulder, it turns its head toward the viewer and gives a flat unimpressed stare with one eyebrow line lowered. Cell 5: goose reaches up and to the right with one wing, as if grabbing something hanging above it, determined face. Cell 6: a small rectangular wooden hanging sign on a short string, front view, the word "CLOSED" in bold black pixel letters on a cream plate with a thick black outline, no goose. Cell 7: the same hanging sign turned edge-on halfway through a flip, seen as a thin plank with motion lines, no goose. Cell 8: the same hanging sign front view with the word "OPEN" instead, a few tiny sparkle marks around it, no goose. Limited palette: cream-beige, light gray, black, matching the attached images. Crisp pixel art with hard edges, no anti-aliasing blur, no gradients, no film grain, no other text, no watermark, no signature, no shadows on the background.
```

---

## 2. Flappy Cato — «кот летит в экран» (актуальный)
Приложи: `assets/intros/cato_ref/Images/CATO.png` (кот из игры) и скриншот игры.

Кот вылетает из глубины, растёт, поворачивается животом к игроку, шлёпается о стекло экрана, распластавшись, и сползает вниз, открывая игру.

```
A sprite sheet of 4 equal cells in a 2 by 2 grid on a plain flat magenta background (#FF00FF), no grid lines, 1:1 aspect ratio. Style: 1-bit pixel art, pure black and pure white only plus simple checker dithering for gray, no other colors, no gradients, no anti-aliasing, exactly like the attached cat sprites. The character is the SAME cat as in the attached sprite sheet: a chubby loaf-shaped cat with a black head and back, white belly and paws, big round eyes, short tail, thick black outline. In all 4 cells the cat is seen from the front, flying straight toward the viewer, the belly facing the camera, drawn large and centered, about the same size in every cell. Cell 1 (top left): mid-leap toward the viewer, front paws reaching forward, hind paws tucked, ears back, excited wide eyes, a few speed lines around it. Cell 2 (top right): even closer, all four paws spread wide like a flying squirrel, white belly fully visible, mouth open in a happy yell, whiskers flying. Cell 3 (bottom left): the cat squashed flat against a glass window, belly and four round paw pads pressed against the glass, cheeks squished, eyes squeezed shut, a tiny impact star near each paw. Cell 4 (bottom right): the cat sliding down the glass, paws dragging down leaving short streaks, dizzy spiral eyes, tongue out. Crisp pixel art with hard edges, no text, no watermark, no signature, no background scenery.
```

## 2б. Flappy Cato — «полёт сквозь обложку» (старый вариант)
Образец: обложка Flappy Cato (из `assets/Flappy-CATO-assets.zip`). Игра **строго чёрно-белая**.

```
A 2x2 grid of four equal panels separated by thin black lines, each panel 4:3. Style: 1-bit black and white pixel art, pure black and pure white only, no gray, no gradients, bold clean silhouettes like a classic handheld game, same cat as in the attached cover. Panel 1 (top left): a small round cartoon cat with tiny wings crouching on the left edge ready to jump, big determined eyes, a simple city skyline and two pipes far on the right, lots of empty white sky. Panel 2 (top right): the same scene from the same camera, the cat mid-leap flapping hard, wings up, motion lines behind it, flying toward the center. Panel 3 (bottom left): a sprite row on plain white: the same cat in 4 flight poses in one horizontal line, wings up, wings middle, wings down, wings middle, same size, facing right, evenly spaced. Panel 4 (bottom right): a wide seamless strip of the game background on plain white: simple city skyline along the bottom and green-pipe shapes drawn in black outline, designed to tile horizontally. Crisp pixel art with hard edges, no anti-aliasing blur, no film grain, no text, no watermark, no signature, no UI.
```

---

## 3. Night Visitors — «ночь наступает»
Образец: `assets/night_visitors_cover.png`, `assets/night_street_src.webp`. Игра **чёрно-белая, тушью**.

```
A 2x2 grid of four equal panels separated by thin white lines, each panel 4:3, all four show the SAME inside of a tiny night kiosk from the same fixed camera behind the counter, so the panels line up exactly like animation keyframes. Style: high-contrast black and white ink-style pixel art, pure black and pure white only, quirky hand-drawn cartoon lines exactly like the attached cover. Panel 1 (top left): a bare light bulb hanging from the ceiling is on, a small service window in the front wall shows a dark empty street, a calculator and a coin tray on the counter. Panel 2 (top right): the bulb is off, almost everything is black, only thin white outlines of the window, the counter edge and the calculator remain, faint moonlight through the window. Panel 3 (bottom left): same dark kiosk, the window lit by moonlight, a strange silhouette of a night visitor behind the glass, only its outline and two glowing white eyes visible. Panel 4 (bottom right): only a comic lettering "KNOCK KNOCK" with small impact lines, white on plain black, nothing else. Crisp pixel art with hard edges, no anti-aliasing blur, no film grain, no other text, no watermark, no signature, no UI.
```

---

## 4. Snack Dash — «рывок по клеткам»
Образец: `assets/snack_dash_cover.jpg`

```
A 2x2 grid of four equal panels separated by thin light-gray lines, each panel 4:3. Style: minimal dark pixel art, near-black navy background, rounded square tiles with thin gray outlines, a cream-white cube hero with two black vertical eyes, red and golden plus signs, exactly like the attached cover. Panel 1 (top left): a 2 by 2 grid of empty rounded tiles in the center, calm and clean. Panel 2 (top right): the same tiles from the same camera, the cube hero dashes into the bottom-left tile from outside the frame, gray afterimage circles and speed lines behind it, a tiny spark burst where it lands. Panel 3 (bottom left): big chunky cream-white pixel digits "3" "2" "1" in one horizontal row, evenly spaced, same bold pixel font as the "SNACK DASH" title on the cover. Panel 4 (bottom right): the word "GO!" in golden yellow with a soft pixel glow in the same font, centered. Crisp pixel art with hard edges, no anti-aliasing blur, no film grain, no other text, no watermark, no signature, no UI.
```

---

## 5. Lift Rush — «двери лифта»
Образец: `assets/lift/cover.png` (и `assets/lift/car.png`)

```
A 2x2 grid of four equal panels separated by thin black lines, each panel 4:3. Style: detailed warm 16-bit pixel art, burgundy wood, brass trim and rivets, warm lamp light, Victorian hotel feel, the same otters and palette as the attached cover. Panel 1 (top left): a close-up of closed ornate elevator doors filling the whole panel, a brass dial floor indicator with an arrow above the doors, a small round call lamp, off. Panel 2 (top right): the same doors from the same camera, the dial arrow points to the ground floor, the call lamp glows warm yellow, a tiny "DING!" lettering on a brass plaque. Panel 3 (bottom left): the inside of the lift car seen straight on with the doors fully open and out of view, warmly lit, a few cute otters inside waving and smiling, one otter in a red cap, patterned back wall. Panel 4 (bottom right): two separate door panels side by side on a plain flat magenta background (#FF00FF), left door and right door, front view, no perspective, same doors as in panel 1. Crisp pixel art with hard edges, no anti-aliasing blur, no film grain, no other text, no watermark, no signature, no UI.
```
