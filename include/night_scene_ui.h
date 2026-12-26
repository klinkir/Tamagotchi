#pragma once
#include "night_rule_icons_art.h"

namespace NightSceneUI {
enum class Icon { Eye, Eyes, Stalk, Gear, Helmet, Pair, Dial, Look, Enter, Reject, Serve, Lift, Brush, Pause, Resume, Leave, Check };

struct Mark {
 GFXcanvas1& c;
 int x,y,size;

 int point(int v) const{return (v*size+8)/16;}
 void line(int a,int b,int d,int e) const{c.drawLine(x+point(a),y+point(b),x+point(d),y+point(e),0);}
 void box(int a,int b,int w,int h) const{c.fillRect(x+point(a),y+point(b),max(1,point(w)),max(1,point(h)),0);}
 void circle(int a,int b,int r,bool fill=false) const{
  if(fill)c.fillCircle(x+point(a),y+point(b),max(1,point(r)),0);
  else c.drawCircle(x+point(a),y+point(b),max(1,point(r)),0);
 }
 void arrow(int a,int b,int d,int e) const{
  line(a,b,d,e);
  const int vx=(d>a)-(d<a),vy=(e>b)-(e<b);
  line(d,e,d-3*vx+3*vy,e-3*vy-3*vx);
  line(d,e,d-3*vx-3*vy,e-3*vy+3*vx);
 }
 void eye(int a,int b,int r) const{
  line(a-r,b,a,b-r/2);line(a,b-r/2,a+r,b);
  line(a+r,b,a,b+r/2);line(a,b+r/2,a-r,b);
  circle(a,b,r>4?2:1,true);
 }
};

// The rules' signs are pictures (scripts/build_night_rule_icons.py): shrunk to the mark's size,
// a pixel is black when any of the picture's pixels under it is, so thin lines never drop out.
static void ruleIcon(const Mark& m,int index){
 constexpr int S=NightRuleIconsArt::size;
 const uint8_t* bits=NightRuleIconsArt::icons[index];
 const int n=max(1,m.size);
 for(int y=0;y<n;++y)for(int x=0;x<n;++x){
  const int x0=x*S/n,x1=max(x0+1,(x+1)*S/n),y0=y*S/n,y1=max(y0+1,(y+1)*S/n);
  bool ink=false;
  for(int sy=y0;sy<y1&&!ink;++sy)for(int sx=x0;sx<x1;++sx)
   if(pgm_read_byte(&bits[sy*S/8+sx/8])&(0x80>>(sx%8))){ink=true;break;}
  if(ink)m.c.drawPixel(m.x+x,m.y+y,0);
 }
}

static void icon(const Mark& m,Icon kind){
 if(int(kind)<=int(Icon::Pair)){ruleIcon(m,int(kind));return;}
 switch(kind){
  case Icon::Eye:m.eye(8,8,7);break;
  case Icon::Eyes:m.eye(8,4,4);m.eye(4,11,4);m.eye(12,11,4);break;
  case Icon::Stalk:m.eye(4,4,4);m.eye(12,4,4);m.line(4,7,7,14);m.line(12,7,9,14);m.line(5,14,11,14);break;
  case Icon::Gear:
   m.circle(8,8,5);m.circle(8,8,2);
   m.box(7,1,2,3);m.box(7,12,2,3);m.box(1,7,3,2);m.box(12,7,3,2);
   m.line(3,3,5,5);m.line(11,11,13,13);m.line(11,5,13,3);m.line(3,13,5,11);break;
  case Icon::Helmet:
   m.circle(8,7,6);m.box(5,13,6,2);
   m.line(4,5,12,5);m.line(4,5,4,9);m.line(12,5,12,9);m.line(4,9,12,9);break;
  case Icon::Pair:
   m.circle(4,5,2,true);m.circle(12,5,2,true);
   m.box(1,9,6,5);m.box(9,9,6,5);break;
  case Icon::Dial:m.circle(8,8,5);m.line(8,8,12,4);m.arrow(13,10,13,13);break;
  case Icon::Look:m.box(6,1,4,14);m.box(1,6,14,4);break;
  case Icon::Enter:m.line(8,2,14,2);m.line(14,2,14,14);m.line(8,14,14,14);m.arrow(1,8,11,8);break;
  case Icon::Reject:m.line(4,4,12,12);m.line(12,4,4,12);break;
  case Icon::Serve:m.circle(8,6,4);m.line(4,9,12,9);m.line(2,12,14,12);break;
  case Icon::Lift:m.arrow(8,10,8,2);m.line(2,13,14,13);m.line(4,15,12,15);break;
  case Icon::Brush:m.line(6,8,13,2);m.box(3,8,7,4);m.line(3,12,2,14);m.line(6,12,5,14);m.line(9,12,8,14);break;
  case Icon::Pause:m.box(3,3,3,10);m.box(10,3,3,10);break;
  case Icon::Resume:m.line(5,3,5,13);m.line(5,3,13,8);m.line(13,8,5,13);break;
  case Icon::Leave:m.line(10,2,3,2);m.line(3,2,3,14);m.line(3,14,10,14);m.arrow(6,8,15,8);break;
  case Icon::Check:m.line(2,9,6,13);m.line(2,10,6,14);m.line(6,13,14,3);m.line(6,14,14,4);break;
 }
}

static void panel(GFXcanvas1& c,int x,int y,int w,int h){
 c.fillRoundRect(x,y,w,h,3,1);c.drawRoundRect(x,y,w,h,3,0);
 c.fillCircle(x+4,y+4,1,0);c.fillCircle(x+w-5,y+h-5,1,0);
}

// The admission rule of each shift, as shown on the window plate.
static constexpr Icon rules[]={Icon::Eye,Icon::Eyes,Icon::Stalk,Icon::Gear,Icon::Helmet,Icon::Pair};

// Seven-segment digits for the plate's clock: segments a..g as bits 0..6.
static void digit(GFXcanvas1& c,int d,int x,int y,int w,int h,int t){
 static constexpr uint8_t seg[10]={0x3f,0x06,0x5b,0x4f,0x66,0x6d,0x7d,0x07,0x7f,0x6f};
 const uint8_t s=seg[d%10];const int m=y+h/2-t/2;
 if(s&1)c.fillRect(x+t,y,w-2*t,t,0);
 if(s&2)c.fillRect(x+w-t,y+t,t,h/2-t,0);
 if(s&4)c.fillRect(x+w-t,m+t,t,y+h-t-m-t,0);
 if(s&8)c.fillRect(x+t,y+h-t,w-2*t,t,0);
 if(s&16)c.fillRect(x,m+t,t,y+h-t-m-t,0);
 if(s&32)c.fillRect(x,y+t,t,h/2-t,0);
 if(s&64)c.fillRect(x+t,m,w-2*t,t,0);
}
// The clock: hours and minutes, the colon blinking with the seconds of real time.
static void clock(GFXcanvas1& c,int minutes,int x,int y,int w,int h){
 const int dh=min(h*3/5,w*2/5),t=max(1,dh/8),gap=1,dw=max(5,min(dh*11/20,(w-6-5*gap-t)/4));
 const int total=4*dw+3*gap+2*gap+t,left=x+(w-total)/2,top=y+(h-dh)/2;
 const int hh=minutes/60,mm=minutes%60;
 int at=left;
 digit(c,hh/10,at,top,dw,dh,t);at+=dw+gap;
 digit(c,hh%10,at,top,dw,dh,t);at+=dw+gap;
 if(millis()/500%2==0){c.fillRect(at,top+dh/3-t/2,t,t,0);c.fillRect(at,top+dh*2/3-t/2,t,t,0);}
 at+=t+gap;
 digit(c,mm/10,at,top,dw,dh,t);at+=dw+gap;
 digit(c,mm%10,at,top,dw,dh,t);
}

static void windowPlate(GFXcanvas1& c,const Night::Visit& v,int x,int y,int w,int h){
 panel(c,x,y,w,h);
 // The left half is the night's clock (the rules are on the hatch and on the sheet under A).
 clock(c,v.clockMinutes(),x,y,w/2,h);
 c.drawFastVLine(x+w/2,y+5,h-10,0);
 const auto action=v.phase==Night::Refused?Icon::Reject:!v.shutter?Icon::Dial:Icon::Look;
 const bool canAdmit=v.inspected&&v.phase==Night::Door;
 const int control=canAdmit?h*2/5:h*3/5;
 icon({c,x+w*9/16,y+(h-control)/2,control},action);
 if(canAdmit)icon({c,x+w*13/16,y+h/3,h/3},Icon::Enter);
}

static void tablePlate(GFXcanvas1& c,const Night::Visit& v){
 constexpr int x=224,y=51,w=48,h=25;
 panel(c,x,y,w,h);
 const auto action=v.phase==Night::Choose?Icon::Dial:v.phase==Night::Eating?Icon::Serve:
                   (v.phase==Night::Clear&&v.plate)?Icon::Lift:
                   v.canSetDown()?Icon::Serve:Icon::Brush;
 icon({c,x+8,y+4,17},action);
 c.drawCircle(x+35,y+12,5,0);
 if(v.phase==Night::Eating||v.phase==Night::Sweep)c.fillCircle(x+35,y+12,3,0);
 else {c.setTextSize(1);c.setTextColor(0,1);c.setCursor(x+33,y+9);c.print('A');}
}

// The pay box counter: the coins held, or the payment just made, flashing.
static void cabinetDisplay(GFXcanvas1& c,const Night::Visit& v,int x=162,int y=108){
 const float since=float(v.age)-Night::paymentContactAge;
 const bool receipt=v.paid&&since<900;
 char digits[8];
 if(receipt&&v.correct&&v.served)snprintf(digits,sizeof(digits),"+%d",v.payment());
 else if(receipt)strcpy(digits,"-");
 else snprintf(digits,sizeof(digits),"%d",v.money);
 c.fillRect(x,y,68,24,0);
 if(receipt&&since>=0&&since<480&&(int(since)/120)%2)return;
 c.setTextColor(1,0);c.setTextSize(2);
 c.setCursor(x+34-int(strlen(digits))*6,y+5);c.print(digits);
 c.setTextSize(1);
}

static void pausePlate(GFXcanvas1& c){
 constexpr int x=99,y=89,w=122,h=63;
 c.fillRoundRect(x+4,y+5,w,h,4,0);
 panel(c,x,y,w,h);
 icon({c,150,95,20},Icon::Pause);
 c.drawFastHLine(113,119,94,0);
 icon({c,126,126,17},Icon::Resume);
 icon({c,178,126,17},Icon::Leave);
 c.drawCircle(117,134,6,0);c.drawCircle(169,134,6,0);
 c.setTextColor(0,1);c.setTextSize(1);
 c.setCursor(114,131);c.print('A');c.setCursor(166,131);c.print('B');
}
}
