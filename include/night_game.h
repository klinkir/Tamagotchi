#pragma once
#include "night_core.h"
#include "night_art.h"
#include "night_accountant_art.h"
#include "night_face.h"
#include "night_scene_ui.h"
#ifdef REAL_P4
#include "night_audio.h"
#endif
namespace NightUI {
static void present(GFXcanvas1&c,GFXcanvas1&previous,uint16_t*strip,bool first){
 const uint8_t*src=c.getBuffer();uint8_t*old=previous.getBuffer();
 for(int y=0;y<240;y+=8){int left=40,right=-1;for(int row=0;row<8;row++)for(int col=0;col<40;col++)if(first||src[(y+row)*40+col]!=old[(y+row)*40+col]){if(col<left)left=col;if(col>right)right=col;}
  if(right<left)continue;int width=(right-left+1)*8;int at=0;
  for(int row=0;row<8;row++)for(int col=left;col<=right;col++){uint8_t b=src[(y+row)*40+col];for(int bit=128;bit;bit>>=1)strip[at++]=(b&bit)?0xe739:0x1082;}
  tft.drawRGBBitmap(left*8,y,strip,width,8);memcpy(old+y*40,src+y*40,320);
 }
}
using namespace Night;
using namespace NightArt;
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
static const NightFace::Patch* visitorLids(uint8_t id,NightFace::Pose face){
 return NightFace::lidPatch(id,face);
}
static const NightFace::Patch* visitorMouth(uint8_t id,NightFace::Pose face){
 return NightFace::mouthPatch(id,face);
}
static void cover(GFXcanvas1& c){
 bg(c,NightArt::cover);
}
// The accountant walks in his place in the rotation, so draw him instead of visitors[id].
static const Visitor& guestArt(const Visit& v){
 return v.accountant()?NightAccountantArt::guest:visitors[v.id];
}
}

#include "night_window_scene.h"
#include "night_visit_scene.h"

namespace NightUI {
static void draw(GFXcanvas1& c,const Visit& v,float camera,int shake,bool paused,
                 NightFace::Pose face={},float look=0,float tilt=0){
 switch(v.phase){
  case Door:case Refused:NightWindow::draw(c,v,camera,look,tilt,shake,face);break;
  case Entry:NightVisitScene::entry(c,v);break;
  case Choose:case Eating:case Clear:case Sweep:NightVisitScene::table(c,v);break;
  case Hall:NightVisitScene::hall(c,v);break;
  case Rest:NightVisitScene::rest(c,v);break;
  case Report:NightVisitScene::report(c,v);break;
 }
 if(paused)NightSceneUI::pausePlate(c);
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
 p.putUInt("progress",state);
 p.putUInt("shift",uint32_t(v.shiftRight)|(uint32_t(v.shiftWrong)<<8)|(uint32_t(v.shiftEarned)<<16));p.end();
}
static void load(Visit& v){
 Preferences p;
 if(p.begin("nightvis",true)){
  uint32_t s=p.getUInt("progress",2),counts=p.getUInt("shift",0);p.end();
  v.shiftRight=counts&255;v.shiftWrong=(counts>>8)&255;v.shiftEarned=(counts>>16)&255;
  v.id=(s&31)%25;v.shift=((s>>5)&7)%6;v.inShift=((s>>8)&7)%6;v.visits=(s>>11)&255;v.money=s>>19;
 }
 v.problem();
}
static void calculatorBeep(bool ok){
 if(ok){gameTone(BUZZER,1568,45);delay(55);gameTone(BUZZER,2093,70);}
 else gameTone(BUZZER,196,260);
}
// Leaving mid-visit. Only the guest's identity is stored, not the phase, so a guest
// who has already paid counts as done: otherwise they would come back and pay again.
static void saveOnExit(Visit v){
 if(v.phase==Hall&&v.paid){++v.visits;v.next();}
 else if(v.phase==Rest)v.next();
 save(v);
}
#endif
}
#ifndef NIGHT_RENDER_TEST
#ifndef REAL_P4
static bool nightOwnsDpad=false;
#endif
static void runNightVisitors(){
 using namespace NightUI;
 Visit v;load(v);
 NightFace::Animation face;
 GameCanvas1 canvas(320,240),previous(320,240);
 GameCanvas16 band(320,8);
 if(!canvas.getBuffer()||!previous.getBuffer()||!band.getBuffer())return;
 bool first=true,paused=false;
#ifdef REAL_P4
 float angleRemainder=0;
#else
 bool zoomHeld=false;
 nightOwnsDpad=true;
#endif
 uint32_t last=millis(),drawAt=last,knockAt=0,nextKnock=0;
 face.reset(v.id,last);
 NightWindow::Motion camera,shutterDisplay,look,tilt;
 int gazeX=0,gazeY=0,heldX=0,heldY=0;
 uint32_t gazeHeld=0;
 confirmClick();backClick();encDelta();
 while(true){
  delay(2);
  if(gamesMenuRequested){saveOnExit(v);break;}
  uint32_t now=millis(),dt=now-last;last=now;
  bool a=confirmClick(),b=backClick();
#ifdef REAL_P4
  const bool zoom=false;
  const auto controls=Hardware::snapshot();
  const int lookDirection=controls.x,tiltDirection=controls.y;
  float raw=Hardware::dialDelta();
  angleRemainder+=raw*(v.phase==Door?8:1);
  int d=int(angleRemainder);angleRemainder-=d;
#else
  bool held=digitalRead(BTN2)==LOW,zoom=held&&!zoomHeld;zoomHeld=held;
  const int lookDirection=int(digitalRead(DPAD_RIGHT)==LOW)-int(digitalRead(DPAD_LEFT)==LOW);
  const int tiltDirection=int(digitalRead(DPAD_DOWN)==LOW)-int(digitalRead(DPAD_UP)==LOW);
  int d=encDelta();if(v.phase==Door)d*=8;
#endif
  // While the accountant's calculator is in the window, the D-pad types on it (one step per
  // press) instead of looking around. The dial still works the cover.
  const bool calculatorOut=v.phase==Door&&v.accountant()&&v.inspected;
  const int padX=lookDirection!=heldX?lookDirection:0,padY=tiltDirection!=heldY?tiltDirection:0;
  heldX=lookDirection;heldY=tiltDirection;
  bool eligible=(guestArt(v).tags&(1<<v.shift))!=0;
  if(paused){if(b){saveOnExit(v);break;}if(a)paused=false;}
  else if(b){paused=true;gameNoTone(BUZZER);face.stopVoice();}
  else{
   face.advance(dt);
   Phase before=v.phase;
   const bool wasPaid=v.paid;
   if(before==Door){
    if(calculatorOut){
     if(v.calculatorReady()&&(padX||padY)){v.press(padX,padY);gameTone(BUZZER,1760,12);}
     if(a&&v.calculatorReady()){v.submit();calculatorBeep(v.answerOk);}
    }
    v.window(d);
    shutterDisplay.move(v.shutter,dt,75.0f,.15f);
    if(shutterDisplay.value<=0){shutterDisplay={};v.finishClosing(eligible);}
    else if(shutterDisplay.value>=100)shutterDisplay={100,0};
    if(zoom&&v.shutter>0)v.zoom=!v.zoom;
    if(a&&v.shutter>=34&&!v.accountant())v.decide(true,eligible);
   }else if(before==Choose){
    v.food=((v.food+d%8)%8+8)%8;if(a)v.serve();
   }else if(before==Clear&&a){
    if(v.plate)v.remove();else v.sweep();
   }
   if(before==v.phase)v.update(dt,a&&(before==Entry||before==Hall||before==Rest||before==Refused||before==Report));
   if(before==Hall&&!wasPaid&&v.paid&&v.correct&&v.served)gameTone(BUZZER,1047,55);
   if(before!=Report&&v.phase==Report){
    // A stamp thud for a reprimand, a short rising chime for a clean shift.
    if(v.reportFine||v.reportWrong>=reprimandMistakes)gameTone(BUZZER,110,220);
    else{gameTone(BUZZER,1319,60);delay(70);gameTone(BUZZER,1760,90);}
    save(v);
   }
   if(before!=Door&&v.phase==Door){
    save(v);nextKnock=0;shutterDisplay={};look={};tilt={};camera={};face.reset(v.id,now);
   }
   if(v.phase==Door&&!v.shutter&&v.age>=nextKnock)v.knock=true;
   if(v.knock&&v.phase==Door&&!v.shutter){
    v.knock=false;knockAt=v.age;nextKnock=v.age+8000+(v.id*213)%6000;
#ifdef REAL_P4
    sound(NightAudio::knocks[v.id%3]);
#else
    soundKnock();
#endif
   }
   if(v.accountant()&&(v.greeting||v.mutter||v.refusal)){
    // He has no recorded voice: the calculator chirps hello, and the result beeps are his reply.
    if(v.greeting){gameTone(BUZZER,2349,30);delay(45);gameTone(BUZZER,2349,30);}
    v.greeting=v.mutter=v.refusal=false;
   }
   if(v.greeting||v.mutter||v.refusal){
    const auto voice=v.refusal?NightFace::Refusal:v.mutter?NightFace::Mutter:NightFace::Greeting;
    face.speak(v.id,voice);
#ifdef REAL_P4
    sound(NightAudio::voices[v.id][voice]);
#endif
    v.greeting=v.mutter=v.refusal=false;
   }
   const bool canLook=v.phase==Door&&shutterDisplay.value>0&&!(v.accountant()&&v.inspected);
   const int targetX=canLook?lookDirection:0,targetY=canLook?tiltDirection:0;
   if(targetX!=gazeX||targetY!=gazeY){gazeHeld=0;gazeX=targetX;gazeY=targetY;}
   const bool peeking=targetX||targetY;
   if(peeking&&gazeHeld<NightWindow::leanDelay)gazeHeld+=dt;
   const bool close=canLook&&(v.zoom||(peeking&&gazeHeld>=NightWindow::leanDelay));
   camera.move(close?1:0,dt,close?NightWindow::leanRate:NightWindow::returnRate,.004f);
   look.move(targetX,dt,targetX?NightWindow::glanceRate:NightWindow::returnRate,.004f);
   tilt.move(targetY,dt,targetY?NightWindow::glanceRate:NightWindow::returnRate,.004f);
  }
  if(first||int32_t(now-drawAt)>=0){
   drawAt+=32;if(int32_t(now-drawAt)>=0)drawAt=now+32;
   int shake=0;
   if(v.phase==Door&&!v.shutter){
    static const int hits[3][4]={{0,190,420,-1},{0,280,-1,-1},{0,120,260,480}};
    for(int hit:hits[v.id%3])if(hit>=0&&v.age-knockAt>=unsigned(hit)&&v.age-knockAt<unsigned(hit+90)){
     const float t=float(v.age-knockAt-hit)/90;
     shake=lroundf(3*sinf(t*9.42f)*(1-t));
    }
   }
   Visit visual=v;
   if(v.phase==Door||v.phase==Refused)visual.shutter=lroundf(shutterDisplay.value);
   draw(canvas,visual,clamp01(camera.value),shake,paused,face.pose(),
        constrain(look.value,-1.0f,1.0f),constrain(tilt.value,-1.0f,1.0f));
   NightUI::present(canvas,previous,band.getBuffer(),first);first=false;
  }
 }
 gameNoTone(BUZZER);
#ifndef REAL_P4
 nightOwnsDpad=false;
#endif
}

#endif // NIGHT_RENDER_TEST
