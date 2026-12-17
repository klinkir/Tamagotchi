# Night Visitors: значки правил смены

Значки, по которым видно, кого впускать: на табличке у окна, на заслонке и на листке с правилами.
Старые значки (глаз, шестерёнка и т. п.) непонятны. Новые — маленькие головы пришельцев, на которых
сразу видна примета. Игра уменьшает их до 16–30 точек, поэтому рисунок должен быть очень простым и жирным.

Шесть примет (по порядку, слева направо, сверху вниз):
1. один глаз (гости 3, 20, 24);
2. два глаза (1, 2, 5, 10, 13, 17, 18, 21, 23);
3. глаза на стебельках (2, 5, 10, 17);
4. железный, механизм: робот, банка, скафандр (8, 12, 22);
5. что-то на голове: шлем, шляпка гриба, колпак (4, 7, 8, 12, 15, 22);
6. их двое: две головы на одном теле (13, 23).

Готовую картинку сохранить как `assets/night/rule_icons.png`.

## Промт

Приложить для стиля `game_ready/night_visitors/portrait4.png`.

```
Draw a set of 6 game icons for a 1-bit pixel-art game, in the style of the attached image:
pure black on pure white only, no grey, no shading, no dithering, no anti-aliasing,
very bold thick black outlines and solid black fills, like road signs. Each icon must stay
readable when shrunk to 20 x 20 pixels, so keep them extremely simple: one round, friendly
alien head seen from the front, and only the one feature that matters, exaggerated.

Arrange the icons in a grid of 3 columns and 2 rows on a white background, each one centred in
its own square cell of equal size, with plenty of empty white space between cells.
No text, no letters, no numbers, no frames, no circles around the icons.

1 (top left): an alien head with ONE single big eye in the middle.
2 (top middle): an alien head with TWO big eyes side by side.
3 (top right): an alien head with two eyes on long thin stalks sticking up from the top.
4 (bottom left): a robot head: square metal head with bolts on the sides and an antenna.
5 (bottom middle): an alien head wearing a big round helmet / cap on top (clearly a hat or a
   helmet, a thick dark shape over the top half of the head).
6 (bottom right): two alien heads side by side on one pair of shoulders (a two-headed alien).

Composition: landscape 3:2, 1536 x 1024 pixels, each cell 512 x 512, the icon filling about
70% of its cell.
```
