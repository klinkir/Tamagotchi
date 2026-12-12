#pragma once
#include <Arduino.h>
#include "standby_art.h"
#include "standby_core.h"
#include "ui_motion.h"

namespace Standby {
static constexpr uint16_t background = 0;
static constexpr uint16_t outline = 0xFFFF;


struct DisplayData {
  unsigned hour, minute, day, month, year, daysTogether, battery;

  static DisplayData randomExample() {
    return {
      unsigned(random(24)), unsigned(random(60)),
      unsigned(random(1, 29)), unsigned(random(1, 13)), unsigned(random(2024, 2027)),
      unsigned(random(1, 1000)), unsigned(random(20, 101))
    };
  }
};

// Native 7x9 masks. Each row occupies seven bits, most significant pixel first.
static void smallGlyph(Adafruit_GFX& d, int x, int y, unsigned id, uint16_t color, int scale=1) {
  static constexpr uint8_t rows[][9] = {
    {62,99,99,99,99,99,99,99,62}, {12,28,60,12,12,12,12,12,63},
    {62,99,3,6,12,24,48,96,127}, {126,3,3,6,28,6,3,99,62},
    {6,14,30,54,102,127,6,6,6}, {127,96,96,126,3,3,3,99,62},
    {30,48,96,126,99,99,99,99,62}, {127,3,6,6,12,12,24,24,24},
    {62,99,99,99,62,99,99,99,62}, {62,99,99,99,63,3,3,6,60},
    {49,75,78,52,8,22,57,105,70}, // %
    {30,54,54,54,54,54,54,127,65}, // Д
    {99,99,99,99,127,99,99,99,99}, // Н
    {127,96,96,96,124,96,96,96,127}, // Е
    {28,0,99,103,111,123,115,99,99}, // Й
    {126,99,99,99,126,99,99,99,126}, // В
    {99,119,127,107,99,99,99,99,99}, // М
    {62,99,96,96,96,96,96,99,62}, // С
    {127,12,12,12,12,12,12,12,12}, // Т
    {127,3,6,12,24,48,96,96,127} // Z
  };
  for (int r=0; r<9; ++r)
    for (int c=0; c<7; ++c)
      if (rows[id][r] & (64 >> c)) d.fillRect(x+c*scale,y+r*scale,scale,scale,color);
}

static void value(Adafruit_GFX& d,int x,int y,const char* text,int scale=1) {
  for(;*text;++text) {
    if(*text=='.' || *text==':') {
      if(*text==':') d.fillRect(x,y+2*scale,2*scale,2*scale,outline);
      d.fillRect(x,y+(*text==':'?6:7)*scale,2*scale,2*scale,outline);
      x+=4*scale;
    } else {
      smallGlyph(d,x,y,*text=='%'?10:*text-'0',outline,scale);
      x+=9*scale;
    }
  }
}

static void sleepLetters(Adafruit_GFX& d,int phase) {
  d.fillRect(106,139,29,38,background);
  if(phase>96) smallGlyph(d,111,158+(256-phase)/24,19,outline);
  if(phase>160) smallGlyph(d,123,142+(256-phase)/24,19,outline);
}

static void decodeRow(uint16_t* row, int width, const uint8_t*& run) {
  int x = 0;
  while (x < width) {
    const uint8_t encoded = *run++;
    const uint16_t color = StandbyArt::palette[encoded >> 2];
    const int end = x + (encoded & 3) + 1;
    while (x < end) row[x++] = color;
  }
}

template <typename Display>
static void drawSprite(Display& display, const StandbyArt::Sprite& sprite, int opacity = UiMotion::full) {
  uint16_t row[StandbyArt::width];
  const uint8_t* run = sprite.runs;
  for (int y = 0; y < sprite.height; ++y) {
    decodeRow(row, sprite.width, run);
    if (opacity != UiMotion::full) {
      for (int x = 0; x < sprite.width; ++x) if (opacity < 96) row[x] = background;
    }
    display.drawRGBBitmap(sprite.x, sprite.y + y, row, sprite.width, 1);
  }
}

static int motionFrame(int progress) {
  return (progress * StandbyArt::steps + UiMotion::full / 2) / UiMotion::full;
}

template <typename Display>
static void drawRayMotion(Display& display, const StandbyArt::Sprite* poses,
                          uint16_t side, uint16_t from, uint16_t to, int progress) {
  const uint16_t before = from == Wake::bothEyes ? Controls::A : from;
  const uint16_t after = to == Wake::bothEyes ? Controls::A : to;
  if ((to & ~from) & side) {
    const int travel = UiMotion::clamp((progress - 36) * UiMotion::full / 186);
    if (!travel && from == 0) return;
    int opacity = UiMotion::clamp(UiMotion::full / 2 + 2 * travel);
    if (!(after & side)) opacity = min(opacity, UiMotion::clamp((UiMotion::full - progress) * 6));
    drawSprite(display, poses[motionFrame(travel)], opacity);
  } else if (before & side) {
    const int opacity = after & side ? UiMotion::full : UiMotion::clamp(UiMotion::full - 2 * progress);
    drawSprite(display, poses[StandbyArt::steps], opacity);
  } else if (progress == UiMotion::full) {
    drawSprite(display, poses[0], 0);
  }
}

template <typename Display>
static void drawEyeMotion(Display& display, uint16_t from, uint16_t to, int progress) {
  const int frame = motionFrame(progress);
  if (to & Controls::A) {
    drawSprite(display, StandbyArt::leftEye[from & Controls::A ? StandbyArt::steps : frame]);
  }
  if (to & Controls::B) {
    drawSprite(display, StandbyArt::rightEye[from & Controls::B ? StandbyArt::steps : frame]);
  }
  if (!from) sleepLetters(display, UiMotion::clamp(UiMotion::full - 3 * progress));
  drawRayMotion(display, StandbyArt::leftRays, Controls::A, from, to, progress);
  drawRayMotion(display, StandbyArt::rightRays, Controls::B, from, to, progress);
}

// The pet alone on black, eyes as `wake` has them.
template <typename Display>
static void drawPet(Display& display, const Wake& wake) {
  display.fillScreen(background);
  drawSprite(display, StandbyArt::asleep);
  if (!wake.eyes) sleepLetters(display, UiMotion::full);
  if (wake.eyes) drawEyeMotion(display, 0, wake.eyes, UiMotion::full);
}

// Date, clock, days together and battery (left column and top-right corner).
static void drawInfo(Adafruit_GFX& display, const DisplayData& data) {
  char text[24];
  snprintf(text,sizeof(text),"%02u.%02u.%04u",data.day,data.month,data.year);
  value(display,20,24,text);
  snprintf(text,sizeof(text),"%02u:%02u",data.hour,data.minute);
  value(display,20,57,text,3);
  constexpr uint8_t label[]={11,12,13,14,15,16,13,17,18,13};
  for(int i=0;i<10;++i) smallGlyph(display,20+9*i+(i>=4?5:0),111,label[i],outline);
  snprintf(text,sizeof(text),"%u",data.daysTogether);
  value(display,20,132,text,2);
  const int n=snprintf(text,sizeof(text),"%u%%",data.battery);
  value(display,271-9*n,24,text);
  display.fillRect(276,22,23,13,outline);
  display.fillRect(278,24,19,9,background);
  display.fillRect(300,26,2,5,outline);
  display.fillRect(280,26,(15*data.battery+99)/100,5,outline);
}

template <typename Display>
static void drawScreen(Display& display, const Wake& wake, const DisplayData& data) {
  drawPet(display, wake);
  drawInfo(display, data);
}
}
