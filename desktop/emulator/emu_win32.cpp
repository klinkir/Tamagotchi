// Windows side of the Tamagotchi emulator: the window, keyboard, dial, sound and power.
// The firmware runs on its own thread (emuFirmwareMain) exactly as on the console.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <mmsystem.h>
#include <atomic>
#include <thread>
#include <mutex>
#include <random>
#include <string>
#include <cstdio>
#include <cstring>
#include "stubs/emu.h"

void emuFirmwareMain();

namespace {
// Controls bits, as in include/input_core.h.
enum : uint16_t {kUp=1,kDown=2,kLeft=4,kRight=8,kA=16,kB=32,kMenu=64,kPower=128};
constexpr int W=320,H=240,HINT_H=36;

LARGE_INTEGER qpcFreq,qpcStart;
HWND window=nullptr;
std::atomic<const uint16_t*> frame{nullptr};
// What the window shows: the frame, with anything the firmware lays over it (the doors of
// the game opening). Refreshed every 16 ms, even while the window is minimized.
std::atomic<bool(*)(const uint16_t*,uint16_t*)> compose{nullptr};
std::mutex shownLock;uint16_t shown[W*H];
void refreshShown(){
 const uint16_t* f=frame.load();if(!f)return;
 static uint16_t over[W*H];auto c=compose.load();const bool on=c&&c(f,over);
 std::lock_guard<std::mutex> g(shownLock);memcpy(shown,on?over:f,sizeof shown);
}
std::atomic<bool> panel{false},asleepDeep{false};
std::atomic<uint16_t> keys{0};
std::atomic<int32_t> dialPos{0};
std::mutex rngLock;std::mt19937 rng{12345};
bool woke=false;
char home[MAX_PATH]={};
uint32_t pixels[W*H];

void (*audioFill)(int16_t*,int)=nullptr;

struct Binding{int vk;uint16_t key;};
const Binding bindings[]={
 {VK_UP,kUp},{'W',kUp},{VK_DOWN,kDown},{'S',kDown},{VK_LEFT,kLeft},{'A',kLeft},{VK_RIGHT,kRight},{'D',kRight},
 {'Z',kA},{VK_SPACE,kA},{VK_RETURN,kA},{'K',kA},
 {'X',kB},{VK_BACK,kB},{'J',kB},
 {VK_ESCAPE,kMenu},{'M',kMenu},
 {'P',kPower},
};
bool down(int vk){return (GetAsyncKeyState(vk)&0x8000)!=0;}

// ---- Autotest: --script file presses keys and saves screenshots instead of the keyboard.
// One step per line: "wait 500", "press A" (A B up down left right menu power, 120 ms),
// "hold E 800" (any key name or Q/E for the dial), "shot name" (BMP into the script's folder), "quit".
std::atomic<bool> scripted{false},scriptQ{false},scriptE{false};
std::atomic<uint16_t> scriptKeys{0};
std::string scriptPath,shotDir;
uint16_t keyByName(const std::string& n){
 if(n=="up")return kUp;if(n=="down")return kDown;if(n=="left")return kLeft;if(n=="right")return kRight;
 if(n=="A")return kA;if(n=="B")return kB;if(n=="menu")return kMenu;if(n=="power")return kPower;return 0;
}
void saveShot(const std::string& name){
 std::lock_guard<std::mutex> lockShown(shownLock);const uint16_t* f=frame.load()?shown:nullptr;
 std::string p=shotDir+name+".bmp";FILE* o=fopen(p.c_str(),"wb");if(!o)return;
 BITMAPFILEHEADER fh{};BITMAPINFOHEADER ih{};
 ih.biSize=sizeof(ih);ih.biWidth=W;ih.biHeight=-H;ih.biPlanes=1;ih.biBitCount=24;ih.biCompression=BI_RGB;
 const int row=W*3;fh.bfType=0x4d42;fh.bfOffBits=sizeof(fh)+sizeof(ih);fh.bfSize=fh.bfOffBits+row*H;
 fwrite(&fh,sizeof(fh),1,o);fwrite(&ih,sizeof(ih),1,o);
 static uint8_t line[W*3];
 for(int y=0;y<H;y++){for(int x=0;x<W;x++){const uint16_t c=(f&&panel)?f[y*W+x]:0;
   line[x*3]=uint8_t((c&31)*255/31);line[x*3+1]=uint8_t(((c>>5)&63)*255/63);line[x*3+2]=uint8_t(((c>>11)&31)*255/31);}
   fwrite(line,1,row,o);}
 fclose(o);
}
void scriptThread(){
 FILE* f=fopen(scriptPath.c_str(),"r");if(!f)ExitProcess(2);
 char buf[256];
 while(fgets(buf,sizeof(buf),f)){
   char cmd[32]={},arg[64]={};int ms=0;
   if(sscanf(buf,"%31s %63s %d",cmd,arg,&ms)<1||cmd[0]=='#')continue;
   const std::string c=cmd,a=arg;
   if(c=="wait")Sleep(atoi(arg));
   else if(c=="shot")saveShot(a);
   else if(c=="quit")ExitProcess(0);
   else if(c=="press"||c=="hold"){
     const int t=c=="press"?120:ms;
     if(a=="E"||a=="Q"){(a=="E"?scriptE:scriptQ)=true;Sleep(t);scriptE=scriptQ=false;}
     else{scriptKeys=scriptKeys|keyByName(a);Sleep(t);scriptKeys=scriptKeys&~keyByName(a);}
     Sleep(60);
   }
 }
 fclose(f);ExitProcess(0);
}

// Keyboard and the dial, every 2 ms while the window has focus (or from the autotest script).
// Q/E: a tap turns the dial one menu step (128 units of 4096 per turn). Held, it keeps
// turning and speeds up like a hand: from about a third of a turn per second to one and a
// half turns per second within a second; Shift doubles it. The mouse wheel: a step per notch.
void inputThread(){
 bool qWas=false,eWas=false;uint32_t heldSince=0,last=Emu::millis();int carry=0;
 for(;;){
   const bool focus=!scripted&&window&&GetForegroundWindow()==window;
   uint16_t k=0;
   if(focus)for(const auto& b:bindings)if(down(b.vk))k|=b.key;
   keys=scripted?scriptKeys.load():k;
   const bool q=scripted?scriptQ.load():focus&&down('Q');
   const bool e=scripted?scriptE.load():focus&&down('E');
   const uint32_t now=Emu::millis(),dt=now-last;last=now;
   if(q!=qWas||e!=eWas){
     if(e&&!eWas)dialPos+=128;
     if(q&&!qWas)dialPos-=128;
     heldSince=now;qWas=q;eWas=e;carry=0;
   }else if((q||e)&&now-heldSince>=250){
     int speed=std::min(6000,1500+int(now-heldSince-250)*6);   // units per second
     if(focus&&down(VK_SHIFT))speed*=2;
     carry+=speed*int(dt);const int step=carry/1000;carry%=1000;
     dialPos+=e?step:-step;
   }
   Sleep(2);
 }
}

// 16 kHz mono through waveOut, four 20 ms buffers in flight.
void audioThread(){
 WAVEFORMATEX f{};f.wFormatTag=WAVE_FORMAT_PCM;f.nChannels=1;f.nSamplesPerSec=16000;f.wBitsPerSample=16;
 f.nBlockAlign=2;f.nAvgBytesPerSec=32000;
 HANDLE ready=CreateEvent(nullptr,FALSE,FALSE,nullptr);
 HWAVEOUT out;
 if(waveOutOpen(&out,WAVE_MAPPER,&f,(DWORD_PTR)ready,0,CALLBACK_EVENT)!=MMSYSERR_NOERROR)return;
 constexpr int N=4,S=320;
 static int16_t data[N][S];WAVEHDR hdr[N]{};
 for(int i=0;i<N;i++){
   audioFill(data[i],S);
   hdr[i].lpData=(LPSTR)data[i];hdr[i].dwBufferLength=sizeof(data[i]);
   waveOutPrepareHeader(out,&hdr[i],sizeof(WAVEHDR));waveOutWrite(out,&hdr[i],sizeof(WAVEHDR));
 }
 for(;;){
   WaitForSingleObject(ready,50);
   for(int i=0;i<N;i++)if(hdr[i].dwFlags&WHDR_DONE){
     audioFill(data[i],S);hdr[i].dwFlags&=~WHDR_DONE;waveOutWrite(out,&hdr[i],sizeof(WAVEHDR));
   }
 }
}

RECT screenRect(const RECT& client){
 const int cw=client.right-client.left,ch=client.bottom-client.top-HINT_H;
 int scale=std::max(1,std::min(cw/W,ch/H));
 const int w=W*scale,h=H*scale;
 const int x=(cw-w)/2,y=std::max(0,(ch-h)/2);
 return {x,y,x+w,y+h};
}

void render(HWND hwnd,HDC dc){
 RECT client;GetClientRect(hwnd,&client);
 const RECT s=screenRect(client);
 HDC mem=CreateCompatibleDC(dc);
 HBITMAP bmp=CreateCompatibleBitmap(dc,client.right,client.bottom);
 HGDIOBJ old=SelectObject(mem,bmp);
 HBRUSH back=CreateSolidBrush(RGB(24,24,28));FillRect(mem,&client,back);DeleteObject(back);
 std::lock_guard<std::mutex> lockShown(shownLock);const uint16_t* f=frame.load()?shown:nullptr;
 if(f&&panel){
   for(int i=0;i<W*H;i++){const uint16_t c=f[i];
     const uint32_t r=((c>>11)&31)*255/31,g=((c>>5)&63)*255/63,b=(c&31)*255/31;pixels[i]=(r<<16)|(g<<8)|b;}
   BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(bi.bmiHeader);bi.bmiHeader.biWidth=W;bi.bmiHeader.biHeight=-H;
   bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
   SetStretchBltMode(mem,COLORONCOLOR);
   StretchDIBits(mem,s.left,s.top,s.right-s.left,s.bottom-s.top,0,0,W,H,pixels,&bi,DIB_RGB_COLORS,SRCCOPY);
 }else{
   HBRUSH black=CreateSolidBrush(RGB(0,0,0));FillRect(mem,&s,black);DeleteObject(black);
   if(asleepDeep){
     SetBkMode(mem,TRANSPARENT);SetTextColor(mem,RGB(120,120,130));
     RECT t=s;DrawTextW(mem,L"Приставка выключена. Нажмите P, чтобы включить (удерживайте около секунды).",-1,&t,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
   }
 }
 HFONT font=(HFONT)GetStockObject(DEFAULT_GUI_FONT);SelectObject(mem,font);
 SetBkMode(mem,TRANSPARENT);SetTextColor(mem,RGB(170,170,180));
 RECT hint{8,client.bottom-HINT_H,client.right-8,client.bottom};
 DrawTextW(mem,L"Стрелки / WASD — крестовина     Z, Пробел, Enter — A     X, Backspace — B     Q / E, колесо мыши — крутилка (Shift — быстрее)\n"
               L"Esc — MENU (пауза)     P — POWER: нажать — сон, удерживать 2 с — выключить",-1,&hint,DT_CENTER|DT_WORDBREAK);
 BitBlt(dc,0,0,client.right,client.bottom,mem,0,0,SRCCOPY);
 SelectObject(mem,old);DeleteObject(bmp);DeleteDC(mem);
}
void paint(HWND hwnd){PAINTSTRUCT ps;HDC dc=BeginPaint(hwnd,&ps);render(hwnd,dc);EndPaint(hwnd,&ps);}

LRESULT CALLBACK proc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
 switch(msg){
   case WM_TIMER:refreshShown();InvalidateRect(hwnd,nullptr,FALSE);return 0;
   case WM_PAINT:paint(hwnd);return 0;
   case WM_PRINTCLIENT:render(hwnd,(HDC)wp);return 0;   // screenshots of the window (PrintWindow)
   case WM_ERASEBKGND:return 1;
   case WM_MOUSEWHEEL:dialPos+=GET_WHEEL_DELTA_WPARAM(wp)*128/WHEEL_DELTA;return 0;   // touchpads send smaller steps
   case WM_GETMINMAXINFO:{auto* m=(MINMAXINFO*)lp;RECT r{0,0,W,H+HINT_H};AdjustWindowRect(&r,WS_OVERLAPPEDWINDOW,FALSE);
     m->ptMinTrackSize.x=r.right-r.left;m->ptMinTrackSize.y=r.bottom-r.top;return 0;}
   case WM_SYSKEYDOWN:if(wp==VK_F10)return 0;break;   // F10 would open the window menu
   case WM_DESTROY:ExitProcess(0);
 }
 return DefWindowProcW(hwnd,msg,wp,lp);
}
}  // namespace

namespace Emu {
uint32_t millis(){LARGE_INTEGER n;QueryPerformanceCounter(&n);return uint32_t((n.QuadPart-qpcStart.QuadPart)*1000/qpcFreq.QuadPart);}
uint32_t micros(){LARGE_INTEGER n;QueryPerformanceCounter(&n);return uint32_t((n.QuadPart-qpcStart.QuadPart)*1000000/qpcFreq.QuadPart);}
void sleepMs(uint32_t ms){Sleep(ms);}
bool pinLow(int pin){
 const uint16_t k=keys.load();
 switch(pin){   // GPIOs of the P4 board, include/board_pins.h
   case 4:return k&kUp; case 5:return k&kDown; case 26:return k&kLeft; case 27:return k&kRight;
   case 33:return k&kA; case 32:return k&kB; case 28:return k&kMenu; case 2:return k&kPower;
 }
 return false;
}
uint16_t dialAngle(){return uint16_t(dialPos.load()&4095);}
uint32_t random32(){std::lock_guard<std::mutex> g(rngLock);return rng();}
void seed(uint32_t s){std::lock_guard<std::mutex> g(rngLock);rng.seed(s);}
void startThread(void(*fn)(void*),void* arg){std::thread(fn,arg).detach();}
void attachFrame(const uint16_t* f,bool(*c)(const uint16_t*,uint16_t*)){compose=c;frame=f;}
void panelOn(bool on){panel=on;}
void startAudio(void(*fill)(int16_t*,int)){if(audioFill)return;audioFill=fill;std::thread(audioThread).detach();}
[[noreturn]] void deepSleep(){
 panel=false;asleepDeep=true;
 while(pinLow(2))Sleep(5);     // let go of POWER first
 while(!pinLow(2))Sleep(5);    // then wait for the next press
 // Start over, as the chip does after deep sleep: setup() runs again and checks POWER is held.
 wchar_t exe[MAX_PATH];GetModuleFileNameW(nullptr,exe,MAX_PATH);
 std::wstring cmd=L"\"";cmd+=exe;cmd+=L"\" --woke";
 STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};
 if(CreateProcessW(exe,&cmd[0],nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&pi)){CloseHandle(pi.hThread);CloseHandle(pi.hProcess);}
 ExitProcess(0);
}
bool wokeFromDeepSleep(){return woke;}
const char* homeDir(){return home;}
void debugText(const char* s){
 OutputDebugStringA(s);OutputDebugStringA("\n");
 if(scripted){   // autotest: keep the firmware's Serial output next to the screenshots
   static std::mutex m;std::lock_guard<std::mutex> g(m);
   if(FILE* f=fopen((shotDir+"serial.log").c_str(),"a")){fprintf(f,"%u %s\n",millis(),s);fclose(f);}
 }
}
}  // namespace Emu

int WINAPI WinMain(HINSTANCE inst,HINSTANCE,LPSTR cmd,int show){
 QueryPerformanceFrequency(&qpcFreq);QueryPerformanceCounter(&qpcStart);
 timeBeginPeriod(1);
 woke=cmd&&strstr(cmd,"--woke");
 if(const char* s=cmd?strstr(cmd,"--script "):nullptr){
   scriptPath=s+9;while(!scriptPath.empty()&&(scriptPath.back()==' '||scriptPath.back()=='"'))scriptPath.pop_back();
   if(!scriptPath.empty()&&scriptPath[0]=='"')scriptPath.erase(0,1);
   const size_t slash=scriptPath.find_last_of("\\/");shotDir=slash==std::string::npos?"":scriptPath.substr(0,slash+1);
   scripted=true;
 }
 GetModuleFileNameA(nullptr,home,MAX_PATH);
 if(char* slash=strrchr(home,'\\'))slash[1]=0;
 rng.seed(uint32_t(GetTickCount()));

 WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=inst;wc.lpszClassName=L"TamagotchiEmu";
 wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hIcon=LoadIcon(nullptr,IDI_APPLICATION);
 RegisterClassW(&wc);
 RECT r{0,0,W*3,H*3+HINT_H};AdjustWindowRect(&r,WS_OVERLAPPEDWINDOW,FALSE);
 window=CreateWindowW(wc.lpszClassName,L"Тамагочи — эмулятор приставки ESP32-P4",WS_OVERLAPPEDWINDOW,
   CW_USEDEFAULT,CW_USEDEFAULT,r.right-r.left,r.bottom-r.top,nullptr,nullptr,inst,nullptr);
 if(cmd&&strstr(cmd,"--offscreen")){   // autotest of the window itself: drawn, but off the screen
   SetWindowPos(window,nullptr,-5000,-5000,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);ShowWindow(window,SW_SHOWNOACTIVATE);
 }else if(scripted)ShowWindow(window,SW_SHOWMINNOACTIVE);   // autotest: stay out of the way
 else{ShowWindow(window,show);SetForegroundWindow(window);}
 SetTimer(window,1,16,nullptr);

 std::thread(inputThread).detach();
 // After a power-off the firmware checks at once whether POWER is still held:
 // let the keyboard be read before it starts.
 if(woke){MSG m;const DWORD until=GetTickCount()+150;while(GetTickCount()<until){while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageW(&m);}Sleep(5);}}
 std::thread(emuFirmwareMain).detach();
 if(scripted)std::thread(scriptThread).detach();

 MSG m;
 while(GetMessageW(&m,nullptr,0,0)>0){TranslateMessage(&m);DispatchMessageW(&m);}
 return 0;
}
