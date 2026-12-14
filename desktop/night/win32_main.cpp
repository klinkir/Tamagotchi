// Windows shell for the PC build of Night Visitors: a window showing the 320x240 screen
// scaled up, the 16 kHz speaker through waveOut, and the console's controls on the keyboard.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <mmsystem.h>
#include <shellapi.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <string>
#include <algorithm>
#include "pc/platform.h"

void pcRunGame();
bool pcQuit = false;

namespace {
constexpr int W = 320, H = 240;
uint16_t frame[W * H];
bool dirty = true;
HWND window = nullptr;
LARGE_INTEGER freq, started;
DWORD lastPresent = 0;

// ---- Input -------------------------------------------------------------------------------
int pressesA = 0, pressesB = 0;
bool held[256] = {};
float wheel = 0;              // Dial units from the mouse wheel, not yet taken.
unsigned long dialAt = 0;

bool down(int vk) { return held[vk & 255]; }

// ---- Sound: like the console's speaker task. A clip plays over (and instead of) a tone. ---
CRITICAL_SECTION soundLock;
const int16_t* clip = nullptr;
uint32_t clipCount = 0, clipOffset = 0;
unsigned toneHz = 0;
unsigned long toneUntil = 0;
double tonePhase = 0;
constexpr int volume = 60, rate = 16000, chunk = 512, chunks = 4;
HWAVEOUT wave = nullptr;
WAVEHDR headers[chunks];
int16_t buffers[chunks][chunk];
HANDLE waveEvent = nullptr;

void mix(int16_t* out) {
  EnterCriticalSection(&soundLock);
  const unsigned long now = pcMillis();
  if (toneUntil && long(now - toneUntil) >= 0) { toneHz = 0; toneUntil = 0; }
  for (int n = 0; n < chunk; ++n) {
    int s = 0;
    if (clip && clipOffset < clipCount) s = clip[clipOffset++] * volume / 100;
    else if (toneHz) {
      tonePhase += 6.283185307 * toneHz / rate;
      if (tonePhase > 6.283185307) tonePhase -= 6.283185307;
      s = int(sin(tonePhase) * volume * 100);
    }
    out[n] = int16_t(s);
  }
  LeaveCriticalSection(&soundLock);
}

DWORD WINAPI soundThread(void*) {
  for (;;) {
    WaitForSingleObject(waveEvent, INFINITE);
    for (auto& h : headers) {
      if (!(h.dwFlags & WHDR_DONE)) continue;
      mix(reinterpret_cast<int16_t*>(h.lpData));
      h.dwFlags &= ~WHDR_DONE;
      waveOutWrite(wave, &h, sizeof h);
    }
  }
}

void startSound() {
  InitializeCriticalSection(&soundLock);
  waveEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
  WAVEFORMATEX f = {};
  f.wFormatTag = WAVE_FORMAT_PCM; f.nChannels = 1; f.nSamplesPerSec = rate; f.wBitsPerSample = 16;
  f.nBlockAlign = 2; f.nAvgBytesPerSec = rate * 2;
  if (waveOutOpen(&wave, WAVE_MAPPER, &f, DWORD_PTR(waveEvent), 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) {
    wave = nullptr;
    return;
  }
  for (int i = 0; i < chunks; ++i) {
    headers[i] = {};
    headers[i].lpData = reinterpret_cast<LPSTR>(buffers[i]);
    headers[i].dwBufferLength = sizeof buffers[i];
    waveOutPrepareHeader(wave, &headers[i], sizeof headers[i]);
    mix(buffers[i]);
    waveOutWrite(wave, &headers[i], sizeof headers[i]);
  }
  CreateThread(nullptr, 0, soundThread, nullptr, 0, nullptr);
}

// ---- Window ------------------------------------------------------------------------------
void present() {
  if (!window) return;
  RECT r;
  GetClientRect(window, &r);
  const int cw = r.right, ch = r.bottom;
  if (cw <= 0 || ch <= 0) return;
  // Whole-number scale where it fits, so the pixels stay square and sharp.
  int scale = std::min(cw / W, ch / H);
  int dw, dh;
  if (scale >= 1) { dw = W * scale; dh = H * scale; }
  else if (cw * H < ch * W) { dw = cw; dh = cw * H / W; }
  else { dh = ch; dw = ch * W / H; }
  const int dx = (cw - dw) / 2, dy = (ch - dh) / 2;
  struct { BITMAPINFOHEADER h; DWORD masks[3]; } info = {};
  info.h.biSize = sizeof info.h; info.h.biWidth = W; info.h.biHeight = -H; info.h.biPlanes = 1;
  info.h.biBitCount = 16; info.h.biCompression = BI_BITFIELDS;
  info.masks[0] = 0xF800; info.masks[1] = 0x07E0; info.masks[2] = 0x001F;
  HDC dc = GetDC(window);
  HBRUSH black = (HBRUSH)GetStockObject(BLACK_BRUSH);
  RECT bars[4] = {{0, 0, cw, dy}, {0, dy + dh, cw, ch}, {0, dy, dx, dy + dh}, {dx + dw, dy, cw, dy + dh}};
  for (auto& b : bars) if (b.right > b.left && b.bottom > b.top) FillRect(dc, &b, black);
  SetStretchBltMode(dc, COLORONCOLOR);
  StretchDIBits(dc, dx, dy, dw, dh, 0, 0, W, H, frame, reinterpret_cast<BITMAPINFO*>(&info), DIB_RGB_COLORS, SRCCOPY);
  ReleaseDC(window, dc);
  dirty = false;
  lastPresent = GetTickCount();
}

LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  switch (msg) {
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN: {
      const bool repeat = lp & (1 << 30);
      held[wp & 255] = true;
      if (!repeat) {
        if (wp == VK_RETURN || wp == VK_SPACE || wp == 'Z') ++pressesA;
        if (wp == VK_ESCAPE || wp == VK_BACK || wp == 'X') ++pressesB;
      }
      if (wp == VK_F4 && (GetKeyState(VK_MENU) & 0x8000)) break;   // Let Alt+F4 close.
      return 0;
    }
    case WM_KEYUP:
    case WM_SYSKEYUP: held[wp & 255] = false; break;
    case WM_KILLFOCUS: memset(held, 0, sizeof held); break;
    case WM_MOUSEWHEEL: wheel += GET_WHEEL_DELTA_WPARAM(wp) / float(WHEEL_DELTA); return 0;
    case WM_LBUTTONDOWN: ++pressesA; return 0;
    case WM_RBUTTONDOWN: ++pressesB; return 0;
    case WM_PAINT: { PAINTSTRUCT ps; BeginPaint(hwnd, &ps); EndPaint(hwnd, &ps); present(); return 0; }
    case WM_ERASEBKGND: return 1;
    case WM_CLOSE: pcQuit = true; return 0;
  }
  return DefWindowProcW(hwnd, msg, wp, lp);
}

void pump() {
  MSG m;
  while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
}

std::string savePath;
std::wstring shotPath;        // --shot file.bmp: self-test, opens the cover, saves a frame, quits.

void writeShot() {
  FILE* f = _wfopen(shotPath.c_str(), L"wb");
  if (!f) return;
  const int row = W * 3, size = 54 + row * H;
  unsigned char head[54] = {'B', 'M'};
  auto put32 = [&](int at, int v) { for (int k = 0; k < 4; ++k) head[at + k] = (unsigned char)(v >> (8 * k)); };
  put32(2, size); put32(10, 54); put32(14, 40); put32(18, W); put32(22, H);
  head[26] = 1; head[28] = 24;
  fwrite(head, 1, 54, f);
  for (int y = H - 1; y >= 0; --y)
    for (int x = 0; x < W; ++x) {
      const uint16_t c = frame[y * W + x];
      const unsigned char px[3] = {(unsigned char)((c & 31) << 3), (unsigned char)(((c >> 5) & 63) << 2), (unsigned char)((c >> 11) << 3)};
      fwrite(px, 1, 3, f);
    }
  fclose(f);
}
}  // namespace

// ---- What the game calls ----------------------------------------------------------------
unsigned long pcMillis() {
  LARGE_INTEGER now;
  QueryPerformanceCounter(&now);
  return (unsigned long)((now.QuadPart - started.QuadPart) * 1000 / freq.QuadPart);
}
void pcDelay(unsigned long ms) {
  pump();
  if (!shotPath.empty()) {
    const unsigned long t = pcMillis();
    if (t > 1200 && t < 2400) wheel += 0.25f;          // Turn the dial: the cover opens.
    if (t > 5000) { writeShot(); pcQuit = true; }
  }
  if (dirty && GetTickCount() - lastPresent >= 15) present();
  Sleep(ms ? DWORD(ms) : 0);
}
void pcBlit(int x, int y, const uint16_t* p, int w, int h) {
  for (int j = 0; j < h; ++j) {
    const int sy = y + j;
    if (sy < 0 || sy >= H) continue;
    for (int i = 0; i < w; ++i) {
      const int sx = x + i;
      if (sx >= 0 && sx < W) frame[sy * W + sx] = p[j * w + i];
    }
  }
  dirty = true;
}
void pcPlayPCM(const int16_t* s, uint32_t n) {
  EnterCriticalSection(&soundLock); clip = s; clipCount = n; clipOffset = 0; LeaveCriticalSection(&soundLock);
}
void pcTone(unsigned hz, unsigned ms) {
  EnterCriticalSection(&soundLock); toneHz = hz; toneUntil = ms ? pcMillis() + ms : 0; LeaveCriticalSection(&soundLock);
}
void pcStopSound() {
  EnterCriticalSection(&soundLock); toneHz = 0; clip = nullptr; clipCount = clipOffset = 0; LeaveCriticalSection(&soundLock);
}
bool pcTakeA() { if (!pressesA) return false; --pressesA; return true; }
bool pcTakeB() { if (!pressesB) return false; --pressesB; return true; }
int pcPadX() { return (down(VK_RIGHT) || down('D')) - (down(VK_LEFT) || down('A')); }
int pcPadY() { return (down(VK_DOWN) || down('S')) - (down(VK_UP) || down('W')); }
float pcDialDelta() {
  // Held E/Q turn the dial steadily, like turning the knob by hand; the wheel turns it in clicks.
  const unsigned long now = pcMillis();
  const float dt = dialAt ? (now - dialAt) / 1000.0f : 0;
  dialAt = now;
  const int dir = (down('E') || down(VK_PRIOR)) - (down('Q') || down(VK_NEXT));
  float d = wheel + dir * 7.0f * (dt > 0.1f ? 0.1f : dt);
  wheel = 0;
  return d;
}
const char* pcSavePath() { return savePath.c_str(); }

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR cmd, int show) {
  {
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    for (int i = 1; i + 1 < argc; ++i) if (!wcscmp(argv[i], L"--shot")) shotPath = argv[i + 1];
    LocalFree(argv);
  }
  QueryPerformanceFrequency(&freq);
  QueryPerformanceCounter(&started);
  timeBeginPeriod(1);
  char exe[MAX_PATH];
  GetModuleFileNameA(nullptr, exe, MAX_PATH);
  savePath = exe;
  savePath = savePath.substr(0, savePath.find_last_of("\\/") + 1) + "night_visitors_save.txt";

  WNDCLASSW wc = {};
  wc.lpfnWndProc = proc;
  wc.hInstance = inst;
  wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
  wc.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
  wc.lpszClassName = L"NightVisitors";
  RegisterClassW(&wc);
  RECT r = {0, 0, W * 3, H * 3};
  AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
  window = CreateWindowW(wc.lpszClassName,
                         L"Night Visitors  |  Q/E или колесо: заслонка   Стрелки/WASD: смотреть   Enter/Пробел: A   Esc: B",
                         WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top,
                         nullptr, nullptr, inst, nullptr);
  ShowWindow(window, show);
  UpdateWindow(window);
  startSound();
  pcRunGame();
  pcStopSound();
  Sleep(60);
  timeEndPeriod(1);
  return 0;
}
