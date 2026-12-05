#pragma once
#include <Arduino.h>
#include <Adafruit_GFX.h>
#include "input_core.h"

// Rewards room: the pet walks here with LEFT from the unlocked standby screen.
// The look is a placeholder until the real room is designed; the state, the input and
// the draw call are the hooks the real design plugs into.
namespace RewardRoom {
static constexpr uint16_t background = 0;
static constexpr uint16_t ink = 0xFFFF;
static constexpr uint16_t dim = 0x632C;

static constexpr int columns = 3, shelves = 2, slotCount = columns * shelves;
static constexpr int slotSize = 52, slotGapX = 22, shelfPitch = 78;
static constexpr int slotsX = 30, slotsY = 56;
static constexpr uint32_t blinkMs = 480;

struct Reward {
  bool owned = false;  // Unlocked rewards are filled in once the room has content.
  uint8_t id = 0;
};

enum class Input { None, Moved, Leave };

struct Room {
  Reward slots[slotCount];
  uint8_t selected = columns - 1;  // The pet enters from the right, next to the door.
  uint32_t enteredAt = 0;
  bool cursorOn = true;

  void enter(uint32_t now) {
    enteredAt = now;
    cursorOn = true;
  }

  // D-pad inside the room. RIGHT from the column next to the door leaves the room.
  Input move(int dx, int dy) {
    const int x = selected % columns + dx, y = selected / columns + dy;
    if (x >= columns) return Input::Leave;
    if (x < 0 || y < 0 || y >= shelves) return Input::None;
    selected = uint8_t(y * columns + x);
    cursorOn = true;
    return Input::Moved;
  }

  // True when the picture changed and has to be drawn again.
  bool update(uint32_t now) {
    const bool on = ((now - enteredAt) / blinkMs) % 2 == 0;
    if (on == cursorOn) return false;
    cursorOn = on;
    return true;
  }
};

static void slotRect(int index, int& x, int& y) {
  x = slotsX + (index % columns) * (slotSize + slotGapX);
  y = slotsY + (index / columns) * shelfPitch;
}

template <typename Display>
static void draw(Display& d, const Room& room) {
  d.fillScreen(background);
  d.setTextWrap(false);
  d.setTextSize(2);
  d.setTextColor(ink);
  d.setCursor(30, 18);
  d.print("REWARDS");

  // Door on the right: the way back to the standby screen.
  d.drawRect(272, 92, 36, 70, ink);
  d.fillRect(276, 96, 28, 66, background);
  d.setTextSize(1);
  d.setTextColor(dim);
  d.setCursor(284, 120);
  d.print(">");

  for (int s = 0; s < shelves; ++s) d.drawFastHLine(18, slotsY + s * shelfPitch + slotSize + 6, 236, ink);
  for (int i = 0; i < slotCount; ++i) {
    int x, y;
    slotRect(i, x, y);
    const Reward& r = room.slots[i];
    if (r.owned) d.fillRoundRect(x + 10, y + 10, slotSize - 20, slotSize - 20, 4, ink);
    else d.drawRoundRect(x + 10, y + 10, slotSize - 20, slotSize - 20, 4, dim);
    if (i == room.selected && room.cursorOn) {
      d.drawRoundRect(x, y, slotSize, slotSize, 6, ink);
      d.drawRoundRect(x + 1, y + 1, slotSize - 2, slotSize - 2, 5, ink);
    }
  }

  d.setTextColor(dim);
  d.setCursor(30, 222);
  d.print("ROOM IN PROGRESS   B / >: BACK");
}
}  // namespace RewardRoom
