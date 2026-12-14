// Windows shell of the console emulator: the 320x240 panel scaled up in a window, the 16 kHz
// speaker through waveOut, the buttons, dial and tilt on keyboard and mouse, and the power
// states (light sleep, power-off and power-on). The firmware runs on its own thread, the
// input worker on another (as on the P4's two cores); this thread only draws and reads keys.
//
// Command line (all optional):
//   --speed N          console time runs N times faster (0.25..16)
//   --data DIR         where saves and the log go (default: next to the exe)
//   --sd DIR           folder used as the SD card root (default: the repo's sdcard/)
//   --no-sd            boot without an SD card
//   --script "..."     scripted input, see Script below; --script-file FILE reads it from a file
//   --headless         no window on screen and no sound; for scripted runs
//   --scale N          window size, 1..6 times the panel
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <mmsystem.h>
#include <shellapi.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <atomic>
#include <mutex>
#include <string>
#include <vector>
#include <algorithm>
#include "pc/emu.h"

#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif

namespace {
constexpr int W = 320, H = 240;
enum Key : uint16_t { Up = 1, Down = 2, Left = 4, Right = 8, A = 16, B = 32, Menu = 64, Power = 128 };

HWND window = nullptr;
std::wstring exePath, dataDir, sdDir;
bool headless = false, woke = false, noSd = false;
int scale = 3;
std::vector<std::wstring> launchArgs;   // To start again the same way after power-off or F5.

// ---- Clock: console time = scaled real time, continuous across speed changes --------------
LARGE_INTEGER freq;
std::mutex clockLock;
int64_t baseTicks = 0;        // QPC value at the last speed change.
double baseMicros = 0;        // Console microseconds at that moment.
double speed = 1;
int64_t ticks() { LARGE_INTEGER t; QueryPerformanceCounter(&t); return t.QuadPart; }
double consoleMicros() {
  std::lock_guard<std::mutex> g(clockLock);
  return baseMicros + double(ticks() - baseTicks) * 1e6 / double(freq.QuadPart) * speed;
}
void setSpeed(double s) {
  std::lock_guard<std::mutex> g(clockLock);
  const int64_t now = ticks();
  baseMicros += double(now - baseTicks) * 1e6 / double(freq.QuadPart) * speed;
  baseTicks = now;
  speed = s;
}
double currentSpeed() { std::lock_guard<std::mutex> g(clockLock); return speed; }

// ---- Input --------------------------------------------------------------------------------
std::atomic<uint16_t> keyboardKeys{0}, mouseKeys{0}, scriptKeys{0};
std::atomic<int32_t> dialRaw{0};
std::atomic<float> tiltX{0}, tiltY{0};
std::atomic<bool> muted{false};
DWORD startedAt = 0;

bool keyDown(int vk) { return GetAsyncKeyState(vk) & 0x8000; }
uint16_t pollKeyboard() {
  if (headless) return 0;
  // Only while the window has focus, except just after power-on from the off state, when
  // POWER is still held from the previous run and the new window may not be in front yet.
  if (GetForegroundWindow() != window && !(woke && GetTickCount() - startedAt < 3000)) return 0;
  uint16_t k = 0;
  if (keyDown(VK_UP) || keyDown('W')) k |= Up;
  if (keyDown(VK_DOWN) || keyDown('S')) k |= Down;
  if (keyDown(VK_LEFT) || keyDown('A')) k |= Left;
  if (keyDown(VK_RIGHT) || keyDown('D')) k |= Right;
  if (keyDown('Z') || keyDown(VK_SPACE) || keyDown(VK_RETURN)) k |= A;
  if (keyDown('X') || keyDown(VK_BACK)) k |= B;
  if (keyDown(VK_ESCAPE) || keyDown('M') || keyDown(VK_TAB)) k |= Menu;
  if (keyDown('P') || keyDown(VK_END)) k |= Power;
  return k;
}

// Held Q/E turn the dial steadily (Shift: faster); the wheel turns it one detent per notch.
DWORD dialAt = 0;
void pollDialAndTilt() {
  const DWORD now = GetTickCount();
  const float dt = dialAt ? std::min(0.1f, (now - dialAt) / 1000.0f) : 0;
  dialAt = now;
  if (headless || GetForegroundWindow() != window) return;
  const int dir = (keyDown('E') || keyDown(VK_PRIOR)) - (keyDown('Q') || keyDown(VK_NEXT));
  if (dir) {
    static float carry = 0;
    carry += dir * dt * (keyDown(VK_SHIFT) ? 2700.0f : 900.0f);
    const int whole = int(carry);
    carry -= whole;
    dialRaw += whole;
  }
  // I/K/J/L (or the numpad) tilt the console up to 45 degrees; it settles back when released.
  const float tx = float((keyDown('L') || keyDown(VK_NUMPAD6)) - (keyDown('J') || keyDown(VK_NUMPAD4)));
  const float ty = float((keyDown('K') || keyDown(VK_NUMPAD2)) - (keyDown('I') || keyDown(VK_NUMPAD8)));
  const float k = std::min(1.0f, dt * 6);
  tiltX = tiltX + (tx * 0.785f - tiltX) * k;
  tiltY = tiltY + (ty * 0.785f - tiltY) * k;
}

// ---- Script: "<ms> <command> [args]" separated by ';' or new lines ------------------------
//   tap KEY [ms]   press and release (default 80 ms)      KEY: up down left right a b menu power
//   down KEY / up KEY                                      hold / release
//   dial N         turn the dial N detents (negative: the other way)
//   tilt X Y       tilt in degrees (x: right, y: towards you)
//   shot FILE      save the screen as a .bmp (relative to --data)
//   speed N        change the time speed
//   log TEXT       write TEXT to the log
//   quit           close the emulator
struct Step { double at; std::string command, a, b; };
std::vector<Step> script;
size_t scriptNext = 0;
std::vector<std::pair<double, uint16_t>> pendingReleases;

uint16_t keyNamed(const std::string& n) {
  static const char* names[] = {"up", "down", "left", "right", "a", "b", "menu", "power"};
  for (int i = 0; i < 8; ++i) if (_stricmp(n.c_str(), names[i]) == 0) return uint16_t(1u << i);
  return 0;
}
void parseScript(const std::string& text) {
  size_t at = 0;
  while (at <= text.size()) {
    size_t end = text.find_first_of(";\n", at);
    if (end == std::string::npos) end = text.size();
    std::string line = text.substr(at, end - at);
    at = end + 1;
    char cmd[64] = {}, a[512] = {}, b[64] = {};
    double t = 0;
    const int n = sscanf(line.c_str(), " %lf %63s %511s %63s", &t, cmd, a, b);
    if (n < 2) continue;
    if (!strcmp(cmd, "log")) {
      const size_t p = line.find("log");
      snprintf(a, sizeof a, "%s", line.substr(p + 4).c_str());
    }
    script.push_back({t, cmd, a, b});
  }
  std::stable_sort(script.begin(), script.end(), [](const Step& x, const Step& y) { return x.at < y.at; });
}

void writeShot(const std::wstring& path);
void requestQuit();
std::wstring widen(const std::string& s);

void runScript() {
  const double now = consoleMicros() / 1000.0;
  for (auto i = pendingReleases.begin(); i != pendingReleases.end();) {
    if (now >= i->first) { scriptKeys &= uint16_t(~i->second); i = pendingReleases.erase(i); }
    else ++i;
  }
  while (scriptNext < script.size() && script[scriptNext].at <= now) {
    const Step& s = script[scriptNext++];
    if (s.command == "tap") {
      const uint16_t k = keyNamed(s.a);
      scriptKeys |= k;
      pendingReleases.push_back({s.at + (s.b.empty() ? 80 : atof(s.b.c_str())), k});
    } else if (s.command == "down") scriptKeys |= keyNamed(s.a);
    else if (s.command == "up") scriptKeys &= uint16_t(~keyNamed(s.a));
    else if (s.command == "dial") dialRaw += int32_t(atof(s.a.c_str()) * 128);
    else if (s.command == "tilt") { tiltX = float(atof(s.a.c_str()) * 0.01745); tiltY = float(atof(s.b.c_str()) * 0.01745); }
    else if (s.command == "shot") writeShot(dataDir + widen(s.a));
    else if (s.command == "speed") setSpeed(std::max(0.05, std::min(64.0, atof(s.a.c_str()))));
    else if (s.command == "log") emuLog(("script: " + s.a).c_str());
    else if (s.command == "quit") requestQuit();
  }
}

// ---- Power states -------------------------------------------------------------------------
std::atomic<bool> poweredOff{false};
constexpr UINT WM_EMU_RESTART = WM_APP + 1;   // wParam: 1 = woken from power-off.

// ---- Sound: 16 kHz mono like the console's codec, fed by the firmware's speaker logic ------
constexpr int rate = 16000, chunk = 320, chunks = 4;   // 20 ms buffers, 80 ms queued at most.
HWAVEOUT wave = nullptr;
WAVEHDR headers[chunks];
int16_t buffers[chunks][chunk];
HANDLE waveEvent = nullptr;

void fill(int16_t* out) {
  emuMixAudio(out, chunk);
  if (muted || poweredOff) memset(out, 0, chunk * 2);
}
DWORD WINAPI soundThread(void*) {
  SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
  for (;;) {
    WaitForSingleObject(waveEvent, INFINITE);
    for (auto& h : headers) {
      if (!(h.dwFlags & WHDR_DONE)) continue;
      fill(reinterpret_cast<int16_t*>(h.lpData));
      h.dwFlags &= ~WHDR_DONE;
      waveOutWrite(wave, &h, sizeof h);
    }
  }
}
void startSound() {
  waveEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
  WAVEFORMATEX f = {};
  f.wFormatTag = WAVE_FORMAT_PCM; f.nChannels = 1; f.nSamplesPerSec = rate; f.wBitsPerSample = 16;
  f.nBlockAlign = 2; f.nAvgBytesPerSec = rate * 2;
  if (waveOutOpen(&wave, WAVE_MAPPER, &f, DWORD_PTR(waveEvent), 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) {
    emuLog("Sound: no output device");
    wave = nullptr;
    return;
  }
  for (int i = 0; i < chunks; ++i) {
    headers[i] = {};
    headers[i].lpData = reinterpret_cast<LPSTR>(buffers[i]);
    headers[i].dwBufferLength = sizeof buffers[i];
    waveOutPrepareHeader(wave, &headers[i], sizeof headers[i]);
    memset(buffers[i], 0, sizeof buffers[i]);
    waveOutWrite(wave, &headers[i], sizeof headers[i]);
  }
  CreateThread(nullptr, 0, soundThread, nullptr, 0, nullptr);
}

// ---- Screen -------------------------------------------------------------------------------
uint16_t shown[W * H];
bool forcePresent = true;
DWORD lastPresent = 0;

void present() {
  if (!window || headless) return;
  const bool on = emuPanelOn() && !poweredOff;
  static uint16_t black[W * H];
  const uint16_t* frame = on ? emuFrame() : black;
  if (!forcePresent && !memcmp(frame, shown, sizeof shown)) return;
  memcpy(shown, frame, sizeof shown);
  forcePresent = false;
  RECT r;
  GetClientRect(window, &r);
  const int cw = r.right, ch = r.bottom;
  if (cw <= 0 || ch <= 0) return;
  // Whole-number scale where it fits, so the pixels stay square and sharp.
  int s = std::min(cw / W, ch / H), dw, dh;
  if (s >= 1) { dw = W * s; dh = H * s; }
  else if (cw * H < ch * W) { dw = cw; dh = cw * H / W; }
  else { dh = ch; dw = ch * W / H; }
  const int dx = (cw - dw) / 2, dy = (ch - dh) / 2;
  struct { BITMAPINFOHEADER h; DWORD masks[3]; } info = {};
  info.h.biSize = sizeof info.h; info.h.biWidth = W; info.h.biHeight = -H; info.h.biPlanes = 1;
  info.h.biBitCount = 16; info.h.biCompression = BI_BITFIELDS;
  info.masks[0] = 0xF800; info.masks[1] = 0x07E0; info.masks[2] = 0x001F;
  HDC dc = GetDC(window);
  HBRUSH back = (HBRUSH)GetStockObject(BLACK_BRUSH);
  RECT bars[4] = {{0, 0, cw, dy}, {0, dy + dh, cw, ch}, {0, dy, dx, dy + dh}, {dx + dw, dy, cw, dy + dh}};
  for (auto& b : bars) if (b.right > b.left && b.bottom > b.top) FillRect(dc, &b, back);
  SetStretchBltMode(dc, COLORONCOLOR);
  StretchDIBits(dc, dx, dy, dw, dh, 0, 0, W, H, shown, reinterpret_cast<BITMAPINFO*>(&info), DIB_RGB_COLORS, SRCCOPY);
  ReleaseDC(window, dc);
}

void writeShot(const std::wstring& path) {
  FILE* f = _wfopen(path.c_str(), L"wb");
  if (!f) { emuLog("Screenshot: cannot write file"); return; }
  const bool on = emuPanelOn() && !poweredOff;
  const uint16_t* frame = emuFrame();
  const int row = W * 3, size = 54 + row * H;
  unsigned char head[54] = {'B', 'M'};
  auto put32 = [&](int at, int v) { for (int k = 0; k < 4; ++k) head[at + k] = (unsigned char)(v >> (8 * k)); };
  put32(2, size); put32(10, 54); put32(14, 40); put32(18, W); put32(22, H);
  head[26] = 1; head[28] = 24;
  fwrite(head, 1, 54, f);
  std::vector<unsigned char> line(row);
  for (int y = H - 1; y >= 0; --y) {
    for (int x = 0; x < W; ++x) {
      const uint16_t c = on ? frame[y * W + x] : 0;
      const int r5 = c >> 11, g6 = (c >> 5) & 63, b5 = c & 31;
      line[x * 3] = (unsigned char)((b5 * 527 + 23) >> 6);
      line[x * 3 + 1] = (unsigned char)((g6 * 259 + 33) >> 6);
      line[x * 3 + 2] = (unsigned char)((r5 * 527 + 23) >> 6);
    }
    fwrite(line.data(), 1, row, f);
  }
  fclose(f);
}

// ---- Window -------------------------------------------------------------------------------
bool fullscreen = false;
WINDOWPLACEMENT placement = {sizeof placement};

void setTitle() {
  if (headless) return;
  wchar_t t[200], extra[64] = L"";
  const double s = currentSpeed();
  if (s != 1) swprintf(extra, 64, L"   [время x%g]", s);
  swprintf(t, 200, L"Тамагочи ESP32-P4 — эмулятор%ls%ls   |   F1 — управление", extra, muted ? L"   [звук выкл.]" : L"");
  SetWindowTextW(window, t);
}

void resizeTo(int k) {
  if (fullscreen) return;
  scale = std::max(1, std::min(6, k));
  RECT r = {0, 0, W * scale, H * scale};
  AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
  SetWindowPos(window, nullptr, 0, 0, r.right - r.left, r.bottom - r.top, SWP_NOMOVE | SWP_NOZORDER);
}

void toggleFullscreen() {
  const DWORD style = GetWindowLongW(window, GWL_STYLE);
  if (!fullscreen) {
    MONITORINFO mi = {sizeof mi};
    if (GetWindowPlacement(window, &placement) && GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTOPRIMARY), &mi)) {
      SetWindowLongW(window, GWL_STYLE, style & ~WS_OVERLAPPEDWINDOW);
      SetWindowPos(window, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left,
                   mi.rcMonitor.bottom - mi.rcMonitor.top, SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
      fullscreen = true;
    }
  } else {
    SetWindowLongW(window, GWL_STYLE, style | WS_OVERLAPPEDWINDOW);
    SetWindowPlacement(window, &placement);
    SetWindowPos(window, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    fullscreen = false;
  }
  forcePresent = true;
}

const wchar_t* helpText =
    L"Приставка\t\tКлавиатура / мышь\n"
    L"────────────────────────────────────\n"
    L"Крестовина\t\tСтрелки или WASD\n"
    L"A\t\t\tZ, Пробел, Enter, левая кнопка мыши\n"
    L"B\t\t\tX, Backspace, правая кнопка мыши\n"
    L"MENU\t\t\tEsc, M, Tab, средняя кнопка мыши\n"
    L"POWER\t\t\tP или End (коротко — сон, держать 2 с — выкл.,\n"
    L"\t\t\tвключить — держать ~1 с)\n"
    L"Ручка (AS5600)\t\tКолесо мыши, Q / E (с Shift быстрее), PgUp / PgDn\n"
    L"Наклон (MPU6050)\tI / K / J / L или цифровой блок 8 / 2 / 4 / 6\n"
    L"\n"
    L"Эмулятор\n"
    L"────────────────────────────────────\n"
    L"F2 — скорость времени (x1, x2, x4, x8)\n"
    L"F4 — звук вкл./выкл.\n"
    L"F5 — перезагрузка (как вынуть батарею; сохранения остаются)\n"
    L"F11 — полный экран\n"
    L"F12 — снимок экрана (папка shots рядом с exe)\n"
    L"+ / − — размер окна\n";

void quote(std::wstring& line, const std::wstring& arg) {
  line += L" \"";
  for (wchar_t c : arg) { if (c == L'"') line += L'\\'; line += c; }
  line += L'"';
}

// Starts this program again and closes this copy: F5 (cold boot) or POWER after power-off.
void restart(bool fromPowerOff) {
  std::wstring line;
  quote(line, exePath);
  for (auto& a : launchArgs) quote(line, a);
  if (fromPowerOff) line += L" --woke";
  if (!headless) {
    RECT r;
    GetWindowRect(window, &r);
    wchar_t pos[96];
    swprintf(pos, 96, L" --pos %ld %ld %ld %ld", r.left, r.top, r.right - r.left, r.bottom - r.top);
    line += pos;
  }
  STARTUPINFOW si = {sizeof si};
  PROCESS_INFORMATION pi = {};
  AllowSetForegroundWindow(ASFW_ANY);
  if (CreateProcessW(nullptr, &line[0], nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
    WaitForInputIdle(pi.hProcess, 3000);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
  }
  if (wave) waveOutReset(wave);
  ExitProcess(0);
}

std::atomic<bool> quitting{false};
void requestQuit() { quitting = true; if (window) PostMessageW(window, WM_CLOSE, 0, 0); }

LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  switch (msg) {
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN: {
      const bool repeat = lp & (1 << 30);
      if (wp == VK_F4 && (GetKeyState(VK_MENU) & 0x8000)) break;   // Alt+F4 closes.
      if (repeat) return 0;
      switch (wp) {
        case VK_F1: MessageBoxW(hwnd, helpText, L"Управление эмулятором", MB_OK | MB_ICONINFORMATION); break;
        case VK_F2: {
          const double s = currentSpeed();
          setSpeed(s >= 8 ? 1 : s < 1 ? 1 : s * 2);
          setTitle();
          break;
        }
        case VK_F4: muted = !muted; setTitle(); break;
        case VK_F5: restart(false); break;
        case VK_F11: toggleFullscreen(); break;
        case VK_F12: {
          CreateDirectoryW((dataDir + L"shots").c_str(), nullptr);
          SYSTEMTIME t; GetLocalTime(&t);
          wchar_t name[80];
          swprintf(name, 80, L"shots\\shot_%04d%02d%02d_%02d%02d%02d_%03d.bmp", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
          writeShot(dataDir + name);
          break;
        }
        case VK_OEM_PLUS: case VK_ADD: resizeTo(scale + 1); break;
        case VK_OEM_MINUS: case VK_SUBTRACT: resizeTo(scale - 1); break;
      }
      return 0;
    }
    case WM_SYSCHAR: case WM_CHAR: return 0;
    case WM_MOUSEWHEEL: dialRaw += GET_WHEEL_DELTA_WPARAM(wp) * 128 / WHEEL_DELTA; return 0;
    case WM_LBUTTONDOWN: SetCapture(hwnd); mouseKeys |= A; return 0;
    case WM_LBUTTONUP: mouseKeys &= uint16_t(~A); ReleaseCapture(); return 0;
    case WM_RBUTTONDOWN: SetCapture(hwnd); mouseKeys |= B; return 0;
    case WM_RBUTTONUP: mouseKeys &= uint16_t(~B); ReleaseCapture(); return 0;
    case WM_MBUTTONDOWN: SetCapture(hwnd); mouseKeys |= Menu; return 0;
    case WM_MBUTTONUP: mouseKeys &= uint16_t(~Menu); ReleaseCapture(); return 0;
    case WM_KILLFOCUS: mouseKeys = 0; break;
    case WM_SIZE: forcePresent = true; break;
    case WM_PAINT: { PAINTSTRUCT ps; BeginPaint(hwnd, &ps); EndPaint(hwnd, &ps); forcePresent = true; present(); return 0; }
    case WM_ERASEBKGND: return 1;
    case WM_EMU_RESTART: restart(wp == 1); return 0;
    case WM_CLOSE: quitting = true; DestroyWindow(hwnd); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
  }
  return DefWindowProcW(hwnd, msg, wp, lp);
}

// ---- Paths --------------------------------------------------------------------------------
std::wstring widen(const std::string& s) {
  if (s.empty()) return {};
  const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0);
  std::wstring w(n, L'\0');
  MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), &w[0], n);
  return w;
}
std::string narrow(const std::wstring& w) {
  if (w.empty()) return {};
  const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), nullptr, 0, nullptr, nullptr);
  std::string s(n, '\0');
  WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), &s[0], n, nullptr, nullptr);
  return s;
}
std::wstring withSlash(std::wstring d) {
  if (!d.empty() && d.back() != L'\\' && d.back() != L'/') d += L'\\';
  return d;
}
bool isDir(const std::wstring& p) { const DWORD a = GetFileAttributesW(p.c_str()); return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY); }

std::mutex logLock;
FILE* logFile = nullptr;

LONG WINAPI crashed(EXCEPTION_POINTERS* e) {
  char text[200];
  snprintf(text, sizeof text, "CRASH: exception 0x%08lX at %p", e->ExceptionRecord->ExceptionCode, e->ExceptionRecord->ExceptionAddress);
  emuLog(text);
  if (!headless) MessageBoxA(window, text, "Console emulator", MB_OK | MB_ICONERROR);
  return EXCEPTION_EXECUTE_HANDLER;
}

DWORD WINAPI gameThread(void*) {
  emuGameMain();
  return 0;
}
}  // namespace

// ---- What the firmware side calls (emu.h) -------------------------------------------------
unsigned long emuMillis() { return (unsigned long)(uint64_t(consoleMicros()) / 1000); }
uint64_t emuMicros() { return uint64_t(consoleMicros()); }

void emuSleep(unsigned long ms) {
  if (!ms) { SwitchToThread(); return; }
  // Console milliseconds to real time; a high-resolution timer keeps short frames accurate.
  const double real = ms / currentSpeed();
  thread_local HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
  if (timer) {
    LARGE_INTEGER due;
    due.QuadPart = -std::max<LONGLONG>(1, LONGLONG(real * 10000));
    if (SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE)) { WaitForSingleObject(timer, INFINITE); return; }
  }
  Sleep(real < 1 ? 0 : DWORD(real));
}

uint16_t emuRawKeys() { return keyboardKeys.load() | mouseKeys.load() | scriptKeys.load(); }
int32_t emuDialRaw() { return dialRaw.load(); }
void emuTilt(float* x, float* y, float* z) {
  const float ax = tiltX, ay = tiltY;
  *x = 9.81f * sinf(ax);
  *y = 9.81f * sinf(ay);
  *z = 9.81f * cosf(ax) * cosf(ay);
}

void emuLightSleep() {
  emuLog("Sleep: screen off until POWER");
  while (!(emuRawKeys() & Power)) emuSleep(10);
}

void emuDeepSleep() {
  emuLog("Power off: press POWER to turn on");
  poweredOff = true;
  forcePresent = true;
  if (headless) { if (logFile) fflush(logFile); ExitProcess(0); }
  while (emuRawKeys() & Power) emuSleep(10);    // The press that switched it off.
  while (!(emuRawKeys() & Power)) emuSleep(10);
  PostMessageW(window, WM_EMU_RESTART, 1, 0);
  for (;;) Sleep(INFINITE);
}

bool emuWokeFromDeepSleep() { return woke; }

FILE* emuOpenData(const char* name, const char* mode) { return _wfopen((dataDir + widen(name)).c_str(), widen(mode).c_str()); }
bool emuReplaceData(const char* from, const char* to) {
  return MoveFileExW((dataDir + widen(from)).c_str(), (dataDir + widen(to)).c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
}
FILE* emuOpenSd(const char* path, const char* mode) {
  if (sdDir.empty()) return nullptr;
  std::wstring p = widen(path);
  while (!p.empty() && (p[0] == L'/' || p[0] == L'\\')) p.erase(0, 1);
  for (auto& c : p) if (c == L'/') c = L'\\';
  return _wfopen((sdDir + p).c_str(), widen(mode).c_str());
}
bool emuSdPresent() { return !sdDir.empty(); }

void emuLog(const char* text) {
  std::lock_guard<std::mutex> g(logLock);
  char stamp[32];
  const unsigned long ms = emuMillis();
  snprintf(stamp, sizeof stamp, "[%6lu.%03lu] ", ms / 1000, ms % 1000);
  if (logFile) { fputs(stamp, logFile); fputs(text, logFile); fputc('\n', logFile); fflush(logFile); }
  OutputDebugStringA(text);
  OutputDebugStringA("\n");
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int show) {
  QueryPerformanceFrequency(&freq);
  baseTicks = ticks();
  startedAt = GetTickCount();
  timeBeginPeriod(1);
  SetUnhandledExceptionFilter(crashed);

  wchar_t exe[MAX_PATH];
  GetModuleFileNameW(nullptr, exe, MAX_PATH);
  exePath = exe;
  const std::wstring exeDir = exePath.substr(0, exePath.find_last_of(L"\\/") + 1);
  dataDir = exeDir;
  int posX = CW_USEDEFAULT, posY = CW_USEDEFAULT, posW = 0, posH = 0;
  std::string scriptText;
  double startSpeed = 1;
  {
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    for (int i = 1; i < argc; ++i) {
      const std::wstring a = argv[i];
      const bool more = i + 1 < argc;
      if (a == L"--woke") { woke = true; continue; }
      if (a == L"--pos" && i + 4 < argc) {
        posX = _wtoi(argv[i + 1]); posY = _wtoi(argv[i + 2]); posW = _wtoi(argv[i + 3]); posH = _wtoi(argv[i + 4]);
        i += 4;
        continue;
      }
      launchArgs.push_back(a);
      if (a == L"--headless") headless = true;
      else if (a == L"--no-sd") noSd = true;
      else if (a == L"--speed" && more) { launchArgs.push_back(argv[++i]); startSpeed = std::max(0.05, std::min(64.0, _wtof(argv[i]))); }
      else if (a == L"--scale" && more) { launchArgs.push_back(argv[++i]); scale = std::max(1, std::min(6, _wtoi(argv[i]))); }
      else if (a == L"--data" && more) { launchArgs.push_back(argv[++i]); dataDir = withSlash(argv[i]); }
      else if (a == L"--sd" && more) { launchArgs.push_back(argv[++i]); sdDir = withSlash(argv[i]); }
      else if (a == L"--script" && more) { launchArgs.pop_back(); scriptText += narrow(argv[++i]) + "\n"; }
      else if (a == L"--script-file" && more) {
        launchArgs.pop_back();
        if (FILE* f = _wfopen(argv[++i], L"rb")) {
          char buf[4096]; size_t n;
          while ((n = fread(buf, 1, sizeof buf, f)) > 0) scriptText.append(buf, n);
          fclose(f);
          scriptText += "\n";
        }
      }
    }
    LocalFree(argv);
  }
  CreateDirectoryW(dataDir.c_str(), nullptr);
  // The SD card: --sd, else the repo's sdcard/ found above the exe.
  if (noSd) sdDir.clear();
  else if (sdDir.empty()) {
    std::wstring d = exeDir;
    for (int up = 0; up < 5 && sdDir.empty(); ++up) {
      if (isDir(d + L"sdcard\\tamagotchi")) sdDir = d + L"sdcard\\";
      const size_t cut = d.find_last_of(L"\\/", d.size() - 2);
      if (cut == std::wstring::npos) break;
      d = d.substr(0, cut + 1);
    }
  }
  // A woken copy appends to the log of the run it continues.
  logFile = _wfopen((dataDir + L"console_log.txt").c_str(), woke ? L"ab" : L"wb");
  setSpeed(startSpeed);
  parseScript(scriptText);
  emuLog(woke ? "Boot: woken from power-off" : "Boot: power on");
  emuLog(sdDir.empty() ? "SD card: none" : ("SD card: " + narrow(sdDir)).c_str());

  WNDCLASSW wc = {};
  wc.lpfnWndProc = proc;
  wc.hInstance = inst;
  wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
  wc.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
  wc.lpszClassName = L"TamagotchiP4Emulator";
  RegisterClassW(&wc);
  RECT r = {0, 0, W * scale, H * scale};
  AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
  if (!posW) { posW = r.right - r.left; posH = r.bottom - r.top; }
  window = CreateWindowW(wc.lpszClassName, L"", WS_OVERLAPPEDWINDOW, posX, posY, posW, posH, nullptr, nullptr, inst, nullptr);
  setTitle();
  if (!headless) {
    ShowWindow(window, show);
    UpdateWindow(window);
    SetForegroundWindow(window);
    startSound();
  }

  // The firmware's own task, with room like a desktop thread rather than the P4's 8 KB.
  HANDLE game = CreateThread(nullptr, 16 << 20, gameThread, nullptr, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr);
  if (!game) { emuLog("Cannot start the firmware thread"); return 1; }

  // Read input and present: ~250 times a second for input, the screen when it changed.
  MSG m;
  while (!quitting) {
    MsgWaitForMultipleObjects(0, nullptr, FALSE, 4, QS_ALLINPUT);
    while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
      if (m.message == WM_QUIT) quitting = true;
      TranslateMessage(&m);
      DispatchMessageW(&m);
    }
    keyboardKeys = pollKeyboard();
    pollDialAndTilt();
    runScript();
    const DWORD now = GetTickCount();
    if (now - lastPresent >= 15) { lastPresent = now; present(); }
  }
  emuLog("Emulator closed");
  if (logFile) fflush(logFile);
  if (wave) waveOutReset(wave);
  timeEndPeriod(1);
  ExitProcess(0);
}
