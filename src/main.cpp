#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <Preferences.h>
#include <time.h>
#include <sys/time.h>
#include "wolf.h"
#include "wolf80.h"

#define TFT_SCK  12
#define TFT_MOSI 11
#define TFT_CS   10
#define TFT_DC   14
#define I2C_SDA  8
#define I2C_SCL  9
#define ENC_CLK  4
#define ENC_DT   5
#define ENC_SW   6
#define BTN1 16
#define BTN2 17
#define BTN3 18
#define BUZZER 7

Adafruit_ILI9341 tft(&SPI, TFT_DC, TFT_CS, -1);
Adafruit_MPU6050 mpu;
Preferences prefs;
bool mpuOk = false;

volatile int position = 0;
volatile unsigned long lastEdge = 0;
int lastPos = 0;
bool knobWas = false, backWas = false;
unsigned long knobT = 0, backT = 0;

void IRAM_ATTR onTurn() {
  unsigned long now = micros();
  if (now - lastEdge < 2000) return;
  lastEdge = now;
  if (digitalRead(ENC_DT) == HIGH) position++;
  else position--;
}

// Сколько щелчков энкодера прошло с прошлого вызова
int encDelta() {
  int p = position;
  int d = p - lastPos;
  lastPos = p;
  return d;
}

// Нажатие на ручку энкодера (срабатывает один раз за нажатие)
bool knobClick() {
  bool pr = (digitalRead(ENC_SW) == LOW);
  bool c = pr && !knobWas && (millis() - knobT > 250);
  if (c) knobT = millis();
  knobWas = pr;
  return c;
}

// Нажатие кнопки 1 = "назад"
bool backClick() {
  bool pr = (digitalRead(BTN1) == LOW);
  bool c = pr && !backWas && (millis() - backT > 250);
  if (c) backT = millis();
  backWas = pr;
  return c;
}

void runPour();
void runSensor();
void runWater();
void runGame();
void runSoon() {
  tft.fillScreen(ILI9341_BLACK);
  tft.setTextSize(3);
  tft.setTextColor(ILI9341_PINK);
  tft.setCursor(52, 100);
  tft.print("Coming soon!");
  delay(1200);
}

struct Item {
  const char* name;
  void (*run)();
  uint16_t color;
};

Item items[] = {
 {"Pour Time",   runGame,   ILI9341_YELLOW},
  {"Water demo",  runWater,  ILI9341_CYAN},
  {"Sensor test", runSensor, ILI9341_GREEN},
  {"Pet (soon)",  runSoon,   ILI9341_PINK}
};
const int ITEM_COUNT = 4;
int sel = 0;

void drawRow(int i) {
  int y = 40 + i * 44;
  bool on = (i == sel);
  uint16_t c = items[i].color;
  if (on) {
    tft.fillRoundRect(30, y, 260, 36, 8, c);
  } else {
    tft.fillRoundRect(30, y, 260, 36, 8, ILI9341_BLACK);
    tft.drawRoundRect(30, y, 260, 36, 8, c);
  }
  tft.setTextSize(2);
  tft.setTextColor(on ? ILI9341_BLACK : c);
  tft.setCursor(48, y + 10);
  tft.print(items[i].name);
}

void drawMenu() {
  tft.fillScreen(ILI9341_BLACK);
  tft.setTextSize(3);
  tft.setTextColor(ILI9341_WHITE);
  tft.setCursor(124, 12);
  tft.print("MENU");
  for (int i = 0; i < ITEM_COUNT; i++) drawRow(i);
  tft.setTextSize(1);
  tft.setTextColor(ILI9341_DARKGREY);
  tft.setCursor(60, 215);
  tft.print("Turn knob: choose   Press knob: start");
}

void setup() {
    Serial.begin(115200);
  pinMode(BTN1, INPUT_PULLUP);
  pinMode(BTN2, INPUT_PULLUP);
  pinMode(BTN3, INPUT_PULLUP);
  pinMode(ENC_CLK, INPUT_PULLUP);
  pinMode(ENC_DT, INPUT_PULLUP);
  pinMode(ENC_SW, INPUT_PULLUP);
  pinMode(BUZZER, OUTPUT);

  SPI.begin(TFT_SCK, -1, TFT_MOSI, TFT_CS);
    tft.begin(40000000);
  tft.setRotation(1);

  Wire.begin(I2C_SDA, I2C_SCL);
  mpuOk = mpu.begin(0x68, &Wire);

  attachInterrupt(digitalPinToInterrupt(ENC_CLK), onTurn, FALLING);
  tone(BUZZER, 880, 100);
  drawMenu();
}

void oldLoop() {
  delay(5);
  static unsigned long lastMove = 0;

  int d = encDelta();
  if (d != 0 && millis() - lastMove > 150) {
    lastMove = millis();
    int old = sel;
    sel = (sel + (d > 0 ? 1 : ITEM_COUNT - 1)) % ITEM_COUNT;
    drawRow(old);
    drawRow(sel);
    tone(BUZZER, 660, 15);
  }

  backClick();
  if (knobClick()) {
    tone(BUZZER, 1047, 60);
    items[sel].run();
    noTone(BUZZER);
    encDelta();
    
  }
}

// ===================== Pour Time (с волком): часть A =====================
enum PourState { P_TITLE, P_PLAY, P_RESULT, P_OVER };
PourState pState = P_TITLE;

const int GX = 210, GY = 50, GW = 64, GH = 160;
const int STEP_PX = 3;
const unsigned long ROUND_MS = 60000;
const uint16_t LIQUID = ILI9341_GREEN;
const int WCV_W = 128, WCV_H = 148;      // холст с волком
const int WCV_X = 36, WCV_Y = 52;        // где он на экране

int fillPx = 0, targetPx = 80, money = 0, best = 0, shownSecs = -1;
int pMood = 0, resultT = 0;
uint16_t panelColor = 0;
unsigned long roundStart = 0, resultAt = 0, overAt = 0, lastAnim = 0;
GFXcanvas16* wolfCv = nullptr;

void drawHud(int secs) {
  tft.fillRect(0, 0, 320, 24, ILI9341_BLACK);
  tft.setTextSize(2);
  tft.setTextColor(ILI9341_WHITE);
  tft.setCursor(6, 4);
  tft.print("Time ");
  tft.print(secs);
  tft.setCursor(170, 4);
  tft.print("Money $");
  tft.print(money);
}

void drawTarget() {
  int y = GY + GH - 1 - targetPx;
  tft.drawFastHLine(GX + 1, y, GW - 2, ILI9341_WHITE);
  tft.fillTriangle(GX - 14, y - 6, GX - 14, y + 6, GX - 2, y, ILI9341_WHITE);
  tft.fillTriangle(GX + GW + 14, y - 6, GX + GW + 14, y + 6, GX + GW + 2, y, ILI9341_WHITE);
}

void drawFill(int oldF, int newF) {
  if (newF > oldF) {
    tft.fillRect(GX + 1, GY + GH - 1 - newF, GW - 2, newF - oldF, LIQUID);
  } else {
    tft.fillRect(GX + 1, GY + GH - 1 - oldF, GW - 2, oldF - newF, ILI9341_BLACK);
  }
  drawTarget();
}

void drawHeart(int x, int y, int r, uint16_t c) {
  wolfCv->fillCircle(x - r, y, r, c);
  wolfCv->fillCircle(x + r, y, r, c);
  wolfCv->fillTriangle(x - 2 * r, y + 1, x + 2 * r, y + 1, x, y + 3 * r, c);
}

// mood: 0 спокойный, 1 радость, 2 злость; t: номер кадра анимации
void drawWolfFrame(int mood, int t) {
  int ox = 0, oy = 20;
  if (mood == 1) oy -= (int)(fabsf(sinf(t * 0.45f)) * 14);
  else if (mood == 2) ox += (int)(sinf(t * 1.8f) * 4);
  else oy += (int)(sinf(t * 0.4f) * 2);

  wolfCv->fillScreen(panelColor);
  for (int y = 0; y < WOLF_H; y++) {
    for (int x = 0; x < WOLF_W; x++) {
      uint16_t c = pgm_read_word(&wolfImg[y * WOLF_W + x]);
      if (c != WOLF_KEY) wolfCv->fillRect(ox + x * 2, oy + y * 2, 2, 2, c);
    }
  }

  if (mood == 1 && t > 0) {                         // сердечки
    drawHeart(14, 40 - (t * 2) % 26, 4, ILI9341_PINK);
    drawHeart(114, 60 - (t * 2 + 10) % 26, 4, ILI9341_PINK);
  } else if (mood == 2 && t > 0 && (t / 3) % 2 == 0) {  // злой знак
    wolfCv->fillRect(110, 14, 6, 16, ILI9341_RED);
    wolfCv->fillRect(110, 34, 6, 6, ILI9341_RED);
  } else if (mood == 0 && t > 0) {                  // капелька пота
    wolfCv->fillCircle(112, 36, 4, ILI9341_CYAN);
    wolfCv->fillTriangle(108, 35, 116, 35, 112, 26, ILI9341_CYAN);
  }

  tft.drawRGBBitmap(WCV_X, WCV_Y, wolfCv->getBuffer(), WCV_W, WCV_H);
}

void newCustomer() {
  uint16_t panels[5] = {
    tft.color565(34, 44, 66), tft.color565(60, 40, 70), tft.color565(30, 62, 56),
    tft.color565(72, 50, 36), tft.color565(48, 48, 80)
  };
  panelColor = panels[random(5)];
  targetPx = random(40, 141);
  fillPx = 0;
  pMood = 0;
  resultT = 0;
  tft.fillRect(0, 214, 320, 26, ILI9341_BLACK);
  drawWolfFrame(0, 0);
  tft.fillRect(GX - 20, GY - 2, GW + 40, GH + 6, ILI9341_BLACK);
  tft.drawRect(GX, GY, GW, GH, ILI9341_WHITE);
  drawTarget();
}

void pourTitle() {
  tft.fillScreen(ILI9341_BLACK);
  tft.setTextSize(4);
  tft.setTextColor(ILI9341_YELLOW);
  tft.setCursor(60, 30);
  tft.print("POUR TIME");
  tft.setTextSize(2);
  tft.setTextColor(ILI9341_WHITE);
  tft.setCursor(16, 90);
  tft.print("Turn knob: pour");
  tft.setCursor(16, 115);
  tft.print("Press knob: serve");
  tft.setCursor(16, 140);
  tft.print("Fill up to the white line!");
  tft.setTextSize(1);
  tft.setTextColor(ILI9341_DARKGREY);
  tft.setCursor(16, 168);
  tft.print("Button 1 = back to menu");
  tft.setTextSize(2);
  tft.setTextColor(ILI9341_CYAN);
  tft.setCursor(16, 195);
  tft.print("Press knob to start");
  tft.setCursor(16, 215);
  tft.print("Best: $");
  tft.print(best);
  pState = P_TITLE;
}

void startRound() {
  money = 0;
  roundStart = millis();
  tft.fillScreen(ILI9341_BLACK);
  newCustomer();
  shownSecs = 60;
  drawHud(shownSecs);
  encDelta();
  pState = P_PLAY;
  tone(BUZZER, 784, 100);
}

void endRound() {
  if (money > best) {
    best = money;
    prefs.putUInt("best", best);
  }
  tft.fillScreen(ILI9341_BLACK);
  tft.setTextSize(4);
  tft.setTextColor(ILI9341_RED);
  tft.setCursor(64, 30);
  tft.print("TIME UP!");
  tft.setTextSize(3);
  tft.setTextColor(ILI9341_WHITE);
  tft.setCursor(50, 100);
  tft.print("Money $");
  tft.print(money);
  tft.setTextSize(2);
  tft.setTextColor(ILI9341_CYAN);
  tft.setCursor(100, 150);
  tft.print("Best $");
  tft.print(best);
  tft.setTextColor(ILI9341_WHITE);
  tft.setCursor(52, 200);
  tft.print("Press knob to play");
  overAt = millis();
  pState = P_OVER;
  tone(BUZZER, 330, 300);
}// ===================== Pour Time (с волком): часть B =====================
void serve() {
  int err = abs(fillPx - targetPx);
  bool spill = fillPx >= GH - 2;
  int tip = 0, mood = 2;
  const char* msg = "TOO MUCH";
  uint16_t col = ILI9341_RED;

  if (spill) {
    msg = "SPILLED!";
  } else if (err <= 3) {
    tip = 5; mood = 1; msg = "PERFECT +$5"; col = ILI9341_GREEN;
  } else if (err <= 8) {
    tip = 3; mood = 1; msg = "GOOD +$3"; col = ILI9341_GREEN;
  } else if (err <= 16) {
    tip = 1; mood = 0; msg = "OK +$1"; col = ILI9341_YELLOW;
  } else if (fillPx < targetPx) {
    msg = "TOO LITTLE";
    mood = 0;
  }

  money += tip;
  pMood = mood;
  resultT = 0;
  lastAnim = millis();
  drawWolfFrame(mood, 0);
  tft.fillRect(0, 214, 320, 26, ILI9341_BLACK);
  tft.setTextSize(2);
  tft.setTextColor(col);
  tft.setCursor(10, 218);
  tft.print(msg);
  drawHud(shownSecs);

  if (tip >= 5) tone(BUZZER, 784, 80);
  else if (tip > 0) tone(BUZZER, 659, 100);
  else tone(BUZZER, 200, 250);

  resultAt = millis();
  pState = P_RESULT;
}

void runPour() {
  wolfCv = new GFXcanvas16(WCV_W, WCV_H);
  if (wolfCv == nullptr || wolfCv->getBuffer() == nullptr) {
    tft.fillScreen(ILI9341_BLACK);
    tft.setTextSize(2);
    tft.setTextColor(ILI9341_RED);
    tft.setCursor(20, 100);
    tft.print("Not enough memory");
    delay(1500);
    delete wolfCv;
    wolfCv = nullptr;
    return;
  }

  prefs.begin("pour", false);
  best = prefs.getUInt("best", 0);
  pourTitle();
  encDelta();

  while (true) {
    delay(5);
    unsigned long now = millis();
    bool click = knobClick();
    if (backClick()) break;

    if (pState == P_TITLE) {
      if (click) startRound();

    } else if (pState == P_PLAY) {
      long left = (long)ROUND_MS - (long)(now - roundStart);
      if (left <= 0) { endRound(); continue; }

      int secs = (left + 999) / 1000;
      if (secs != shownSecs) {
        shownSecs = secs;
        drawHud(shownSecs);
      }

      int d = encDelta();
      if (d != 0) {
        int nf = constrain(fillPx + d * STEP_PX, 0, GH - 2);
        if (nf != fillPx) {
          drawFill(fillPx, nf);
          fillPx = nf;
          tone(BUZZER, 300 + nf * 3, 15);
        }
        if (fillPx >= GH - 2) { serve(); continue; }
      }
      if (click) serve();

    } else if (pState == P_RESULT) {
      if (now - lastAnim > 45) {
        lastAnim = now;
        resultT++;
        drawWolfFrame(pMood, resultT);
      }
      if (now - resultAt > 1100) {
        if ((long)ROUND_MS - (long)(now - roundStart) <= 0) {
          endRound();
        } else {
          newCustomer();
          encDelta();
          pState = P_PLAY;
        }
      }

    } else if (pState == P_OVER) {
      if (click && now - overAt > 600) startRound();
    }
  }

  delete wolfCv;
  wolfCv = nullptr;
  prefs.end();
  noTone(BUZZER);
}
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
  tft.print("Button 1 or knob: back");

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
  knobClick();
  backClick();

  while (true) {
    delay(5);
    bool k = knobClick();
    bool b = backClick();
    if (k || b) break;

    if (mpuOk && millis() - lastRead > 100) {
      lastRead = millis();
      sensors_event_t a, g, t;
      mpu.getEvent(&a, &g, &t);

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
}void runWater();
void runGame();
// ===================== Water demo: часть A =====================
#define W_CW 100            // ширина холста со стаканом
#define W_CH 160            // высота холста
#define W_COL 2             // ширина одного столбика воды
#define W_N 46              // число столбиков
#define W_X0 4              // левый край воды
const int W_SCR_X = 190, W_SCR_Y = 42;   // где стакан на экране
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
}// ===================== Water demo: часть B =====================
void wDraw(GFXcanvas16* cv, bool streaming, int sx,
           uint16_t cWater, uint16_t cTop, uint16_t cBub, uint16_t cGlass) {
  cv->fillScreen(0);

  // вода
  ;  int ys[W_N];
  int yMax = 0;
  for (int i = 0; i < W_N; i++) {
    ys[i] = (int)wSurf(i);
    if (ys[i] > yMax) yMax = ys[i];
  }
  int bodyTop = (yMax < W_CH - 6) ? yMax : (W_CH - 3);
  for (int y = bodyTop; y < W_CH - 3; y++) {
    cv->drawFastHLine(W_X0, y, W_N * W_COL, cWater);
  }
  for (int i = 0; i < W_N; i++) {
    if (ys[i] >= W_CH - 5) continue;
    int x = W_X0 + i * W_COL;
    if (bodyTop > ys[i]) cv->fillRect(x, ys[i], W_COL, bodyTop - ys[i], cWater);
    cv->fillRect(x, ys[i], W_COL, 2, cTop);
  }
  

  // струя
  if (streaming) {
    cv->fillRect(sx - 1, 0, 3, (int)wSurf(wCol(sx)), cTop);
  }

  // пузырьки, капли, пена
  for (auto &b : bubs) {
    if (b.on) cv->drawCircle((int)b.x, (int)b.y, b.r, cBub);
  }
  for (auto &d : drops) {
    if (d.on) cv->fillRect((int)d.x, (int)d.y, 2, 2, cTop);
  }
  for (auto &f : foams) {
    if (f.on) cv->fillCircle((int)f.x, (int)wSurf(wCol(f.x)) - 1, 2, 0xFFFF);
  }

  // стакан (сверху открыт)
  cv->drawFastVLine(0, 20, W_CH - 20, cGlass);
  cv->drawFastVLine(1, 20, W_CH - 20, cGlass);
  cv->drawFastVLine(W_CW - 1, 20, W_CH - 20, cGlass);
  cv->drawFastVLine(W_CW - 2, 20, W_CH - 20, cGlass);
  cv->drawFastHLine(0, W_CH - 1, W_CW, cGlass);
  cv->drawFastHLine(0, W_CH - 2, W_CW, cGlass);
}

void wReset() {
  for (int i = 0; i < W_N; i++) { wh[i] = 0; wv[i] = 0; }
  for (auto &d : drops) d.on = false;
  for (auto &b : bubs) b.on = false;
  for (auto &f : foams) f.on = false;
  wLevel = 40;
}

void runWater() {
  GFXcanvas16* cv = new GFXcanvas16(W_CW, W_CH);
  if (cv == nullptr || cv->getBuffer() == nullptr) {
    tft.fillScreen(ILI9341_BLACK);
    tft.setTextSize(2);
    tft.setTextColor(ILI9341_RED);
    tft.setCursor(20, 100);
    tft.print("Not enough memory");
    delay(1500);
    delete cv;
    return;
  }

  const uint16_t cWater = tft.color565(30, 110, 255);
  const uint16_t cTop   = tft.color565(130, 205, 255);
  const uint16_t cBub   = tft.color565(210, 235, 255);
  const uint16_t cGlass = tft.color565(170, 180, 190);

  tft.fillScreen(ILI9341_BLACK);
  tft.setTextSize(2);
  tft.setTextColor(ILI9341_CYAN);
  tft.setCursor(10, 10);
  tft.print("Water demo");
  tft.setTextSize(1);
  tft.setTextColor(ILI9341_LIGHTGREY);
  tft.setCursor(10, 44);  tft.print("Turn knob: pour");
  tft.setCursor(10, 58);  tft.print("Press knob: empty");
  tft.setCursor(10, 72);  tft.print("Btn 2 hold: pour");
  tft.setCursor(10, 86);  tft.print("Btn 3 hold: bubbles");
  tft.setCursor(10, 100); tft.print("Tilt sensor: slosh");
  tft.setCursor(10, 114); tft.print("Btn 1: back");

  wReset();
  knobClick();
  backClick();
  encDelta();
  unsigned long lastFrame = 0, fpsT = millis();
  int frames = 0, frameNo = 0, pouring = 0;
  float tilt = 0;
  unsigned long tCalc = 0, tPush = 0;
  while (true) {
    unsigned long now = millis();
    if (now - lastFrame < 20) { delay(1); continue; }
    lastFrame = now;
    frameNo++;

    bool k = knobClick();
    bool b = backClick();
    if (b) break;
    if (k) { wReset(); tone(BUZZER, 300, 60); }

    int d = encDelta();
    if (d > 0) {
      pouring = min(pouring + d * 5, 30);
      tone(BUZZER, 350 + (int)wLevel * 3, 12);
    } else if (d < 0) {
      wLevel = max(0.0f, wLevel + d * 3.0f);
    }
    if (digitalRead(BTN2) == LOW) pouring = max(pouring, 2);
    if (digitalRead(BTN3) == LOW) {
      spawnBubble(random(8, W_CW - 8), W_CH - 6, 1 + random(3));
      spawnBubble(random(8, W_CW - 8), W_CH - 6, 1 + random(3));
    }

    // наклон
    if (mpuOk && frameNo % 2 == 0) {
      sensors_event_t a, g, t;
      mpu.getEvent(&a, &g, &t);
      float tt = constrain(a.acceleration.x / 9.8f, -1.0f, 1.0f) * TILT_SIGN;
      tilt = tilt * 0.7f + tt * 0.3f;
    }

    // струя
    bool streaming = pouring > 0;
    int sx = W_CW / 2 + (int)(sinf(frameNo * 0.3f) * 1.5f);
    if (streaming) {
      pouring--;
      wLevel = min(wLevel + 0.7f, 130.0f);
      int c = wCol(sx);
      wv[c] -= 1.2f;
      if (c > 0) wv[c - 1] -= 0.6f;
      if (c < W_N - 1) wv[c + 1] -= 0.6f;
      if (random(100) < 70) {
        spawnDrop(sx, wSurf(c) - 2, random(-15, 16) / 10.0f, -random(20, 45) / 10.0f);
      }
      if (random(100) < 15) {
        spawnBubble(sx + random(-3, 4), wSurf(c) + 6, 1 + random(2));
      }
    }

    // газировка: редкие пузырьки со дна
    if (wLevel > 25 && random(100) < 6) {
      spawnBubble(random(8, W_CW - 8), W_CH - 6, 1 + random(2));
    }
    unsigned long t0 = micros();
    wUpdateWaves(tilt);
    wUpdateParticles();
    wDraw(cv, streaming, sx, cWater, cTop, cBub, cGlass);
    unsigned long t1 = micros();
    tft.drawRGBBitmap(W_SCR_X, W_SCR_Y, cv->getBuffer(), W_CW, W_CH);
    unsigned long t2 = micros();
    tCalc += t1 - t0;
    tPush += t2 - t1;

    // счётчик кадров
    frames++;
    if (now - fpsT >= 1000) {
      tft.setTextSize(1);
      tft.setTextColor(ILI9341_YELLOW, ILI9341_BLACK);
      tft.setCursor(10, 196);
      tft.print("FPS ");
      tft.print(frames);
      tft.print("   ");
      tft.setCursor(10, 208);
      tft.print("calc ");
      tft.print(frames ? tCalc / frames / 1000 : 0);
      tft.print(" ms  push ");
      tft.print(frames ? tPush / frames / 1000 : 0);
      tft.print(" ms   ");
            Serial.print("FPS ");
      Serial.print(frames);
      Serial.print("  calc us: ");
      Serial.print(frames ? tCalc / frames : 0);
      Serial.print("  push us: ");
      Serial.println(frames ? tPush / frames : 0);
      frames = 0;
      tCalc = 0;
      tPush = 0;
      fpsT = now;
    }
  }

  delete cv;
  noTone(BUZZER);
}
  // ============ Pour Time 2 (волк + живая вода): часть A ============
enum GmState { GM_TITLE, GM_PLAY, GM_RESULT, GM_OVER };
static GmState gmState = GM_TITLE;

static const int GM_GX = 196, GM_GY = 48;      // стакан на экране
static const int GM_WX = 40,  GM_WY = 48;      // волк в игре
static const int GM_WW = 128, GM_WH = 156;     // холст волка
static const unsigned long GM_ROUND_MS = 60000;
static const int GM_MAX_LEVEL = 130;

static GFXcanvas16* gmWolf = nullptr;
static GFXcanvas16* gmGlass = nullptr;
static uint16_t gBG, gShadow, gWater, gDeep, gTop, gBub, gGlassC, gGlassHi;
static int gmWolfX = GM_WX, gmWolfY = GM_WY;
static int gTarget = 70, gMoney = 0, gBest = 0, gSecs = 60, gMood = 3, gT = 0, gPouring = 0;
static unsigned long gRoundStart = 0, gResultAt = 0, gOverAt = 0, gAnimAt = 0;
static float gTilt = 0;

static const char* const GM_HEART[6] = {".XX.XX.", "XXXXXXX", "XXXXXXX", ".XXXXX.", "..XXX..", "...X..."};
static const char* const GM_DROP[5] = {"..X..", ".XXX.", "XXXXX", "XXXXX", ".XXX."};

static void gmInitColors() {
  gBG       = tft.color565(22, 28, 52);
  gShadow   = tft.color565(12, 16, 32);
  gWater    = tft.color565(30, 110, 255);
  gDeep     = tft.color565(20, 70, 200);
  gTop      = tft.color565(130, 205, 255);
  gBub      = tft.color565(210, 235, 255);
  gGlassC   = tft.color565(150, 165, 190);
  gGlassHi  = tft.color565(220, 235, 255);
}

static void gmHud() {
  tft.fillRect(0, 0, 320, 24, gBG);
  tft.setTextSize(2);
  tft.setTextColor(ILI9341_WHITE, gBG);
  tft.setCursor(6, 4);
  tft.print("Time ");
  tft.print(gSecs);
  tft.setTextColor(ILI9341_YELLOW, gBG);
  tft.setCursor(170, 4);
  tft.print("Money $");
  tft.print(gMoney);
}

static void gmPattern(const char* const* pat, int rows, int cols, int x, int y, uint16_t c) {
  for (int r = 0; r < rows; r++) {
    for (int q = 0; q < cols; q++) {
      if (pat[r][q] == 'X') gmWolf->fillRect(x + q * 2, y + r * 2, 2, 2, c);
    }
  }
}

// mood: 0 смущён, 1 радость, 2 злость, 3 ждёт (без эффектов)
static void gmDrawWolf(int mood, int t) {
  int ox = 0, oy = 20;
  if (mood == 1) oy -= (int)(fabsf(sinf(t * 0.45f)) * 14);
  else if (mood == 2) ox += (int)(sinf(t * 1.8f) * 4);
  else oy += (int)(sinf(t * 0.4f) * 2);
  ox &= ~1;
  oy &= ~1;

  gmWolf->fillScreen(gBG);
  gmWolf->fillRoundRect(26, 146, 76, 8, 4, gShadow);
  for (int y = 0; y < WOLF_H; y++) {
    for (int x = 0; x < WOLF_W; x++) {
      uint16_t c = pgm_read_word(&wolfImg[y * WOLF_W + x]);
      if (c != WOLF_KEY) gmWolf->fillRect(ox + x * 2, oy + y * 2, 2, 2, c);
    }
  }

  if (mood == 1 && t > 0) {
    gmPattern(GM_HEART, 6, 7, 8, (40 - (t * 2) % 26) & ~1, ILI9341_PINK);
    gmPattern(GM_HEART, 6, 7, 106, (60 - (t * 2 + 10) % 26) & ~1, ILI9341_PINK);
  } else if (mood == 2 && t > 0 && (t / 3) % 2 == 0) {
    gmWolf->fillRect(108, 14, 6, 16, ILI9341_RED);
    gmWolf->fillRect(108, 34, 6, 6, ILI9341_RED);
  } else if (mood == 0 && t > 0) {
    gmPattern(GM_DROP, 5, 5, 104, 20, ILI9341_CYAN);
  }

  tft.drawRGBBitmap(gmWolfX, gmWolfY, gmWolf->getBuffer(), GM_WW, GM_WH);
}

static void gmDrawGlass(bool streaming, int sx) {
  gmGlass->fillScreen(gBG);

  int ys[W_N];
  int yMax = 0;
  for (int i = 0; i < W_N; i++) {
    ys[i] = ((int)wSurf(i)) & ~1;
    if (ys[i] > yMax) yMax = ys[i];
  }
  const int bottom = W_CH - 4;
  if (wLevel >= 1.0f) {
    int bodyTop = (yMax < bottom) ? yMax : bottom;
    gmGlass->fillRect(W_X0, bodyTop, W_N * W_COL, bottom - bodyTop, gWater);
    for (int i = 0; i < W_N; i++) {
      int x = W_X0 + i * W_COL;
      if (bodyTop > ys[i]) gmGlass->fillRect(x, ys[i], W_COL, bodyTop - ys[i], gWater);
      gmGlass->fillRect(x, ys[i], W_COL, 2, gTop);
    }
    int deepTop = (bodyTop > bottom - 24) ? bodyTop : bottom - 24;
    if (bottom > deepTop) gmGlass->fillRect(W_X0, deepTop, W_N * W_COL, bottom - deepTop, gDeep);
  }

  if (streaming) {
    int sy = ((int)wSurf(wCol(sx))) & ~1;
    int stx = (sx - 2) & ~1;
    gmGlass->fillRect(stx, 0, 4, sy, gTop);
    gmGlass->fillRect(stx, 0, 2, sy, gBub);
  }

  for (auto &b : bubs) {
    if (!b.on) continue;
    int bx = ((int)b.x) & ~1, by = ((int)b.y) & ~1;
    if (b.r <= 1) {
      gmGlass->fillRect(bx, by, 2, 2, gBub);
    } else {
      gmGlass->fillRect(bx - 2, by - 2, 6, 6, gBub);
      gmGlass->fillRect(bx, by, 2, 2, gWater);
    }
  }
  for (auto &d : drops) {
    if (d.on) gmGlass->fillRect(((int)d.x) & ~1, ((int)d.y) & ~1, 2, 2, gTop);
  }
  for (auto &f : foams) {
    if (f.on) gmGlass->fillRect(((int)f.x) & ~1, (((int)wSurf(wCol(f.x))) - 2) & ~1, 4, 2, ILI9341_WHITE);
  }

  // целевая линия (пунктир)
  int ty = (W_CH - 3 - gTarget) & ~1;
  for (int x = 4; x < W_CW - 4; x += 8) gmGlass->fillRect(x, ty, 4, 2, ILI9341_WHITE);

  // стакан
  gmGlass->fillRect(0, 20, 4, W_CH - 20, gGlassC);
  gmGlass->fillRect(W_CW - 4, 20, 4, W_CH - 20, gGlassC);
  gmGlass->fillRect(0, W_CH - 4, W_CW, 4, gGlassC);
  gmGlass->fillRect(6, 28, 2, 36, gGlassHi);
  gmGlass->fillRect(6, 68, 2, 6, gGlassHi);

  tft.drawRGBBitmap(GM_GX, GM_GY, gmGlass->getBuffer(), W_CW, W_CH);
}
  // ============ Pour Time 2 (волк + живая вода): часть B ============
static void gmStep(bool streaming, int sx) {
  if (streaming) {
    wLevel = min(wLevel + 0.7f, (float)GM_MAX_LEVEL);
    int c = wCol(sx);
    wv[c] -= 1.2f;
    if (c > 0) wv[c - 1] -= 0.6f;
    if (c < W_N - 1) wv[c + 1] -= 0.6f;
    if (random(100) < 70) {
      spawnDrop(sx, wSurf(c) - 2, random(-15, 16) / 10.0f, -random(20, 45) / 10.0f);
    }
    if (random(100) < 15) {
      spawnBubble(sx + random(-3, 4), wSurf(c) + 6, 1 + random(2));
    }
  }
  if (wLevel > 25 && random(100) < 6) {
    spawnBubble(random(8, W_CW - 8), W_CH - 8, 1 + random(2));
  }
  wUpdateWaves(gTilt);
  wUpdateParticles();
}

static void gmReadTilt() {
  if (!mpuOk) return;
  sensors_event_t a, g, t;
  mpu.getEvent(&a, &g, &t);
  float tt = constrain(a.acceleration.x / 9.8f, -1.0f, 1.0f) * TILT_SIGN;
  gTilt = gTilt * 0.7f + tt * 0.3f;
}

static void gmNewCustomer() {
  gTarget = random(30, 121);
  wReset();
  wLevel = 0;
  gPouring = 0;
  gMood = 3;
  gT = 0;
  tft.fillRect(0, 214, 320, 26, gBG);
  gmWolfX = GM_WX;
  gmWolfY = GM_WY;
  gmDrawWolf(3, 0);

  // отметки целевой линии по бокам стакана
  tft.fillRect(GM_GX - 22, GM_GY, 22, W_CH, gBG);
  tft.fillRect(GM_GX + W_CW, GM_GY, 22, W_CH, gBG);
  int ty = GM_GY + ((W_CH - 3 - gTarget) & ~1);
  tft.fillTriangle(GM_GX - 18, ty - 6, GM_GX - 18, ty + 7, GM_GX - 4, ty + 1, ILI9341_WHITE);
  tft.fillTriangle(GM_GX + W_CW + 18, ty - 6, GM_GX + W_CW + 18, ty + 7, GM_GX + W_CW + 4, ty + 1, ILI9341_WHITE);
}

static void gmTitle() {
  tft.fillScreen(gBG);
  tft.setTextSize(3);
  tft.setTextColor(ILI9341_YELLOW, gBG);
  tft.setCursor(79, 8);
  tft.print("POUR TIME");
  gmWolfX = 16;
  gmWolfY = 52;
  gmDrawWolf(3, 0);
  tft.setTextSize(2);
  tft.setTextColor(ILI9341_WHITE, gBG);
  tft.setCursor(160, 70);  tft.print("Turn: pour");
  tft.setCursor(160, 96);  tft.print("Press: serve");
  tft.setCursor(160, 122); tft.print("Hit the line");
  tft.setTextColor(ILI9341_DARKGREY, gBG);
  tft.setCursor(160, 148); tft.print("Btn1: menu");
  tft.setTextColor(ILI9341_CYAN, gBG);
  tft.setCursor(160, 178); tft.print("Best $");
  tft.print(gBest);
  tft.setCursor(46, 216);  tft.print("Press knob to start");
  gmState = GM_TITLE;
}

static void gmOver() {
  if (gMoney > gBest) {
    gBest = gMoney;
    prefs.putUInt("best", gBest);
  }
  tft.fillScreen(gBG);
  tft.setTextSize(3);
  tft.setTextColor(ILI9341_RED, gBG);
  tft.setCursor(160, 40);
  tft.print("TIME UP!");
  tft.setTextSize(2);
  tft.setTextColor(ILI9341_WHITE, gBG);
  tft.setCursor(160, 96);  tft.print("Money $");
  tft.print(gMoney);
  tft.setTextColor(ILI9341_CYAN, gBG);
  tft.setCursor(160, 126); tft.print("Best $");
  tft.print(gBest);
  tft.setTextColor(ILI9341_WHITE, gBG);
  tft.setCursor(160, 170); tft.print("Press knob");
  tft.setCursor(160, 190); tft.print("to play");
  gmWolfX = 16;
  gmWolfY = 52;
  gMood = (gMoney >= 15) ? 1 : 0;
  gT = 1;
  gmDrawWolf(gMood, gT);
  gOverAt = millis();
  gAnimAt = gOverAt;
  gmState = GM_OVER;
  tone(BUZZER, 330, 300);
}

static void gmServe() {
  float s = 0;
  for (int i = 18; i < 28; i++) s += wh[i];
  int lvl = (int)(wLevel + s / 10.0f);
  int err = abs(lvl - gTarget);
  bool spill = wLevel >= GM_MAX_LEVEL - 1;
  int tip = 0, mood = 2;
  const char* msg = "TOO MUCH";
  uint16_t col = ILI9341_RED;

  if (spill) {
    msg = "SPILLED!";
  } else if (err <= 3) {
    tip = 5; mood = 1; msg = "PERFECT +$5"; col = ILI9341_GREEN;
  } else if (err <= 8) {
    tip = 3; mood = 1; msg = "GOOD +$3"; col = ILI9341_GREEN;
  } else if (err <= 16) {
    tip = 1; mood = 0; msg = "OK +$1"; col = ILI9341_YELLOW;
  } else if (lvl < gTarget) {
    mood = 0; msg = "TOO LITTLE";
  }

  gMoney += tip;
  gMood = mood;
  gT = 0;
  gmWolfX = GM_WX;
  gmWolfY = GM_WY;
  gmDrawWolf(mood, 0);
  tft.fillRect(0, 214, 320, 26, gBG);
  tft.setTextSize(2);
  tft.setTextColor(col, gBG);
  tft.setCursor(10, 218);
  tft.print(msg);
  gmHud();

  if (tip >= 5) tone(BUZZER, 784, 80);
  else if (tip > 0) tone(BUZZER, 659, 100);
  else tone(BUZZER, 200, 250);

  gResultAt = millis();
  gAnimAt = gResultAt;
  gmState = GM_RESULT;
}

static void gmStart() {
  gMoney = 0;
  gRoundStart = millis();
  gSecs = 60;
  tft.fillScreen(gBG);
  gmNewCustomer();
  gmHud();
  encDelta();
  gmState = GM_PLAY;
  tone(BUZZER, 784, 100);
}
// ============ Pour Time 2 (волк + живая вода): часть C ============
void runGame() {
  gmWolf = new GFXcanvas16(GM_WW, GM_WH);
  gmGlass = new GFXcanvas16(W_CW, W_CH);
  if (gmWolf == nullptr || gmGlass == nullptr ||
      gmWolf->getBuffer() == nullptr || gmGlass->getBuffer() == nullptr) {
    tft.fillScreen(ILI9341_BLACK);
    tft.setTextSize(2);
    tft.setTextColor(ILI9341_RED);
    tft.setCursor(20, 100);
    tft.print("Not enough memory");
    delay(1500);
    delete gmWolf;
    delete gmGlass;
    gmWolf = nullptr;
    gmGlass = nullptr;
    return;
  }

  gmInitColors();
  prefs.begin("pour", false);
  gBest = prefs.getUInt("best", 0);
  gTilt = 0;
  gmTitle();
  gAnimAt = millis();
  gT = 0;
  knobClick();
  backClick();
  encDelta();

  unsigned long lastFrame = 0;
  int frameNo = 0;

  while (true) {
    unsigned long now = millis();
    if (now - lastFrame < 20) { delay(1); continue; }
    lastFrame = now;
    frameNo++;

    bool click = knobClick();
    if (backClick()) break;

    if (gmState == GM_TITLE) {
      if (click) { gmStart(); continue; }
      if (now - gAnimAt > 60) {
        gAnimAt = now;
        gT++;
        gmDrawWolf(3, gT);
      }

    } else if (gmState == GM_PLAY) {
      long left = (long)GM_ROUND_MS - (long)(now - gRoundStart);
      if (left <= 0) { gmOver(); continue; }
      int secs = (left + 999) / 1000;
      if (secs != gSecs) {
        gSecs = secs;
        gmHud();
      }

      int d = encDelta();
      if (d > 0) {
        gPouring = min(gPouring + d * 5, 30);
        tone(BUZZER, 350 + (int)wLevel * 3, 12);
      } else if (d < 0) {
        wLevel = max(0.0f, wLevel + d * 3.0f);
      }
      if (digitalRead(BTN2) == LOW) gPouring = max(gPouring, 2);
      if (frameNo % 2 == 0) gmReadTilt();

      bool streaming = gPouring > 0;
      if (streaming) gPouring--;
      int sx = W_CW / 2 + (int)(sinf(frameNo * 0.3f) * 1.5f);
      gmStep(streaming, sx);
      gmDrawGlass(streaming, sx);

      if (click || wLevel >= GM_MAX_LEVEL - 1) gmServe();

    } else if (gmState == GM_RESULT) {
      gmStep(false, 0);
      gmDrawGlass(false, 0);
      if (now - gAnimAt > 45) {
        gAnimAt = now;
        gT++;
        gmDrawWolf(gMood, gT);
      }
      if (now - gResultAt > 1200) {
        if ((long)GM_ROUND_MS - (long)(now - gRoundStart) <= 0) {
          gmOver();
        } else {
          gmNewCustomer();
          encDelta();
          gmState = GM_PLAY;
        }
      }

    } else if (gmState == GM_OVER) {
      if (now - gAnimAt > 60) {
        gAnimAt = now;
        gT++;
        gmDrawWolf(gMood, gT);
      }
      if (click && now - gOverAt > 600) gmStart();
    }
  }

  delete gmWolf;
  delete gmGlass;
  gmWolf = nullptr;
  gmGlass = nullptr;
  prefs.end();
  noTone(BUZZER);
}

// ============ Главный экран: часть A (данные, иконки, нижняя панель) ============
static const int HM_WX = 80, HM_WY = 0;       // холст с волком на экране
static const int HM_CW = 160, HM_CH = 180;    // размер холста волка
static const int HM_BAR_Y = 184;              // верх нижней панели с иконками
static const int HM_LOW = 25;                 // ниже этого значения на иконке появляется "!"
static const char* const HM_LABELS[5] = {"FEED", "GAMES", "SLEEP", "STATS", "SETUP"};

static GFXcanvas16* hmCv = nullptr;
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
  prefs.begin("pet", false);
  prefs.putUChar("food", hmFood);
  prefs.putUChar("fun", hmFun);
  prefs.putUChar("nrg", hmEnergy);
  prefs.end();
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
      hmPattern(GM_HEART, 6, 7, 8, (60 - (t * 2) % 36) & ~1, ILI9341_PINK);
      hmPattern(GM_HEART, 6, 7, 138, (84 - (t * 2 + 14) % 36) & ~1, ILI9341_PINK);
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
    hmPattern(GM_DROP, 5, 5, 128, 50, ILI9341_CYAN);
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

// возвращает номер выбранного пункта или -1, если нажали "назад"
static int hmPick(const char* title, const char* const* names, int n) {
  int sel = 0;
  tft.fillScreen(hmBG);
  tft.setTextSize(3);
  tft.setTextColor(ILI9341_WHITE, hmBG);
  tft.setCursor((320 - (int)strlen(title) * 18) / 2, 12);
  tft.print(title);
  for (int i = 0; i < n; i++) hmPickRow(names, i, sel);
  tft.setTextSize(1);
  tft.setTextColor(ILI9341_DARKGREY, hmBG);
  tft.setCursor(40, 224);
  tft.print("Turn: choose   Press: ok   Btn1: back");

  knobClick();
  backClick();
  encDelta();
  unsigned long lastMove = 0;
  while (true) {
    delay(5);
    int d = encDelta();
    if (d != 0 && millis() - lastMove > 150) {
      lastMove = millis();
      int old = sel;
      sel = (sel + (d > 0 ? 1 : n - 1)) % n;
      hmPickRow(names, old, sel);
      hmPickRow(names, sel, sel);
      tone(BUZZER, 660, 15);
    }
    bool k = knobClick();
    bool b = backClick();
    if (b) return -1;
    if (k) { tone(BUZZER, 1047, 60); return sel; }
  }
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
  tft.setCursor(96, 224);
  tft.print("Press or Btn1: back");
  knobClick();
  backClick();
  while (true) {
    delay(20);
    bool k = knobClick();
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
    if (t == 8) tone(BUZZER, 523, 60);
    if (t == 14) tone(BUZZER, 659, 60);
    if (t == 20) tone(BUZZER, 784, 120);
    delay(60);
  }
}

// ---------- сон ----------
static void hmSleep() {
  tft.fillScreen(hmNightBG);
  tft.setTextSize(1);
  tft.setTextColor(tft.color565(110, 120, 150), hmNightBG);
  tft.setCursor(112, 224);
  tft.print("Press to wake up");
  knobClick();
  backClick();
  unsigned long tEnergy = millis();
  int t = 0;
  while (true) {
    delay(60);
    t++;
    hmDrawWolf(2, t);
    if (millis() - tEnergy > 800) {
      tEnergy = millis();
      if (hmEnergy < 100) hmEnergy++;
    }
    bool k = knobClick();
    bool b = backClick();
    if (k || b) break;
  }
  hmSave();
  tone(BUZZER, 784, 80);
}
// ============ Главный экран: часть C (запуск) ============
static constexpr unsigned long LOCK_IDLE_MS = 30000;
static constexpr int SECONDS_PER_DAY = 86400;

static int calendarMonthDays(int year, int month) {
  static const int lengths[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
  return lengths[month - 1] + (month == 2 && leap);
}

static long calendarDay(int year, int month, int day) {
  long total = day - 1;
  for (int y = 1970; y < year; ++y)
    total += 365 + (calendarMonthDays(y, 2) == 29);
  for (int m = 1; m < month; ++m) total += calendarMonthDays(year, m);
  return total;
}

static bool readClock(struct tm& local) {
  const time_t stamp = time(nullptr);
  // Store the manually entered local wall time directly. No timezone conversion.
  return stamp >= 1577836800 && gmtime_r(&stamp, &local) != nullptr;
}

static void lockText(const char* label, int y, int size) {
  tft.setTextSize(size);
  tft.setTextColor(ILI9341_WHITE, ILI9341_BLACK);
  tft.setCursor((320 - (int)strlen(label) * 6 * size) / 2, y);
  tft.print(label);
}

static void redrawLock(bool firstDraw) {
  static int lastMinute = -2;
  static long lastDays = -2;
  struct tm local = {};
  const bool valid = readClock(local);
  const int minute = valid ? local.tm_hour * 60 + local.tm_min : -1;
  const long days = valid
    ? calendarDay(local.tm_year + 1900, local.tm_mon + 1, local.tm_mday) - calendarDay(2025, 4, 27)
    : -1;
  if (firstDraw) tft.fillScreen(ILI9341_BLACK);
  if (firstDraw || minute != lastMinute) {
    char label[16] = "--:--";
    if (valid) snprintf(label, sizeof(label), "%02d:%02d", minute / 60, minute % 60);
    lockText(label, 65, 10);
    lastMinute = minute;
  }
  if (firstDraw || days != lastDays) {
    char label[40];
    if (days >= 0) snprintf(label, sizeof(label), "%ld %s TOGETHER", days, days == 1 ? "DAY" : "DAYS");
    else snprintf(label, sizeof(label), "-- DAYS TOGETHER");
    tft.fillRect(0, 193, 320, 16, ILI9341_BLACK);
    lockText(label, 193, 2);
    lastDays = days;
  }
}

static void editHomeClock() {
  struct tm local = {};
  const bool valid = readClock(local);
  int values[] = {valid ? local.tm_year + 1900 : 2026, valid ? local.tm_mon + 1 : 1,
                  valid ? local.tm_mday : 1, local.tm_hour, local.tm_min};
  const int mins[] = {2025, 1, 1, 0, 0};
  const char* labels[] = {"YEAR", "MONTH", "DAY", "HOUR", "MINUTE"};
  int field = 0;
  bool redraw = true;
  encDelta();
  while (field < 5) {
    if (redraw) {
      tft.fillScreen(ILI9341_BLACK);
      lockText(labels[field], 36, 3);
      char label[24];
      snprintf(label, sizeof(label), "%04d-%02d-%02d", values[0], values[1], values[2]);
      lockText(label, 84, 4);
      snprintf(label, sizeof(label), "%02d:%02d", values[3], values[4]);
      lockText(label, 134, 4);
      lockText("Turn: change  Press: next  Btn1: cancel", 211, 1);
      redraw = false;
    }
    const int d = encDelta();
    if (d) {
      const int maxs[] = {2099, 12, calendarMonthDays(values[0], values[1]), 23, 59};
      const int span = maxs[field] - mins[field] + 1;
      values[field] = mins[field] + (values[field] - mins[field] + d % span + span) % span;
      values[2] = min(values[2], calendarMonthDays(values[0], values[1]));
      redraw = true;
    }
    if (backClick()) return;
    if (knobClick()) { ++field; redraw = true; }
    delay(5);
  }
  const time_t days = calendarDay(values[0], values[1], values[2]);
  const struct timeval stamp = {days * SECONDS_PER_DAY + values[3] * 3600 + values[4] * 60, 0};
  settimeofday(&stamp, nullptr);
}

void runHome() {
  hmCv = new GFXcanvas16(HM_CW, HM_CH);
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
  hmRedrawAll();
  knobClick();
  backClick();
  encDelta();

  unsigned long last = 0, lastMove = 0, lastAnim = 0, lastTick = millis();
  int t = 0, tickN = 0;
  unsigned long lastActivity = millis();
  bool locked = false;
  bool auxHeld = digitalRead(BTN2) == LOW || digitalRead(BTN3) == LOW;

  while (true) {
    unsigned long now = millis();
    if (now - last < 30) { delay(1); continue; }
    last = now;

    // выбор иконки энкодером
    int d = encDelta();
    const bool back = backClick();
    const bool click = knobClick();
    const bool aux = digitalRead(BTN2) == LOW || digitalRead(BTN3) == LOW;
    const bool active = d != 0 || click || back || (aux && !auxHeld);
    auxHeld = aux;
    if (active) lastActivity = now;
    if (locked && active) {
      locked = false;
      hmRedrawAll();
      lastAnim = now;
      continue;
    }
    if (!locked && now - lastActivity >= LOCK_IDLE_MS) {
      locked = true;
      redrawLock(true);
      lastAnim = now;
    }

    if (!locked && d != 0 && now - lastMove > 150) {
      lastMove = now;
      int old = hmSel;
      hmSel = (hmSel + (d > 0 ? 1 : 4)) % 5;
      hmCell(old);
      hmCell(hmSel);
      tone(BUZZER, 660, 15);
    }

    // нажатие на ручку: запускаем выбранное
    if (click) {
      tone(BUZZER, 1047, 60);
      if (hmSel == 0) {
        hmEat();
      } else if (hmSel == 1) {
        const char* names[2] = {"Pour Time", "Water demo"};
        int r = hmPick("GAMES", names, 2);
        if (r == 0) { runGame(); hmFun = min(100, hmFun + 10); hmSave(); }
        else if (r == 1) { runWater(); }
      } else if (hmSel == 2) {
        hmSleep();
      } else if (hmSel == 3) {
        hmStats();
      } else {
        const char* names[4] = {"Sensor test", "Reset pet", "Set clock", "Back"};
        int r = hmPick("SETUP", names, 4);
        if (r == 0) { runSensor(); }
        else if (r == 1) { hmFood = 80; hmFun = 80; hmEnergy = 80; hmSave(); }
        else if (r == 2) editHomeClock();
      }
      hmMask = hmLowMask();
      hmRedrawAll();
      knobClick();
      backClick();
      encDelta();
      lastAnim = millis();
      lastTick = lastActivity = millis();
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
        if (!locked) for (int i = 0; i < 3; i++) hmCell(i);
      }
    }

    // лёгкое покачивание волка
    if (now - lastAnim > 120) {
      lastAnim = now;
      if (locked) redrawLock(false);
      else hmDrawWolf(hmMask ? 3 : 0, ++t);
    }
  }
}

void loop() {
  runHome();
}
