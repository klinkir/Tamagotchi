#pragma once
// Emulator version of include/p4_display.h: the same 320x240 RGB565 frame and API,
// but instead of SPI to the ILI9341 the window (emu_win32.cpp) shows the frame directly.
// The game-opening doors (game_open.h) are laid over it by the window, as the board's
// driver does band by band on the way to the panel.
#include <atomic>
#include "emu.h"
#include "game_open.h"
class P4Display : public GFXcanvas16 {
public:
  static constexpr int W=320,H=240,BAND=16,BANDS=H/BAND;
private:
  // Bands drawn while the doors are shut: the doors open once the game has drawn them all.
  static void mark(int y0,int y1){
    if(!GameOpen::busy())return;
    if(y1<y0){int t=y0;y0=y1;y1=t;}
    if(y1<0||y0>=H)return;if(y0<0)y0=0;if(y1>=H)y1=H-1;
    const int a=y0/BAND,b=y1/BAND;GameOpen::noteDrawn(((2u<<b)-1)&~((1u<<a)-1));
  }
  static bool compose(const uint16_t* frame,uint16_t* out){
    static GameOpen::Pose doors;
    if(!GameOpen::busy()||!GameOpen::pose(doors))return false;
    for(int y=0;y<H;y++)GameOpen::row(doors,y,frame+y*W,out+y*W);
    return true;
  }
public:
  struct Style {int16_t x,y;uint16_t fg,bg;uint8_t sx,sy;};
  Style saveStyle(){return {cursor_x,cursor_y,textcolor,textbgcolor,textsize_x,textsize_y};}
  void restoreStyle(Style s){cursor_x=s.x;cursor_y=s.y;textcolor=s.fg;textbgcolor=s.bg;textsize_x=s.sx;textsize_y=s.sy;}
  bool ready=false;
  P4Display():GFXcanvas16(320,240){}
  static uint16_t color565(uint8_t r,uint8_t g,uint8_t b){return ((r&248)<<8)|((g&252)<<3)|(b>>3);}
  void begin(uint32_t){
    if(!buffer)return;
    Emu::attachFrame(buffer,compose);Emu::panelOn(true);ready=true;GameOpen::available=true;
  }
  void setRotation(uint8_t){}
  void drawPixel(int16_t x,int16_t y,uint16_t c) override {
    if(x<0||y<0||x>=W||y>=H)return;buffer[y*W+x]=c;mark(y,y);
  }
  void drawFastHLine(int16_t x,int16_t y,int16_t w,uint16_t c) override {
    if(y<0||y>=H||w<=0)return;if(x<0){w+=x;x=0;}if(x+w>W)w=W-x;if(w<=0)return;
    uint16_t* p=buffer+y*W+x;for(int i=0;i<w;i++)p[i]=c;mark(y,y);
  }
  void drawFastVLine(int16_t x,int16_t y,int16_t h,uint16_t c) override {
    if(x<0||x>=W||h<=0)return;if(y<0){h+=y;y=0;}if(y+h>H)h=H-y;if(h<=0)return;
    uint16_t* p=buffer+y*W+x;for(int i=0;i<h;i++)p[i*W]=c;mark(y,y+h-1);
  }
  void fillRect(int16_t x,int16_t y,int16_t w,int16_t h,uint16_t c) override {
    if(w<=0||h<=0)return;if(x<0){w+=x;x=0;}if(y<0){h+=y;y=0;}if(x+w>W)w=W-x;if(y+h>H)h=H-y;if(w<=0||h<=0)return;
    for(int j=0;j<h;j++){uint16_t* p=buffer+(y+j)*W+x;for(int i=0;i<w;i++)p[i]=c;}mark(y,y+h-1);
  }
  void fillScreen(uint16_t c) override {fillRect(0,0,W,H,c);}
  void drawRGBBitmap(int16_t x,int16_t y,const uint16_t* p,int16_t w,int16_t h){
    const int left=x<0?-x:0,right=x+w>W?W-x:w;if(left>=right)return;
    int top=H,bottom=-1;
    for(int j=0;j<h;j++){if(y+j<0||y+j>=H)continue;memcpy(buffer+(y+j)*W+x+left,p+j*w+left,(right-left)*2);if(top>y+j)top=y+j;bottom=y+j;}
    if(bottom>=top)mark(top,bottom);
  }
  void drawRGBBitmap(int16_t x,int16_t y,uint16_t* p,int16_t w,int16_t h){drawRGBBitmap(x,y,(const uint16_t*)p,w,h);}
  bool pending() const {return false;}
  bool flushBand(){return false;}
  void sleepPanel(bool sleep){if(ready)Emu::panelOn(!sleep);}
  void copyFrame(uint16_t* dest){memcpy(dest,buffer,W*H*2);}
};
