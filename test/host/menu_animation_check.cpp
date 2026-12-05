#include "Print.h"
#include "../../src/main.cpp"
#include <cassert>

static void resetInputs() {
  for (auto& pin : pins) pin = HIGH;
  confirmWas = backWas = false;
  confirmT = backT = 0;
  position = lastPos = 0;
}

int main() {
  assert(GamesMenu::count == 4);
  assert(GamesMenu::cardWidth > 272 && GamesMenu::cardHeight > 204);
  assert(GamesMenu::cardWidth * 3 == GamesMenu::cardHeight * 4);
  for (auto& pin : pins) pin = HIGH;
  gamesMenuCard(0);
  assert(tft.getPixel(GamesMenu::cardX, GamesMenu::cardY - 1) == ILI9341_BLACK);
  assert(tft.getPixel(GamesMenu::cardX - 1, 120) == ILI9341_BLACK);
  const uint16_t first = tft.getPixel(143, 111);
  gamesMenuCard(1);
  const uint16_t second = tft.getPixel(143, 111);
  assert(first != second);

  GamesMenu::drawScroll(tft, 0, 1, 1, 0);
  assert(tft.getPixel(143, 111) == first);
  GamesMenu::drawScroll(tft, 0, 1, 1, 256);
  assert(tft.getPixel(143, 111) == second);
  GamesMenu::drawScroll(tft, 0, 1, -1, 128);
  assert(tft.getPixel(GamesMenu::cardX + GamesMenu::cardWidth / 2, GamesMenu::cardY)
         == GamesMenu::cover(1)[102 * 272 + 136]);
  GamesMenu::drawScroll(tft, 0, 1, 1, 128);
  assert(tft.getPixel(GamesMenu::cardX + GamesMenu::cardWidth / 2, GamesMenu::cardY)
         == GamesMenu::cover(0)[101 * 272 + 136]);

  const auto start = fakeNow;
  bool moved = false;
  tick = [&]() {
    const auto age = fakeNow - start;
    if (!moved && age >= 400) { ++position; moved = true; }
    if (age >= 490) pins[BTN3] = LOW;
    assert(age < 1000);
  };
  assert(gamesMenuPick(0) == 1);
  tick = {};

  resetInputs();
  gamesMenuCard(2);
  const uint16_t night = tft.getPixel(143, 111);
  assert(night != second);
  GamesMenu::drawScroll(tft, 0, 2, -1, UiMotion::full);
  gamesMenuCard(3);
  const uint16_t snack = tft.getPixel(143, 111);
  assert(snack == GamesMenu::cover(3)[((111 - GamesMenu::cardY) * 204 / GamesMenu::cardHeight) * 272
                                       + (143 - GamesMenu::cardX) * 272 / GamesMenu::cardWidth]);
  assert(GamesMenu::cover(3) != GamesMenu::cover(0));
  GamesMenu::drawScroll(tft, 3, 0, 1, UiMotion::full);
  assert(tft.getPixel(143, 111) == first);
  GamesMenu::drawScroll(tft, 0, 2, -1, UiMotion::full);
  assert(tft.getPixel(143, 111) == night);

  auto from = fakeNow;
  tick = [&]() {
    const auto age = fakeNow - from;
    if (age == 80) position += 2;
    if (age >= 180) pins[BTN3] = LOW;
    assert(age < 1000);
  };
  assert(gamesMenuPick(0) == 2);

  resetInputs();
  auto& progress = Preferences::m["nightvis/progress"];
  progress = 2;
  from = fakeNow;
  tick = [&]() {
    const auto age = fakeNow - from;
    if (age == 90) position -= 2;  // Wrap backwards past Snack Dash to Night Visitors.
    if (age == 650) position += 6;
    if (age == 980) position -= 5;
    if (age == 1100) --position;
    if (age == 1850) assert((progress & 31) == 9);
    if (age == 1900) gamesMenuRequested = true;
    pins[BTN3] = (age >= 400 && age < 460) ? LOW : HIGH;
    pins[BTN1] = age >= 2200 ? LOW : HIGH;
    assert(age < 2500);
  };
  runGamesMenu();
  assert((progress & 31) == 9);
  tick = {};
  puts("PASS: four covers (runtime Snack Dash cover), animated wrap, queued turns and Night Visitors launched from card 3");
}
