#include "Print.h"
#include "../../src/main.cpp"
#include <cassert>

using namespace SnackDash;

static void resetInputs() {
  for (auto& pin : pins) pin = HIGH;
  confirmWas = backWas = false;
  confirmT = backT = 0;
  position = lastPos = 0;
}

// Five cells: a 2x2 square on the right plus one cell to the lower left.
static void checkBoard() {
  assert(cellsUsed() == 5 && cellAt(startCell));
  assert(!cell(0, 0) && cell(1, 0) && cell(2, 0) && cell(0, 1) && cell(1, 1) && cell(2, 1));
  assert(!cell(-1, 0) && !cell(0, -1) && !cell(3, 0) && !cell(0, 2));
  puts("PASS: five-cell board");
}

static void checkHops() {
  Round r;
  r.start(0);
  assert(r.cube == 4);
  r.target = 3;
  assert(r.hop(1, 1) == Blocked && r.hop(0, 0) == Blocked && r.cube == 4);
  assert(r.hop(0, -1) == Moved && r.cube == 1 && r.from == 4);
  assert(r.hop(0, -1) == Blocked && r.hop(-1, 0) == Blocked && r.cube == 1);  // No top-left cell.
  assert(r.hop(1, 0) == Moved && r.cube == 2);
  assert(r.hop(0, 1) == Moved && r.cube == 5);
  assert(r.hop(-1, 0) == Moved && r.cube == 4);
  assert(r.hop(-1, 0) == Hit && r.cube == 3);
  assert(r.hop(-1, 0) == Blocked && r.hop(0, -1) == Blocked && r.hop(0, 1) == Blocked);
  puts("PASS: hops only to neighbouring cells");
}

static void checkSpawn() {
  Round r;
  for (uint32_t s = 0; s < 50; ++s) {
    r.start(s * 2654435761u);
    assert(r.target != r.cube && cellAt(r.target) && !r.golden);
  }
  // After a hop the target avoids the cube's cell and the cell the cube came from.
  r.start(0);
  assert(r.hop(0, -1) == Moved || r.target == 1);
  r.cube = 1;
  r.from = 4;
  bool seen[cellCount] = {};
  for (uint32_t s = 0; s < 400; ++s) {
    r.spawn(s * 2654435761u);
    assert(cellAt(r.target) && r.target != 1 && r.target != 4);
    seen[r.target] = true;
  }
  int reached = 0;
  for (bool v : seen) reached += v;
  assert(reached == 3);
  int golden = 0;
  for (uint32_t s = 0; s < 15000; ++s) { r.spawn(s * 2654435761u); golden += r.golden; }
  assert(golden > 1000 && golden < 1500);  // About one in 12.
  puts("PASS: target never on the cube, avoids the last cell, ~1/12 golden");
}

// Hits within 750 ms build a combo; every 10 combo hits raise the multiplier (max x4).
static void checkCombo() {
  assert(multiplierFor(0) == 1 && multiplierFor(10) == 1 && multiplierFor(11) == 2 &&
         multiplierFor(21) == 3 && multiplierFor(31) == 4 && multiplierFor(90) == 4);
  Round r;
  r.start(0);  // Cube on 4; bounce between 4 and 5.
  auto hitNext = [&]() {
    const int to = r.cube == 4 ? 5 : 4;
    r.target = uint8_t(to);
    r.golden = false;
    assert(r.hop(to - r.cube, 0) == Hit);
  };
  hitNext();
  assert(r.score == 1 && r.combo == 1 && r.lastPoints == 1 && r.comboLeft() == 256);
  r.advance(375);
  assert(r.comboLeft() == 128);
  for (int i = 2; i <= 10; ++i) {
    r.advance(i == 2 ? 375 : 750);
    hitNext();
    assert(r.combo == i && r.score == i && !r.levelUp);
  }
  r.advance(100);
  hitNext();
  assert(r.combo == 11 && r.levelUp && r.multiplier() == 2 && r.lastPoints == 2 && r.score == 12);
  r.advance(100);
  r.target = uint8_t(r.cube == 4 ? 5 : 4);
  r.golden = true;
  assert(r.hop(r.target - r.cube, 0) == Hit && r.lastPoints == goldenPoints * 2 && r.score == 18);
  r.advance(751);
  assert(r.combo == 0 && r.comboLeft() == 0 && r.bestCombo == 12 && r.hits == 12);
  // The round lasts 60 s of play time and refuses hops afterwards.
  r.age = roundMs - 1;
  assert(!r.over() && r.secondsLeft() == 1 && r.msLeft() == 1);
  r.advance(1);
  assert(r.over() && r.secondsLeft() == 0 && r.hop(-1, 0) == Blocked);
  puts("PASS: combo window, multiplier steps, golden worth 3x, 60 s end");
}

// The whole loop: READY, A starts a 3-2-1 countdown, mashing the D-pad hops and hits, B
// pauses (the clock stops), A resumes through another countdown, a 5 s MENU block is not
// counted, the result appears after 60 s of play, B leaves.
static void checkPlay() {
  resetInputs();
  Preferences::m.erase("snackdash/best");
  Preferences saves;
  saves.begin("snackdash", false);
  const auto from = fakeNow;
  // Up, right, down, left, left, right: a loop from the start cell through all five cells.
  const int keys[6] = {DPAD_UP, DPAD_RIGHT, DPAD_DOWN, DPAD_LEFT, DPAD_LEFT, DPAD_RIGHT};
  bool sawResult = false;
  tick = [&]() {
    const auto age = fakeNow - from;
    pins[BTN3] = ((age >= 100 && age < 160) || (age >= 20100 && age < 20160)) ? LOW : HIGH;
    pins[BTN1] = ((age >= 10000 && age < 10060) || (age >= 80000 && age < 80060)) ? LOW : HIGH;
    for (int k : {DPAD_UP, DPAD_DOWN, DPAD_LEFT, DPAD_RIGHT}) pins[k] = HIGH;
    // One press every 100 ms, held 40 ms, during both stretches of play.
    if (age >= 300 && age < 72000 && age % 100 < 40) pins[keys[(age / 100) % 6]] = LOW;
    if (age == 30000) fakeNow += 5000;
    // Play: ~1.45..10 s and ~21.45 s onward plus the uncounted block, so it ends near 73 s.
    if (age == 71000) assert(tft.getPixel(160, 44) != SnackDashUI::panelFill);
    if (age == 76000) { assert(tft.getPixel(160, 44) == SnackDashUI::panelFill); sawResult = true; }
    assert(age < 85000);
  };
  const int funBefore = hmFun;
  assert(SnackDashUI::play(saves) == SnackDashUI::Quit);
  tick = {};
  assert(sawResult);
  const unsigned best = saves.getUInt("best", 0);
  assert(best > 20);
  assert(hmFun == min(100, funBefore + int(best) / 4));
  saves.end();
  puts("PASS: ready, countdown, mashing hits, pause and MENU block stop the clock, result, B exits");
}

int main() {
  checkBoard();
  checkHops();
  checkSpawn();
  checkCombo();
  checkPlay();
  // The runtime cover is drawn once and reused.
  const uint16_t* cover = GamesMenu::cover(GamesMenu::SnackDash);
  assert(cover && cover == GamesMenu::cover(GamesMenu::SnackDash) && cover != GamesMenuArt::pour);
  puts("PASS: Snack Dash");
}
