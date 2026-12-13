#pragma once
// Emulator version of include/p4_display.h: the same 320x240 RGB565 frame and API,
// but instead of SPI to the ILI9341 the window (emu_win32.cpp) shows the frame directly.
#include <atomic>
#include "emu.h"
class P4Display : public GFXcanvas16 {
public:
  static constexpr int W=320,H=240,BAND=16,BANDS=H/BAND;
  struct Style {int16_t x,y;uint16_t fg,bg;uint8_t sx,sy;};
  Style saveStyle(){return {cursor_x,cursor_y,textcolor,textbgcolor,textsize_x,textsize_y};}
  void restoreStyle(Style s){cursor_x=s.x;cursor_y=s.y;textcolor=s.fg;textbgcolor=s.bg;textsize_x=s.sx;textsize_y=s.sy;}
  bool ready=false;
  P4Display():GFXcanvas16(320,240){}
  static uint16_t color565(uint8_t r,uint8_t g,uint8_t b){return ((r&248)<<8)|((g&252)<<3)|(b>>3);}
  void begin(uint32_t){
    if(!buffer)return;
    Emu::attachFrame(buffer);Emu::panelOn(true);ready=true;
  }
  void setRotation(uint8_t){}
  void drawPixel(int16_t x,int16_t y,uint16_t c) override {
    if(x<0||y<0||x>=W||y>=H)return;buffer[y*W+x]=c;
  }
  void drawFastHLine(int16_t x,int16_t y,int16_t w,uint16_t c) override {
    if(y<0||y>=H||w<=0)return;if(x<0){w+=x;x=0;}if(x+w>W)w=W-x;if(w<=0)return;
    uint16_t* p=buffer+y*W+x;for(int i=0;i<w;i++)p[i]=c;
  }
  void drawFastVLine(int16_t x,int16_t y,int16_t h,uint16_t c) override {
    if(x<0||x>=W||h<=0)return;if(y<0){h+=y;y=0;}if(y+h>H)h=H-y;if(h<=0)return;
    uint16_t* p=buffer+y*W+x;for(int i=0;i<h;i++)p[i*W]=c;
  }
  void fillRect(int16_t x,int16_t y,int16_t w,int16_t h,uint16_t c) override {
    if(w<=0||h<=0)return;if(x<0){w+=x;x=0;}if(y<0){h+=y;y=0;}if(x+w>W)w=W-x;if(y+h>H)h=H-y;if(w<=0||h<=0)return;
    for(int j=0;j<h;j++){uint16_t* p=buffer+(y+j)*W+x;for(int i=0;i<w;i++)p[i]=c;}
  }
  void fillScreen(uint16_t c) override {fillRect(0,0,W,H,c);}
  void drawRGBBitmap(int16_t x,int16_t y,const uint16_t* p,int16_t w,int16_t h){
    const int left=x<0?-x:0,right=x+w>W?W-x:w;if(left>=right)return;
    for(int j=0;j<h;j++){if(y+j<0||y+j>=H)continue;memcpy(buffer+(y+j)*W+x+left,p+j*w+left,(right-left)*2);}
  }
  void drawRGBBitmap(int16_t x,int16_t y,uint16_t* p,int16_t w,int16_t h){drawRGBBitmap(x,y,(const uint16_t*)p,w,h);}
  bool pending() const {return false;}
  bool flushBand(){return false;}
  void sleepPanel(bool sleep){if(ready)Emu::panelOn(!sleep);}
  void copyFrame(uint16_t* dest){memcpy(dest,buffer,W*H*2);}
};
