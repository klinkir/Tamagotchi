// PC test build of the robot game: same game code as the console (lib/robots), a Win32 window
// with integer scaling, waveOut sound at 16 kHz, keyboard and a gamepad through winmm.
// No external libraries. Build: desktop/robots/build.ps1
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include "rb_game.h"

using namespace rb;

static std::string exeDir() {
  char p[MAX_PATH];
  GetModuleFileNameA(nullptr, p, MAX_PATH);
  std::string s(p);
  size_t k = s.find_last_of("\\/");
  return k == std::string::npos ? "." : s.substr(0, k);
}

struct PcPlatform : Platform {
  std::string dir = exeDir();
  bool readFile(const char* name, uint8_t** data, size_t* size) override {
    FILE* f = fopen(name, "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    *data = (uint8_t*)malloc(n);
    *size = (size_t)n;
    bool ok = *data && fread(*data, 1, n, f) == (size_t)n;
    fclose(f);
    return ok;
  }
  bool saveWrite(const void* d, size_t n) override {
    FILE* f = fopen((dir + "\\robots_save.bin").c_str(), "wb");
    if (!f) return false;
    fwrite(d, 1, n, f);
    fclose(f);
    return true;
  }
  bool saveRead(void* d, size_t n) override {
    FILE* f = fopen((dir + "\\robots_save.bin").c_str(), "rb");
    if (!f) return false;
    bool ok = fread(d, 1, n, f) == n;
    fclose(f);
    return ok;
  }
  void log(const char* line) override {
    FILE* f = fopen((dir + "\\robots_playtest.csv").c_str(), "ab");
    if (!f) return;
    SYSTEMTIME t;
    GetLocalTime(&t);
    fprintf(f, "%04d-%02d-%02d %02d:%02d:%02d,%s\r\n", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, line);
    fclose(f);
  }
};

static Game game;
static PcPlatform platform;
static uint16_t fb[SCREEN_W * SCREEN_H];
static bool keys[256];
static int scale = 3;
static bool showDebug = false, fps60 = false;
static float wheelTurn = 0;
static HWND wnd;
static volatile bool running = true;

// ---------------------------------------------------------------------------- sound
static HWAVEOUT wo;
static const int ABUF = 4, ALEN = 320;    // 20 ms each at 16 kHz
static WAVEHDR hdr[ABUF];
static int16_t abuf[ABUF][ALEN];
static HANDLE audioEvent;

static DWORD WINAPI audioThread(LPVOID) {
  while (running) {
    WaitForSingleObject(audioEvent, 50);
    for (int i = 0; i < ABUF; i++) {
      if (!(hdr[i].dwFlags & WHDR_DONE)) continue;
      game.audio.mix(abuf[i], ALEN);
      hdr[i].dwFlags &= ~WHDR_DONE;
      waveOutWrite(wo, &hdr[i], sizeof(WAVEHDR));
    }
  }
  return 0;
}

static void startAudio() {
  WAVEFORMATEX f = {};
  f.wFormatTag = WAVE_FORMAT_PCM;
  f.nChannels = 1;
  f.nSamplesPerSec = Audio::RATE;
  f.wBitsPerSample = 16;
  f.nBlockAlign = 2;
  f.nAvgBytesPerSec = Audio::RATE * 2;
  audioEvent = CreateEvent(nullptr, FALSE, FALSE, nullptr);
  if (waveOutOpen(&wo, WAVE_MAPPER, &f, (DWORD_PTR)audioEvent, 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) return;
  for (int i = 0; i < ABUF; i++) {
    hdr[i] = WAVEHDR();
    hdr[i].lpData = (LPSTR)abuf[i];
    hdr[i].dwBufferLength = ALEN * 2;
    waveOutPrepareHeader(wo, &hdr[i], sizeof(WAVEHDR));
    memset(abuf[i], 0, sizeof abuf[i]);
    waveOutWrite(wo, &hdr[i], sizeof(WAVEHDR));
  }
  CreateThread(nullptr, 0, audioThread, nullptr, 0, nullptr);
}

// ---------------------------------------------------------------------------- input
static Buttons readButtons() {
  Buttons b;
  auto k = [](int vk) { return keys[vk & 255]; };
  b.left = k(VK_LEFT) || k('A');
  b.right = k(VK_RIGHT) || k('D');
  b.up = k(VK_UP) || k('W');
  b.down = k(VK_DOWN) || k('S');
  b.a = k('Z') || k(VK_SPACE) || k('K');
  b.b = k('X') || k(VK_SHIFT) || k('J');
  b.menu = k(VK_ESCAPE) || k(VK_RETURN);
  float turn = 0;   // knob: Q/E one turn per second, mouse wheel 30 degrees per notch
  if (k('E')) turn += 6.2832f * DT;
  if (k('Q')) turn -= 6.2832f * DT;
  JOYINFOEX j = {};
  j.dwSize = sizeof j;
  j.dwFlags = JOY_RETURNALL;
  if (joyGetPosEx(JOYSTICKID1, &j) == JOYERR_NOERROR) {
    if (j.dwXpos < 16000) b.left = true;
    if (j.dwXpos > 49000) b.right = true;
    if (j.dwYpos < 16000) b.up = true;
    if (j.dwYpos > 49000) b.down = true;
    if (j.dwPOV != JOY_POVCENTERED) {
      DWORD p = j.dwPOV;
      if (p >= 31500 || p <= 4500) b.up = true;
      if (p >= 4500 && p <= 13500) b.right = true;
      if (p >= 13500 && p <= 22500) b.down = true;
      if (p >= 22500 && p <= 31500) b.left = true;
    }
    if (j.dwButtons & 1) b.a = true;
    if (j.dwButtons & 2) b.b = true;
    if (j.dwButtons & 128) b.menu = true;
    if (j.dwButtons & 16) turn -= 6.2832f * DT;   // LB / RB turn the knob
    if (j.dwButtons & 32) turn += 6.2832f * DT;
  }
  b.knob = turn + wheelTurn;
  wheelTurn = 0;
  return b;
}

// ---------------------------------------------------------------------------- window
static void resizeWindow() {
  RECT r = {0, 0, SCREEN_W * scale, SCREEN_H * scale};
  AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
  SetWindowPos(wnd, nullptr, 0, 0, r.right - r.left, r.bottom - r.top, SWP_NOMOVE | SWP_NOZORDER);
}

static void present(HDC dc) {
  struct { BITMAPINFOHEADER h; DWORD masks[3]; } bi = {};
  bi.h.biSize = sizeof(BITMAPINFOHEADER);
  bi.h.biWidth = SCREEN_W;
  bi.h.biHeight = -SCREEN_H;
  bi.h.biPlanes = 1;
  bi.h.biBitCount = 16;
  bi.h.biCompression = BI_BITFIELDS;
  bi.masks[0] = 0xF800; bi.masks[1] = 0x07E0; bi.masks[2] = 0x001F;
  RECT cr;
  GetClientRect(wnd, &cr);
  int s = (cr.right / SCREEN_W) < (cr.bottom / SCREEN_H) ? cr.right / SCREEN_W : cr.bottom / SCREEN_H;
  if (s < 1) s = 1;
  int w = SCREEN_W * s, h = SCREEN_H * s, x = (cr.right - w) / 2, y = (cr.bottom - h) / 2;
  SetStretchBltMode(dc, COLORONCOLOR);
  StretchDIBits(dc, x, y, w, h, 0, 0, SCREEN_W, SCREEN_H, fb, (BITMAPINFO*)&bi, DIB_RGB_COLORS, SRCCOPY);
  if (showDebug) {
    char t[256];
    game.debugText(t, sizeof t);
    SetBkMode(dc, OPAQUE);
    SetBkColor(dc, RGB(0, 0, 0));
    SetTextColor(dc, RGB(120, 255, 200));
    TextOutA(dc, x + 4, y + 4, t, (int)strlen(t));
    const char* help = "arrows/WASD move  Z/Space=A jump  X/Shift=B grab  Q/E/wheel=knob  Esc=menu  "
                       "F5 checkpoint  F9 new game  1-4 room  F2 30/60fps  +/- size";
    TextOutA(dc, x + 4, y + 22, help, (int)strlen(help));
  }
}

static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
  switch (m) {
    case WM_DESTROY: running = false; PostQuitMessage(0); return 0;
    case WM_KILLFOCUS: memset(keys, 0, sizeof keys); return 0;
    case WM_MOUSEWHEEL: wheelTurn += (GET_WHEEL_DELTA_WPARAM(w) / 120.0f) * 0.5236f; return 0;
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
      if (!(l & (1 << 30))) {
        switch (w) {
          case VK_F1: showDebug = !showDebug; break;
          case VK_F2: fps60 = !fps60; break;
          case VK_F5: game.respawnNow(); break;
          case VK_F9: game.newGame(); break;
          case '1': case '2': case '3': case '4': game.debugRoom((int)(w - '1')); break;
          case VK_OEM_PLUS: case VK_ADD: if (scale < 6) { scale++; resizeWindow(); } break;
          case VK_OEM_MINUS: case VK_SUBTRACT: if (scale > 1) { scale--; resizeWindow(); } break;
        }
      }
      keys[w & 255] = true;
      if (w == VK_SHIFT) keys[VK_SHIFT] = true;
      return 0;
    case WM_KEYUP:
    case WM_SYSKEYUP: keys[w & 255] = false; return 0;
    case WM_PAINT: {
      PAINTSTRUCT ps;
      HDC dc = BeginPaint(h, &ps);
      present(dc);
      EndPaint(h, &ps);
      return 0;
    }
    case WM_ERASEBKGND: {
      RECT r;
      GetClientRect(h, &r);
      FillRect((HDC)w, &r, (HBRUSH)GetStockObject(BLACK_BRUSH));
      return 1;
    }
  }
  return DefWindowProcA(h, m, w, l);
}

static bool exists(const std::string& p) { return GetFileAttributesA(p.c_str()) != INVALID_FILE_ATTRIBUTES; }

int WINAPI WinMain(HINSTANCE inst, HINSTANCE, LPSTR cmd, int) {
  std::string pack;
  if (cmd && *cmd) pack = cmd;
  const std::string d = exeDir();
  const char* tries[] = {"\\ch1.pak", "\\..\\..\\..\\sdcard\\tamagotchi\\robots\\ch1.pak"};
  for (const char* t : tries)
    if (pack.empty() && exists(d + t)) pack = d + t;
  if (pack.empty()) pack = "sdcard\\tamagotchi\\robots\\ch1.pak";
  if (!game.init(platform, pack.c_str())) {
    MessageBoxA(nullptr, ("Cannot load " + pack + "\nRun scripts/robots/build_pack.py first.").c_str(),
                "Robots", MB_ICONERROR);
    return 1;
  }

  WNDCLASSA wc = {};
  wc.lpfnWndProc = proc;
  wc.hInstance = inst;
  wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
  wc.lpszClassName = "RobotsPC";
  RegisterClassA(&wc);
  RECT r = {0, 0, SCREEN_W * scale, SCREEN_H * scale};
  AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
  wnd = CreateWindowA("RobotsPC", "Robots - Chapter I (PC test, 320x240)", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                      CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top, nullptr, nullptr, inst, nullptr);
  timeBeginPeriod(1);
  startAudio();

  LARGE_INTEGER freq, last, now;
  QueryPerformanceFrequency(&freq);
  QueryPerformanceCounter(&last);
  double acc = 0;
  int stepsSinceDraw = 0;
  MSG msg;
  while (running) {
    while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE)) {
      if (msg.message == WM_QUIT) running = false;
      TranslateMessage(&msg);
      DispatchMessageA(&msg);
    }
    QueryPerformanceCounter(&now);
    acc += double(now.QuadPart - last.QuadPart) / freq.QuadPart;
    last = now;
    if (acc > 0.25) acc = 0.25;
    bool drew = false;
    while (acc >= DT) {
      acc -= DT;
      keys[VK_SHIFT] = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
      game.step(readButtons());
      if (++stepsSinceDraw >= (fps60 ? 1 : 2)) {   // the console draws every second step
        stepsSinceDraw = 0;
        game.render(fb);
        drew = true;
      }
    }
    if (drew) {
      HDC dc = GetDC(wnd);
      present(dc);
      ReleaseDC(wnd, dc);
    }
    Sleep(1);
  }
  timeEndPeriod(1);
  if (wo) waveOutReset(wo);
  return 0;
}
