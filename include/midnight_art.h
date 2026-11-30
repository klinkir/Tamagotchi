#pragma once
#include "midnight_font.h"
namespace MidnightArt {
static void text(GFXcanvas1&c,int x,int y,const char*s,int scale=1,int ink=1){
 int start=x;
 while(*s){uint32_t cp=(uint8_t)*s++;if(cp>=0xc0){uint8_t b=(uint8_t)*s;if(!b)break;s++;cp=((cp&31)<<6)|(b&63);}
  if(cp=='\n'){x=start;y+=14*scale;continue;}
  int idx=cp>=32&&cp<=126?cp-32:cp>=0x410&&cp<=0x44f?95+cp-0x410:cp==0x401?159:cp==0x451?160:'?'-32;
  for(int row=0;row<13;row++){uint8_t bits=pgm_read_byte(&midnightFont[idx][row]);for(int col=0;col<7;col++)if(bits&(64>>col))c.fillRect(x+col*scale,y+row*scale,scale,scale,ink);}
  x+=7*scale;
 }
}
static void stipple(GFXcanvas1&c,int x,int y,int w,int h,int spacing=4){for(int j=y;j<y+h;j+=spacing)for(int i=x+((j/spacing)%2)*2;i<x+w;i+=spacing)c.drawPixel(i,j,1);}
static void bolts(GFXcanvas1&c,int x,int y,int w,int h){for(int i=0;i<2;i++)for(int j=0;j<2;j++){int a=x+6+i*(w-12),b=y+6+j*(h-12);c.drawCircle(a,b,2,1);c.drawLine(a-1,b+1,a+1,b-1,1);}}
static void alien(GFXcanvas1&c,const Midnight::Guest&g,int x,int y,int size,uint32_t frame){
 int w=size,h=size*6/7;int bob=((frame/6+g.seed)%12<6)?1:0;y+=bob;
 // Feet, shoulders, ear silhouettes and a different head for each species.
 c.fillRoundRect(x-w/2,y+h/2,w,h/2,12,1);
 if(g.shape==0)c.fillCircle(x,y,w/2,1);
 else if(g.shape==1)c.fillRoundRect(x-w/2,y-h/2,w,h,18,1);
 else if(g.shape==2){c.fillTriangle(x-w/2,y+h/2,x,y-h/2-8,x+w/2,y+h/2,1);c.fillCircle(x,y+8,w/3,1);}
 else {c.fillCircle(x-w/5,y,w/3,1);c.fillCircle(x+w/5,y,w/3,1);c.fillCircle(x,y-h/4,w/3,1);}
 for(int i=0;i<g.horns;i++){int hx=x+(g.horns==1?0:(i==0?-w/3:w/3));c.fillTriangle(hx-8,y-h/3,hx-4,y-h/2-23,hx+8,y-h/3,1);c.drawLine(hx-4,y-h/2-18,hx-1,y-h/3,0);}
 c.fillCircle(x-w/2,y+3,9,1);c.fillCircle(x+w/2,y+3,9,1);
 for(int j=0;j<16;j++){uint32_t r=Midnight::hash(g.seed+j);int px=x-int(w/3)+r%(w*2/3+1),py=y-int(h/3)+(r>>12)%(h*2/3+1);c.fillCircle(px,py,1+(r&1),0);}
 bool blink=(frame+g.seed)%90<3;
 for(int i=0;i<g.eyes;i++){
  int ex=x+(2*i-int(g.eyes)+1)*(w/(int(g.eyes)*2+1));int ey=y-6+(i%2)*4;
  c.fillCircle(ex,ey,g.eyes>=3?9:13,0);
  if(blink)c.drawFastHLine(ex-6,ey,12,1);
  else {c.fillCircle(ex,ey,g.eyes>=3?7:10,1);c.fillCircle(ex+((frame/30)%3)-1,ey+1,3,0);c.drawPixel(ex+2,ey-2,0);}
 }
 int my=y+h/4;
 if(g.sad){c.drawLine(x-14,my+5,x-7,my-1,0);c.drawLine(x-7,my-1,x+7,my-1,0);c.drawLine(x+7,my-1,x+14,my+5,0);}
 else {c.fillRoundRect(x-18,my-3,36,14,5,0);for(int i=0;i<4;i++)c.fillRect(x-14+i*8,my-2,5,5,1);}
 // Ribbed collar.
 c.fillRoundRect(x-w/3,y+h/2-1,w*2/3,12,3,0);for(int i=0;i<7;i++)c.drawFastVLine(x-w/3+4+i*(w*2/3-8)/7,y+h/2+2,6,1);
}
static void moon(GFXcanvas1&c,int x,int y){c.fillCircle(x,y,22,1);c.fillCircle(x+7,y-6,18,0);for(int i=0;i<30;i++){uint32_t z=Midnight::hash(i+7);c.drawPixel(12+z%296,12+(z>>10)%90,1);}}
static void cover(GFXcanvas1&c){
 c.fillScreen(0);stipple(c,0,0,320,240,8);c.fillRect(16,12,288,216,0);c.drawRect(16,12,288,216,1);c.drawRect(20,16,280,208,1);
 text(c,34,25,"НОЧНАЯ",3);text(c,34,62,"СМЕНА",3);text(c,36,103,"ЦЕНТР ВНЕЗЕМНОЙ ПОДДЕРЖКИ");
 c.drawRoundRect(35,124,248,69,8,1);
 for(int i=0;i<3;i++){Midnight::State s;s.night=i;auto g=Midnight::guest(s,i);alien(c,g,77+i*82,166,43,20);}
 c.fillRect(36,185,246,7,0);text(c,63,204,"03 / MIDNIGHT OUTPOST");
}
}
