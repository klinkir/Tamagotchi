// Headless test runner: plays the game from a script of button presses and saves screenshots.
//   autoplay.exe <pack> <outdir> "<script>"
// Script commands separated by ';':
//   wait N          N logic steps (1/60 s) with no buttons
//   hold KEYS N     hold keys for N steps. KEYS: L R U D A B (any combination, e.g. RB)
//   knob RAD N      turn the knob by RAD radians spread over N steps
//   shot NAME       save NAME.bmp (320x240) and print the hero state
//   room I          jump to room I (0..3) like the PC debug keys
//   new             new game
//   until EXPR N    (not supported) -- keep scripts explicit
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>
#include <sstream>
#include "rb_game.h"

using namespace rb;

struct MemPlatform : Platform {
  std::vector<uint8_t> saved;
  bool readFile(const char* name, uint8_t** data, size_t* size) override {
    FILE* f = fopen(name, "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    *data = (uint8_t*)malloc(n);
    *size = n;
    bool ok = fread(*data, 1, n, f) == (size_t)n;
    fclose(f);
    return ok;
  }
  bool saveWrite(const void* d, size_t n) override { saved.assign((const uint8_t*)d, (const uint8_t*)d + n); return true; }
  bool saveRead(void* d, size_t n) override { if (saved.size() != n) return false; memcpy(d, saved.data(), n); return true; }
  void log(const char* line) override { printf("  log: %s\n", line); }
};

static Game game;
static MemPlatform plat;
static uint16_t fb[SCREEN_W * SCREEN_H];
static int stepNo = 0;

static void writeBmp(const std::string& path) {
  FILE* f = fopen(path.c_str(), "wb");
  if (!f) return;
  int rowBytes = SCREEN_W * 3, size = 54 + rowBytes * SCREEN_H;
  uint8_t h[54] = {'B', 'M'};
  auto put32 = [&](int o, int v) { h[o] = v; h[o + 1] = v >> 8; h[o + 2] = v >> 16; h[o + 3] = v >> 24; };
  put32(2, size); put32(10, 54); put32(14, 40); put32(18, SCREEN_W); put32(22, SCREEN_H);
  h[26] = 1; h[28] = 24;
  fwrite(h, 1, 54, f);
  for (int y = SCREEN_H - 1; y >= 0; y--)
    for (int x = 0; x < SCREEN_W; x++) {
      uint16_t c = fb[y * SCREEN_W + x];
      uint8_t px[3] = {(uint8_t)((c & 31) << 3), (uint8_t)(((c >> 5) & 63) << 2), (uint8_t)((c >> 11) << 3)};
      fwrite(px, 1, 3, f);
    }
  fclose(f);
}

// recording: raw RGB24 frames at 30 fps and 16 kHz mono PCM, joined by ffmpeg
static FILE *recV = nullptr, *recA = nullptr;
static double audioDue = 0;

static void recordStep() {
  audioDue += 16000.0 / 60.0;
  int n = (int)audioDue;
  audioDue -= n;
  int16_t buf[300];
  game.audio.mix(buf, n);
  fwrite(buf, 2, n, recA);
  if (stepNo % 2 == 0) {
    game.render(fb);
    static uint8_t rgb[SCREEN_W * SCREEN_H * 3];
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
      uint16_t c = fb[i];
      rgb[i * 3] = (uint8_t)((c >> 11) << 3 | (c >> 13));
      rgb[i * 3 + 1] = (uint8_t)(((c >> 5) & 63) << 2 | ((c >> 9) & 3));
      rgb[i * 3 + 2] = (uint8_t)((c & 31) << 3 | ((c >> 2) & 7));
    }
    fwrite(rgb, 1, sizeof rgb, recV);
  }
}

static void run(const Buttons& b, int n) {
  for (int i = 0; i < n; i++) {
    game.step(b);
    stepNo++;
    if (recV) recordStep();
  }
}

int main(int argc, char** argv) {
  if (argc < 4) { fprintf(stderr, "usage: autoplay <pack> <outdir> <script>\n"); return 2; }
  if (!game.init(plat, argv[1])) { fprintf(stderr, "cannot load %s\n", argv[1]); return 1; }
  std::string out = argv[2];
  std::stringstream ss(argv[3]);
  std::string cmd;
  while (std::getline(ss, cmd, ';')) {
    std::stringstream c(cmd);
    std::string op;
    c >> op;
    if (op.empty()) continue;
    if (op == "wait") { int n; c >> n; run(Buttons(), n); }
    else if (op == "hold") {
      std::string k; int n; c >> k >> n;
      Buttons b;
      for (char ch : k) {
        if (ch == 'L') b.left = true; if (ch == 'R') b.right = true; if (ch == 'U') b.up = true;
        if (ch == 'D') b.down = true; if (ch == 'A') b.a = true; if (ch == 'B') b.b = true;
      }
      run(b, n);
    } else if (op == "to") {   // to KEYS ROOM: hold keys until that room is entered (max 30 s)
      std::string k; int r; c >> k >> r;
      Buttons b;
      for (char ch : k) { if (ch == 'R') b.right = true; if (ch == 'L') b.left = true; if (ch == 'B') b.b = true; }
      for (int i = 0; i < 1800 && game.roomIndex() != r; i++) run(b, 1);
    } else if (op == "knob") {
      float r; int n; c >> r >> n;
      Buttons b; b.knob = r / n;
      Buttons hb; hb.b = true; hb.knob = r / n;
      run(hb, n);
    } else if (op == "shot") {
      std::string name; c >> name;
      game.render(fb);
      writeBmp(out + "/" + name + ".bmp");
      char t[256]; game.debugText(t, sizeof t);
      printf("[%5d] %-10s %s\n", stepNo, name.c_str(), t);
    } else if (op == "room") { int i; c >> i; game.debugRoom(i); }
    else if (op == "new") game.newGame();
    else if (op == "rec") {
      recV = fopen((out + "/video.rgb").c_str(), "wb");
      recA = fopen((out + "/audio.pcm").c_str(), "wb");
    } else if (op == "stop" && recV) { fclose(recV); fclose(recA); recV = recA = nullptr; }
    else if (op == "state") { char t[256]; game.debugText(t, sizeof t); printf("[%5d] %s\n", stepNo, t); }
  }
  if (recV) { fclose(recV); fclose(recA); }
  return 0;
}
