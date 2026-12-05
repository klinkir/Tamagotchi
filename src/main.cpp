#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <Preferences.h>
#include "wolf80.h"
#include "barscene.h"
#include "goose_sprites.h"
#include "pour_art.h"
#include "pour_mug_runs.h"
#include "pour_reactions.h"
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
struct CatoCheckpoint {float y=135,speed=0,pipeX=320;int32_t phase=0,score=0,kind=0,gap=112,best=0;uint32_t jumpAge=1000;};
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
static const int GM_GX = 197, GM_GY = 72, GM_CW = 62, GM_CH = 84;
static const int GM_MUG_X = 205, GM_MUG_Y = 85, GM_TOP = 95, GM_BOTTOM = 135;
static const unsigned long GM_ROUND_MS = 60000;
static const int GM_MAX_LEVEL = 130;
static const float GM_POUR_PER_FRAME = 0.875f; // +25% к прежним 0.7
static const int GM_EX = 71, GM_EY = 48, GM_EW = GM_GX - GM_EX, GM_EH = 110;
static_assert(GM_EW >= PourReaction::size && GM_EH >= PourReaction::size,
              "Goose canvas must hold a complete reaction");
enum GooseMood { GOOSE_IDLE, GOOSE_HAPPY, GOOSE_DELIGHTED, GOOSE_SAD, GOOSE_ANGRY,
                 GOOSE_THUMBS_UP, GOOSE_CHEEK_TEAR, GOOSE_OVERFLOW };
static GooseMood gGooseMood = GOOSE_IDLE;
static unsigned long gGooseSince = 0, gGooseFrameAt = 0;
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
static char gResultMessage[24]={};
static float gFoamHeight = 0; // Same vertical units as wLevel.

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
    case GOOSE_THUMBS_UP:  return thumb[0];
    case GOOSE_CHEEK_TEAR: return tear[gmReactionIndex(tearStarts, elapsed)];
    case GOOSE_OVERFLOW:   return spill[gmReactionIndex(spillStarts, elapsed)];
    default:               return nullptr;
  }
}

static void gmDrawGoose(unsigned long elapsed) {
  uint16_t *buffer = gmGoose->getBuffer();
  const uint16_t *reaction = gmReactionRows(elapsed);
  const bool blink = elapsed % 3200 >= 3070;
  const uint16_t *classic = gGooseMood == GOOSE_SAD ? gooseSad :
                            gGooseMood == GOOSE_ANGRY ? gooseSpill : goosePerfect;
  for (int y=0; y<GM_EH; ++y) {
    uint16_t *line = buffer+y*GM_EW;
    memcpy(line, barScene+(GM_EY-BAR_Y+y)*BAR_W+GM_EX, GM_EW*sizeof(*line));
    if (y>=PourReaction::size) continue;
    const uint16_t *src;
    int left=0, width=PourReaction::size;
    if (reaction) {
      src = PourReaction::pixels[reaction[y]];
    } else if (gGooseMood == GOOSE_IDLE) {
      src = PourArt::body+y*width;
    } else {
      const int sy=y-3;
      if (sy<0 || sy>=GOOSE_H) continue;
      src=classic+sy*GOOSE_W;
      left=5;
      width=GOOSE_W;
    }
    for (int x=0; x<width; ++x) {
      uint16_t pixel=src[x];
      if (gGooseMood==GOOSE_IDLE && blink && x>=48 && x<=61 && y>=16 && y<=29)
        pixel=(y==23 && x>=50 && x<=60) ? gBG : 0xef3b;
      if (pixel!=GOOSE_KEY) line[left+x]=pixel;
    }
  }
  if (gGooseMood==GOOSE_IDLE) gmDrawWing(*gmGoose, GM_EX, GM_EY);
  tft.drawRGBBitmap(GM_EX,GM_EY,buffer,GM_EW,GM_EH);
}

static void gmSetGooseMood(GooseMood mood) {
  gGooseMood = mood;
  gGooseSince = gGooseFrameAt = gWingAt = millis();
  gmDrawGoose(0);
}

static void gmAnimateGoose(unsigned long now) {
  if (gGooseMood!=GOOSE_IDLE) {
    const unsigned long elapsed=now-gGooseSince;
    if (gmReactionRows(elapsed)!=gmReactionRows(gGooseFrameAt-gGooseSince)) {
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
  if (row != gWingRow || wasBlink != blink) {
    gWingRow = row;
    gGooseFrameAt = now;
    gmDrawGoose(now - gGooseSince);
  }
}

static void gmCounterText(const char* text, int y, uint8_t size = 1) {
  tft.setTextSize(size);
  tft.setTextColor(gBG);
  tft.setCursor((BAR_W - (int)strlen(text) * 6 * size) / 2, y);
  tft.print(text);
}

static void gmHud() {
  PourTimeClock::draw(tft, gSecs);
  tft.fillRect(32, 121, 18, 12, gGlassHi);
  tft.setTextSize(1); tft.setTextColor(gBG, gGlassHi);
  tft.setCursor(33, 123); tft.print(gMoney);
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

static void gmDrawGlass(bool streaming, int sx) {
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
      for (int y=72; y<=gmWaterY(wSurf(wCol(sx))-gFoamHeight); ++y)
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
  if (gmSpilled())
    gmGlass->drawFastVLine(GM_MUG_X-GM_GX,GM_TOP-GM_GY,52,gTop);
  tft.drawRGBBitmap(GM_GX,GM_GY,buffer,GM_CW,GM_CH);
}

static void gmStep(float flow, int sx) {
  // Each unit of foam contains a quarter unit of drink. As bubbles pop,
  // liquid rises slightly while the top of the head falls.
  const float settlingRate = (flow > 0) ? 1.0f : 2.0f;
  const float collapsed=min(gFoamHeight, settlingRate*(0.06f + 0.016f*gFoamHeight));
  gFoamHeight-=collapsed;
  wLevel+=collapsed*0.25f;
  if (flow>0) {
    const float poured=GM_POUR_PER_FRAME*flow;
    const float newFoam=poured*(0.22f+0.55f*flow);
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
  if (gmSpilled()) gSpillOccurred = true;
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

static void gmNewCustomer() {
  gDialStreamVisible = false;
  gmDialReset();
  gTarget = random(30, 121);
  gFoamHeight = 0;
  gSpillOccurred = false;
  wReset();
  wLevel = 0;
  // Clear the previous customer's result using the original wood grain.
  gmRestoreScene(171,16);
  gmDrawGlass(false, 0);
  gmSetGooseMood(GOOSE_IDLE);
}

static void gmTitle() {
  gmScene();
  wReset(); wLevel = 0; gFoamHeight = 0; gTarget = 70;
  gSpillOccurred = false;
  gWingLevel=gTarget; gWingRow=gmLevelRow(gTarget); gWingAt=millis();
  PourTimeClock::draw(tft, GM_ROUND_MS/1000);
  gmDrawGlass(false, 0);
  gmSetGooseMood(GOOSE_IDLE);
  gmCounterText("POUR TIME", 166, 2);
  gmCounterText(TXT_POUR_HINT, 188);
  gmCounterText(TXT_POUR_START, 201);
  gmState = GM_TITLE;
}

static void gmOver() {
  if (gMoney > gBest) {
    gBest = gMoney;
    prefs.putUInt("best", gBest);
  }
  gSecs = 0;
  gmRestoreScene(160,64); // Keep the bar visible during the transition.
  gmHud();
  gmDrawGlass(false, 0);
  tft.setTextSize(2); tft.setTextColor(gBG);
  tft.setCursor(112, 170); tft.print("TIME UP!");
  tft.setTextSize(1); tft.setCursor(124, 194);
  tft.print("Best $"); tft.print(gBest);
  gmCounterText(TXT_POUR_AGAIN, 207);
  gmSetGooseMood(gMoney >= 15 ? GOOSE_DELIGHTED :
                 (gMoney > 0 ? GOOSE_HAPPY : GOOSE_SAD));
  gOverAt = millis();
  gmState = GM_OVER;
  gameTone(BUZZER, 330, 300);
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
    mood = GOOSE_THUMBS_UP;
    tip = 5; msg = "PERFECT +$5";
  } else if (err <= 8) {
    mood = GOOSE_HAPPY;
    tip = 3; msg = "GOOD +$3";
  } else if (err <= 16) {
    mood = GOOSE_HAPPY;
    tip = 1; msg = "OK +$1";
  } else if (lvl < gTarget) {
    mood = GOOSE_CHEEK_TEAR;
    msg = "TOO LITTLE";
  }
  gMoney += tip;
  gmDrawGlass(false, 0);
  strncpy(gResultMessage,msg,sizeof(gResultMessage)-1);
  gmCounterText(msg, 171, 2);
  gmHud();
  gmSetGooseMood(mood);
  if (tip >= 5) gameTone(BUZZER, 784, 80);
  else if (tip > 0) gameTone(BUZZER, 659, 100);
  else gameTone(BUZZER, 200, 250);
  gResultAt = millis();
  gmState = GM_RESULT;
}

static void gmStart() {
  gMoney = 0;
  gRoundStart = millis();
  gSecs = GM_ROUND_MS/1000;
  gTilt = 0;
  gmRestoreScene(160,64); // Keep the bar visible during the transition.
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
  const int secs = (GM_ROUND_MS - elapsed + 999) / 1000;
  if (secs != gSecs) { gSecs = secs; PourTimeClock::draw(tft,gSecs); }
  return true;
}

// B during a round: pause with the clock stopped. True when the player leaves.
static bool gmPause() {
  const unsigned long started = millis();
  gameNoTone(BUZZER);
  gmRestoreScene(160,64);
  gmCounterText("PAUSED", 168, 2);
  gmCounterText("A: CONTINUE   B: LEAVE", 194);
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
  gRoundStart += paused; gResultAt += paused;
  gGooseSince += paused; gGooseFrameAt += paused;
  gLastDialAt += paused; gWingAt = millis();
  gmRestoreScene(160,64);
  gmHud();
  if (gmState == GM_RESULT) gmCounterText(gResultMessage, 171, 2);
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
  gmTitle();
  if(resumeMode==1)restorePour();
  confirmClick(); backClick(); encDelta();
  unsigned long lastFrame = millis();
  int frameNo = 0;
  while (true) {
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
      gmAnimateGoose(now);
      gmDrawGlass(false, 0);
      if (now - gResultAt >= 1200) {
        gmNewCustomer();
        gmState = GM_PLAY;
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

// mode: 0 обычный, 1 радость (ест), 2 спит, 3 переживает; t: номер кадра
static void hmDrawWolf(int mode, int t) {
  int ox = 0, oy = 14;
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
  int t = 0, tickN = 0;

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
        const char* names[3] = {"Sensor test", "Reset pet", "Back"};
        int r = hmPick("SETUP", names, 3);
        if (r == 0) { runSensor(); }
        else if (r == 1) { hmFood = 80; hmFun = 80; hmEnergy = 80; hmSave(); }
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

    // питомец медленно голодает и скучает
    if (now - lastTick > 45000) {
      lastTick = now;
      tickN++;
      hmFood = max(0, hmFood - 1);
      if (tickN % 2 == 0) hmFun = max(0, hmFun - 1);
      if (tickN % 3 == 0) hmEnergy = max(0, hmEnergy - 1);
      hmSave();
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
