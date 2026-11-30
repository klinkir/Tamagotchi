#pragma once
#include "night_core.h"
#include "night_art.h"
#include "night_face.h"
#ifdef REAL_P4
#include "night_audio.h"
#endif
namespace NightUI {
using namespace Night;
using namespace NightArt;
static const char* rules[]={"ONE TRUE EYE","MANY EYES","EYES ON STALKS","MECHANICAL","PROTECTED HEAD","ARRIVE AS TWO"};
static float clamp01(float v){return v<0?0:v>1?1:v;}
static float ease(float t){t=clamp01(t);return t*t*(3-2*t);}
static int mix(int a,int b,float t){return lroundf(a+(b-a)*t);}
struct Box {int l,t,r,b;};
static constexpr Box screen={0,0,320,240};
static bool pixelBit(const uint8_t* data,int stride,int x,int y){
 return data[y*stride+x/8]&(128>>(x&7));
}
static void sprite(GFXcanvas1& c,const Sprite& s,int x,int y,int w,int h,Box clip=screen,
                   const NightFace::Patch* lids=nullptr,const NightFace::Patch* mouth=nullptr){
 if(w<=0||h<=0)return;
 if(w==320&&h==240&&x==0&&y==0&&!s.mask&&clip.l==0&&clip.t==0&&clip.r==320&&clip.b==240){
  memcpy(c.getBuffer(),s.bits,9600);return;
 }
 int l=max(x,clip.l),t=max(y,clip.t),r=min(x+w,clip.r),b=min(y+h,clip.b);
 const int stride=(s.w+7)/8;
 for(int dy=t;dy<b;dy++){
  int sy=(dy-y)*s.h/h;
  for(int dx=l;dx<r;dx++){
   int sx=(dx-x)*s.w/w;
   if(!s.mask||pixelBit(s.mask,stride,sx,sy)){
    bool white=pixelBit(s.bits,stride,sx,sy);
    if((lids&&NightFace::changes(*lids,sx,sy))||(mouth&&NightFace::changes(*mouth,sx,sy)))white=!white;
    c.drawPixel(dx,dy,white);
   }
  }
 }
}
static void bg(GFXcanvas1& c,const Sprite& s){sprite(c,s,0,0,320,240);}
static void portrait(GFXcanvas1& c,uint8_t id,Box window,NightFace::Pose face,bool atTable=false){
 auto p=visitors[id].portrait;
 if(atTable)p.mask=NightFace::tableMasks[id];
 const auto& patches=NightFace::patches[id];
 const int w=min(window.r-window.l,p.w*(window.b-window.t)/p.h);
 const int h=w*p.h/p.w;
 const auto* lids=face.blink&&patches[0].bits?&patches[0]:nullptr;
 const auto* mouth=face.talk?&patches[1]:nullptr;
 sprite(c,p,(window.l+window.r-w)/2,window.b-h,w,h,window,lids,mouth);
}
static void caption(GFXcanvas1& c,const char* label,int y=226){
 c.fillRect(0,y-2,320,240-y+2,0);
 c.setCursor(6,y);c.setTextSize(1);c.setTextColor(1);c.print(label);
}
static void cover(GFXcanvas1& c){
 bg(c,city);
 c.fillRect(62,54,196,45,0);c.setCursor(82,69);
 c.setTextColor(1);c.setTextSize(2);c.print("NIGHT VISITORS");
}
static float gait(const Visit& v,float t){
 float s=sinf(t*0.021f+v.id);
 switch(visitors[v.id].motion){
  case 1:return fabsf(s)*5;
  case 2:return fabsf(sinf(t*.012f))*1.5f;
  case 3:return s>0?1:0;
  case 4:return fabsf(s)*1.5f;
  case 5:return 0;
  default:return fabsf(s)*2;
 }
}
static void rear(GFXcanvas1& c,const Visit& v,int x,int foot,int h,Box clip=screen){
 auto& s=visitors[v.id].back;int w=h*s.w/s.h;
 sprite(c,s,x-w/2,foot-h-int(gait(v,v.age)),w,h,clip);
}
static void tentacle(GFXcanvas1& c,int root,int x,int y,int direction){
 for(int i=0;i<=36;i++){
  float u=i/36.0f;
  int cx=mix(root,x,u)+int(sinf(u*3.14159f)*direction*17);
  int cy=mix(241,y,u)-int(sinf(u*3.14159f)*20);
  int r=mix(10,3,u);
  c.fillCircle(cx,cy,r+1,0);c.fillCircle(cx,cy,r,1);
  if(i%6==3)c.drawCircle(cx,cy,2,0);
 }
}
static void draw(GFXcanvas1& c,const Visit& v,float camera,int shake,bool paused,NightFace::Pose face={}){
 char line[64];
 switch(v.phase){
  case Door:case Refused:{
   const float zoom=ease(camera);
   // Both approved views share visitor state. Ordered dissolve avoids a geometry jump.
   bg(c,overview);
   if(zoom>=1)bg(c,closeup);
   else if(zoom>0){
    static const int order[4]={0,2,3,1};
    int count=int(zoom*4+.5f);
    for(int y=0;y<240;y++)for(int x=0;x<320;x++)
     if(order[(x&1)+2*(y&1)]<count)c.drawPixel(x,y,pixelBit(closeup.bits,40,x,y));
   }
   Box window={mix(49,12,zoom),mix(61,21,zoom),mix(270,308,zoom),mix(155,223,zoom)};
   c.fillRect(window.l,window.t,window.r-window.l,window.b-window.t,0);
   portrait(c,v.id,window,v.phase==Door?face:NightFace::Pose{});
   int height=window.b-window.t;
   int exposed=(height+3)*(100-v.shutter)/100;
   if(exposed>0){
    // Coverage belongs to the panel mask, never to its rectangular bounding box.
    sprite(c,shutter,window.l-3,window.t+exposed-height-6+shake,window.r-window.l+6,height+6,window);
   }
   snprintf(line,sizeof(line),"RULE: %s   COINS: %d",rules[v.shift],v.money);
   caption(c,line,216);
   c.setCursor(6,231);
#ifdef REAL_P4
   c.print("DIAL: WINDOW  UP: ZOOM  A: ADMIT  B: PAUSE");
#else
   c.print("DIAL: WINDOW  BTN2: ZOOM  A: ADMIT  B: PAUSE");
#endif
   break;
  }
  case Entry:{
   bg(c,city);
   constexpr Box portal={141,65,257,204};
   float open=ease((float(v.age)-160)/180)*(1-ease((float(v.age)-860)/200));
   float walk=ease((float(v.age)-340)/520);
   c.fillRect(portal.l,portal.t,portal.r-portal.l,portal.b-portal.t,1);
   if(v.age<860){
    Box clip=walk>.7f?portal:screen;
    rear(c,v,mix(98,198,walk),mix(218,202,walk),mix(119,30,walk),clip);
   }
   int w=mix(116,17,open);
   // Fixed hinge, free edge retreats into the room: project the panel by columns.
   for(int col=0;col<w;col++){
    float u=float(col)/max(1,w-1);
    int inset=int(open*(1-u)*11);
    int sx=col*panel.w/w;
    for(int dy=0;dy<139-2*inset;dy++){
     int sy=dy*panel.h/(139-2*inset);
     c.drawPixel(257-w+col,65+inset+dy,pixelBit(panel.bits,(panel.w+7)/8,sx,sy));
    }
   }
   if(v.age>=860&&open<.1f) sprite(c,panel,141,65,116,139,portal);
   break;
  }
  case Choose:case Eating:case Clear:case Sweep:{
   bg(c,table);
   portrait(c,v.id,Box{78,1,242,90},face,true);
   bool wiping=v.phase==Sweep;
   float sweep=ease((float(v.age)-200)/1000);
   float progress=sweep*(1-ease((float(v.age)-1200)/700));
   if(v.dirty)for(int i=0;i<28;i++){
     int x=35+(i*71)%251,y=103+(i*31)%76;
     if(!wiping||y>92+90*sweep)c.fillCircle(x,y,i%3==0?2:1,0);
   }
   int bw=mix(250,310,wiping?progress:0),by=mix(79,171,wiping?progress:0);
   sprite(c,brush,160-bw/2,by-13,bw,18);
   if(wiping||(v.phase==Clear&&!v.plate)){
    float lift=ease(float(v.age+(wiping?v.liftAtSweep:0))/plateLiftDuration);
    int py=mix(151,66,lift);
    tentacle(c,63,mix(122,71,lift),py,-1);
    sprite(c,plate,mix(136,47,lift),py-22,48,22);
   }
   if(v.phase==Choose||v.plate){
    auto& dish=v.phase==Clear?plate:foods[v.food];
    int y=151;
    if(v.phase==Eating){
     float t=ease(float(v.age)/260);
     tentacle(c,251,mix(241,160+dish.w/2-2,t),mix(221,y,t),1);
    }
    sprite(c,dish,160-dish.w/2,y-dish.h,dish.w,dish.h);
   }
   caption(c,v.phase==Choose?"DIAL: MEAL   A: SERVE":v.phase==Eating?"SERVING":
     v.phase==Clear?(v.plate?"A: PICK UP PLATE":"A: SWEEP"):"CLEANING");
   break;
  }
  case Hall:{
   bg(c,hall);
   float enter=ease(v.age/1400.0f),leave=ease((float(v.age)-2050)/1400);
   int x=mix(mix(134,217,enter),160,leave);
   int y=mix(mix(259,192,enter),140,leave);
   rear(c,v,x,y,mix(mix(118,71,enter),32,leave));
   // Paint the front of the donation box over the passerby.
   sprite(c,hall,0,0,320,240,Box{235,115,279,186});
   if(v.correct&&v.served&&v.age>=1400&&v.age<1820){
    float p=(v.age-1400)/420.0f;
    const auto& s=(v.age/80)&1?coin:edge;
    sprite(c,s,mix(214,253,p)-5,mix(135,118,p)-int(25*sinf(p*3.14159f)),s.w,s.h);
   }
   if(v.paid)caption(c,v.correct?(v.wasClean?"+2 COINS":"+1 COIN"):"NO DONATION");
   break;
  }
  case Rest:{
   bg(c,sweat);
   float lift=ease((float(v.age)-160)/280)*(1-ease((float(v.age)-590)/270));
   if(lift>0.001f)tentacle(c,237,mix(237,208,lift),mix(240,77,lift),1);
   if(v.age<535){c.fillTriangle(201,55,197,62,205,62,0);c.fillCircle(201,62,4,0);c.drawPixel(200,61,1);}
   else if(v.age<675){
    int distance=(v.age-535)/27;
    c.drawPixel(210+distance,60-distance,1);
    c.drawPixel(212+distance,66+distance,1);
   }
   break;
  }
 }
 if(paused){
  c.fillRect(48,87,224,64,0);c.drawRect(48,87,224,64,1);
  c.setCursor(62,101);c.setTextSize(2);c.setTextColor(1);c.print("PAUSED");
  c.setTextSize(1);c.setCursor(62,130);c.print("A: RESUME     B: EXIT");
 }
}
#ifndef NIGHT_RENDER_TEST
#ifdef REAL_P4
static void sound(const NightAudio::Clip& s){Speaker::playPCM(s.samples,s.count);}
#else
static void soundKnock(){gameTone(BUZZER,160,90);}
#endif
static void save(const Visit& v){
 Preferences p;if(!p.begin("nightvis",false))return;
 uint32_t state=uint32_t(v.id)|(uint32_t(v.shift)<<5)|(uint32_t(v.inShift)<<8)|(uint32_t(v.visits)<<11)|(uint32_t(v.money&8191)<<19);
 p.putUInt("progress",state);p.end();
}
static void load(Visit& v){
 Preferences p;if(!p.begin("nightvis",true))return;
 uint32_t s=p.getUInt("progress",2);p.end();
 v.id=(s&31)%25;v.shift=((s>>5)&7)%6;v.inShift=((s>>8)&7)%6;v.visits=(s>>11)&255;v.money=s>>19;
}
#endif
}
#ifndef NIGHT_RENDER_TEST
static void runNightVisitors(){
 using namespace NightUI;
 Visit v;load(v);
 NightFace::Animation face;
 GameCanvas1 canvas(320,240),previous(320,240);
 GameCanvas16 band(320,8);
 if(!canvas.getBuffer()||!previous.getBuffer()||!band.getBuffer())return;
 bool first=true,paused=false,zoomHeld=false;
 uint32_t last=millis(),drawAt=last,knockAt=0,nextKnock=0;
 face.reset(v.id,last);
 float camera=0,angleRemainder=0,shutterDisplay=0;
 confirmClick();backClick();encDelta();
 while(true){
  delay(2);
  uint32_t now=millis(),dt=now-last;last=now;
  bool a=confirmClick(),b=backClick();
#ifdef REAL_P4
  bool zoom=Hardware::take(Controls::Up)||Hardware::take(Controls::Down);
  float raw=Hardware::dialDelta();
  angleRemainder+=raw*(v.phase==Door?8:1);
  int d=int(angleRemainder);angleRemainder-=d;
#else
  bool held=digitalRead(BTN2)==LOW,zoom=held&&!zoomHeld;zoomHeld=held;
  int d=encDelta();if(v.phase==Door)d*=8;
#endif
  bool eligible=(visitors[v.id].tags&(1<<v.shift))!=0;
  if(paused){if(b)break;if(a)paused=false;}
  else if(b){paused=true;gameNoTone(BUZZER);face.stopVoice();}
  else{
   face.advance(dt);
   Phase before=v.phase;
   if(before==Door){
    v.window(d);
    const float amount=dt*0.65f;
    shutterDisplay+=constrain(float(v.shutter)-shutterDisplay,-amount,amount);
    if(shutterDisplay<=0)v.finishClosing(eligible);
    if(zoom&&v.shutter>0)v.zoom=!v.zoom;
    if(a&&v.shutter>=34)v.decide(true,eligible);
   }else if(before==Choose){
    v.food=((v.food+d%8)%8+8)%8;if(a)v.serve();
   }else if(before==Clear&&a){
    if(v.plate)v.remove();else v.sweep();
   }
   if(before==v.phase)v.update(dt,a&&(before==Entry||before==Hall||before==Rest||before==Refused));
   if(before!=Door&&v.phase==Door){save(v);nextKnock=0;shutterDisplay=0;face.reset(v.id,now);}
   if(v.phase==Door&&!v.shutter&&v.age>=nextKnock)v.knock=true;
   int k=v.id%3;
   if(v.knock&&v.phase==Door&&!v.shutter){
    v.knock=false;knockAt=v.age;nextKnock=v.age+8000+(v.id*213)%6000;
#ifdef REAL_P4
    sound(NightAudio::knocks[k]);
#else
    soundKnock();
#endif
   }
   if(v.greeting||v.mutter||v.refusal){
    const auto voice=v.refusal?NightFace::Refusal:v.mutter?NightFace::Mutter:NightFace::Greeting;
    face.speak(v.id,voice);
#ifdef REAL_P4
    sound(NightAudio::voices[v.id][voice]);
#endif
    v.greeting=v.mutter=v.refusal=false;
   }
   camera=clamp01(camera+(v.zoom?1:-1)*dt/240.0f);
  }
  if(first||now-drawAt>=32){
   drawAt=now;int shake=0;
   if(v.phase==Door&&!v.shutter){
    static const int hits[3][4]={{0,190,420,-1},{0,280,-1,-1},{0,120,260,480}};
    for(int hit:hits[v.id%3])if(hit>=0&&v.age-knockAt>=unsigned(hit)&&v.age-knockAt<unsigned(hit+90))shake=1;
   }
   Visit visual=v;
   if(v.phase==Door||v.phase==Refused)visual.shutter=lroundf(shutterDisplay);
   else shutterDisplay=v.shutter;
   draw(canvas,visual,camera,shake,paused,face.pose());
   MidnightUI::present(canvas,previous,band.getBuffer(),first);first=false;
  }
 }
 gameNoTone(BUZZER);
}

#endif // NIGHT_RENDER_TEST
