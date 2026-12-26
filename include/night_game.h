#pragma once
#include "night_core.h"
#include "night_art.h"
#include "night_accountant_art.h"
#include "night_angry_art.h"
#include "night_special_art.h"
#include "night_event_art.h"
#include "night_face.h"
#include "night_scene_ui.h"
#ifdef REAL_P4
#include "night_audio.h"
#include "night_special_audio.h"
#include "night_event_audio.h"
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
// The special guests, as visitors: first portrait, back, the rules they fit, walk.
// Every one of them wears a cap or hat (the helmet rule); the courier comes as a pair with
// his live parcel. The photographer's camera and the rewinding robot count as gear; the
// puppeteer comes as a pair with his sock, under a hood.
static const Visitor specialGuests[6]={
 {NightSpecialArt::inspector_glare,NightSpecialArt::inspector_back,1<<4,0},
 {NightSpecialArt::courier_polite,NightSpecialArt::courier_back,(1<<4)|(1<<5),0},
 {NightSpecialArt::mime_closed,NightSpecialArt::mime_back,1<<4,0},
 {NightEventArt::photographer_ready,NightEventArt::photographer_back,1<<3,0},
 {NightEventArt::rewind_greet,NightEventArt::rewind_back,1<<3,0},
 {NightEventArt::puppeteer_downcast,NightEventArt::puppeteer_back,(1<<4)|(1<<5),0}};
static const Visitor& guestArt(const Visit& v){
 if(v.special)return specialGuests[v.special-1];
 return v.angry?NightAngryArt::guest:v.accountant()?NightAccountantArt::guest:visitors[v.id];
}
}

#include "night_street.h"
#include "night_doorkeeper_art.h"
#include "night_pay_machine.h"
#include "night_arms_art.h"
#include "night_window_scene.h"
#include "night_subtitles.h"
#include "night_album_scene.h"
#include "night_rules_scene.h"
#include "night_visit_scene.h"

namespace NightUI {
// Letting a guest in: the doorkeeper's tentacle reaches up from the bottom right and
// presses the button where the door lever was; once it is in, the guest comes in.
constexpr int32_t pressReachMs=430,pressDownMs=180,pressMs=820;
// A has to be held to let a guest in: ticks come up round the button one by one, and once the
// ring is closed the tentacle goes for it. Letting go early starts the ring again.
constexpr uint32_t admitHoldMs=1000;
constexpr int admitTicks=8;
// A press shorter than this is a tap: it takes out the rules sheet instead of starting the hold.
constexpr uint32_t tapMs=200;
// pressing: ms since A let the guest in, or -1. close: 0 the usual view of the window,
// 1 face pressed to the opening (B at the window).
static void draw(GFXcanvas1& c,const Visit& v,float camera,int shake,bool paused,
                 NightFace::Pose face={},float look=0,float tilt=0,int32_t pressing=-1,float close=0,
                 float hold=0){
 switch(v.phase){
  case Door:case Refused:{
   const float t=float(pressing);
   const float press=pressing<pressReachMs?0:clamp01((t-pressReachMs)/pressDownMs);
   NightWindow::draw(c,v,camera,look,tilt,shake,face,press,close);
   // Up close (B) the button is out of view: while A is held, an A button with its ring shows
   // in the bottom right corner instead.
   const bool corner=close>=.5f;
   if(v.phase==Door&&(!corner||(hold>0&&pressing<0))){
    // A bold light A on the button's cap (written at screen size, so it reads even from afar):
    // hold it to let the guest in. It sinks with the cap.
    int bx,by;float scale;
    NightWindow::buttonOnScreen(camera,look,tilt,bx,by,scale,close);
    if(corner){bx=272;by=192;scale=1;}
    const int cy=by+int(lroundf(press*1.5f*scale));
    c.fillCircle(bx,cy,max(6,int(lroundf(8.2f*scale))),0);
    if(const auto* g=NightSubtitles::glyph('A')){
     const int gx=bx-g->width/2,gy=cy-NightSubtitleFont::height/2;
     for(int row=0;row<NightSubtitleFont::height;++row){
      const uint16_t bits=pgm_read_word(&NightSubtitleFont::rows[g->at+row]);
      for(int col=0;col<g->width;++col)if(bits&(1u<<col))c.drawPixel(gx+col,gy+row,1);
     }
    }
   }
   if(hold>0&&pressing<0){
    // The ticks round the button: one more for every eighth of the hold, from the top round.
    int bx,by;float scale;
    NightWindow::buttonOnScreen(camera,look,tilt,bx,by,scale,close);
    if(corner){bx=272;by=192;scale=1;}
    const int shown=min(admitTicks,int(hold*admitTicks)+1);
    // Big segments, narrow at the button and widening outward (a trapezoid with its outer
    // corners rounded off), dark with a light edge so they show on the wall and the plate.
    const float r0=17*scale,r1=31*scale,inner=2.8f*scale,outer=8.5f*scale,half=outer;
    for(int k=0;k<shown;++k){
     const float a=k*6.2831853f/admitTicks,ux=sinf(a),uy=-cosf(a);
     const int l=int(bx+min(ux*r0,ux*r1)-half-2),r=int(bx+max(ux*r0,ux*r1)+half+2);
     const int t=int(by+min(uy*r0,uy*r1)-half-2),b=int(by+max(uy*r0,uy*r1)+half+2);
     for(int y=max(0,t);y<=min(239,b);++y)for(int x=max(0,l);x<=min(319,r);++x){
      const float px=x-bx,py=y-by,along=px*ux+py*uy,across=fabsf(px*uy-py*ux);
      const float width=inner+(outer-inner)*min(1.0f,max(0.0f,(along-r0)/(r1-r0)));
      // Rounded outer corners: the last pixels of the outer edge pulled in.
      const float round=2.0f*scale,cut=max(0.0f,round-(r1-along));
      const float w=width-(cut>0?round-sqrtf(max(0.0f,round*round-cut*cut)):0);
      if(along<r0-1.5f||along>r1+1.5f||across>w+1.5f)continue;
      const bool in=along>=r0&&along<=r1&&across<=w;
      c.drawPixel(x,y,!in);
     }
    }
   }
   if(pressing>=0){
    int bx,by;float scale;
    NightWindow::buttonOnScreen(camera,look,tilt,bx,by,scale,close);
    const NightVisitScene::Point root={338,262},target={bx+int(lroundf(2*scale)),by+int(lroundf((1+1.5f*press)*scale))};
    NightVisitScene::flexibleArm(c,root,NightVisitScene::between(root,target,ease(t/pressReachMs)),14,3);
   }
   NightSubtitles::draw(c,v);
   break;
  }
  case Entry:NightVisitScene::entry(c,v);break;
  case Choose:case Eating:case Clear:case Sweep:NightVisitScene::table(c,v);break;
  case Hall:NightVisitScene::hall(c,v);break;
  case Rest:NightVisitScene::rest(c,v);break;
  case Sigh:if(v.unpaid())NightVisitScene::sadSigh(c,v);else NightVisitScene::sigh(c,v);break;
  case Report:NightVisitScene::report(c,v);break;
 }
 // The photographer's flash: the whole screen white, over the scene and the interface.
 if(v.phase==Door&&v.special==Photographer&&v.flashed&&v.age-v.flashAt<NightEventArt::flashMs)c.fillScreen(1);
 if(paused)NightSceneUI::pausePlate(c);
}
#ifndef NIGHT_RENDER_TEST
#ifdef REAL_P4
static void sound(const NightAudio::Clip& s,int gain=100){Speaker::playPCM(s.samples,s.count,gain);}
#else
static void soundKnock(bool hard=false){if(hard)gameTone(BUZZER,110,160);else gameTone(BUZZER,160,90);}
#endif
// One-off effects of the special guests' scenes (paper, parcel, cloth); a tick on the buzzer
// where there is no speaker.
enum class Effect : uint8_t { PaperFlip, ParcelRustle, ParcelScurry, MimeCloth, CameraClick, PhotoPrint,
                              Whisper, PuppetBark, RewindForward, RewindReverse };
#ifdef REAL_P4
static const NightAudio::Clip* const effectClips[10]={
 &NightSpecialAudio::paper_flip,&NightSpecialAudio::parcel_rustle,&NightSpecialAudio::parcel_scurry,
 &NightSpecialAudio::mime_cloth,&NightEventAudio::camera_click,&NightEventAudio::photo_print,
 &NightEventAudio::puppeteer_whisper,&NightEventAudio::puppet_bark,&NightEventAudio::rewind_forward,
 &NightEventAudio::rewind_reverse};
#endif
static void effect(Effect e){
#ifdef REAL_P4
 sound(*effectClips[int(e)]);
#else
 static const uint16_t pitch[10]={1900,700,1200,500,2600,900,350,260,620,520};
 static const uint16_t length[10]={25,25,25,25,25,60,90,70,160,160};
 gameTone(BUZZER,pitch[int(e)],length[int(e)]);
#endif
}
// The rewinding guest's track, picked up where it was after a pause.
static void resumeRewind(const Visit& v){
#ifdef REAL_P4
 if(v.special!=Rewind||v.phase!=Door||!v.inspected)return;
 const uint32_t seen=v.age-v.seenAt;
 if(seen>=2*NightEventArt::rewindMs)return;
 const auto& clip=*effectClips[int(seen<NightEventArt::rewindMs?Effect::RewindForward:Effect::RewindReverse)];
 const uint32_t at=(seen%NightEventArt::rewindMs)*16;   // 16 samples a millisecond.
 if(at<clip.count)Speaker::playPCM(clip.samples+at,clip.count-at);
#else
 (void)v;
#endif
}
static void save(const Visit& v){
 Preferences p;if(!p.begin("nightvis",false))return;
 uint32_t state=uint32_t(v.id)|(uint32_t(v.shift)<<5)|(uint32_t(v.inShift)<<8)|(uint32_t(v.visits)<<11)|(uint32_t(v.money&8191)<<19);
 p.putUInt("progress",state);
 p.putUInt("shift",uint32_t(v.shiftRight)|(uint32_t(v.shiftWrong)<<8)|(uint32_t(v.shiftEarned)<<16)|(uint32_t(v.shiftStolen)<<24));
 p.putUInt("shifts",v.shifts);p.putUInt("met",v.met);p.putUInt("night",v.nightMs);p.end();
}
static void load(Visit& v){
 Preferences p;
 if(p.begin("nightvis",true)){
  uint32_t s=p.getUInt("progress",2),counts=p.getUInt("shift",0);v.shifts=p.getUInt("shifts",0);v.met=p.getUInt("met",0);v.nightMs=p.getUInt("night",0);p.end();
  v.shiftRight=counts&255;v.shiftWrong=(counts>>8)&255;v.shiftEarned=(counts>>16)&255;v.shiftStolen=counts>>24;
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
 // Once the guest has paid, the sigh, the clearing up and the rest belong to the visit that's over.
 if(v.phase==Hall&&v.paid){++v.visits;v.next();}
 else if(v.phase==Sigh||v.phase==Clear||v.phase==Sweep||v.phase==Rest||v.phase==Refused)v.next();
 else if(v.phase==Entry||v.phase==Choose||v.phase==Eating||v.phase==Hall){
  // Let in but not yet paid: the guest comes back to the window, so take back the
  // verdict already counted for the shift, or the report would count it twice.
  if(!v.correct){if(v.shiftWrong)--v.shiftWrong;}
  else if(!v.angry&&v.shiftRight)--v.shiftRight;
 }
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
 int32_t pressing=-1;  // Letting the guest in: ms since the tentacle set off for the button.
 uint32_t holdA=0;     // How long A has been held at the window, toward letting the guest in.
 uint32_t last=millis(),drawAt=last,knockAt=0,nextKnock=0,nextChat=0;
 face.reset(v.id,last);
 NightWindow::Motion camera,shutterDisplay,look,tilt,nearView;
 bool closeView=false;  // B at the window: face pressed to the opening.
 uint32_t closeAt=millis();
 int gazeX=0,gazeY=0,heldX=0,heldY=0;
 // The archive of photos (left twice at the window): open, the photo picked, the last left press.
 bool album=false,albumZoom=false;
 int albumPick=0;
 NightWindow::Motion albumView;   // 0 the whole wall, 1 right up at the picked photo.
 uint32_t leftAt=0;
 bool rulesOut=false,aWas=false;   // The rules sheet (a tap of A at the window).
 NightWindow::Motion rulesView;
 uint32_t aDownFor=0;
 bool aFromDoor=false;   // A went down at the window (not to skip the rest before it).
 uint32_t gazeHeld=0;
 confirmClick();backClick();encDelta();
 while(true){
  delay(2);
  if(gamesMenuRequested){saveOnExit(v);break;}
  uint32_t now=millis(),dt=now-last;last=now;
  bool a=confirmClick(),b=backClick();
#ifdef REAL_P4
  const bool aHeld=(Hardware::snapshot().held&Controls::A)!=0;
#else
  const bool aHeld=digitalRead(BTN3)==LOW;
#endif
  const bool tapA=!aHeld&&aWas&&aDownFor<tapMs&&aFromDoor;
  if(aHeld&&!aWas)aFromDoor=v.phase==Door;
  aDownFor=aHeld?(aWas?aDownFor+dt:0):aDownFor;aWas=aHeld;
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
  bool eligible=(guestArt(v).tags&v.ruleMask())!=0&&!v.evil();   // No rule lets a double in.
  const bool doubleLeft=padX<0&&v.phase==Door&&!calculatorOut&&pressing<0&&!album&&leftAt&&now-leftAt<=400;
  if(padX<0)leftAt=doubleLeft?0:now;
  if(paused){if(b){saveOnExit(v);break;}if(a){paused=false;resumeRewind(v);}}
  // In the archive the guest waits: nothing at the window moves on. The pad picks a photo.
  else if(album&&albumZoom){if(b){albumZoom=false;gameTone(BUZZER,262,18);}}
  else if(album){
   if(a){
    if(v.met&(1u<<albumPick)){albumZoom=true;gameTone(BUZZER,1568,14);}
    else gameTone(BUZZER,180,25);   // Nobody's photo there yet.
   }
   if(padX||padY){
    const int col=albumPick%NightAlbum::columns+padX,row=albumPick/NightAlbum::columns+padY;
    if(col>=0&&col<NightAlbum::columns&&row>=0&&row<NightAlbum::rows){
     albumPick=row*NightAlbum::columns+col;gameTone(BUZZER,1175,10);
    }
   }
   if(b){album=false;albumView={};gameTone(BUZZER,262,18);}
  }
  // Left twice quickly at the window turns to the archive on the wall beside it.
  else if(doubleLeft){album=true;gameTone(BUZZER,392,18);}
  // The rules sheet: the guest waits while it is out.
  else if(rulesOut){if(tapA||b){rulesOut=false;gameTone(BUZZER,294,16);}}
  else if(tapA&&v.phase==Door&&!calculatorOut&&pressing<0){rulesOut=true;holdA=0;gameTone(BUZZER,440,16);}
  // At the window B moves the doorkeeper's face up to the opening and back; the pause is
  // then on MENU, as everywhere.
  else if(b&&v.phase==Door){closeView=!closeView;gameTone(BUZZER,closeView?330:262,18);}
  else if(b){paused=true;gameNoTone(BUZZER);face.stopVoice();}
  else{
   face.advance(dt);
   v.tick(dt);v.wait(dt);
   Phase before=v.phase;
   const bool wasPaid=v.paid;
   const bool flashedBefore=v.flashed;
   if(before==Door){
    if(calculatorOut){
     if(v.calculatorReady()&&(padX||padY)){v.moveKey(padX,padY);gameTone(BUZZER,1320,8);}
     if(a&&v.calculatorReady()){
      const uint8_t key=v.pressKey();
      if(key==Equals)calculatorBeep(v.answerOk);else gameTone(BUZZER,1760,14);
     }
    }
    if(pressing<0)v.window(d);
    shutterDisplay.move(v.shutter,dt,75.0f,.15f);
    if(shutterDisplay.value<=0){shutterDisplay={};v.finishClosing(eligible);}
    else if(shutterDisplay.value>=100){shutterDisplay={100,0};v.fullyOpen();}
    if(zoom&&v.shutter>0)v.zoom=!v.zoom;
    const bool canAdmit=pressing<0&&v.shutter>=34&&v.inspected&&!v.admitted&&!v.accountant();
    if(canAdmit&&aHeld){
     const uint32_t was=holdA;holdA+=dt;
     // The first moments could still be a tap (the rules sheet): the ring starts after them.
     if(holdA>tapMs&&(was>tapMs?was-tapMs:0)*admitTicks/admitHoldMs!=(holdA-tapMs)*admitTicks/admitHoldMs)
      gameTone(BUZZER,660+int((holdA-tapMs)*600/admitHoldMs),8);
     if(holdA>=admitHoldMs+tapMs){holdA=0;pressing=0;}
    }else holdA=0;
    if(pressing>=0){
     const int32_t was=pressing;
     pressing+=int32_t(dt);
     if(was<pressReachMs+pressDownMs&&pressing>=pressReachMs+pressDownMs)gameTone(BUZZER,880,35);
     if(pressing>=pressMs){pressing=-1;v.decide(true,eligible);}
    }
   }else if(before==Choose){
    v.turnFood(d%8);if(a)v.serve();
   }else if(before==Clear||before==Sweep){
    // The tentacle: the D-pad drives its tip, A grabs the plate under it; once the brush is
    // done, A puts the stack back on the table.
    v.moveTip(lookDirection,tiltDirection,dt);
    if(a){
     if(before==Sweep){if(v.putDown())gameTone(BUZZER,392,40);else if(!v.setDown)gameTone(BUZZER,180,25);}
     else if(v.plate){if(v.grab())gameTone(BUZZER,520+v.held()*130,30);else gameTone(BUZZER,180,25);}
     else v.sweep();
    }
   }
   const uint32_t ageBefore=v.age;
   const bool leanedBefore=v.mimeLeaned;
   if(before==v.phase)v.update(dt,a&&(before==Entry||before==Hall||before==Sigh||before==Rest||before==Refused||before==Report));
   // The special guests' scenes run on game time, so the pause holds them; each sound once.
   const auto crossed=[&](uint32_t from,uint32_t at){return ageBefore-from<at&&v.age-from>=at;};
   if(v.special&&before==Door&&v.phase==Door&&v.inspected){
    if(v.special==Inspector&&crossed(v.seenAt,NightSpecialArt::inspectorFlipAt))effect(Effect::PaperFlip);
    if(v.special==Courier&&crossed(v.seenAt,NightSpecialArt::courierRustleAt))effect(Effect::ParcelRustle);
   }
   if(v.special==Courier&&before==Choose&&v.phase==Choose&&crossed(0,tableArrivalDuration))effect(Effect::ParcelScurry);
   if(v.special==Mime&&!leanedBefore&&v.mimeLeaned)effect(Effect::MimeCloth);
   // A double let in turns round at the table: a long low drone.
   if(v.evil()&&before==Eating&&v.phase==Eating&&crossed(0,eatingDuration*2/5))gameTone(BUZZER,65,520);
   // The event guests: the shutter's click with the flash, the print coming out; the
   // puppeteer's whisper and his sock's snap; the rewinding guest's track backwards and his
   // second hello. Leaving the door ends whatever is still playing.
   if(v.special==Photographer&&!flashedBefore&&v.flashed)effect(Effect::CameraClick);
   if(v.phase==Door&&before==Door){
    if(v.special==Photographer&&v.flashed&&crossed(v.flashAt,NightEventArt::photoPrintAt))effect(Effect::PhotoPrint);
    if(v.special==Puppeteer&&v.revealed){
     if(crossed(v.revealAt,NightEventArt::whisperAt))effect(Effect::Whisper);
     if(crossed(v.revealAt,NightEventArt::barkAt))effect(Effect::PuppetBark);
    }
    if(v.special==Rewind&&v.inspected){
     if(crossed(v.seenAt,NightEventArt::rewindMs))effect(Effect::RewindReverse);
     if(crossed(v.seenAt,2*NightEventArt::rewindMs)){
#ifdef REAL_P4
      sound(NightEventAudio::rewindVoice[NightFace::Greeting]);
#else
      gameTone(BUZZER,880,60);
#endif
     }
    }
   }
   if(v.special>=Photographer&&before==Door&&v.phase!=Door)gameNoTone(BUZZER);
   if(before==Rest&&v.phase==Rest&&ageBefore<v.knockAge()&&v.age>=v.knockAge()){
    // The next guest knocks while the doorkeeper is still wiping his brow.
#ifdef REAL_P4
    sound(NightAudio::knocks[(v.id+7)%25%3]);
#else
    soundKnock();
#endif
   }
   if(before==Hall&&!wasPaid&&v.paid&&v.correct&&v.served)gameTone(BUZZER,1047,55);
   else if(before==Hall&&!wasPaid&&v.paid&&v.stolen)gameTone(BUZZER,196,160);   // The till robbed.
   if(before!=Report&&v.phase==Report)save(v);
   if(v.phase==Report&&(before!=Report||ageBefore<reportStampAge)&&v.age>=reportStampAge){
    // The stamp comes down: a thud for a reprimand, a short rising chime for a good shift.
    if(v.reportWrong>=reprimandMistakes)gameTone(BUZZER,110,220);
    else{gameTone(BUZZER,1319,60);delay(70);gameTone(BUZZER,1760,90);}
   }
   if(before!=Door&&v.phase==Door){
    save(v);nextKnock=0;nextChat=0;
    // Coming from the rest the knock has just been heard: the guest knocks again later.
    if(before==Rest){v.knock=false;nextKnock=6000;}
   shutterDisplay={};look={};tilt={};camera={};face.reset(v.id,now);pressing=-1;
   }
   if(v.phase==Door&&!v.shutter&&v.age>=nextKnock)v.knock=true;
   if(v.knock&&v.phase==Door&&!v.shutter&&!v.away){
    v.knock=false;knockAt=v.knockAt=v.age;
    // The angry guest doesn't wait long before he bangs again.
    nextKnock=v.age+(v.angry?3200:v.hardKnock()?5000:8000+(v.id*213)%6000);
#ifdef REAL_P4
    if(v.special==Rewind)sound(NightEventAudio::rewind_knock);
    else sound(NightAudio::knocks[v.hardKnock()?2:v.id%3],v.hardKnock()?240:100);
#else
    soundKnock(v.hardKnock());
#endif
   }
   if(v.angry&&(v.greeting||v.mutter||v.refusal)){
    // No words from him, just a growl.
    gameTone(BUZZER,v.refusal?82:110,v.refusal?260:180);
    v.greeting=v.mutter=v.refusal=false;
   }
   if(v.special==Rewind&&v.greeting){
    // His hello is the start of the track he then plays backwards.
    effect(Effect::RewindForward);
    v.greeting=false;
   }
   if(v.special&&(v.greeting||v.mutter||v.refusal)){
    // Their own recorded voices; the mime says nothing. The puppeteer's sock does the
    // talking until he shows himself.
    if(v.special!=Mime)v.chatAt=v.age;
#ifdef REAL_P4
    const int line=v.refusal?NightFace::Refusal:v.mutter?NightFace::Mutter:NightFace::Greeting;
    if(v.special==Inspector)sound(NightSpecialAudio::inspectorVoice[line]);
    else if(v.special==Courier)sound(NightSpecialAudio::courierVoice[line]);
    else if(v.special==Photographer)sound(NightEventAudio::photographerVoice[line]);
    else if(v.special==Rewind)sound(NightEventAudio::rewindVoice[line]);
    else if(v.special==Puppeteer)sound(v.revealed||line==NightFace::Refusal?NightEventAudio::puppeteerVoice[line]:NightEventAudio::puppet_bark);
#else
    if(v.special==Puppeteer&&!v.revealed&&!v.refusal)effect(Effect::PuppetBark);
#endif
    v.greeting=v.mutter=v.refusal=false;
   }
   if(v.accountant()&&(v.greeting||v.mutter||v.refusal)){
    // He has no recorded voice: the calculator chirps hello, and the result beeps are his reply.
    if(v.greeting){gameTone(BUZZER,2349,30);delay(45);gameTone(BUZZER,2349,30);}
    v.greeting=v.mutter=v.refusal=false;
   }
   // While the player studies them, a guest keeps talking to themselves now and then.
   if(v.greeting)nextChat=v.age+4500+(v.id*377)%2500;
   if(v.phase==Door&&!v.accountant()&&!v.angry&&v.special!=Mime&&nextChat&&v.shutter>=34&&v.age>=nextChat&&!face.pose().talk){
    v.mutter=true;nextChat=v.age+6500+(v.id*613+v.age)%3500;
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
   if(v.phase==Door&&!v.shutter&&!v.away){
    static const int hits[4][5]={{0,190,420,-1,-1},{0,280,-1,-1,-1},{0,120,260,480,-1},{0,110,220,330,440}};
    for(int hit:hits[v.hardKnock()?3:v.id%3])if(hit>=0&&v.age-knockAt>=unsigned(hit)&&v.age-knockAt<unsigned(hit+90)){
     const float t=float(v.age-knockAt-hit)/90;
     shake=lroundf((v.hardKnock()?6:3)*sinf(t*9.42f)*(1-t));
    }
   }
   Visit visual=v;
   if(v.phase==Door||v.phase==Refused)visual.shutter=lroundf(shutterDisplay.value);
   if(v.phase!=Door)pressing=-1;
   nearView.move(closeView?1:0,now-closeAt,9.0f,.004f);closeAt=now;
   albumView.move(albumZoom?1:0,32,8.0f,.004f);
   rulesView.move(rulesOut?1:0,32,8.0f,.004f);
   if(album)NightAlbum::draw(canvas,v,albumPick,clamp01(albumView.value),now);
   else draw(canvas,visual,clamp01(camera.value),shake,paused,face.pose(),
        constrain(look.value,-1.0f,1.0f),constrain(tilt.value,-1.0f,1.0f),pressing,
        NightUI::ease(clamp01(nearView.value)),album||holdA<=tapMs?0:float(holdA-tapMs)/admitHoldMs);
   if(!album)NightRules::draw(canvas,v,clamp01(rulesView.value));
   NightUI::present(canvas,previous,band.getBuffer(),first);first=false;
  }
 }
 gameNoTone(BUZZER);
#ifndef REAL_P4
 nightOwnsDpad=false;
#endif
}

#endif // NIGHT_RENDER_TEST
