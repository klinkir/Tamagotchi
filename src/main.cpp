#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <Preferences.h>
#include <new>
#include "wolf80.h"
#include "barscene.h"
#include "pour_art.h"
#include "pour_mug_runs.h"
#include "pour_reactions.h"
#include "pour_perfect_card.h"
#include "pour_spill_card.h"
#include "pour_jar_art.h"
#include "pour_angry.h"
#include "pour_tap_art.h"
#include "ui_motion.h"
#include "pour_time_clock.h"

#include "board_pins.h"
#include "game_memory.h"
#include "input_core.h"
#if defined(CONFIG_IDF_TARGET_ESP32P4) && defined(ARDUINO_ARCH_ESP32)
#define REAL_P4 1
#include "p4_display.h"
#endif

// On-screen hints name the buttons of the device the firmware runs on.
#ifdef REAL_P4
#define TXT_SENSOR_BACK "A or B: back"
#define TXT_POUR_HINT "TURN TO POUR  /  A TO SERVE"
#define TXT_POUR_START "A TO START"
#define TXT_POUR_AGAIN "A TO PLAY AGAIN"
#define TXT_PICK_HINT "Turn: choose   A: OK   B: back"
#define TXT_PICK_X 70
#define TXT_STATS_BACK "A or B: back"
#define TXT_STATS_X 124
#define TXT_WAKE "A to wake up"
#define TXT_WAKE_X 124
#else
#define TXT_SENSOR_BACK "Btn1 or Btn3: back"
#define TXT_POUR_HINT "TURN TO POUR  /  BTN3 TO SERVE"
#define TXT_POUR_START "BTN3 TO START"
#define TXT_POUR_AGAIN "BTN3 TO PLAY AGAIN"
#define TXT_PICK_HINT "Turn: choose   Btn3: OK   Btn1: back"
#define TXT_PICK_X 40
#define TXT_STATS_BACK "Btn3 or Btn1: back"
#define TXT_STATS_X 96
#define TXT_WAKE "Btn3 to wake up"
#define TXT_WAKE_X 112
#endif

#ifdef REAL_P4
P4Display tft;
#else
Adafruit_ILI9341 tft(&SPI, TFT_DC, TFT_CS, TFT_RST);
#endif
Adafruit_MPU6050 mpu;
Preferences prefs;
bool mpuOk = false;
#ifdef REAL_P4
#include "p4_hardware.h"
#endif
static uint32_t pausedMs=0,clockHold=0;static volatile bool clockPaused=false;
static unsigned long IRAM_ATTR gameMillis(){return clockPaused?clockHold:millis()-pausedMs;}
static void gameDelay(unsigned long ms);
static void systemService();
static bool gamesMenuRequested = false;
// gameRunning: a game is on screen, so the pause menu offers QUIT GAME.
// quitToMenu: gamesMenuRequested came from QUIT GAME, not from the lock screen.
static bool gameRunning = false, quitToMenu = false;
#ifdef REAL_P4
#include <esp_sleep.h>
#include <driver/gpio.h>
static void runStandby(bool returnAfter=false);
static void powerOnGate();
#endif
static int activeGame=0,resumeMode=0;
static uint8_t systemVolume=60;static bool systemMuted=false;
// Two pipes are on the way at once: pipe 0 uses pipeX/kind/gap/half, pipe 1 the "2" fields.
struct CatoCheckpoint {float y=135,speed=0,pipeX=320;int32_t phase=0,score=0,kind=0,gap=112,best=0;uint32_t jumpAge=1000;
 float pipeX2=500;int32_t kind2=0,gap2=112,half=38,half2=38;};
static CatoCheckpoint catoCheckpoint;
static void loadCheckpoint();
static void restorePour();
static void applyVolume(){
#ifdef REAL_P4
 Speaker::volume=systemVolume;Speaker::muted=systemMuted;
#endif
}
static void gameTone(int pin,unsigned hz,unsigned ms=0){
#ifdef REAL_P4
 Speaker::tone(hz,ms);
#else
 if(!systemMuted&&systemVolume)tone(pin,hz,ms);
#endif
}
static void gameNoTone(int pin){
#ifdef REAL_P4
 Speaker::stop();
#else
 noTone(pin);
#endif
}
static void readMpu(sensors_event_t* a,sensors_event_t* g,sensors_event_t* t){
#ifdef REAL_P4
 auto s=Hardware::snapshot();*a=s.accel;*g=s.gyro;*t=s.temp;
#else
 mpu.getEvent(a,g,t);
#endif
}


volatile int position = 0;
volatile unsigned long lastEdge = 0;
int lastPos = 0;
bool confirmWas = false, backWas = false;
unsigned long confirmT = 0, backT = 0;

#ifndef REAL_P4
void IRAM_ATTR onTurn() {
  unsigned long now = micros();
  if (now - lastEdge < 2000) return;
  lastEdge = now;
  if (digitalRead(ENC_DT) == HIGH) position++;
  else position--;
}

#endif
// Сколько щелчков энкодера прошло с прошлого вызова
int encDelta() {
#ifdef REAL_P4
 return Hardware::menuDelta();
#else
  int p = position;
  int d = p - lastPos;
  lastPos = p;
  return d;
#endif
}

// Нажатие кнопки 3 (срабатывает один раз за нажатие)
bool confirmClick() {
#ifdef REAL_P4
 return Hardware::take(Controls::A);
#else
  bool pr = (digitalRead(BTN3) == LOW);
  bool c = pr && !confirmWas && (millis() - confirmT > 250);
  if (c) confirmT = millis();
  confirmWas = pr;
  return c;
#endif
}

// Нажатие кнопки 1 = "назад"
bool backClick() {
#ifdef REAL_P4
 return Hardware::take(Controls::B);
#else
  bool pr = (digitalRead(BTN1) == LOW);
  bool c = pr && !backWas && (millis() - backT > 250);
  if (c) backT = millis();
  backWas = pr;
  return c;
#endif
}

void setup() {
#ifdef REAL_P4
  powerOnGate();  // Back to power-off unless POWER is held; releases the off-state pin holds.
#endif
    Serial.begin(115200);
  pinMode(BTN1, INPUT_PULLUP);
  pinMode(BTN2, INPUT_PULLUP);
  pinMode(BTN3, INPUT_PULLUP);
#ifndef REAL_P4
  pinMode(ENC_CLK, INPUT_PULLUP);
  pinMode(ENC_DT, INPUT_PULLUP);
  pinMode(ENC_SW, INPUT_PULLUP);
  pinMode(BUZZER, OUTPUT);

  SPI.begin(TFT_SCK, -1, TFT_MOSI, TFT_CS);
#endif
    tft.begin(40000000);
  tft.setRotation(1);
  tft.fillScreen(ILI9341_BLACK);

  Wire.begin(I2C_SDA, I2C_SCL);
  mpuOk = mpu.begin(0x68, &Wire);

#ifdef REAL_P4
  Hardware::begin();
  loadCheckpoint();
#else
  attachInterrupt(digitalPinToInterrupt(ENC_CLK), onTurn, FALLING);
  for(int p:{DPAD_UP,DPAD_DOWN,DPAD_LEFT,DPAD_RIGHT,BUTTON_MENU,BUTTON_POWER})pinMode(p,INPUT_PULLUP);
#endif
  applyVolume();
  gameTone(BUZZER, 880, 100);
}

#define delay gameDelay
#define millis gameMillis

void printVal(int x, int y, const char* name, float v) {
  char line[24];
  snprintf(line, sizeof(line), "%s %7.2f", name, v);
  tft.setCursor(x, y);
  tft.print(line);
}

void runSensor() {
  tft.fillScreen(ILI9341_BLACK);
  tft.setTextSize(2);
  tft.setTextColor(ILI9341_CYAN);
  tft.setCursor(10, 8);
  tft.print("Sensor test");
  tft.setTextSize(1);
  tft.setTextColor(ILI9341_DARKGREY);
  tft.setCursor(10, 228);
  tft.print(TXT_SENSOR_BACK);

  if (!mpuOk) {
    tft.setTextSize(2);
    tft.setTextColor(ILI9341_RED);
    tft.setCursor(10, 60);
    tft.print("MPU6050 not found");
  }

  static const char* names[6] = {"AX", "AY", "AZ", "GX", "GY", "GZ"};
  static const int xs[6] = {10, 10, 10, 170, 170, 170};
  static const int ys[6] = {40, 66, 92, 40, 66, 92};
  float last[6] = {1000, 1000, 1000, 1000, 1000, 1000};
  unsigned long lastRead = 0;
  int bx = 160, by = 175;

  tft.drawRect(20, 124, 280, 96, ILI9341_DARKGREY);
  confirmClick();
  backClick();

  while (true) {
    delay(5);
    if (gamesMenuRequested) break;
    bool k = confirmClick();
    bool b = backClick();
    if (k || b) break;

    if (mpuOk && millis() - lastRead > 100) {
      lastRead = millis();
      sensors_event_t a, g, t;
      readMpu(&a, &g, &t);

      float v[6] = {a.acceleration.x, a.acceleration.y, a.acceleration.z,
                    g.gyro.x, g.gyro.y, g.gyro.z};
      tft.setTextSize(2);
      tft.setTextColor(ILI9341_WHITE, ILI9341_BLACK);
      for (int i = 0; i < 6; i++) {
        if (fabs(v[i] - last[i]) > 0.1) {
          printVal(xs[i], ys[i], names[i], v[i]);
          last[i] = v[i];
        }
      }

      int nx = constrain(160 + (int)(a.acceleration.x * 12), 30, 290);
      int ny = constrain(172 + (int)(a.acceleration.y * 4), 134, 210);
      if (nx != bx || ny != by) {
        tft.fillCircle(bx, by, 8, ILI9341_BLACK);
        bx = nx;
        by = ny;
        tft.fillCircle(bx, by, 8, ILI9341_GREEN);
      }
    }
  }
}
// Water simulation shared by the Pour Time renderer.
#define W_CW 100            // ширина холста со стаканом
#define W_CH 160            // высота холста
#define W_COL 2             // ширина одного столбика воды
#define W_N 46              // число столбиков
#define W_X0 4              // левый край воды
const float TILT_SIGN = 1.0f;            // если вода наклоняется "не туда", поставь -1.0f

struct Drop   { float x, y, vx, vy; bool on; };
struct Bubble { float x, y, ph; uint8_t r; bool on; };
struct Foam   { float x; uint8_t life; bool on; };

static float wh[W_N], wv[W_N];     // высота и скорость столбиков
static float wLevel = 40;          // уровень воды в пикселях
static Drop drops[24];
static Bubble bubs[28];
static Foam foams[24];

int wCol(float x) {
  int c = (int)((x - W_X0) / W_COL);
  return constrain(c, 0, W_N - 1);
}

float wSurf(int c) {
  float y = (W_CH - 3) - wLevel - wh[c];
  return constrain(y, 4.0f, (float)(W_CH - 4));
}

void spawnDrop(float x, float y, float vx, float vy) {
  for (auto &d : drops) {
    if (!d.on) { d = {x, y, vx, vy, true}; return; }
  }
}

void spawnBubble(float x, float y, uint8_t r) {
  for (auto &b : bubs) {
    if (!b.on) { b = {x, y, random(0, 628) / 100.0f, r, true}; return; }
  }
}

void spawnFoam(float x) {
  for (auto &f : foams) {
    if (!f.on) { f = {x, (uint8_t)(25 + random(20)), true}; return; }
  }
}

// Волны: пружинки на каждом столбике + передача соседям
void wUpdateWaves(float tilt) {
  const float K = 0.03f, D = 0.04f, S = 0.25f;
  for (int i = 0; i < W_N; i++) {
    float target = -tilt * (i - (W_N - 1) / 2.0f) * 0.9f;
    float acc = -K * (wh[i] - target) - D * wv[i];
    wv[i] += acc;
    wh[i] += wv[i];
  }
  float l[W_N], r[W_N];
  for (int pass = 0; pass < 3; pass++) {
    for (int i = 0; i < W_N; i++) {
      l[i] = (i > 0) ? S * (wh[i] - wh[i - 1]) : 0;
      r[i] = (i < W_N - 1) ? S * (wh[i] - wh[i + 1]) : 0;
    }
    for (int i = 0; i < W_N; i++) {
      if (i > 0) { wv[i - 1] += l[i]; wh[i - 1] += l[i]; }
      if (i < W_N - 1) { wv[i + 1] += r[i]; wh[i + 1] += r[i]; }
    }
  }
}

// Капли, пузырьки, пена
void wUpdateParticles() {
  for (auto &d : drops) {
    if (!d.on) continue;
    d.x += d.vx;
    d.y += d.vy;
    d.vy += 0.35f;
    if (d.x < W_X0 + 1 || d.x > W_CW - W_X0 - 2) d.vx = -d.vx;
    int c = wCol(d.x);
    if (d.y >= wSurf(c)) {
      d.on = false;
      wv[c] += 0.9f;
      if (random(100) < 15) spawnFoam(d.x);
    }
  }
  for (auto &b : bubs) {
    if (!b.on) continue;
    b.y -= 0.5f + b.r * 0.2f;
    b.ph += 0.25f;
    b.x += sinf(b.ph) * 0.35f;
    int c = wCol(b.x);
    if (b.y <= wSurf(c) + b.r) {
      b.on = false;
      wv[c] -= 0.4f;
      spawnFoam(b.x);
    }
  }
  for (auto &f : foams) {
    if (!f.on) continue;
    if (f.life > 0) f.life--;
    if (f.life == 0) f.on = false;
  }
}

void wReset() {
  for (int i = 0; i < W_N; i++) { wh[i] = 0; wv[i] = 0; }
  for (auto &d : drops) d.on = false;
  for (auto &b : bubs) b.on = false;
  for (auto &f : foams) f.on = false;
  wLevel = 40;
}

// ============ Pour Time: бар с гусём и живая вода ============
enum GmState { GM_TITLE, GM_PLAY, GM_RESULT, GM_OVER };
static GmState gmState = GM_TITLE;

// Glass and character canvases align with the reference counter.
// The scene sits 35 px lower than the original art so the counter takes less of the screen;
// the strip below the goose (y 192..239) holds the counter captions.
static const int GM_GX = 197, GM_GY = 107, GM_CW = 62, GM_CH = 84;
static const int GM_MUG_X = 205, GM_MUG_Y = 120, GM_TOP = 130, GM_BOTTOM = 170;
static const unsigned long GM_ROUND_MS = 60000;
static const int GM_MAX_LEVEL = 130;
static const float GM_POUR_PER_FRAME = 2.2f; // В 2.5 раза быстрее прежних 0.875
static const int GM_EX = 71, GM_EY = 83, GM_EW = GM_GX - GM_EX, GM_EH = 108;
static const int GM_TEXT_Y = GM_EY + GM_EH + 1; // First row free for captions.
static_assert(GM_EW >= PourReaction::size && GM_EH >= PourReaction::size,
              "Goose canvas must hold a complete reaction");
static const uint16_t GOOSE_KEY = 0xf81f;  // Transparent pixel in goose art.
enum GooseMood { GOOSE_IDLE, GOOSE_HAPPY, GOOSE_DELIGHTED, GOOSE_SAD, GOOSE_ANGRY,
                 GOOSE_THUMBS_UP, GOOSE_CHEEK_TEAR, GOOSE_OVERFLOW };
static GooseMood gGooseMood = GOOSE_IDLE;
static unsigned long gGooseSince = 0, gGooseFrameAt = 0;
static_assert(TapArt::gripX >= GM_EX && TapArt::gripX + TapArt::gripW <= GM_EX + GM_EW &&
              TapArt::gripY + TapArt::gripH <= GM_EY + GM_EH, "Grip must sit in the goose patch");
static_assert(GM_EX + GM_EW <= GM_GX && GM_EY + GM_EH <= BAR_Y + BAR_H,
              "Goose animation overlaps glass or leaves scene");
static_assert(GM_GX >= 0 && GM_GX + GM_CW <= BAR_W, "Glass outside scene");
static_assert(GM_GY >= BAR_Y && GM_GY + GM_CH <= BAR_Y + BAR_H,
              "Glass outside scene");

static GameCanvas16* gmGlass = nullptr;
static GameCanvas16* gmGoose = nullptr;
static uint16_t gBG, gWater, gDeep, gTop, gBub, gGlassHi;
static int gTarget = 70, gMoney = 0, gBest = 0, gSecs = 60;
static unsigned long gRoundStart = 0, gResultAt = 0, gOverAt = 0;
// Bridge gaps between encoder detents visually, without queuing any liquid.
static unsigned long gLastDialAt = 0;
static bool gDialStreamVisible = false;
static const unsigned long GM_STREAM_GAP_MS = 120;
// The AS5600 reports ±1-2 counts of noise at rest. A turn has to pass a start
// threshold first; once the dial is moving, smaller steps pass for a short while.
static const float GM_DIAL_START = 0.15f, GM_DIAL_STEP = 0.04f; // 1.0 = 128 counts
static const unsigned long GM_DIAL_HOLD_MS = 150;
static float gDialAcc = 0;
static unsigned long gDialMoveAt = 0;
static float gTilt = 0;
static bool gSpillOccurred = false;
static unsigned long gSpillAt = 0;    // When the beer first went over the rim.
static char gResultMessage[24]={};
static float gFoamHeight = 0; // Same vertical units as wLevel.
static int gResultLevel = -1;           // Measured level of the last serve, for the marker.
static int gStreak = 0, gBestStreak = 0, gPerfects = 0;
static int gJarShown = 0;               // Money drawn in the jar; catches up as coins land.
static int gClockFlash = 0;
static float gTapTurn = 0;               // Dial position, 0..1 turn.
static int gTapGrip = 0, gTapCross = 0;  // Tap frames on screen (frame 0 is in barScene).
static bool gmInstant = false;          // Resume from power-off: skip the animations.
static bool gMugInPlace = false;        // The opening already brought the mug in.
static const uint16_t GM_WALL = 0x18e3;
static const int GM_TABLE_Y = 175;      // First row of the counter top.

static float gmFillHeight() { return wLevel + gFoamHeight; }
static bool gmSpilled() { return gmFillHeight() >= GM_MAX_LEVEL - 1; }

static void gmInitColors() {
  gBG = ILI9341_BLACK;
  gWater = tft.color565(135, 135, 135);
  gDeep = tft.color565(91, 91, 91);
  gTop = tft.color565(207, 207, 207);
  gBub = tft.color565(245, 245, 245);

  gGlassHi = tft.color565(245, 229, 207);
}

// Stream flash artwork through small RAM strips: the RAM bitmap overload
// sends contiguous SPI data instead of reading and sending individual pixels.
static void gmRestoreScene(int y, int height) {
  uint16_t strip[BAR_W * 8];
  for (int row=y; row<y+height; row+=8) {
    const int rows=min(8,y+height-row);
    memcpy(strip,barScene+row*BAR_W,BAR_W*rows*sizeof(uint16_t));
    tft.drawRGBBitmap(0,row,strip,BAR_W,rows);
  }
}
static void gmScene() {
  static_assert(BAR_W == 320 && BAR_H == 240 && BAR_Y == 0, "Full LCD background required");
  gmRestoreScene(0,240);
  gTapGrip = gTapCross = 0;  // The scene art shows the tap at rest.
  PourTimeClock::drawLeftFoot(tft);
}

// Water height, target marker and wing use the same 41 cavity rows.
static int gmLevelRow(float level) {
  return constrain((int)lroundf(40 * (1 - level / GM_MAX_LEVEL)), 0, 40);
}
static float gWingLevel = 65;
static int gWingRow = 20;
static unsigned long gWingAt;
static void gmDrawWing(GFXcanvas16 &canvas, int ox, int oy) {
  for (uint32_t i = PourArt::wingOffset[gWingRow]; i < PourArt::wingOffset[gWingRow+1]; ++i) {
    const auto &r = PourArt::wing[i];
    // RGB565 samples from the torso, from outline to feather highlight.
    static constexpr uint16_t colors[] = {0x0000,0x1082,0x2104,0x3186,
      0x4207,0x5289,0x630b,0x7b8d,0x8c0f,0x9c91,0xad13,0xbd94,
      0xce16,0xde98,0xef1a,0xff9c};
    canvas.drawFastHLine(PourArt::wingX+r.x-ox, PourArt::wingY+r.y-oy,
                         r.width, colors[r.shade]);
  }
}
template<size_t N>
static size_t gmReactionIndex(const uint16_t (&starts)[N], unsigned long elapsed) {
  size_t frame = 0;
  while (frame+1 < N && starts[frame+1] <= elapsed) ++frame;
  return frame;
}

static const uint16_t* gmReactionRows(unsigned long elapsed) {
  using namespace PourReaction;
  switch (gGooseMood) {
    case GOOSE_THUMBS_UP:
    case GOOSE_DELIGHTED:  return thumb[0];
    case GOOSE_CHEEK_TEAR: return tear[gmReactionIndex(tearStarts, elapsed)];
    case GOOSE_OVERFLOW:   return spill[gmReactionIndex(spillStarts, elapsed)];
    default:               return nullptr;
  }
}

// While pouring, the goose watches the beer: the pupil follows the surface, a drop of
// sweat runs down as the level nears the line, and it is startled once the pour passes it.
enum GooseExtra : uint8_t { LOOK_CALM, LOOK_SWEAT, LOOK_SHOCK };
struct GooseLook {
  int8_t dx = 0, dy = 0;
  uint8_t extra = LOOK_CALM, phase = 0;
  bool operator!=(const GooseLook &o) const {
    return dx != o.dx || dy != o.dy || extra != o.extra || phase != o.phase;
  }
};
static GooseLook gLook;

static GooseLook gmLookFor(unsigned long now) {
  GooseLook look;
  const float level = gmFillHeight();
  look.dx = 1; // The glass is to the right.
  look.dy = (int8_t)constrain((int)lroundf(2 - 3 * level / GM_MAX_LEVEL), -1, 2);
  if (gmState == GM_PLAY && level > 0) {
    if (level > gTarget + 4) { look.extra = LOOK_SHOCK; look.phase = (now / 70) % 2; }
    else if (level >= gTarget - 10) { look.extra = LOOK_SWEAT; look.phase = (now / 160) % 4; }
  }
  return look;
}

static void gmDrawLook(uint16_t *buffer, bool blink) {
  auto put = [buffer](int x, int y, uint16_t c) {
    if (x >= 0 && x < GM_EW && y >= 0 && y < GM_EH) buffer[y * GM_EW + x] = c;
  };
  static constexpr uint16_t cream = 0xef1a, shine = 0xffff;
  const uint16_t ink = PourArt::body[22 * 108 + 57];
  if (!blink) {
    // Clear the painted pupil, then place a new one inside the eye (x 50..61, y 17..28).
    for (int y = 19; y <= 26; ++y)
      for (int x = 54; x <= 60; ++x)
        if (PourArt::body[y * 108 + x] < 0x8000) put(x, y, cream);
    const bool shocked = gLook.extra == LOOK_SHOCK;
    const int w = shocked ? 2 : 3, h = shocked ? 2 : 4;
    const int px = (shocked ? 57 : 56) + gLook.dx, py = (shocked ? 22 : 21) + gLook.dy;
    for (int y = 0; y < h; ++y)
      for (int x = 0; x < w; ++x) put(px + x, py + y, ink);
  }
  if (gLook.extra == LOOK_SWEAT) {
    // A drop slides down behind the head (empty sprite area at x 30..35).
    static const char *drop[] = {"..X..", "..X..", ".XXX.", "XXXXX", "XXXXX", "XXXXX", ".XXX."};
    const int top = 11 + gLook.phase;
    for (int y = 0; y < 7; ++y)
      for (int x = 0; x < 5; ++x)
        if (drop[y][x] == 'X') put(30 + x, top + y, (x == 1 && (y == 3 || y == 4)) ? shine : cream);
  } else if (gLook.extra == LOOK_SHOCK) {
    // "!" above the head, trembling by one pixel.
    const int x0 = 45 + gLook.phase;
    for (int x = x0; x < x0 + 3; ++x) {
      for (int y = 0; y <= 5; ++y) put(x, y, cream);
      put(x, 7, cream); put(x, 8, cream);
    }
  }
}

// GOOD (and a good shift): the thumbs-up goose with stars twinkling around it.
// OK (GOOSE_HAPPY): the calm goose nods twice with smiling, squinted eyes.
// Both start and end in the same still frame.
static const unsigned long GM_NOD_STEP_MS = 110, GM_STARS_MS = 1000;
static int gmNodOffset(unsigned long elapsed) {
  static const int8_t nod[] = {0, 1, 2, 2, 1, 0, 1, 2, 2, 1, 0};
  const unsigned long step = elapsed / GM_NOD_STEP_MS;
  return step < sizeof(nod) ? nod[step] : 0;
}
static int gmStarPhase(unsigned long elapsed) {
  return elapsed < GM_STARS_MS ? int(elapsed / 100) : 0;
}
// TOO MUCH: glare, scold (shaking, wing up), glare, scold again, then a lasting glare.
static const unsigned long GM_ANGRY_STEPS[] = {260, 560, 760, 1060};
static int gmAngryStep(unsigned long elapsed) {
  int step = 0;
  while (step < 4 && elapsed >= GM_ANGRY_STEPS[step]) ++step;
  return step;
}
static const uint16_t* gmAngryFrame(unsigned long elapsed) {
  if (gGooseMood != GOOSE_ANGRY) return nullptr;
  return PourAngry::frames[gmAngryStep(elapsed) % 2];
}
static int gmAngryShake(unsigned long elapsed) {
  if (gGooseMood != GOOSE_ANGRY || gmAngryStep(elapsed) % 2 == 0) return 0;
  return (elapsed / 45) % 2 ? 1 : -1;
}

// A redraw is due when this changes.
static int gmMoodFrame(unsigned long elapsed) {
  if (gGooseMood == GOOSE_ANGRY) return gmAngryStep(elapsed) * 4 + gmAngryShake(elapsed) + 1;
  if (gGooseMood == GOOSE_HAPPY) return gmNodOffset(elapsed) + 10 * int(elapsed / GM_NOD_STEP_MS > 0);
  if (gGooseMood == GOOSE_THUMBS_UP || gGooseMood == GOOSE_DELIGHTED) return gmStarPhase(elapsed);
  return 0;
}

static void gmDrawStars(uint16_t *buffer, int phase) {
  if (!phase) return;
  // x < 108: the area right of the sprite stays clear of every reaction.
  static const int8_t stars[][3] = {{14, 18, 0}, {98, 10, 3}, {8, 50, 5}, {28, 4, 2}};
  for (const auto &s : stars) {
    const int age = phase - 1 - s[2];
    if (age < 0 || age > 4) continue;
    const int arm = age == 2 ? 3 : (age == 1 || age == 3) ? 2 : 1;
    for (int d = -arm; d <= arm; ++d) {
      const int x = s[0] + d, y = s[1] + d;
      if (x >= 0 && x < GM_EW) buffer[s[1] * GM_EW + x] = 0xffff;
      if (y >= 0 && y < GM_EH) buffer[y * GM_EW + s[0]] = 0xffff;
    }
  }
}

static void gmDrawHappyEyes(uint16_t *buffer, int dy) {
  const uint16_t ink = PourArt::body[22 * 108 + 57];
  for (int y = 17; y <= 28; ++y)
    for (int x = 50; x <= 61; ++x) {
      const float ex = x - 55.5f, ey = y - 22.5f;
      if (ex * ex + ey * ey < 27) buffer[(y + dy) * GM_EW + x] = 0xef1a;
    }
  for (int x = 53; x <= 58; ++x) buffer[(21 + dy) * GM_EW + x] = ink;
  buffer[(22 + dy) * GM_EW + 52] = buffer[(22 + dy) * GM_EW + 59] = ink;
  buffer[(23 + dy) * GM_EW + 51] = buffer[(23 + dy) * GM_EW + 60] = ink;
}

// The tap follows the dial: the knurled grip rolls and the cross handle on the valve
// turns with the magnet's absolute angle, one dial turn = one turn of both.
static int gmTapGripFrame() {
  return int(gTapTurn * TapArt::gripGrooves * TapArt::gripFrames) % TapArt::gripFrames;
}
static int gmTapCrossFrame() {
  return int(gTapTurn * 4 * TapArt::crossFrames) % TapArt::crossFrames;
}

static void gmDrawGoose(unsigned long elapsed) {
  uint16_t *buffer = gmGoose->getBuffer();
  const uint16_t *reaction = gmReactionRows(elapsed);
  const bool blink = gGooseMood == GOOSE_IDLE && elapsed % 3200 >= 3070;
  const int nod = gGooseMood == GOOSE_HAPPY ? gmNodOffset(elapsed) : 0;
  const uint16_t *angry = gmAngryFrame(elapsed);
  const int shake = gmAngryShake(elapsed);
  static const int neckCut = 40; // Rows above this (the head) move down while nodding.
  for (int y=0; y<GM_EH; ++y) {
    uint16_t *line = buffer+y*GM_EW;
    memcpy(line, barScene+(GM_EY-BAR_Y+y)*BAR_W+GM_EX, GM_EW*sizeof(*line));
    // The grip sits behind the goose's patch: the turned frame goes in first.
    const int gy = GM_EY + y - TapArt::gripY;
    if (gTapGrip && gy >= 0 && gy < TapArt::gripH)
      for (int x = 0; x < TapArt::gripW; ++x)
        line[TapArt::gripX - GM_EX + x] = pgm_read_word(TapArt::grip[gTapGrip] + gy * TapArt::gripW + x);
    if (y>=PourReaction::size) continue;
    const int width=PourReaction::size;
    // SAD has no art yet: it shows the calm goose.
    const int sy = y < neckCut + nod ? y - nod : y;
    if (sy < 0) continue;
    const uint16_t *src = reaction ? PourReaction::pixels[reaction[y]]
                        : angry ? angry + y*width : PourArt::body+sy*width;
    for (int x=0; x<width; ++x) {
      uint16_t pixel=src[x];
      if (blink && x>=48 && x<=61 && y>=16 && y<=29)
        pixel=(y==23 && x>=50 && x<=60) ? gBG : 0xef3b;
      if (pixel!=GOOSE_KEY && x+shake>=0 && x+shake<GM_EW) line[x+shake]=pixel;
    }
  }
  if (gGooseMood == GOOSE_IDLE) gmDrawLook(buffer, blink);
  if (gGooseMood == GOOSE_HAPPY) gmDrawHappyEyes(buffer, nod);
  gmDrawStars(buffer, gmStarPhase(elapsed) * (gGooseMood == GOOSE_THUMBS_UP || gGooseMood == GOOSE_DELIGHTED));
  // The pointing wing belongs to the calm goose waiting for its drink.
  if (!reaction && !angry && gGooseMood != GOOSE_HAPPY) gmDrawWing(*gmGoose, GM_EX, GM_EY);
  tft.drawRGBBitmap(GM_EX,GM_EY,buffer,GM_EW,GM_EH);
}

static void gmSetGooseMood(GooseMood mood) {
  gGooseMood = mood;
  gLook = gmLookFor(millis());
  gGooseSince = gGooseFrameAt = gWingAt = millis();
  gmDrawGoose(0);
}

static void gmAnimateGoose(unsigned long now) {
  if (gGooseMood!=GOOSE_IDLE) {
    const unsigned long elapsed=now-gGooseSince;
    const unsigned long before=gGooseFrameAt-gGooseSince;
    if (gmReactionRows(elapsed)!=gmReactionRows(before) ||
        gmMoodFrame(elapsed)!=gmMoodFrame(before)) {
      // OK: the second "uh-huh" lands on the first nod.
      if (gGooseMood==GOOSE_HAPPY && before<GM_NOD_STEP_MS*2 && elapsed>=GM_NOD_STEP_MS*2)
        gameTone(BUZZER, 659, 70);
      // Each scolding starts with a low honk.
      if (gGooseMood==GOOSE_ANGRY && gmAngryStep(elapsed)%2==1 && gmAngryStep(before)!=gmAngryStep(elapsed))
        gameTone(BUZZER, gmAngryStep(elapsed)==1 ? 196 : 175, 140);
      gGooseFrameAt=now;
      gmDrawGoose(elapsed);
    }
    return;
  }
  const unsigned long dt = now - gWingAt;
  gWingAt = now;
  gWingLevel += (gTarget-gWingLevel)*(1-expf(-0.012f*dt));
  const int row = gmLevelRow(gWingLevel);
  const bool wasBlink = (gGooseFrameAt-gGooseSince)%3200 >= 3070;
  const bool blink = (now-gGooseSince)%3200 >= 3070;
  const GooseLook look = gmLookFor(now);
  if (row != gWingRow || wasBlink != blink || look != gLook) {
    gWingRow = row;
    gLook = look;
    gGooseFrameAt = now;
    gmDrawGoose(now - gGooseSince);
  }
}

// Read the dial and redraw whatever part of the tap moved. extraTurn turns the tap
// without a dial (the host's pour button).
static void gmTurnTap(float extraTurn = 0) {
#ifdef REAL_P4
  gTapTurn = Hardware::snapshot().angle / 4096.0f;
#endif
  gTapTurn += extraTurn;
  gTapTurn -= floorf(gTapTurn);
  const int cross = gmTapCrossFrame();
  if (cross != gTapCross) {
    gTapCross = cross;
    uint16_t line[TapArt::crossW];
    for (int y = 0; y < TapArt::crossH; ++y) {
      for (int x = 0; x < TapArt::crossW; ++x)
        line[x] = pgm_read_word(TapArt::cross[cross] + y * TapArt::crossW + x);
      tft.drawRGBBitmap(TapArt::crossX, TapArt::crossY + y, line, TapArt::crossW, 1);
    }
  }
  const int grip = gmTapGripFrame();
  if (grip != gTapGrip) {
    gTapGrip = grip;
    gmDrawGoose(gGooseFrameAt - gGooseSince);  // The grip lives inside the goose's patch.
  }
}

static void gmCounterText(const char* text, int y, uint8_t size = 1) {
  tft.setTextSize(size);
  tft.setTextColor(gBG);
  tft.setCursor((BAR_W - (int)strlen(text) * 6 * size) / 2, y);
  tft.print(text);
}

// Coin art shared by the jar and the coins flying into it: cream face, light rim,
// black outline so it reads on the dark wall and on other coins.
static const int GM_COIN_W = 8, GM_COIN_H = 6;
static const char *const GM_COIN[GM_COIN_H] = {"..####..", ".#eeee#.", "#ehhhhe#", "#esssse#", ".#eeee#.", "..####.."};
static uint16_t gmCoinColor(char c, int x) {
  return c == '#' ? 0x0000 : c == 'e' ? JarArt::rim : c == 's' ? 0xce16 : (x == 3 ? 0xffff : 0xef1a);
}

// The tip jar starts empty. Coins pile up in its mouth with the first tips, then
// banknotes appear: one from $5, two from $15, three from $25.
static void gmDrawJar(int money) {
  using namespace JarArt;
  static constexpr int jx = 18, jy = 120, jw = 45, jh = 30;   // Area above the front rim.
  static constexpr int mouthY = 148;                          // Contents stay above this row.
  uint16_t area[jw * jh];
  for (int y = 0; y < jh; ++y)
    memcpy(area + y * jw, barScene + (jy + y) * BAR_W + jx, jw * sizeof(uint16_t));
  auto put = [&](int x, int y, uint16_t c) {
    if (x >= jx && x < jx + jw && y >= jy && y <= mouthY && y < jy + jh) area[(y - jy) * jw + x - jx] = c;
  };
  const int notes = money >= 25 ? 3 : money >= 15 ? 2 : money >= 5 ? 1 : 0;
  // Notes behind the coins: the original one leaning left, a mirrored one leaning
  // right, and a third standing a little higher in the middle.
  static const int8_t place[3][3] = {{0, 0, 0}, {14, 0, 1}, {6, -3, 0}};
  for (int n = notes - 1; n >= 0; --n)
    for (int y = 0; y < noteH; ++y)
      for (int x = 0; x < noteW; ++x) {
        const int sx = place[n][2] ? noteW - 1 - x : x;
        const uint16_t c = pgm_read_word(note + y * noteW + sx);
        if (c != key) put(noteX + place[n][0] + x, noteY + place[n][1] + y, c);
      }
  const int coins = money <= 0 ? 0 : min(6, 1 + money / 3);
  // A mound of cream coins rising out of the mouth, each with a black outline so it
  // stands out against both the dark mouth and the other coins.
  static const int16_t pile[6][2] = {{33, 144}, {43, 144}, {38, 145}, {35, 141}, {41, 141}, {38, 138}};
  for (int k = 0; k < coins; ++k)
    for (int y = 0; y < GM_COIN_H; ++y)
      for (int x = 0; x < GM_COIN_W; ++x)
        if (GM_COIN[y][x] != '.') put(pile[k][0] + x, pile[k][1] + y, gmCoinColor(GM_COIN[y][x], x));
  tft.drawRGBBitmap(jx, jy, area, jw, jh);
}

static void gmDrawClock() {
  // The last ten seconds blink: face and digits swap every half second.
  if (gClockFlash)
    PourTimeClock::draw(tft, gSecs, PourTimeClock::FaceX, PourTimeClock::FaceY,
                        PourTimeClock::DigitColor, PourTimeClock::FaceBackground);
  else
    PourTimeClock::draw(tft, gSecs);
}

static void gmHud() {
  gmDrawJar(gJarShown);
  gmDrawClock();
  tft.fillRect(32, 156, 18, 12, gGlassHi);
  tft.setTextSize(1); tft.setTextColor(gBG, gGlassHi);
  tft.setCursor(33, 158); tft.print(gJarShown);
}

// Text in the dark band above the scene (streaks, best score, new record).
static void gmBandText(const char *text) {
  gmRestoreScene(8, 20);
  if (!text) return;
  const int x = (BAR_W - (int)strlen(text) * 12) / 2;
  tft.setTextSize(2);
  tft.setTextColor(ILI9341_BLACK); tft.setCursor(x + 1, 11); tft.print(text);
  tft.setTextColor(gGlassHi);      tft.setCursor(x, 10);     tft.print(text);
}

// Paid tips fly from the goose into the jar one coin at a time; the jar fills as
// each lands. Each frame erases the coins (restoring what was under them) before
// the goose and glass redraw, and draws them again afterwards.
static const unsigned long GM_COIN_MS = 420, GM_COIN_GAP = 110;
static int gCoinCount = 0, gCoinLanded = 0;
static unsigned long gCoinStart = 0;
static int gCoinX[3], gCoinY[3];
static bool gCoinOn[3];
static uint16_t gCoinUnder[3][GM_COIN_W * GM_COIN_H];

static void gmCoinsErase() {
  for (int i = gCoinCount - 1; i >= 0; --i)
    if (gCoinOn[i]) {
      tft.drawRGBBitmap(gCoinX[i], gCoinY[i], gCoinUnder[i], GM_COIN_W, GM_COIN_H);
      gCoinOn[i] = false;
    }
}

static void gmCoinsFinish() {
  gmCoinsErase();
  gCoinCount = gCoinLanded = 0;
  if (gJarShown != gMoney) { gJarShown = gMoney; gmHud(); }
}

static void gmCoinsDraw(unsigned long now) {
  if (!gCoinCount) return;
#if defined(REAL_P4) || !defined(ARDUINO_ARCH_ESP32)
  const long since = (long)(now - gCoinStart);
  while (gCoinLanded < gCoinCount && since - (long)(gCoinLanded * GM_COIN_GAP) >= (long)GM_COIN_MS) {
    ++gCoinLanded;
    gameTone(BUZZER, 1568 + 220 * gCoinLanded, 30);
    if (gCoinLanded == gCoinCount) { gJarShown = gMoney; gmHud(); }
  }
  const uint16_t *screen = tft.getBuffer();
  for (int i = gCoinLanded; i < gCoinCount; ++i) {
    const long t = since - (long)(i * GM_COIN_GAP);
    if (t < 0) continue;
    const float p = float(t) / GM_COIN_MS;
    const int x = lroundf(146 + (37 - 146) * p);
    const int y = lroundf(104 + (141 - 104) * p - 46 * sinf(PI * p));
    gCoinX[i] = x; gCoinY[i] = y; gCoinOn[i] = true;
    for (int yy = 0; yy < GM_COIN_H; ++yy)
      memcpy(gCoinUnder[i] + yy * GM_COIN_W, screen + (y + yy) * BAR_W + x, GM_COIN_W * sizeof(uint16_t));
    for (int yy = 0; yy < GM_COIN_H; ++yy)
      for (int xx = 0; xx < GM_COIN_W; ++xx)
        if (GM_COIN[yy][xx] != '.') tft.drawPixel(x + xx, y + yy, gmCoinColor(GM_COIN[yy][xx], xx));
  }
#else
  gmCoinsFinish();
  (void)now;
#endif
}

// The tip jar is part of the scene art. To move it, the jar (with its coins, notes and
// counter) is cut out of the screen: inside its columns, everything that is not bare
// wall above the counter, plus the dark shadow under it. The counter top behind it
// repeats every 20 px, so a copy from 40 px to the right fills the hole.
static const int GM_JR_W = 70, GM_JR_Y = 118, GM_JR_H = GM_TABLE_Y + 5 - GM_JR_Y;
static const int GM_JAR_X0 = 22, GM_JAR_X1 = 60;

#if defined(REAL_P4) || !defined(ARDUINO_ARCH_ESP32)
static uint16_t gJarCut[GM_JR_W * GM_JR_H];
static int8_t gJarShadow[2][GM_JR_Y + GM_JR_H - GM_TABLE_Y];

static void gmJarPrepare() {
  static bool ready = false;
  if (ready) return;
  ready = true;
  for (int y = GM_TABLE_Y; y < GM_JR_Y + GM_JR_H; ++y) {
    int lo = 127, hi = -1;
    for (int x = GM_JAR_X0; x <= GM_JAR_X1; ++x)
      if (barScene[y * BAR_W + x] == GM_WALL) { lo = min(lo, x); hi = max(hi, x); }
    gJarShadow[0][y - GM_TABLE_Y] = hi < 0 ? 127 : lo - 1;
    gJarShadow[1][y - GM_TABLE_Y] = hi < 0 ? -1 : hi + 1;
  }
}
static bool gmJarShadowAt(int x, int y) {
  return y >= GM_TABLE_Y && x >= gJarShadow[0][y - GM_TABLE_Y] && x <= gJarShadow[1][y - GM_TABLE_Y];
}
static uint16_t gmJarBare(int x, int y) {
  if (x < GM_JAR_X0 || x > GM_JAR_X1) return barScene[y * BAR_W + x];
  return y < GM_TABLE_Y ? GM_WALL : barScene[y * BAR_W + x + 40];
}
static bool gmJarOwns(int x, int y, uint16_t c) {
  if (x < GM_JAR_X0 || x > GM_JAR_X1) return false;
  return y < GM_TABLE_Y ? c != GM_WALL : gmJarShadowAt(x, y);
}
// Copy the jar as it is on screen now.
static void gmJarCapture() {
  gmJarPrepare();
  const uint16_t *screen = tft.getBuffer();
  for (int y = 0; y < GM_JR_H; ++y)
    memcpy(gJarCut + y * GM_JR_W, screen + (GM_JR_Y + y) * BAR_W, GM_JR_W * sizeof(uint16_t));
}
// Draw the cut-out jar moved by (dx, dy). When lifted, the shadow stays on the counter.
// present = false draws the counter without any jar.
static void gmJarAt(int dx, int dy, bool present = true) {
  uint16_t line[GM_JR_W];
  for (int y = GM_JR_Y; y < GM_JR_Y + GM_JR_H; ++y) {
    for (int x = 0; x < GM_JR_W; ++x) {
      uint16_t c = dy && gmJarShadowAt(x, y) ? GM_WALL : gmJarBare(x, y);
      const int sx = x - dx, sy = y - dy;
      if (present && sx >= 0 && sx < GM_JR_W && sy >= GM_JR_Y && sy < GM_JR_Y + GM_JR_H) {
        const uint16_t j = gJarCut[(sy - GM_JR_Y) * GM_JR_W + sx];
        if (gmJarOwns(sx, sy, j)) c = j;
      }
      line[x] = c;
    }
    tft.drawRGBBitmap(0, y, line, GM_JR_W, 1);
  }
}
#endif

// Title: the counter waits without a jar.
static void gmJarHide() {
#if defined(REAL_P4) || !defined(ARDUINO_ARCH_ESP32)
  gmJarPrepare();
  gmJarAt(0, 0, false);
#endif
}

// Shift start: an empty jar slides in from the left and settles with a little rock.
static void gmJarSlideIn() {
  gmHud();
#if defined(REAL_P4) || !defined(ARDUINO_ARCH_ESP32)
  if (gmInstant) return;
  // The title hid the jar: put the scene's jar back, fill it, cut it out.
  for (int y = GM_JR_Y; y < GM_JR_Y + GM_JR_H; ++y)
    tft.drawRGBBitmap(0, y, barScene + y * BAR_W, GM_JR_W, 1);
  gmHud();
  gmJarCapture();
  gmJarAt(-64, 0);
  const unsigned long start = millis(), ms = 360;
  while (true) {
    const unsigned long now = millis();
    const float p = min(1.0f, float(now - start) / ms);
    // Ease out with a small overshoot past its place, then back.
    const float q = 1 - p;
    const float e = 1 - q * q * q - 0.12f * sinf(PI * p) * q * 4;
    gmJarAt(int(lroundf(-64 * (1 - e))), 0);
    gmAnimateGoose(now);
    if (p >= 1) break;
    delay(20);
  }
  gmJarAt(0, 0);
  gameTone(BUZZER, 1319, 25);
  gRoundStart += millis() - start;
#endif
}

// Hops of the jar (with its coins jingling): end of shift, and a shake for a record.
static void gmJarHop(int height, unsigned long ms, unsigned hz) {
#if defined(REAL_P4) || !defined(ARDUINO_ARCH_ESP32)
  const unsigned long start = millis();
  while (true) {
    const float p = min(1.0f, float(millis() - start) / ms);
    gmJarAt(0, -int(lroundf(height * sinf(PI * p))));
    if (p >= 1) break;
    delay(20);
  }
  gameTone(BUZZER, hz, 30);
  delay(40);
  gameTone(BUZZER, hz * 5 / 4, 25);
#else
  (void)height; (void)ms; (void)hz;
#endif
}

// Preserve the 100x160 simulation coordinates; scale only the rendering.
static int gmWaterY(float modelY) {
  return GM_TOP + gmLevelRow(W_CH-3-modelY);
}
static bool gmInside(int x,int y) {
  if (y<GM_TOP || y>GM_BOTTOM) return false;
  int row=y-GM_TOP;
  return x>=GM_MUG_X+PourArt::left[row] && x<=GM_MUG_X+PourArt::right[row];
}
static void gmParticle(int x,int y,uint16_t c) {
  if (gmInside(x,y)) gmGlass->getBuffer()[(y-GM_GY)*GM_CW+x-GM_GX] = c;
}
static int gmWaterX(float x) { return GM_MUG_X+6+lroundf(x*29/(W_CW-1)); }

// Overflow: foam heaps over the rim, beer runs down the outside of the mug and pools
// on the counter. It grows with the time since the spill.
static const uint16_t GM_SPILL_PUDDLE = 0x8410;
static unsigned long gmSpillAge() {
  if (!gSpillOccurred && !gmSpilled()) return 0;
  return gSpillAt ? millis() - gSpillAt + 1 : 1;
}
static void gmSpillPixel(int x, int y, uint16_t c) {
  if (x >= GM_GX && x < GM_GX + GM_CW && y >= GM_GY && y < GM_GY + GM_CH)
    gmGlass->getBuffer()[(y - GM_GY) * GM_CW + x - GM_GX] = c;
}
// Under the mug: the puddle spreads out to both sides of the base.
static void gmDrawPuddle(unsigned long age) {
  if (!age) return;
  const int spread = min(9, 2 + (int)(age / 120));
  for (int y = 180; y <= 184; ++y) {
    const int inset = abs(y - 182);   // Lens shape.
    for (int x = 205 - spread + inset; x <= 246 + spread - inset; ++x)
      gmSpillPixel(x, y, y == 180 ? gTop : y == 184 ? gDeep : gWater);
  }
}
// Over the mug: a cloud of foam on the rim with tongues hanging over the front, and
// beer running down both walls to the counter. Shapes go into a mask first, so the
// whole spill gets one dark outline and reads on the glass and on the wall.
static void gmDrawOverflow(unsigned long age) {
  if (!age) return;
  static uint8_t mask[GM_CW * GM_CH];   // 0 empty, 1 foam, 2 beer.
  memset(mask, 0, sizeof(mask));
  auto put = [](int x, int y, uint8_t v) {
    if (x >= GM_GX && x < GM_GX + GM_CW && y >= GM_GY && y < GM_GY + GM_CH) {
      uint8_t &m = mask[(y - GM_GY) * GM_CW + x - GM_GX];
      if (v > m || v == 1) m = v;
    }
  };
  // Cloud: round lumps along the rim that swell a little as the foam keeps coming.
  const float swell = min(1.0f, age / 400.0f);
  static const int16_t lumps[][3] = {{203, 126, 4}, {247, 127, 4}, {207, 123, 4}, {214, 120, 5}, {222, 119, 5}, {230, 120, 5}, {238, 121, 5}, {244, 124, 4}};
  const int bob = (age / 160) % 2;
  for (const auto &l : lumps) {
    const float r = l[2] * (0.6f + 0.4f * swell);
    const int cy = l[1] + 4 - (int)(4 * swell) + ((l[0] / 8 + bob) % 2);
    for (int y = cy - (int)r; y <= cy + (int)r; ++y)
      for (int x = l[0] - (int)r; x <= l[0] + (int)r; ++x)
        if ((x - l[0]) * (x - l[0]) + (y - cy) * (y - cy) <= r * r) put(x, y, 1);
  }
  for (int y = 124; y <= 130; ++y)
    for (int x = 205; x <= 246; ++x) put(x, y, 1);
  // Tongues of foam over the front and beer down the walls: x, width, delay, longest.
  static const int16_t runs[][5] = {
    {202, 5, 0, 47, 2}, {242, 5, 90, 42, 2},                       // Beer down the walls.
    {209, 5, 40, 9, 1}, {219, 4, 180, 5, 1}, {227, 6, 70, 13, 1}, {237, 4, 240, 7, 1}};  // Foam.
  for (const auto &r : runs) {
    if ((long)age < r[2]) continue;
    const int len = min((int)r[3], (int)((age - r[2]) / (r[4] == 2 ? 16 : 45)));
    const int bottom = 130 + len;
    for (int y = 128; y <= bottom + 1; ++y) {
      // Narrow neck, round drop at the end.
      const int w = y >= bottom ? r[1] : max(2, r[1] - 1);
      const int x0 = r[0] + (r[1] - w) / 2 - (y == bottom ? 0 : 0);
      for (int x = x0; x < x0 + w; ++x)
        if (!(y == bottom + 1 && (x == x0 || x == x0 + w - 1))) put(x, y, y < 133 ? 1 : (uint8_t)r[4]);
    }
  }
  uint16_t *buf = gmGlass->getBuffer();
  const int sparkle = age / 120;
  for (int y = 1; y < GM_CH - 1; ++y)
    for (int x = 1; x < GM_CW - 1; ++x) {
      const uint8_t m = mask[y * GM_CW + x];
      if (!m) continue;
      const bool edge = !mask[y * GM_CW + x - 1] || !mask[y * GM_CW + x + 1] ||
                        !mask[(y - 1) * GM_CW + x] || !mask[(y + 1) * GM_CW + x];
      uint16_t c;
      if (edge) c = 0x0000;
      else if (m == 1) c = ((x * 3 + y * 7 + sparkle) % 17 == 0) ? gTop : (mask[(y + 2 < GM_CH ? y + 2 : y) * GM_CW + x] ? gBub : gTop);
      else c = !mask[y * GM_CW + x - 2] ? gTop : gWater;
      buf[y * GM_CW + x] = c;
    }
}

static void gmDrawGlass(bool streaming, int sx, bool blit = true) {
  uint16_t *buffer=gmGlass->getBuffer();
  for (int y=0; y<GM_CH; ++y)
    memcpy(buffer+y*GM_CW,barScene+(GM_GY-BAR_Y+y)*BAR_W+GM_GX,GM_CW*sizeof(uint16_t));
  if (wLevel>0) {
    for (int x=GM_MUG_X+6; x<=GM_MUG_X+35; ++x) {
      const float surface=wSurf(wCol((x-GM_MUG_X-6)*(W_CW-1)/29));
      const int top=gmWaterY(surface);
      const int foamTop=gmWaterY(surface-gFoamHeight);
      for (int y=foamTop; y<top; ++y) {
        const bool bubble=(x*3+y*7)%19==0;
        gmParticle(x,y,(bubble || y==top-1) ? gTop : gBub);
      }
      for (int y=top; y<=GM_BOTTOM; ++y)
        gmParticle(x,y,y==top ? gTop : y>GM_BOTTOM-5 ? gDeep : gWater);
    }
  }
  if (streaming) {
    for (int x=226; x<=227; ++x)
      for (int y=GM_GY; y<=gmWaterY(wSurf(wCol(sx))-gFoamHeight); ++y)
        if (y<GM_TOP || gmInside(x,y))
          gmGlass->drawPixel(x-GM_GX,y-GM_GY,x==226 ? gTop : gBub);
  }
  for (auto &b:bubs) if (b.on && b.y>wSurf(wCol(b.x)))
    gmParticle(gmWaterX(b.x),gmWaterY(b.y),gBub);
  for (auto &d:drops) if (d.on) gmParticle(gmWaterX(d.x),gmWaterY(d.y),gTop);
  for (auto &f:foams) if (f.on) gmParticle(gmWaterX(f.x),gmWaterY(wSurf(wCol(f.x))),gBub);
  static_assert(GM_CW == 62 && GM_MUG_X >= GM_GX && GM_MUG_Y >= GM_GY &&
                GM_MUG_X+52 <= GM_GX+GM_CW && GM_MUG_Y+64 <= GM_GY+GM_CH,
                "Mug runs require an unclipped, unrotated canvas");
  const unsigned long spillAge = gmSpillAge();
  gmDrawPuddle(spillAge);
  const int mugOrigin=(GM_MUG_Y-GM_GY)*GM_CW+GM_MUG_X-GM_GX;
  for (const auto &run : MugRuns::runs)
    memcpy(buffer+mugOrigin+run.destination, PourArt::mug+run.source,
           run.width*sizeof(uint16_t));
  const int row=gmLevelRow(gTarget);
  const int right=GM_MUG_X+PourArt::right[row]-1;
  for (int x=GM_MUG_X+PourArt::left[row]+1; x<=right; x+=5) {
    gmGlass->drawFastHLine(x-GM_GX,GM_TOP+row-GM_GY,min(3,right-x+1),ILI9341_WHITE);
    if (row < GM_BOTTOM-GM_TOP)
      for (int k=0; k<3 && x+k<=right; ++k) gmParticle(x+k,GM_TOP+row+1,gBG);
  }
  gmDrawOverflow(spillAge);
  if (gmState == GM_RESULT && gResultLevel >= 0) {
    // Where the pour was measured: a solid black line and a pointer left of the mug.
    const int mr = gmLevelRow(min(gResultLevel, GM_MAX_LEVEL));
    const int my = GM_TOP + mr;
    for (int x = GM_MUG_X + PourArt::left[mr] + 1; x < GM_MUG_X + PourArt::right[mr]; ++x)
      gmParticle(x, my, gBG);
    for (int k = 0; k < 3; ++k)
      gmGlass->drawFastVLine(GM_MUG_X - 6 + k - GM_GX, my - (2 - k) - GM_GY, 1 + 2 * (2 - k), gGlassHi);
  }
  if (blit) tft.drawRGBBitmap(GM_GX,GM_GY,buffer,GM_CW,GM_CH);
}

// Customer change. The served mug slides down the counter towards the guest, then a
// fresh one drops in under the tap from above. On the way down from the top it passes
// behind the tap and anything else on the wall. The round clock waits meanwhile.
static const unsigned long GM_MUG_OUT_MS = 280, GM_MUG_GAP_MS = 80, GM_MUG_IN_MS = 260, GM_MUG_BOUNCE_MS = 100;

#if defined(REAL_P4) || !defined(ARDUINO_ARCH_ESP32)
// back: what the mug columns look like without a mug; the mug itself is whatever in the
// glass canvas differs from the bare scene.
static void gmMugFrame(const uint16_t *back, int dy) {
  const uint16_t *mug = gmGlass->getBuffer();
  uint16_t line[GM_CW];
  for (int y = 0; y < 240; ++y) {
    memcpy(line, back + y * GM_CW, sizeof(line));
    const int sy = y - GM_GY - dy;
    if (sy >= 0 && sy < GM_CH) {
      const uint16_t *bare = barScene + (GM_GY + sy) * BAR_W + GM_GX;
      for (int x = 0; x < GM_CW; ++x) {
        const uint16_t c = mug[sy * GM_CW + x];
        if (c == bare[x]) continue;
        if (y < GM_TABLE_Y && line[x] != GM_WALL) continue;  // Behind the tap.
        line[x] = c;
      }
    }
    tft.drawRGBBitmap(GM_GX, y, line, GM_CW, 1);
  }
}
#endif

// Runs one animation phase: shape(p) gives the mug offset for p in 0..1.
template <typename Shape>
static void gmMugMove(const uint16_t *back, unsigned long ms, Shape shape) {
#if defined(REAL_P4) || !defined(ARDUINO_ARCH_ESP32)
  const unsigned long start = millis();
  while (true) {
    const unsigned long now = millis();
    const float p = min(1.0f, float(now - start) / ms);
    gmAnimateGoose(now);
    gmMugFrame(back, shape(p));
    if (p >= 1) break;
    delay(20);
  }
#else
  (void)back; (void)ms; (void)shape;
#endif
}

// serveOld: slide the current mug away first. fresh() resets the drink for the next
// customer; the new mug is drawn from that state.
template <typename Fresh>
static void gmSwapMug(bool serveOld, Fresh fresh) {
#if defined(REAL_P4) || !defined(ARDUINO_ARCH_ESP32)
  uint16_t *back = gmInstant || gMugInPlace ? nullptr : new (std::nothrow) uint16_t[GM_CW * 240];
  if (back) {
    const unsigned long started = millis();
    const uint16_t *screen = tft.getBuffer();
    for (int y = 0; y < 240; ++y) {
      const bool glass = y >= GM_GY && y < GM_GY + GM_CH;
      memcpy(back + y * GM_CW, (glass ? barScene : screen) + y * BAR_W + GM_GX, GM_CW * sizeof(uint16_t));
    }
    if (serveOld) {
      gameTone(BUZZER, 260, 50);
      gmMugMove(back, GM_MUG_OUT_MS, [](float p) { return int(lroundf(135 * p * p)); });
    } else {
      gmMugFrame(back, 240);   // Off screen: just the bare counter.
    }
    fresh();
    gmDrawGlass(false, 0, false);
    gmMugMove(back, GM_MUG_GAP_MS, [](float) { return 240; });
    gmMugMove(back, GM_MUG_IN_MS, [](float p) { return int(lroundf(-(GM_GY + GM_CH) * (1 - p * p))); });
    gameTone(BUZZER, 1760, 25);
    gmMugMove(back, GM_MUG_BOUNCE_MS, [](float p) { return int(lroundf(-4 * sinf(PI * p))); });
    gameTone(BUZZER, 2349, 15);
    delete[] back;
    const unsigned long spent = millis() - started;
    gRoundStart += spent; gWingAt = millis();
    gmDrawGlass(false, 0);
    return;
  }
#endif
  (void)serveOld;
  fresh();
  gmDrawGlass(false, 0);
}

static void gmStep(float flow, int sx) {
  // Each unit of foam contains a quarter unit of drink. As bubbles pop,
  // liquid rises slightly while the top of the head falls.
  // A thick head while pouring: about half of what rises is foam. It barely settles while
  // beer keeps coming, then melts away over a few seconds once the pour stops.
  const float collapsed=min(gFoamHeight, flow > 0 ? 0.004f + 0.002f*gFoamHeight
                                                  : 0.015f + 0.008f*gFoamHeight);
  gFoamHeight-=collapsed;
  wLevel+=collapsed*0.25f;
  if (flow>0) {
    const float poured=GM_POUR_PER_FRAME*flow;
    const float newFoam=poured*(0.8f+0.4f*min(flow,1.0f));
    wLevel+=poured-0.25f*newFoam;
    gFoamHeight+=newFoam;
    int c = wCol(sx);
    wv[c] -= 1.2f*flow;
    if (c > 0) wv[c - 1] -= 0.6f;
    if (c < W_N - 1) wv[c + 1] -= 0.6f;
    if (random(100) < 70)
      spawnDrop(sx, wSurf(c) - 2, random(-15, 16) / 10.0f, -random(20, 45) / 10.0f);
    if (random(100) < 15)
      spawnBubble(sx + random(-3, 4), wSurf(c) + 6, 1 + random(2));
  }
  if (wLevel > 25 && random(100) < 6)
    spawnBubble(random(8, W_CW - 8), W_CH - 8, 1 + random(2));
  // Overflow waits for BTN3 too. Remember the spill and discard excess
  // liquid instead of letting the simulated volume grow without bounds.
  if (gmSpilled() && !gSpillOccurred) { gSpillOccurred = true; gSpillAt = millis(); }
  const float total=gmFillHeight();
  if (total > GM_MAX_LEVEL) {
    const float keep=GM_MAX_LEVEL/total;
    wLevel*=keep;
    gFoamHeight*=keep;
  }
  wUpdateWaves(gTilt);
  wUpdateParticles();
}

static void gmReadTilt() {
  if (!mpuOk) return;
  sensors_event_t a, g, t;
  readMpu(&a, &g, &t);
  const float tt = constrain(a.acceleration.x / 9.8f, -1.0f, 1.0f) * TILT_SIGN;
  gTilt = gTilt * 0.7f + tt * 0.3f;
}

// Dial movement for this frame with the sensor noise filtered out.
static float gmDial(unsigned long now) {
#ifdef REAL_P4
  gDialAcc += Hardware::dialDelta();
  const bool moving = now - gDialMoveAt < GM_DIAL_HOLD_MS;
  if (fabsf(gDialAcc) < (moving ? GM_DIAL_STEP : GM_DIAL_START)) {
    if (!moving) gDialAcc *= 0.9f; // Noise never adds up to a turn.
    return 0;
  }
  const float d = gDialAcc;
  gDialAcc = 0;
  gDialMoveAt = now;
  return d;
#else
  return encDelta();
#endif
}

static void gmDialReset() {
#ifdef REAL_P4
  Hardware::dialDelta();
#endif
  gDialAcc = 0;
  gDialMoveAt = 0;
}

static void gmNewCustomer(bool serveOld = false) {
  gmCoinsFinish();
  // Clear the previous customer's result using the original wood grain.
  gmRestoreScene(194,18);
  gmSetGooseMood(GOOSE_IDLE);
  gmSwapMug(serveOld, [] {
    gResultLevel = -1;
    gDialStreamVisible = false;
    gmDialReset();
    gTarget = random(30, 121);
    gFoamHeight = 0;
    gSpillOccurred = false;
    gSpillAt = 0;
    wReset();
    wLevel = 0;
  });
}

// ---- Opening: a mug slides down the counter.
// An empty mug comes sliding in from the right, slows down and rocks to a stop under the
// tap; the tap turns by itself, one drop falls in with a "plink" and the tap turns back.
// The goose watches from behind the counter. A or B skips it.
static const int GM_SLIDE_W = BAR_W - GM_GX;             // Glass canvas to the right edge.
static const int GM_SLIDE_FROM = BAR_W - GM_MUG_X + 4;   // Mug offset that hides it.
static const int GM_DROP_X = 226 - GM_GX;                // Under the spout, in the strip.
static const int GM_DROP_BOTTOM = GM_BOTTOM - 3 - GM_GY;
static const unsigned long GM_INTRO_MS = 1900;

#if defined(REAL_P4) || !defined(ARDUINO_ARCH_ESP32)
// back: the counter strip without the mug. dx: mug offset to the right. dropY < 0: no
// drop. splash: 1-3 while the drop's splash spreads.
static void gmIntroFrame(const uint16_t *back, uint16_t *frame, int dx, int dropY, int splash) {
  const uint16_t *mug = gmGlass->getBuffer();
  memcpy(frame, back, GM_SLIDE_W * GM_CH * sizeof(uint16_t));
  for (int y = 0; y < GM_CH; ++y) {
    const uint16_t *bare = barScene + (GM_GY + y) * BAR_W + GM_GX;
    for (int x = 0; x < GM_CW; ++x) {
      const int tx = x + dx;
      if (tx < 0 || tx >= GM_SLIDE_W) continue;
      const uint16_t c = mug[y * GM_CW + x];
      if (c != bare[x]) frame[y * GM_SLIDE_W + tx] = c;   // Whatever differs is the mug.
    }
  }
  auto dot = [frame](int x, int y, uint16_t c) {
    if (x >= 0 && x < GM_SLIDE_W && y >= 0 && y < GM_CH) frame[y * GM_SLIDE_W + x] = c;
  };
  if (dropY >= 0)
    for (int y = 0; y < 3; ++y) {
      dot(GM_DROP_X, dropY + y, y == 2 ? gTop : gBub);
      if (y) dot(GM_DROP_X + 1, dropY + y, gTop);
    }
  if (splash) {
    const int rise = splash == 2 ? 2 : 1;
    dot(GM_DROP_X - 1 - splash, GM_DROP_BOTTOM + 2 - rise, gBub);
    dot(GM_DROP_X + 2 + splash, GM_DROP_BOTTOM + 2 - rise, gBub);
  }
  tft.drawRGBBitmap(GM_GX, GM_GY, frame, GM_SLIDE_W, GM_CH);
}
#endif

static void gmIntro() {
#if defined(REAL_P4) || !defined(ARDUINO_ARCH_ESP32)
  uint16_t *back = new (std::nothrow) uint16_t[GM_SLIDE_W * GM_CH];
  uint16_t *frame = new (std::nothrow) uint16_t[GM_SLIDE_W * GM_CH];
  if (!back || !frame) { delete[] back; delete[] frame; gmDrawGlass(false, 0); return; }
  // The counter without the mug: the bare scene under the glass canvas, the screen
  // (clock and all) to its right.
  const uint16_t *screen = tft.getBuffer();
  for (int y = 0; y < GM_CH; ++y)
    for (int x = 0; x < GM_SLIDE_W; ++x) {
      const int i = (GM_GY + y) * BAR_W + GM_GX + x;
      back[y * GM_SLIDE_W + x] = x < GM_CW ? barScene[i] : screen[i];
    }
  gmDrawGlass(false, 0, false);   // The mug's pixels; shown by gmIntroFrame.
  confirmClick(); backClick();
  const unsigned long start = millis();
  unsigned long tickAt = 0;
  bool clink = false, plink = false;
  while (true) {
    const unsigned long now = millis(), t = now - start;
    if (gamesMenuRequested || confirmClick() || backClick() || t >= GM_INTRO_MS) break;
    // The slide: it arrives still moving, overshoots a little and rocks back.
    int dx = GM_SLIDE_FROM;
    if (t >= 150 && t < 750) {
      const float p = (t - 150) / 600.0f;
      dx = lroundf(GM_SLIDE_FROM * (1 - p) * (1 - 0.7f * p));
      if (dx > 10 && now - tickAt >= 60) { tickAt = now; gameTone(BUZZER, 90 + random(40), 20); }
    } else if (t >= 750) {
      const float s = (t - 750) / 1000.0f;
      dx = lroundf(-4 * expf(-s * 9) * sinf(s * 40));
      if (!clink) { clink = true; gameTone(BUZZER, 1760, 25); }
    }
    // The tap opens a little, lets one drop go and closes again.
    float tap = 0;
    if (t >= 1000 && t < 1250) tap = 0.1f * (t - 1000) / 250;
    else if (t >= 1250 && t < 1550) tap = 0.1f;
    else if (t >= 1550 && t < 1800) tap = 0.1f * (1 - (t - 1550) / 250.0f);
    gmTurnTap(tap);
    int dropY = -1, splash = 0;
    if (t >= 1250 && t < 1480) {
      const float p = (t - 1250) / 230.0f;
      dropY = lroundf(GM_DROP_BOTTOM * p * p);
    } else if (t >= 1480 && t < 1600) {
      splash = 1 + (t - 1480) / 40;
      if (!plink) { plink = true; gameTone(BUZZER, 1400, 35); }
    }
    gmAnimateGoose(now);
    gmIntroFrame(back, frame, dx, dropY, splash);
    delay(UiMotion::frameMs);
  }
  gmTurnTap(0);
  gmIntroFrame(back, frame, 0, -1, 0);
  delete[] back;
  delete[] frame;
#endif
  gmDrawGlass(false, 0);
}

// ---- Title: the name in the foam.
// A big mug on the counter fills with beer, the head rises over the rim and its foam
// forms the letters POUR TIME. Then it idles: bubbles rise, foam pops, a drip runs down
// the glass, PRESS A blinks. A slides the mug off to the right (the game's mug then
// slides in the same way); B leaves the game. Returns true to play.
static const int GM_FT_MX = 108, GM_FT_MY = 60;    // The mug, drawn twice its size.
static const int GM_FT_FOAM_H = 82;                // Rows the foam can reach.
static const unsigned long GM_FT_FILL_AT = 300, GM_FT_FILL_MS = 1200;
// The head starts spilling out just before the mug is full, so it reads as one pour.
static const unsigned long GM_FT_RISE_AT = GM_FT_FILL_AT + GM_FT_FILL_MS - 200, GM_FT_RISE_MS = 1000;
static const unsigned long GM_FT_IDLE_AT = GM_FT_RISE_AT + GM_FT_RISE_MS;
enum : uint8_t { FT_NONE, FT_INK, FT_BODY, FT_SHADE, FT_SHINE, FT_LETTER = 0x10 };

static uint32_t gmFtHash(int x, int y) {
  uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u;
  h = (h ^ (h >> 13)) * 1274126177u;
  return h ^ (h >> 16);
}

// The foam head: letters and the cloud on the rim, as a map of colours.
static void gmFtBuildFoam(uint8_t *map) {
  static const uint8_t IN = 1, LETTER = 2;
  uint8_t *shape = new (std::nothrow) uint8_t[BAR_W * GM_FT_FOAM_H];
  if (!shape) { memset(map, 0, BAR_W * GM_FT_FOAM_H); return; }
  memset(shape, 0, BAR_W * GM_FT_FOAM_H);
  GFXcanvas1 text(BAR_W, 40);
  text.fillScreen(0);
  text.setTextSize(4); text.setTextColor(1);
  static const char name[] = "POUR TIME";
  const int pitch = 27, x0 = (BAR_W - (int(sizeof(name)) - 1) * pitch + 7) / 2;
  for (int i = 0; name[i]; ++i) { text.setCursor(x0 + i * pitch, 5); text.print(name[i]); }
  // Letters: the glyphs puffed up by two pixels, a little lumpy.
  for (int y = 0; y < 40; ++y)
    for (int x = 0; x < BAR_W; ++x) {
      if (!text.getPixel(x, y)) continue;
      const int r = 2 + int(gmFtHash(x, y) % 5 == 0);
      for (int dy = -r; dy <= r; ++dy)
        for (int dx = -r; dx <= r; ++dx) {
          const int px = x + dx, py = y + dy;
          if (dx * dx + dy * dy > r * r + 1 || px < 0 || px >= BAR_W || py < 0 || py >= GM_FT_FOAM_H) continue;
          shape[py * BAR_W + px] = LETTER;
        }
    }
  // The cloud on the rim: round lumps, a bit wider than the mug.
  static const int8_t lumps[][3] = {{-48, 64, 9}, {-36, 58, 12}, {-20, 55, 13}, {-4, 53, 14},
                                    {12, 54, 13}, {28, 57, 12}, {42, 62, 10}, {52, 67, 7},
                                    {-52, 70, 6}, {-26, 66, 10}, {20, 66, 10}};
  for (const auto &l : lumps) {
    const int cx = GM_FT_MX + 52 + l[0], cy = l[1], r = l[2];
    for (int y = cy - r; y <= cy + r; ++y)
      for (int x = cx - r; x <= cx + r; ++x)
        if ((x - cx) * (x - cx) + (y - cy) * (y - cy) <= r * r && y >= 0 && y < GM_FT_FOAM_H)
          if (!shape[y * BAR_W + x]) shape[y * BAR_W + x] = IN;
  }
  auto at = [shape](int x, int y) {
    return x >= 0 && x < BAR_W && y >= 0 && y < GM_FT_FOAM_H ? shape[y * BAR_W + x] : 0;
  };
  for (int y = 0; y < GM_FT_FOAM_H; ++y)
    for (int x = 0; x < BAR_W; ++x) {
      const uint8_t s = at(x, y);
      uint8_t v = FT_NONE;
      if (!s) {
        // The outline takes the kind of what it surrounds, so letters and cloud part cleanly.
        const uint8_t n = at(x - 1, y) | at(x + 1, y) | at(x, y - 1) | at(x, y + 1);
        if (n) v = FT_INK | (n & LETTER ? FT_LETTER : 0);
      } else {
        const bool rim = (at(x, y + 1) && at(x, y + 2) && at(x + 1, y + 1)) == false;
        v = rim ? FT_SHADE : gmFtHash(x, y) % 23 == 0 ? FT_SHINE : FT_BODY;
        if (s == LETTER) v |= FT_LETTER;
      }
      map[y * BAR_W + x] = v;
    }
  delete[] shape;
}

static bool gmFoamTitle() {
  GameCanvas16 view(BAR_W, 240);
  uint16_t *screen = view.getBuffer();
  uint16_t *back = new (std::nothrow) uint16_t[BAR_W * 240];
  uint8_t *foam = new (std::nothrow) uint8_t[BAR_W * GM_FT_FOAM_H];
  if (!screen || !back || !foam) { delete[] back; delete[] foam; return true; }
  // The empty bar: plain wall over the counter, without the jar and the clock.
  for (int y = 0; y < 240; ++y)
    for (int x = 0; x < BAR_W; ++x) {
      int sx = x;
      if (y < 182 && x >= 16 && x < 66) sx = x + 90;
      if (y < 182 && x >= 248 && x < 304) sx = x - 120;
      back[y * BAR_W + x] = y < 165 ? GM_WALL : barScene[y * BAR_W + sx];
    }
  gmFtBuildFoam(foam);
  // How far each foam pixel is from the mug's mouth, a little lumpy: the head grows out
  // of the mug and spreads by this distance.
  uint8_t *grow = new (std::nothrow) uint8_t[BAR_W * GM_FT_FOAM_H];
  if (!grow) { delete[] back; delete[] foam; return true; }
  const int mouthX = GM_FT_MX + 52, mouthY = GM_FT_MY + 18;
  for (int y = 0; y < GM_FT_FOAM_H; ++y)
    for (int x = 0; x < BAR_W; ++x) {
      const float d = sqrtf(float(sq(x - mouthX)) + float(sq(y - mouthY)) * 1.6f);
      grow[y * BAR_W + x] = uint8_t(min(255.0f, d + gmFtHash(x / 5, y / 5) % 8));
    }
  // Foam spots that pop now and then, picked inside the foam body.
  int pops[14][2] = {};
  for (int k = 0, i = 0; k < 14 && i < 4000; ++i) {
    const int x = 40 + int(gmFtHash(i, 7) % 240), y = int(gmFtHash(i, 9) % (GM_FT_FOAM_H - 4));
    if ((foam[y * BAR_W + x] & 0x0f) == FT_BODY && (foam[(y + 1) * BAR_W + x + 1] & 0x0f) == FT_BODY) {
      pops[k][0] = x; pops[k][1] = y; ++k;
    }
  }
  const uint16_t ink = 0x0000, colours[] = {0, ink, gBub, gTop, 0xffff};
  float bubbles[7][2];
  for (auto &b : bubbles) { b[0] = 9 + random(24); b[1] = 50 - random(40); }
  uint16_t mug1[52 * 64];
  char best[16] = {};
  if (gBest > 0) snprintf(best, sizeof(best), "BEST $%d", gBest);

  confirmClick(); backClick(); encDelta();
  unsigned long start = millis(), tickAt = 0, leaveAt = 0, lastFrame = 0;
  bool chimed = false, play = true;
  while (true) {
    const unsigned long now = millis();
    if (now - lastFrame < 25) { delay(1); continue; }
    const unsigned long frameGap = lastFrame ? now - lastFrame : 0;
    lastFrame = now;
    systemService();
    if (gamesMenuRequested) { play = false; break; }
    unsigned long t = now - start;
    const bool a = confirmClick(), b = backClick();
    encDelta();
    if (b && !leaveAt) { play = false; break; }
    if (a && !leaveAt) {
      if (t < GM_FT_IDLE_AT) { start = now - GM_FT_IDLE_AT; t = GM_FT_IDLE_AT; }   // Skip to the end.
      else { leaveAt = now; gameTone(BUZZER, 260, 50); }
    }
    const int exitDx = leaveAt ? int(lroundf(260 * sq(min(1.0f, (now - leaveAt) / 380.0f)))) : 0;
    if (leaveAt && now - leaveAt >= 380) break;

    // Beer in the mug, filling up; a little foam on top once it is nearly full.
    const float fill = t < GM_FT_FILL_AT ? 0 : min(1.0f, float(t - GM_FT_FILL_AT) / GM_FT_FILL_MS);
    const int level = lroundf(41 * (fill < 0.5f ? 2 * fill * fill : 1 - 2 * sq(1 - fill)));
    const int foamRows = level > 22 ? (level - 22) * 2 / 3 : 0;   // Up to the rim when full.
    if (fill > 0 && fill < 1 && now - tickAt >= 45) { tickAt = now; gameTone(BUZZER, 350 + level * 6, 12); }
    for (int i = 0; i < 52 * 64; ++i) mug1[i] = GOOSE_KEY;
    for (int r = 0; r < level; ++r) {
      const int my = 50 - r, row = my - 10;
      const int surface = r == level - 1;
      for (int x = PourArt::left[row] + 1; x < PourArt::right[row]; ++x) {
        uint16_t c = r < 5 ? gDeep : gWater;
        if (r >= level - foamRows) c = (x * 3 + my * 7) % 19 == 0 ? gTop : gBub;
        else if (surface) c = gTop;
        mug1[my * 52 + x] = c;
      }
    }
    for (auto &bb : bubbles) {
      bb[1] -= frameGap * 0.012f;
      if (bb[1] < 51 - level + foamRows) { bb[0] = 9 + random(24); bb[1] = 50; }
      const int bx = int(bb[0]), by = int(bb[1]);
      if (level > 6 && by <= 50 && by > 50 - level + foamRows) mug1[by * 52 + bx] = gBub;
    }
    for (int i = 0; i < 52 * 64; ++i)
      if (PourArt::mug[i] != GOOSE_KEY) mug1[i] = PourArt::mug[i];

    memcpy(screen, back, BAR_W * 240 * sizeof(uint16_t));
    const int mx = GM_FT_MX + exitDx;
    // The stream while it fills.
    if (fill > 0 && fill < 1)
      for (int y = 0; y < GM_FT_MY + 2 * (50 - level); ++y)
        for (int x = 0; x < 4; ++x) screen[y * BAR_W + mx + 50 + x] = x == 0 ? gTop : gBub;
    for (int y = 0; y < 128; ++y)
      for (int x = 0; x < 104; ++x) {
        const uint16_t c = mug1[(y / 2) * 52 + x / 2];
        const int sx = mx + x;
        if (c != GOOSE_KEY && sx < BAR_W) screen[(GM_FT_MY + y) * BAR_W + sx] = c;
      }
    // The head: it wells up out of the mouth of the mug and spreads outward, swelling
    // over the rim and then into the letters; its advancing edge is outlined.
    if (t >= GM_FT_RISE_AT) {
      const float p = min(1.0f, float(t - GM_FT_RISE_AT) / GM_FT_RISE_MS);
      const float reach = 175 * (1 - sq(1 - p)) + 6 * sinf(t * 0.025f) * (1 - p);
      if (p < 1 && now - tickAt >= 55) { tickAt = now; gameTone(BUZZER, 700 + int(500 * p), 8); }
      for (int y = 0; y < GM_FT_FOAM_H; ++y)
        for (int x = 0; x < BAR_W; ++x) {
          const uint8_t v = foam[y * BAR_W + x];
          if (!v) continue;
          const bool letter = v & FT_LETTER;
          if (leaveAt && letter) continue;   // The letters pop as the mug leaves.
          const float g = grow[y * BAR_W + x];
          if (p < 1 && g > reach) continue;
          uint16_t c = colours[v & 0x0f];
          if (p < 1 && g > reach - 2 && (v & 0x0f) != FT_INK) c = ink;   // The front.
          const int sx = x + (letter ? 0 : exitDx);
          if (sx < BAR_W) screen[y * BAR_W + sx] = c;
        }
      if (p >= 1 && !chimed) { chimed = true; gameTone(BUZZER, 1568, 110); }
    }
    if (t >= GM_FT_IDLE_AT && !leaveAt) {
      // Foam pops: a dimple shows for a moment, then the foam closes over it.
      for (int k = 0; k < 14; ++k) {
        if (((t / 140) + k * 5) % 31) continue;
        const int x = pops[k][0], y = pops[k][1];
        screen[y * BAR_W + x] = screen[y * BAR_W + x + 1] = gTop;
        screen[(y + 1) * BAR_W + x] = gTop;
      }
      // A drip down the front of the glass every few seconds.
      const unsigned long d = (t - GM_FT_IDLE_AT) % 2800;
      if (d < 1300) {
        const int dy = GM_FT_MY + 12 + int(60 * sq(d / 1300.0f)), dx = mx + 22;
        for (int y = -3; y <= 3; ++y)
          for (int x = -3; x <= 3; ++x) {
            const int rr = x * x + y * y;
            if (rr <= 4) screen[(dy + y) * BAR_W + dx + x] = rr <= 1 ? 0xffff : gBub;
            else if (rr <= 9) screen[(dy + y) * BAR_W + dx + x] = ink;
          }
      }
      // Captions on the counter.
      view.setTextSize(1);
      view.setTextColor(gBG);
      if (best[0]) { view.setCursor((BAR_W - int(strlen(best)) * 6) / 2, 200); view.print(best); }
      if ((t - GM_FT_IDLE_AT) % 1000 < 680) {
        static const char press[] = "PRESS A TO POUR";
        view.setTextSize(2);
        view.setCursor((BAR_W - int(sizeof(press) - 1) * 12) / 2, 216);
        view.print(press);
      }
    }
    tft.drawRGBBitmap(0, 0, screen, BAR_W, 240);
  }
  delete[] back;
  delete[] foam;
  delete[] grow;
  return play;
}

static void gmTitle(bool intro = false) {
  gmScene();
  wReset(); wLevel = 0; gFoamHeight = 0; gTarget = 70;
  gSpillOccurred = false;
  gWingLevel=gTarget; gWingRow=gmLevelRow(gTarget); gWingAt=millis();
  PourTimeClock::draw(tft, GM_ROUND_MS/1000);
  if (!intro) gmDrawGlass(false, 0);   // The opening brings the mug in itself.
  gmJarHide();
  gmSetGooseMood(GOOSE_IDLE);
  if (intro) {
    // From the foam title: the mug slides in and the round starts with it.
    gmIntro();
    gmState = GM_TITLE;
    return;
  }
  char best[16] = {};
  if (gBest > 0) snprintf(best, sizeof(best), "BEST $%d", gBest);
  gmBandText(gBest > 0 ? best : nullptr);
  gmCounterText("POUR TIME", 196, 2);
  gmCounterText(TXT_POUR_HINT, 215);
  gmCounterText(TXT_POUR_START, 227);
  gmState = GM_TITLE;
}

static void gmOver() {
  gmCoinsFinish();
  const bool record = gMoney > gBest;
  if (record) {
    gBest = gMoney;
    prefs.putUInt("best", gBest);
  }
  gSecs = 0; gClockFlash = 0;
  gResultLevel = -1;
  gmRestoreScene(GM_TEXT_Y,240-GM_TEXT_Y); // Keep the bar visible during the transition.
  gmHud();
  gmDrawGlass(false, 0);
#if defined(REAL_P4) || !defined(ARDUINO_ARCH_ESP32)
  // The jar hops twice, coins jingling, before the summary: the tips are counted.
  if (!gmInstant && gMoney > 0) {
    gmJarCapture();
    gmJarHop(9, 280, 1568);
    gmJarHop(3, 160, 2093);
    gmJarAt(0, 0);
  }
#endif
  gmCounterText("TIME UP!", 196, 2);
  // Shift summary: tips earned, perfect pours, best streak, record.
  char line[40];
  snprintf(line, sizeof(line), "TIPS $%d  PERFECT %d  STREAK %d", gMoney, gPerfects, gBestStreak);
  gmCounterText(line, 215);
  gmCounterText(TXT_POUR_AGAIN, 227);
  if (record) gmBandText("NEW BEST!");
  else { snprintf(line, sizeof(line), "BEST $%d", gBest); gmBandText(line); }
  gmSetGooseMood(gMoney >= 15 ? GOOSE_DELIGHTED :
                 (gMoney > 0 ? GOOSE_HAPPY : GOOSE_SAD));
  gOverAt = millis();
  gmState = GM_OVER;
  if (record) {
    static const unsigned fanfare[] = {523, 659, 784, 1047};
    for (unsigned hz : fanfare) {
      gameTone(BUZZER, hz, 90);
#if defined(REAL_P4) || !defined(ARDUINO_ARCH_ESP32)
      // The jar shakes with joy through the fanfare.
      if (!gmInstant) {
        gmJarCapture();
        for (int k = 0; k < 5; ++k) { gmJarAt(k % 2 ? 1 : -1, 0); delay(20); }
        gmJarAt(0, 0);
        continue;
      }
#endif
      delay(100);
    }
  } else {
    gameTone(BUZZER, 330, 300);
  }
}

// PERFECT: a close-up reward card slides over the bar, the rays pulse outward, the foam
// twinkles and the caption drops in; then the card slides away. The round clock pauses.
static const unsigned long GM_CARD_IN_MS = 260, GM_CARD_HOLD_MS = 1300, GM_CARD_OUT_MS = 240;

static void gmCardText(GFXcanvas16 &c, const char *text, int x, int y, uint8_t size) {
  c.setTextSize(size);
  c.setTextColor(ILI9341_BLACK);
  for (int d = 1; d <= size; ++d) { c.setCursor(x + d, y + d); c.print(text); }
  c.setTextColor(PerfectCard::palette[PerfectCard::hi]);
  c.setCursor(x, y); c.print(text);
}

static void gmPerfectCard(int tip) {
#if defined(REAL_P4) || !defined(ARDUINO_ARCH_ESP32)
  using namespace PerfectCard;
  GameCanvas16 frame(width, height), under(width, height);
  if (!frame.getBuffer() || !under.getBuffer()) return;
  memcpy(under.getBuffer(), tft.getBuffer(), width * height * sizeof(uint16_t));
  static const int16_t twinkle[][2] = {{226, 104}, {252, 98}, {276, 106}};
  char tipText[8];
  snprintf(tipText, sizeof(tipText), "+$%d", tip);
  const unsigned long total = GM_CARD_IN_MS + GM_CARD_HOLD_MS + GM_CARD_OUT_MS;
  const unsigned long start = millis();
  int chime = 0;
  while (!gamesMenuRequested) {
    const unsigned long t = millis() - start;
    if (t >= total) break;
    int offset = 0; // Card's left edge on screen.
    if (t < GM_CARD_IN_MS)
      offset = width - width * UiMotion::ease(t, GM_CARD_IN_MS) / UiMotion::full;
    else if (t >= GM_CARD_IN_MS + GM_CARD_HOLD_MS)
      offset = -width * UiMotion::ease(t - GM_CARD_IN_MS - GM_CARD_HOLD_MS, GM_CARD_OUT_MS) / UiMotion::full;
    const unsigned long shown = t > GM_CARD_IN_MS ? t - GM_CARD_IN_MS : 0;
    uint16_t pal[16];
    memcpy(pal, palette, sizeof(pal));
    const int lead = (t / 110) % rayGroups; // Brightest ray group, moving outward.
    for (int g = 0; g < rayGroups; ++g) {
      const int behind = (lead - g + rayGroups) % rayGroups;
      pal[ray0 + g] = behind == 0 ? palette[hi] : behind == 1 ? palette[body] : palette[shade];
    }
    const bool flash = t >= GM_CARD_IN_MS && shown < 50;
    uint16_t *out = frame.getBuffer();
    const uint16_t *old = under.getBuffer();
    for (int y = 0; y < height; ++y) {
      const uint8_t *row = pixels + y * (width / 2);
      for (int x = 0; x < width; ++x) {
        const int cx = x - offset;
        uint16_t c;
        if (cx < 0 || cx >= width) c = old[y * width + x];
        else if (flash) c = palette[hi];
        else {
          const uint8_t pair = pgm_read_byte(row + cx / 2);
          c = pal[(cx & 1) ? (pair & 15) : (pair >> 4)];
        }
        out[y * width + x] = c;
      }
    }
    if (!flash) {
      for (int i = 0; i < 3; ++i) {
        if (((shown / 140) + i) % 3) continue;
        const int x = twinkle[i][0] + offset, y = twinkle[i][1];
        frame.drawFastHLine(x - 2, y, 5, 0xffff);
        frame.drawFastVLine(x, y - 2, 5, 0xffff);
      }
      if (shown >= 60) {
        // Drop in from above with a small overshoot.
        const unsigned long a = shown - 60;
        const int p = UiMotion::ease(a, 220);
        const int bounce = a < 220 ? 0 : a < 320 ? (int)(4 * sinf((a - 220) * PI / 100)) : 0;
        gmCardText(frame, "PERFECT!", 168 + offset, -24 + 44 * p / UiMotion::full - bounce, 3);
      }
      if (shown >= 300) gmCardText(frame, tipText, 214 + offset, 50, 2);
    }
    tft.drawRGBBitmap(0, 0, out, width, height);
    if (t >= GM_CARD_IN_MS && chime < 3 && shown >= (unsigned long)chime * 90) {
      static const unsigned notes[] = {784, 988, 1319};
      gameTone(BUZZER, notes[chime], 70);
      ++chime;
    }
    delay(UiMotion::frameMs);
  }
  tft.drawRGBBitmap(0, 0, under.getBuffer(), width, height);
  gRoundStart += millis() - start; // The card does not use up the shift.
#else
  (void)tip;
#endif
}

// SPILLED: a close-up of the goose screaming at the overflowing mug. The card slides
// in, shakes with the scream, the shock strokes flicker and the caption drops in.
static const unsigned long GM_SPILL_HOLD_MS = 1500;

static void gmSpillCard() {
#if defined(REAL_P4) || !defined(ARDUINO_ARCH_ESP32)
  using namespace SpillCard;
  GameCanvas16 frame(width, height), under(width, height);
  if (!frame.getBuffer() || !under.getBuffer()) return;
  memcpy(under.getBuffer(), tft.getBuffer(), width * height * sizeof(uint16_t));
  const unsigned long total = GM_CARD_IN_MS + GM_SPILL_HOLD_MS + GM_CARD_OUT_MS;
  const unsigned long start = millis();
  int sound = 0;
  while (!gamesMenuRequested) {
    const unsigned long t = millis() - start;
    if (t >= total) break;
    int offset = 0;
    if (t < GM_CARD_IN_MS)
      offset = width - width * UiMotion::ease(t, GM_CARD_IN_MS) / UiMotion::full;
    else if (t >= GM_CARD_IN_MS + GM_SPILL_HOLD_MS)
      offset = -width * UiMotion::ease(t - GM_CARD_IN_MS - GM_SPILL_HOLD_MS, GM_CARD_OUT_MS) / UiMotion::full;
    const unsigned long shown = t > GM_CARD_IN_MS ? t - GM_CARD_IN_MS : 0;
    // The scream shakes the picture, hard at first, then calming down.
    int sx = 0, sy = 0;
    if (t >= GM_CARD_IN_MS && shown < 900) {
      const int a = 4 - (int)shown * 4 / 900;
      const int step = shown / 40;
      sx = step % 2 ? a : -a;
      sy = step % 3 == 0 ? a / 2 : 0;
    }
    // Shock strokes: one group bright, one dim, one gone; the pattern jumps round.
    uint16_t pal[16];
    memcpy(pal, palette, sizeof(pal));
    const int lead = (t / 70) % rayGroups;
    for (int g = 0; g < rayGroups; ++g) {
      const int behind = (lead - g + rayGroups) % rayGroups;
      pal[ray0 + g] = behind == 0 ? palette[hi] : behind == 1 ? palette[body] : palette[bg];
    }
    uint16_t *out = frame.getBuffer();
    const uint16_t *old = under.getBuffer();
    for (int y = 0; y < height; ++y) {
      const int cy = constrain(y - sy, 0, height - 1);
      const uint8_t *row = pixels + cy * (width / 2);
      for (int x = 0; x < width; ++x) {
        const int left = x - offset;
        if (left < 0 || left >= width) { out[y * width + x] = old[y * width + x]; continue; }
        const int cx = constrain(left - sx, 0, width - 1);
        const uint8_t pair = pgm_read_byte(row + cx / 2);
        out[y * width + x] = pal[(cx & 1) ? (pair & 15) : (pair >> 4)];
      }
    }
    if (shown >= 120) {
      const unsigned long a = shown - 120;
      const int p = UiMotion::ease(a, 200);
      const int bounce = a >= 200 && a < 300 ? (int)(4 * sinf((a - 200) * PI / 100)) : 0;
      gmCardText(frame, "SPILLED!", 172 + offset + sx, -24 + 101 * p / UiMotion::full - bounce, 3);
    }
    tft.drawRGBBitmap(0, 0, out, width, height);
    // A falling wail, then a low honk.
    if (t >= GM_CARD_IN_MS && sound < 8 && shown >= (unsigned long)sound * 60) {
      gameTone(BUZZER, sound < 7 ? 1300 - sound * 140 : 175, sound < 7 ? 60 : 220);
      ++sound;
    }
    delay(UiMotion::frameMs);
  }
  tft.drawRGBBitmap(0, 0, under.getBuffer(), width, height);
  gRoundStart += millis() - start; // The card does not use up the shift.
#endif
}

static void gmServe() {
  float s = 0;
  for (int i = 18; i < 28; i++) s += wh[i];
  const int lvl = lroundf(gmFillHeight() + s / 10.0f);
  const int err = abs(lvl - gTarget);
  const bool spill = gSpillOccurred || gmSpilled();
  int tip = 0;
  GooseMood mood = GOOSE_ANGRY;
  const char* msg = "TOO MUCH";
  if (spill) {
    mood = GOOSE_OVERFLOW;
    msg = "SPILLED!";
  } else if (err <= 3) {
    // Back-to-back perfect pours multiply the tip: x2, then x3.
    mood = GOOSE_THUMBS_UP;
    tip = 5 * min(gStreak + 1, 3); msg = "PERFECT";
  } else if (err <= 8) {
    mood = GOOSE_THUMBS_UP;
    tip = 3; msg = "GOOD +$3";
  } else if (err <= 16) {
    mood = GOOSE_HAPPY;
    tip = 1; msg = "OK +$1";
  } else if (lvl < gTarget) {
    mood = GOOSE_CHEEK_TEAR;
    msg = "TOO LITTLE";
  }
  const bool perfect = !spill && err <= 3;
  if (perfect) {
    ++gStreak; ++gPerfects;
    gBestStreak = max(gBestStreak, gStreak);
    snprintf(gResultMessage, sizeof(gResultMessage), "PERFECT +$%d", tip);
  } else {
    strncpy(gResultMessage, msg, sizeof(gResultMessage)-1);
  }
  if (perfect && gStreak >= 2) {
    char band[16];
    snprintf(band, sizeof(band), "STREAK x%d", min(gStreak, 3));
    gmBandText(band);
  } else if (!perfect && gStreak > 0) {
    gmBandText(nullptr);
  }
  if (!perfect) gStreak = 0;
  gResultLevel = spill ? GM_MAX_LEVEL : lvl;
  gMoney += tip;
  gmDrawGlass(false, 0);
  gmCounterText(gResultMessage, 196, 2);
  gmHud();
  gmSetGooseMood(mood);
  if (perfect) gmPerfectCard(tip);
  else if (spill) gmSpillCard();
  else if (tip >= 3) gameTone(BUZZER, 880, 90);
  else if (tip > 0) gameTone(BUZZER, 523, 70);
  else gameTone(BUZZER, 200, 250);
  gResultAt = millis();
  gmState = GM_RESULT;
  gCoinCount = tip >= 5 ? 3 : tip >= 3 ? 2 : tip > 0 ? 1 : 0;
  gCoinLanded = 0;
  gCoinStart = gResultAt;
}

static void gmStart() {
  gMoney = 0; gJarShown = 0;
  gStreak = gBestStreak = gPerfects = 0;
  gClockFlash = 0;
  gmBandText(nullptr);
  gRoundStart = millis();
  gSecs = GM_ROUND_MS/1000;
  gTilt = 0;
  gmRestoreScene(GM_TEXT_Y,240-GM_TEXT_Y); // Keep the bar visible during the transition.
  gmJarSlideIn();
  gmNewCustomer();
  gmHud();
  encDelta();
  gmState = GM_PLAY;
  gameTone(BUZZER, 784, 100);
}

// The timer also runs while the result is displayed.
static bool gmUpdateClock(unsigned long now) {
  const unsigned long elapsed = now - gRoundStart;
  if (elapsed >= GM_ROUND_MS) { gmOver(); return false; }
  const unsigned long left = GM_ROUND_MS - elapsed;
  const int secs = (left + 999) / 1000;
  const int flash = secs <= 10 && (left / 500) % 2;
  if (secs != gSecs || flash != gClockFlash) {
    if (secs != gSecs && secs <= 10) gameTone(BUZZER, 1200, 15); // Ticking.
    gSecs = secs; gClockFlash = flash;
    gmDrawClock();
  }
  return true;
}

// B during a round: pause with the clock stopped. True when the player leaves.
static bool gmPause() {
  const unsigned long started = millis();
  gameNoTone(BUZZER);
  gmCoinsErase();
  gmRestoreScene(GM_TEXT_Y,240-GM_TEXT_Y);
  gmCounterText("PAUSED", 196, 2);
  gmCounterText("A: CONTINUE   B: LEAVE", 220);
  confirmClick(); backClick();
  bool leave = false;
  while (true) {
    delay(20);
    if (gamesMenuRequested || backClick()) { leave = true; break; }
    if (confirmClick()) break;
    encDelta();
    gmDialReset();
  }
  if (leave) {
    if (gMoney > gBest) { gBest = gMoney; prefs.putUInt("best", gBest); }
    return true;
  }
  const unsigned long paused = millis() - started;
  gRoundStart += paused; gResultAt += paused; gCoinStart += paused;
  gGooseSince += paused; gGooseFrameAt += paused;
  gLastDialAt += paused; gWingAt = millis();
  gmRestoreScene(GM_TEXT_Y,240-GM_TEXT_Y);
  gmHud();
  if (gmState == GM_RESULT) gmCounterText(gResultMessage, 196, 2);
  gmDrawGlass(false, 0);
  return false;
}

void runGame() {
  activeGame=1;
  gmGlass = new GameCanvas16(GM_CW, GM_CH);
  gmGoose = new GameCanvas16(GM_EW, GM_EH);
  if (gmGlass == nullptr || gmGoose == nullptr ||
      gmGlass->getBuffer() == nullptr || gmGoose->getBuffer() == nullptr) {
    tft.fillScreen(ILI9341_BLACK);
    tft.setTextSize(2);
    tft.setTextColor(ILI9341_RED);
    tft.setCursor(20, 100); tft.print("Not enough memory");
    delay(1500);
    delete gmGlass;
    delete gmGoose;
    gmGlass = nullptr;
    gmGoose = nullptr;
    activeGame=0;
    return;
  }
  gmInitColors();
  prefs.begin("pour", false);
  gBest = prefs.getUInt("best", 0);
  bool leave = false;      // B on the title: back to the games menu.
  if (resumeMode == 1) {   // Back from power-off: straight to where it was.
    gmTitle();
    restorePour();
  } else if (gmFoamTitle()) {
    gmTitle(true);
    // The mug that slid in is the first customer's: no second mug drops in.
    gMugInPlace = true;
    gmStart();
    gMugInPlace = false;
  } else {
    leave = true;
  }
  confirmClick(); backClick(); encDelta();
  unsigned long lastFrame = millis();
  int frameNo = 0;
  while (!leave) {
    const unsigned long now = millis();
    if (now - lastFrame < 20) { delay(1); continue; }
    lastFrame = now;
    systemService(); // MENU/POWER even when a frame takes longer than its budget.
    frameNo++;
    const bool click = confirmClick();
    if (gamesMenuRequested) break;
    if (backClick()) {
      if ((gmState == GM_PLAY || gmState == GM_RESULT) && !gmPause()) continue;
      break;
    }
    if ((gmState == GM_PLAY || gmState == GM_RESULT) && !gmUpdateClock(now))
      continue;
#ifdef REAL_P4
    gmTurnTap();  // The tap follows the dial in every state.
#endif
    if (gmState == GM_TITLE) {
      encDelta();
      if (click) gmStart();
    } else if (gmState == GM_PLAY) {
      if (click) { gmServe(); continue; }
      // Turning back only stops the stream: poured beer stays in the glass.
      const float d = gmDial(now);
      if (d > 0) gameTone(BUZZER, 350 + (int)wLevel * 3, 12);
#ifdef REAL_P4
      const float buttonFlow=0; // B is Back; AS5600 controls continuous pouring.
#else
      const float buttonFlow=digitalRead(BTN2)==LOW ? 1.0f : 0.0f;
#endif
      // No queued frames: only encoder movement in this frame adds liquid.
      const float dialFlow=d>0 ? min(float(d), 6.0f) : 0.0f;
      const float flow=max(dialFlow,buttonFlow);
#ifndef REAL_P4
      gmTurnTap(buttonFlow * 0.012f + d / 32.0f);  // No magnet: turn with the pour.
#endif
      if (frameNo % 2 == 0) gmReadTilt();
      if (d > 0) { gLastDialAt = now; gDialStreamVisible = true; }
      if (d < 0 || now - gLastDialAt >= GM_STREAM_GAP_MS)
        gDialStreamVisible = false;
      const bool streaming = buttonFlow > 0 || gDialStreamVisible;
      const int sx = W_CW / 2 + (int)(sinf(frameNo * 0.3f) * 1.5f);
      gmStep(flow, sx);
      gmAnimateGoose(now);
      gmDrawGlass(streaming, sx);
    } else if (gmState == GM_RESULT) {
      encDelta();
      gmStep(false, 0);
      gmCoinsErase();
      gmAnimateGoose(now);
      gmDrawGlass(false, 0);
      gmCoinsDraw(now);
      if (now - gResultAt >= 1200) {
        gmState = GM_PLAY;
        gmNewCustomer(true);
      }
    } else if (gmState == GM_OVER) {
      encDelta();
      if (click && now - gOverAt > 600) gmStart();
    }
  }
  delete gmGlass;
  delete gmGoose;
  gmGlass = nullptr;
  gmGoose = nullptr;
  prefs.end();
  gameNoTone(BUZZER);
  activeGame=0;
}

// ============ Главный экран: часть A (данные, иконки, нижняя панель) ============
static const char* const HM_HEART[6] = {".XX.XX.", "XXXXXXX", "XXXXXXX", ".XXXXX.", "..XXX..", "...X..."};
static const char* const HM_DROP[5] = {"..X..", ".XXX.", "XXXXX", "XXXXX", ".XXX."};
static const int HM_WX = 80, HM_WY = 0;       // холст с волком на экране
static const int HM_CW = 160, HM_CH = 180;    // размер холста волка
static const int HM_BAR_Y = 184;              // верх нижней панели с иконками
static const int HM_LOW = 25;                 // ниже этого значения на иконке появляется "!"
static const char* const HM_LABELS[5] = {"FEED", "GAMES", "SLEEP", "STATS", "SETUP"};

static GameCanvas16* hmCv = nullptr;
static uint16_t hmBG, hmNightBG, hmSelBG, hmShadow, hmNightShadow;
static int hmFood = 80, hmFun = 80, hmEnergy = 80;
static int hmSel = 1;
static uint8_t hmMask = 0;

static void hmColors() {
  hmBG = tft.color565(22, 28, 52);
  hmNightBG = tft.color565(8, 10, 22);
  hmSelBG = tft.color565(52, 64, 110);
  hmShadow = tft.color565(12, 16, 32);
  hmNightShadow = tft.color565(4, 5, 12);
}

static uint8_t hmLowMask() {
  return (hmFood < HM_LOW ? 1 : 0) | (hmFun < HM_LOW ? 2 : 0) | (hmEnergy < HM_LOW ? 4 : 0);
}

static void hmLoad() {
  prefs.begin("pet", false);
  hmFood = prefs.getUChar("food", 80);
  hmFun = prefs.getUChar("fun", 80);
  hmEnergy = prefs.getUChar("nrg", 80);
  prefs.end();
}

static void hmSave() {
  Preferences petStore;
  petStore.begin("pet", false);
  petStore.putUChar("food", hmFood);
  petStore.putUChar("fun", hmFun);
  petStore.putUChar("nrg", hmEnergy);
  petStore.end();
}

// The pet lives in real time, on every screen, not only while the home screen is open.
// While the console is on: food -1 every 3 min, fun -1 every 4 min, energy -1 every 6 min.
// A gap of more than 2 min means the console slept or was off: the pet slept too, so
// energy comes back (+1 every 2 min) and food and fun drop slower (6 and 8 min).
// time() keeps counting through deep sleep; after a full power loss it restarts from 0
// and that gap is simply not counted.
static void petTick() {
  static uint32_t clock = 0;   // Seconds up to which the stats are already updated.
  static bool started = false;
  const uint32_t now = (uint32_t)time(nullptr);
  if (!started) {
    started = true;
    // Own Preferences object: a game may hold the shared `prefs` open right now.
    Preferences p;
    p.begin("pet", true);
    clock = p.getUInt("t", now);
    hmFood = p.getUChar("food", 80);
    hmFun = p.getUChar("fun", 80);
    hmEnergy = p.getUChar("nrg", 80);
    p.end();
  }
  if (now < clock) clock = now;  // The clock restarted after a power loss.
  const uint32_t minutes = (now - clock) / 60;
  if (!minutes) return;
  const bool away = minutes > 2;
  const uint32_t steps = minutes < 3 * 24 * 60 ? minutes : 3 * 24 * 60;  // At most three days count.
  uint32_t minute = clock / 60;
  for (uint32_t i = 0; i < steps; ++i) {
    ++minute;
    if (away) {
      if (minute % 2 == 0) hmEnergy = min(100, hmEnergy + 1);
      if (minute % 6 == 0) hmFood = max(0, hmFood - 1);
      if (minute % 8 == 0) hmFun = max(0, hmFun - 1);
    } else {
      if (minute % 3 == 0) hmFood = max(0, hmFood - 1);
      if (minute % 4 == 0) hmFun = max(0, hmFun - 1);
      if (minute % 6 == 0) hmEnergy = max(0, hmEnergy - 1);
    }
  }
  clock += minutes * 60;
  hmSave();
  Preferences p;
  p.begin("pet", false);
  p.putUInt("t", clock);
  p.end();
}

// ---------- иконки 32x32 ----------
static void hmIconBone(int ox, int oy) {
  uint16_t out = tft.color565(120, 85, 60), fill = tft.color565(255, 236, 214);
  const int cxs[4] = {7, 7, 25, 25}, cys[4] = {12, 20, 12, 20};
  for (int i = 0; i < 4; i++) tft.fillCircle(ox + cxs[i], oy + cys[i], 6, out);
  tft.fillRect(ox + 7, oy + 11, 19, 11, out);
  for (int i = 0; i < 4; i++) tft.fillCircle(ox + cxs[i], oy + cys[i], 4, fill);
  tft.fillRect(ox + 7, oy + 13, 19, 7, fill);
}

static void hmIconPad(int ox, int oy) {
  tft.fillRoundRect(ox + 2, oy + 9, 28, 17, 7, tft.color565(30, 30, 70));
  tft.fillRoundRect(ox + 4, oy + 11, 24, 13, 5, tft.color565(110, 125, 215));
  tft.fillRect(ox + 7, oy + 16, 8, 3, ILI9341_WHITE);
  tft.fillRect(ox + 9, oy + 14, 4, 7, ILI9341_WHITE);
  tft.fillCircle(ox + 21, oy + 16, 2, tft.color565(255, 90, 90));
  tft.fillCircle(ox + 24, oy + 20, 2, tft.color565(255, 220, 90));
}

static void hmIconMoon(int ox, int oy, uint16_t cellBg) {
  tft.fillCircle(ox + 16, oy + 16, 11, tft.color565(255, 226, 120));
  tft.fillCircle(ox + 21, oy + 11, 10, cellBg);
  tft.fillRect(ox + 22, oy + 20, 3, 3, ILI9341_WHITE);
  tft.fillRect(ox + 26, oy + 12, 2, 2, ILI9341_WHITE);
}

static void hmIconHeart(int ox, int oy) {
  uint16_t c = tft.color565(255, 95, 125);
  tft.fillCircle(ox + 10, oy + 12, 7, c);
  tft.fillCircle(ox + 21, oy + 12, 7, c);
  tft.fillTriangle(ox + 4, oy + 15, ox + 27, oy + 15, ox + 15, oy + 28, c);
  tft.fillRect(ox + 8, oy + 9, 3, 3, tft.color565(255, 200, 215));
}

static void hmIconGear(int ox, int oy, uint16_t cellBg) {
  uint16_t c = tft.color565(175, 185, 210);
  const int dx[8] = {10, 7, 0, -7, -10, -7, 0, 7};
  const int dy[8] = {0, 7, 10, 7, 0, -7, -10, -7};
  for (int k = 0; k < 8; k++) tft.fillCircle(ox + 16 + dx[k], oy + 16 + dy[k], 3, c);
  tft.fillCircle(ox + 16, oy + 16, 9, c);
  tft.fillCircle(ox + 16, oy + 16, 4, cellBg);
}

// одна ячейка нижней панели (с подсветкой, подписью и значком "!")
static void hmCell(int i) {
  int cx = 32 + i * 64;
  bool sel = (i == hmSel);
  uint16_t bg = sel ? hmSelBG : hmBG;
  tft.fillRect(cx - 30, HM_BAR_Y, 60, 56, hmBG);
  if (sel) {
    uint16_t yel = tft.color565(255, 215, 90);
    tft.fillRoundRect(cx - 29, HM_BAR_Y + 1, 58, 54, 8, hmSelBG);
    tft.drawRoundRect(cx - 29, HM_BAR_Y + 1, 58, 54, 8, yel);
    tft.drawRoundRect(cx - 28, HM_BAR_Y + 2, 56, 52, 7, yel);
  }
  int ox = cx - 16, oy = HM_BAR_Y + 4;
  switch (i) {
    case 0: hmIconBone(ox, oy); break;
    case 1: hmIconPad(ox, oy); break;
    case 2: hmIconMoon(ox, oy, bg); break;
    case 3: hmIconHeart(ox, oy); break;
    default: hmIconGear(ox, oy, bg); break;
  }
  if (i < 3 && (hmMask & (1 << i))) {
    tft.fillCircle(cx + 15, HM_BAR_Y + 9, 6, ILI9341_RED);
    tft.setTextSize(1);
    tft.setTextColor(ILI9341_WHITE, ILI9341_RED);
    tft.setCursor(cx + 12, HM_BAR_Y + 5);
    tft.print("!");
  }
  if (sel) {
    tft.setTextSize(1);
    tft.setTextColor(tft.color565(255, 235, 150), hmSelBG);
    tft.setCursor(cx - (int)strlen(HM_LABELS[i]) * 3, HM_BAR_Y + 42);
    tft.print(HM_LABELS[i]);
  }
}
// ============ Главный экран: часть B (волк и экраны) ============
static uint16_t hmShade(uint16_t c, int pct) {
  int r = ((c >> 11) & 0x1F) * pct / 100;
  int g = ((c >> 5) & 0x3F) * pct / 100;
  int b = (c & 0x1F) * pct / 100;
  return (r << 11) | (g << 5) | b;
}

static void hmPattern(const char* const* pat, int rows, int cols, int x, int y, uint16_t c) {
  for (int r = 0; r < rows; r++) {
    for (int q = 0; q < cols; q++) {
      if (pat[r][q] == 'X') hmCv->fillRect(x + q * 2, y + r * 2, 2, 2, c);
    }
  }
}

// mode: 0 обычный, 1 радость (ест), 2 спит, 3 переживает, 4 сыт (мотает головой); t: номер кадра
static void hmDrawWolf(int mode, int t) {
  int ox = 0, oy = 14;
  if (mode == 4) ox = t < 12 ? ((int)(sinf(t * 1.2f) * 6) & ~1) : 0;
  if (mode == 1) oy -= (int)(fabsf(sinf(t * 0.45f)) * 12);
  else if (mode == 2) oy += (int)(sinf(t * 0.15f) * 2);
  else oy += (int)(sinf(t * 0.2f) * 2);
  oy &= ~1;
  bool night = (mode == 2);

  hmCv->fillScreen(night ? hmNightBG : hmBG);
  hmCv->fillRoundRect(20, 168, 120, 10, 5, night ? hmNightShadow : hmShadow);
  for (int y = 0; y < WOLF80_H; y++) {
    for (int x = 0; x < WOLF80_W; x++) {
      uint16_t c = pgm_read_word(&wolf80Img[y * WOLF80_W + x]);
      if (c == WOLF80_KEY) continue;
      if (night) c = hmShade(c, 45);
      hmCv->fillRect(ox + x * 2, oy + y * 2, 2, 2, c);
    }
  }

  if (mode == 1) {
    if (t < 20) {                                  // косточка падает в рот
      int by = 4 + t * 6;
      uint16_t cream = tft.color565(255, 236, 214);
      hmCv->fillRect(72, by + 2, 16, 5, cream);
      hmCv->fillCircle(72, by + 2, 3, cream);
      hmCv->fillCircle(72, by + 7, 3, cream);
      hmCv->fillCircle(88, by + 2, 3, cream);
      hmCv->fillCircle(88, by + 7, 3, cream);
    }
    if (t >= 10) {                                 // сердечки
      hmPattern(HM_HEART, 6, 7, 8, (60 - (t * 2) % 36) & ~1, ILI9341_PINK);
      hmPattern(HM_HEART, 6, 7, 138, (84 - (t * 2 + 14) % 36) & ~1, ILI9341_PINK);
    }
  } else if (mode == 2) {                          // "Z-z-z"
    hmCv->setTextColor(ILI9341_WHITE);
    hmCv->setTextSize(3);
    hmCv->setCursor(118, 40 - (t % 20));
    hmCv->print("Z");
    hmCv->setTextSize(2);
    hmCv->setCursor(136, 22 - ((t + 8) % 16));
    hmCv->print("z");
  } else if (mode == 3) {                          // капелька пота
    hmPattern(HM_DROP, 5, 5, 128, 50, ILI9341_CYAN);
  } else if (mode == 4) {                          // "FULL": не хочет есть
    hmCv->setTextColor(tft.color565(255, 215, 90));
    hmCv->setTextSize(2);
    hmCv->setCursor(56, 4);
    hmCv->print("FULL!");
  }

  tft.drawRGBBitmap(HM_WX, HM_WY, hmCv->getBuffer(), HM_CW, HM_CH);
}

static void hmRedrawAll() {
  tft.fillScreen(hmBG);
  tft.drawFastHLine(0, HM_BAR_Y - 2, 320, tft.color565(60, 72, 120));
  for (int i = 0; i < 5; i++) hmCell(i);
  hmDrawWolf(hmMask ? 3 : 0, 0);
}

// ---------- список для пунктов ИГРЫ и НАСТРОЙКИ ----------
static void hmPickRow(const char* const* names, int i, int sel) {
  const uint16_t cols[4] = {ILI9341_YELLOW, ILI9341_CYAN, ILI9341_GREEN, ILI9341_PINK};
  int y = 56 + i * 44;
  uint16_t c = cols[i % 4];
  if (i == sel) {
    tft.fillRoundRect(30, y, 260, 36, 8, c);
  } else {
    tft.fillRoundRect(30, y, 260, 36, 8, hmBG);
    tft.drawRoundRect(30, y, 260, 36, 8, c);
  }
  tft.setTextSize(2);
  tft.setTextColor(i == sel ? ILI9341_BLACK : c);
  tft.setCursor(48, y + 10);
  tft.print(names[i]);
}

template<typename DrawRow>
static int hmNavigateList(int n, DrawRow drawRow) {
  int sel = 0;
  confirmClick();
  backClick();
  encDelta();
  unsigned long lastMove = 0;
  while (true) {
    delay(5);
    if (gamesMenuRequested) return -1;
    int d = encDelta();
    if (d != 0 && millis() - lastMove > 150) {
      lastMove = millis();
      int old = sel;
      sel = (sel + (d > 0 ? 1 : n - 1)) % n;
      drawRow(old, sel);
      drawRow(sel, sel);
      gameTone(BUZZER, 660, 15);
    }
    bool k = confirmClick();
    bool b = backClick();
    if (b) return -1;
    if (k) { gameTone(BUZZER, 1047, 60); return sel; }
  }
}

// возвращает номер выбранного пункта или -1, если нажали "назад"
static int hmPick(const char* title, const char* const* names, int n) {
  tft.fillScreen(hmBG);
  tft.setTextSize(3);
  tft.setTextColor(ILI9341_WHITE, hmBG);
  tft.setCursor((320 - (int)strlen(title) * 18) / 2, 12);
  tft.print(title);
  for (int i = 0; i < n; i++) hmPickRow(names, i, 0);
  tft.setTextSize(1);
  tft.setTextColor(ILI9341_DARKGREY, hmBG);
  tft.setCursor(TXT_PICK_X, 224);
  tft.print(TXT_PICK_HINT);

  return hmNavigateList(n, [&](int row, int selected) { hmPickRow(names, row, selected); });
}

// ---------- экран СОСТОЯНИЕ ----------
static void hmStatRow(int y, const char* name, int val, uint16_t col) {
  tft.setTextSize(2);
  tft.setTextColor(ILI9341_WHITE, hmBG);
  tft.setCursor(10, y + 3);
  tft.print(name);
  tft.drawRect(110, y, 180, 20, tft.color565(150, 160, 190));
  tft.fillRect(112, y + 2, 176, 16, hmBG);
  tft.fillRect(112, y + 2, (176 * val) / 100, 16, col);
}

static void hmStats() {
  tft.fillScreen(hmBG);
  tft.setTextSize(3);
  tft.setTextColor(ILI9341_YELLOW, hmBG);
  tft.setCursor(115, 12);
  tft.print("STATS");
  hmStatRow(70, "Food", hmFood, tft.color565(255, 170, 60));
  hmStatRow(120, "Fun", hmFun, tft.color565(255, 110, 150));
  hmStatRow(170, "Energy", hmEnergy, tft.color565(90, 170, 255));
  tft.setTextSize(1);
  tft.setTextColor(ILI9341_DARKGREY, hmBG);
  tft.setCursor(TXT_STATS_X, 224);
  tft.print(TXT_STATS_BACK);
  confirmClick();
  backClick();
  while (true) {
    delay(20);
    if (gamesMenuRequested) break;
    bool k = confirmClick();
    bool b = backClick();
    if (k || b) break;
  }
}

// ---------- кормление ----------
static void hmEat() {
  // A full pet turns the bone away instead of eating forever.
  if (hmFood >= 90) {
    gameTone(BUZZER, 220, 160);
    for (int t = 0; t <= 16; t++) {
      hmDrawWolf(4, t);
      delay(60);
      if (gamesMenuRequested) break;
    }
    return;
  }
  hmFood = min(100, hmFood + 25);
  hmFun = min(100, hmFun + 5);
  hmSave();
  for (int t = 0; t <= 30; t++) {
    hmDrawWolf(1, t);
    if (t == 8) gameTone(BUZZER, 523, 60);
    if (t == 14) gameTone(BUZZER, 659, 60);
    if (t == 20) gameTone(BUZZER, 784, 120);
    delay(60);
    if (gamesMenuRequested) break;
  }
}

// ---------- сон ----------
static void hmSleep() {
  tft.fillScreen(hmNightBG);
  tft.setTextSize(1);
  tft.setTextColor(tft.color565(110, 120, 150), hmNightBG);
  tft.setCursor(TXT_WAKE_X, 224);
  tft.print(TXT_WAKE);
  confirmClick();
  backClick();
  unsigned long tEnergy = millis();
  int t = 0;
  while (true) {
    delay(60);
    if (gamesMenuRequested) break;
    t++;
    hmDrawWolf(2, t);
    if (millis() - tEnergy > 800) {
      tEnergy = millis();
      if (hmEnergy < 100) hmEnergy++;
    }
    bool k = confirmClick();
    bool b = backClick();
    if (k || b) break;
  }
  hmSave();
  gameTone(BUZZER, 784, 80);
}
// ============ Главный экран: часть C (запуск) ============
#include "flappy_game.h"

#include "night_game.h"
#include "snack_dash_game.h"
#include "lift_game.h"
#include "games_menu.h"

void runHome() {
  if(resumeMode){hmLoad();gameRunning=true;if(resumeMode==1)runGame();else if(resumeMode==2)runFlappyCato();gameRunning=false;resumeMode=0;}
  activeGame=0;
  hmCv = new GameCanvas16(HM_CW, HM_CH);
  if (hmCv == nullptr || hmCv->getBuffer() == nullptr) {
    tft.fillScreen(ILI9341_BLACK);
    tft.setTextSize(2);
    tft.setTextColor(ILI9341_RED);
    tft.setCursor(20, 100);
    tft.print("Not enough memory");
    delay(1500);
    delete hmCv;
    hmCv = nullptr;
    return;
  }

  hmColors();
  hmLoad();
  hmMask = hmLowMask();
  if (!gamesMenuRequested) hmRedrawAll();
  confirmClick();
  backClick();
  encDelta();

  unsigned long last = 0, lastMove = 0, lastAnim = 0, lastTick = millis();
  int t = 0;

  while (true) {
    unsigned long now = millis();
    const bool fromStandby = gamesMenuRequested;
    if (!fromStandby && now - last < 30) { delay(1); continue; }
    last = now;
    if (!fromStandby) {
      systemService(); // MENU/POWER even when a frame takes longer than its budget.
      if (gamesMenuRequested) continue; // Standby asked for games: open them next pass.
    }

    // выбор иконки энкодером
    int d = encDelta();
    if (d != 0 && now - lastMove > 150) {
      lastMove = now;
      int old = hmSel;
      hmSel = (hmSel + (d > 0 ? 1 : 4)) % 5;
      hmCell(old);
      hmCell(hmSel);
      gameTone(BUZZER, 660, 15);
    }
    backClick();

    // кнопка 3: запускаем выбранное
    if (fromStandby || confirmClick()) {
      if (!fromStandby) gameTone(BUZZER, 1047, 60);
      if (fromStandby || hmSel == 1) {
        delete hmCv;
        hmCv=nullptr;
        runGamesMenu();
        hmCv=new GameCanvas16(HM_CW,HM_CH);
        if(!hmCv || !hmCv->getBuffer()){
          delete hmCv;
          hmCv=nullptr;
          return;
        }
      } else if (hmSel == 0) {
        hmEat();
      } else if (hmSel == 2) {
        hmSleep();
      } else if (hmSel == 3) {
        hmStats();
      } else {
        // The sensor test is for the developer: it appears only while UP is held
        // as SETUP opens.
#ifdef REAL_P4
        const bool developer = Hardware::snapshot().held & Controls::Up;
#else
        const bool developer = digitalRead(DPAD_UP) == LOW;
#endif
        const char* names[3] = {"Reset pet", "Back", "Sensor test"};
        int r = hmPick("SETUP", names, developer ? 3 : 2);
        if (r == 2) { runSensor(); }
        else if (r == 0) {
          const char* sure[2] = {"No", "Yes, reset"};
          if (hmPick("RESET PET?", sure, 2) == 1) {
            hmFood = 80; hmFun = 80; hmEnergy = 80; hmSave();
            gameTone(BUZZER, 330, 200);
          }
        }
      }
      hmMask = hmLowMask();
      if (!gamesMenuRequested) hmRedrawAll();
      confirmClick();
      backClick();
      encDelta();
      lastAnim = millis();
      lastTick = millis();
      continue;
    }

    // Stats change in petTick(); here only the "!" badges and the wolf's mood follow them.
    if (now - lastTick > 1000) {
      lastTick = now;
      uint8_t m = hmLowMask();
      if (m != hmMask) {
        hmMask = m;
        for (int i = 0; i < 3; i++) hmCell(i);
      }
    }

    // лёгкое покачивание волка
    if (now - lastAnim > 120) {
      lastAnim = now;
      t++;
      hmDrawWolf(hmMask ? 3 : 0, t);
    }
  }
}

void loop() {
#ifdef REAL_P4
  static bool firstRun = true;
  if (firstRun) {
    firstRun = false;
    if (!resumeMode && Hardware::running && tft.ready) {
      hmLoad();
      runStandby();
    }
  }
#endif
  runHome();
}

#undef delay
#undef millis
#include "system_runtime.h"
