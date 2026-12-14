#pragma once
#include "games_menu_art.h"
#include "ui_motion.h"

namespace GamesMenu {
enum Game { Pour, FlappyCato, NightVisitors, SnackDash, LiftRush, count };
static constexpr int sourceWidth = 272, sourceHeight = 204;
static constexpr int cardX = 28, cardWidth = 320 - cardX, cardHeight = cardWidth * 3 / 4;
static constexpr int cardY = (240 - cardHeight) / 2;
static constexpr int barX = 4;
static constexpr int cornerRadius = 12;   // The card's rounded corners.
static constexpr uint32_t scrollMs = 320, entranceMs = 400, confirmMs = 160, growMs = 260;
static constexpr uint16_t dim = 0x52AA, bright = 0xF7BE;

static const uint16_t* cover(int selected) {
  // Snack Dash draws its cover at runtime (PSRAM canvas); Pour Time is the fallback.
  if (selected == SnackDash) return SnackDashUI::cover(GamesMenuArt::pour);
  if (selected == LiftRush) return LiftRushUI::cover(GamesMenuArt::pour);
  static const struct {
    const uint16_t* pixels;
    const char* path;
  } covers[SnackDash] = {
    {GamesMenuArt::pour, "/tamagotchi/pour_cover.tgr"},
    {GamesMenuArt::cato, "/tamagotchi/cato_cover.tgr"},
    {GamesMenuArt::nightVisitors, "/tamagotchi/night_visitors_cover.tgr"}
  };
  const auto& art = covers[selected];
#ifdef REAL_P4
  static const uint16_t* cache[count] = {};
  static bool tried[count] = {};
  if (!tried[selected]) {
    tried[selected] = true;
    cache[selected] = static_cast<const uint16_t*>(Resources::load(
      art.path, art.pixels, sourceWidth * sourceHeight * sizeof(uint16_t)));
  }
  if (cache[selected]) return cache[selected];
#endif
  return art.pixels;
}

template <typename Display>
static void drawIndicator(Display& display, int index, int width, uint16_t color) {
  const int y = 49 + index * 10;
  display.fillRect(barX, y, 22, 3, ILI9341_BLACK);
  display.fillRoundRect(barX, y, width, 3, 1, color);
}

// How many pixels of card row y are cut off at each side by the rounded corners.
static int cornerInset(int y) {
  static int8_t inset[cornerRadius];
  static bool ready = false;
  if (!ready) {
    for (int i = 0; i < cornerRadius; ++i) {
      const float dy = cornerRadius - i - 0.5f;
      inset[i] = int8_t(cornerRadius - (int)(sqrtf(cornerRadius * cornerRadius - dy * dy) + 0.5f));
    }
    ready = true;
  }
  if (y < cornerRadius) return inset[y];
  if (y >= cardHeight - cornerRadius) return inset[cardHeight - 1 - y];
  return 0;
}

// Whole cards scroll, rounded corners and all: the outgoing card leaves the screen and the
// next one follows a small gap behind it. direction 1 moves the cards up.
static constexpr int cardGap = 14;
static constexpr int cardPitch = cardHeight + cardGap;

template <typename Display>
static void drawScroll(Display& display, int from, int to, int direction, int progress) {
  const uint16_t* outgoing = cover(from);
  const uint16_t* incoming = cover(to);
  const int offset = cardPitch * progress / UiMotion::full;
  const int outTop = cardY - direction * offset;
  const int inTop = outTop + direction * cardPitch;
  uint16_t strip[cardWidth * 4];
  uint16_t columns[cardWidth];
  for (int x = 0; x < cardWidth; ++x) columns[x] = x * sourceWidth / cardWidth;
  for (int y = 0; y < 240; y += 4) {
    const int rows = min(4, 240 - y);
    for (int row = 0; row < rows; ++row) {
      const int screenY = y + row;
      uint16_t* target = strip + row * cardWidth;
      const uint16_t* source = nullptr;
      int cardRow = screenY - outTop;
      if (cardRow >= 0 && cardRow < cardHeight) source = outgoing;
      else if ((cardRow = screenY - inTop) >= 0 && cardRow < cardHeight) source = incoming;
      if (!source) {
        for (int x = 0; x < cardWidth; ++x) target[x] = ILI9341_BLACK;
        continue;
      }
      const uint16_t* pixels = source + (cardRow * sourceHeight / cardHeight) * sourceWidth;
      for (int x = 0; x < cardWidth; ++x) target[x] = pixels[columns[x]];
      const int cut = cornerInset(cardRow);
      for (int x = 0; x < cut; ++x) target[x] = target[cardWidth - 1 - x] = ILI9341_BLACK;
    }
    display.drawRGBBitmap(cardX, y, strip, cardWidth, rows);
  }
  for (int i = 0; i < count; ++i) {
    const int weight = i == from ? UiMotion::full - progress : i == to ? progress : 0;
    drawIndicator(display, i, 10 + 10 * weight / UiMotion::full, UiMotion::blend(dim, bright, weight));
  }
}

template <typename Display>
static void drawCard(Display& display, int selected) {
  display.fillScreen(ILI9341_BLACK);
  drawScroll(display, selected, selected, 1, 0);
}

static constexpr uint32_t diveMs = 760;

// Sample the unlocked framebuffer directly so the face and lettering stay pixel aligned.
template<typename Display>
static void dive(Display& d, uint16_t* old, uint16_t* menu, uint32_t ms, int selected=0) {
  if (ms >= diveMs) { d.drawRGBBitmap(0,0,menu,320,240); return; }
  auto phase = [ms](unsigned start,unsigned duration) {
    return ms <= start ? 0 : UiMotion::ease(ms-start,duration);
  };
  const int gaze = (7*phase(0,110)+128)/256;
  const int squash = 20*(phase(90,110)-phase(200,100))/256;
  const int fall = min(200,int(ms>200 ? ms-200 : 0));
  const int drop = fall*fall/200;
  const int fade = 256-phase(110,270);
  const int rise = 240-240*phase(380,280)/256;
  const uint16_t bg = UiMotion::blend(0,old[0],fade);
  uint16_t row[320];
  for(int y=0;y<240;++y){
    const int sy = 216-(216+drop-y)*172/(172-squash);
    const int my = y-rise;
    for(int x=0;x<320;++x){
      if(my>=0 && x>=cardX) { row[x]=menu[my*320+x]; continue; }
      if(x<136 || y<44){
        row[x]=y*256 < fade*240 ? old[y*320+x] : 0;
        continue;
      }
      row[x]=bg;
      if(sy<44 || sy>216) continue;
      uint16_t pixel=old[sy*320+x];
      // Move each iris inside its fixed outline, exposing a crescent of sclera.
      const int dx=x-(x<211?178:246), dy=sy-146;
      if(gaze && dx*dx+dy*dy<17*17){
        pixel=dx*dx+(dy-gaze)*(dy-gaze)>=17*17 ? 0xFFFF : old[(sy-gaze)*320+x];
      }
      row[x]=pixel==old[0]?bg:pixel;
    }
    d.drawRGBBitmap(0,y,row,320,1);
  }
  for(int i=0;i<count;++i){
    const int p=phase(520+40*i,120);
    const int width=(i==selected?20:10)*p/256;
    if(width) drawIndicator(d,i,width,i==selected?bright:dim);
  }
}

}

static void gamesMenuCard(int selected) {
  GamesMenu::drawCard(tft, selected);
}

static void gamesMenuEntrance(int selected, bool waking=false) {
#ifdef REAL_P4
  GameCanvas16 outgoing(320, 240), incoming(320, 240);
  if (outgoing.getBuffer() && incoming.getBuffer()) {
    tft.copyFrame(outgoing.getBuffer());
    GamesMenu::drawCard(incoming, selected);
    const uint32_t start = millis();
    while (true) {
      const uint32_t elapsed=millis()-start;
      const int progress = UiMotion::ease(elapsed, GamesMenu::entranceMs);
      if(waking){
        GamesMenu::dive(tft,outgoing.getBuffer(),incoming.getBuffer(),elapsed,selected);
        if(elapsed>=GamesMenu::diveMs)return;
        const uint32_t spent=millis()-start-elapsed;
        delay(spent<UiMotion::frameMs ? UiMotion::frameMs-spent : 1);
        if(gamesMenuRequested)return;
        continue;
      }
      UiMotion::slideUp(tft, outgoing.getBuffer(), incoming.getBuffer(), progress);
      if (progress == UiMotion::full) return;
      delay(UiMotion::frameMs);
      if (gamesMenuRequested) return;
    }
  }
#endif
  gamesMenuCard(selected);
}

static void gamesMenuConfirm(int selected) {
  const uint32_t started = millis();
  while (true) {
    const uint32_t elapsed = millis() - started;
    if (gamesMenuRequested) return;
    const int half = GamesMenu::confirmMs / 2;
    const int brightness = elapsed < half ? UiMotion::ease(elapsed, half)
                                          : UiMotion::full - UiMotion::ease(elapsed-half, half);
    const uint16_t glow = UiMotion::blend(GamesMenu::bright, ILI9341_WHITE, brightness);
    GamesMenu::drawIndicator(tft, selected, 20 + 2 * brightness / UiMotion::full, glow);
    if (elapsed >= GamesMenu::confirmMs) return;
    delay(UiMotion::frameMs);
  }
}

// The common opening of every game: the chosen card grows over the whole screen, then
// the cover splits into doors that swing open on the game (game_open.h).
static void gamesMenuOpen(int selected) {
#ifdef REAL_P4   // The doors are laid on by the P4 display driver.
  using namespace GamesMenu;
  uint16_t* full = GameOpen::coverBuffer();
  if (!full) return;
  const uint16_t* source = cover(selected);
  uint16_t row[320];
  const uint32_t started = millis();
  while (true) {
    const uint32_t elapsed = millis() - started;
    const int k = UiMotion::ease(elapsed, growMs);
    const int left = cardX * (UiMotion::full - k) / UiMotion::full;
    const int top = cardY * (UiMotion::full - k) / UiMotion::full;
    const int width = 320 - left, height = 240 - 2 * top + (cardY * 2 + cardHeight - 240) * (UiMotion::full - k) / UiMotion::full;
    const int radius = cornerRadius * (UiMotion::full - k) / UiMotion::full;
    for (int y = 0; y < 240; ++y) {
      uint16_t* out = k == UiMotion::full ? full + y * 320 : row;
      const int cy = y - top;
      if (cy < 0 || cy >= height) {
        for (int x = 0; x < 320; ++x) out[x] = ILI9341_BLACK;
      } else {
        // Rounded corners shrink away as the card fills the screen.
        int cut = 0;
        const int edge = cy < radius ? radius - 1 - cy : cy >= height - radius ? cy - (height - radius) : -1;
        if (edge >= 0) {
          const float dy = edge + 0.5f;
          cut = radius - (int)(sqrtf(float(radius * radius) - dy * dy) + 0.5f);
        }
        const uint16_t* line = source + (cy * sourceHeight / height) * sourceWidth;
        for (int x = 0; x < 320; ++x) {
          const int cx = x - left;
          out[x] = cx < cut || cx >= width - cut ? ILI9341_BLACK : line[cx * sourceWidth / width];
        }
      }
      tft.drawRGBBitmap(0, y, out, 320, 1);
    }
    if (k == UiMotion::full || gamesMenuRequested) break;
    delay(UiMotion::frameMs);
  }
  if (gamesMenuRequested) return;
  // Let the last grown frame reach the panel first: from here on every band the display
  // sends counts as drawn by the game.
  const uint32_t waitFrom = millis();
  while (tft.pending() && millis() - waitFrom < 80) delay(1);
  GameOpen::shut(selected == Pour ? GameOpen::Beer : selected == GamesMenu::LiftRush ? GameOpen::Lift
                 : selected == GamesMenu::NightVisitors ? GameOpen::Shutter : GameOpen::Doors);
#else
  (void)selected;
#endif
}

static int gamesMenuPick(int selected) {
  // QUIT GAME from the pause menu lands here with the ordinary entrance, not the dive
  // from the lock screen.
  const bool waking=gamesMenuRequested&&!quitToMenu;
  gamesMenuRequested = false;
  quitToMenu = false;
  encDelta();
  confirmClick();
  backClick();
  gamesMenuEntrance(selected,waking);

  bool moving = false;
  int from = selected, direction = 1, queued = 0;
  uint32_t started = 0, drawnAt = 0;
  while (true) {
    delay(1);
    if (gamesMenuRequested) {
      gamesMenuRequested = false;
      moving = false;
      queued = 0;

      gamesMenuEntrance(selected,true);
      continue;
    }
    const int delta = encDelta();
    queued = (queued + delta % GamesMenu::count) % GamesMenu::count;
    const uint32_t now = millis();
    if (moving && (now - drawnAt >= UiMotion::frameMs || now - started >= GamesMenu::scrollMs)) {
      const int progress = UiMotion::ease(now - started, GamesMenu::scrollMs);
      GamesMenu::drawScroll(tft, from, selected, direction, progress);
      drawnAt = now;
      moving = progress != UiMotion::full;
    }
    if (!moving && queued) {
      from = selected;
      direction = queued > 0 ? 1 : -1;
      selected = (selected + direction + GamesMenu::count) % GamesMenu::count;
      queued -= direction;
      started = drawnAt = now;
      moving = true;
    }

    if (backClick()) return -1;
    if (confirmClick()) {
      if (moving || queued) {
        selected = (selected + queued + GamesMenu::count) % GamesMenu::count;
        queued = 0;
        gamesMenuCard(selected);
      }
      gamesMenuConfirm(selected);
      if (!gamesMenuRequested) return selected;
    }
  }
}

static void runGamesMenu() {
  int selected = 0;
  while (true) {
    selected = gamesMenuPick(selected);
    if (selected < 0) return;
    gamesMenuOpen(selected);
    gameRunning = true;
    switch (selected) {
      case GamesMenu::Pour: runGame(); break;
      case GamesMenu::FlappyCato: runFlappyCato(); break;
      case GamesMenu::NightVisitors: runNightVisitors(); break;
      case GamesMenu::SnackDash: runSnackDash(); break;
      case GamesMenu::LiftRush: runLiftRush(); break;
    }
    gameRunning = false;
#ifdef REAL_P4
    GameOpen::cancel();
#endif
    // One rule for every game: playing cheers the pet up and tires it a little.
    hmFun = min(100, hmFun + 15);
    hmEnergy = max(0, hmEnergy - 5);
    hmSave();
  }
}

