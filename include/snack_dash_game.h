#pragma once
#include <math.h>
#include "snack_dash_core.h"
#include "snack_dash_art.h"
// Snack Dash: rendering, animation, input, best score and the game loop. Included from
// main.cpp after night_game.h, so tft, hmFun/hmSave and the input helpers are visible.
//
// The board is drawn every animated frame into an off-screen canvas and copied to the
// screen in one go, so the cube never flickers; the display only sends pixels that changed.
namespace SnackDashUI {
namespace SD=SnackDash;

constexpr uint32_t frameMs=16;                     // ~60 fps.
constexpr uint32_t hopMs=85, landMs=150, bumpMs=110, popMs=170, burstMs=220,
                   glowMs=160, shakeMs=160, beatMs=450, goMs=380;

static int cellX(int i){return margin+(i%SD::cols)*pitch;}
static int cellY(int i){return margin+(i/SD::cols)*pitch;}
static float centerX(int i){return float(cellX(i)+cellSize/2);}
static float centerY(int i){return float(cellY(i)+cellSize/2);}
static float clamp01(float t){return t<0?0:t>1?1:t;}
static float easeOut(float t){t=1-clamp01(t);return 1-t*t*t;}
static float easeBack(float t){const float c=1.9f,u=clamp01(t)-1;return 1+(c+1)*u*u*u+c*u*u;}
static float progress(uint32_t now,uint32_t at,uint32_t span){return clamp01(float(now-at)/float(span));}

// Everything that moves on the board. Game logic stays in SD::Round; this only animates it.
struct Fx {
 float x=0,y=0;                  // Cube centre on the canvas.
 float fromX=0,fromY=0,toX=0,toY=0;
 int dx=0,dy=0;                  // Direction of the current or last hop.
 bool moving=false,landing=false,bumping=false,popping=false,shaking=false;
 uint32_t hopAt=0,landAt=0,bumpAt=0,popAt=0,shakeAt=0,goAt=0;
 int landCell=0;
 float ghost[3][2]={};int ghostN=0;
 bool glow[SD::cellCount]={};uint32_t glowAt[SD::cellCount]={};
 struct Burst{bool on=false;bool gold=false;uint32_t at=0;float x=0,y=0;} bursts[4];
 int countdown=0;                // 3,2,1 before the round; 0 when hidden.
 bool showGo=false;

 void place(int cell){x=toX=fromX=centerX(cell);y=toY=fromY=centerY(cell);moving=landing=bumping=false;ghostN=0;}
 void hop(int cell,int hx,int hy,uint32_t now){
  // Start from wherever the cube is drawn right now, so mashing chains hops smoothly.
  fromX=x;fromY=y;toX=centerX(cell);toY=centerY(cell);dx=hx;dy=hy;
  hopAt=now;moving=true;landing=bumping=false;landCell=cell;
 }
 void bump(int hx,int hy,uint32_t now){if(moving)return;dx=hx;dy=hy;bumpAt=now;bumping=true;landing=false;}
 void hit(float hx,float hy,bool gold,bool levelUp,uint32_t now){
  Burst* slot=&bursts[0];
  for(auto& b:bursts){if(!b.on){slot=&b;break;}if(b.at<slot->at)slot=&b;}
  slot->on=true;slot->gold=gold;slot->at=now;slot->x=hx;slot->y=hy;
  popAt=now;popping=true;
  if(levelUp){shakeAt=now;shaking=true;}
 }
 void appear(uint32_t now){popAt=now;popping=true;}
 // Advances time-based state; true while anything is still animating.
 bool update(uint32_t now){
  bool active=false;
  if(moving){
   const float t=progress(now,hopAt,hopMs),p=easeOut(t);
   // Trail: remember where the cube was on recent frames.
   for(int k=2;k>0;--k){ghost[k][0]=ghost[k-1][0];ghost[k][1]=ghost[k-1][1];}
   ghost[0][0]=x;ghost[0][1]=y;if(ghostN<3)++ghostN;
   x=fromX+(toX-fromX)*p;y=fromY+(toY-fromY)*p;
   if(t>=1){moving=false;landing=true;landAt=now;glow[landCell]=true;glowAt[landCell]=now;}
   active=true;
  }else if(ghostN){--ghostN;active=true;}
  if(landing){if(now-landAt>=landMs)landing=false;active=true;}
  if(bumping){if(now-bumpAt>=bumpMs)bumping=false;active=true;}
  if(popping){if(now-popAt>=popMs)popping=false;active=true;}
  if(shaking){if(now-shakeAt>=shakeMs)shaking=false;active=true;}
  if(showGo){if(now-goAt>=goMs)showGo=false;active=true;}
  for(int i=0;i<SD::cellCount;++i)if(glow[i]){if(now-glowAt[i]>=glowMs)glow[i]=false;active=true;}
  for(auto& b:bursts)if(b.on){if(now-b.at>=burstMs)b.on=false;active=true;}
  return active||countdown>0;
 }
};

static void drawBoard(GFXcanvas16& c,const SD::Round& r,const Fx& fx,uint32_t now){
 c.fillScreen(bg);
 // Screen shake when the multiplier goes up.
 int ox=0,oy=0;
 if(fx.shaking){
  const float a=3.5f*(1-progress(now,fx.shakeAt,shakeMs));
  ox=int(((now/17)&1?a:-a));oy=int(((now/23)&1?-a:a)*0.6f);
 }
 for(int i=0;i<SD::cellCount;++i){
  if(!SD::cellAt(i))continue;
  uint16_t fill=cellFill;
  if(fx.glow[i])fill=mix(cellGlow,cellFill,int(256*progress(now,fx.glowAt[i],glowMs)));
  cellShape(c,cellX(i)+ox,cellY(i)+oy,cellSize,fill);
 }
 // Target: pops in with a little overshoot; golden ones are bigger and warmer.
 {
  const float s=fx.popping?easeBack(progress(now,fx.popAt,popMs)):1.f;
  const int cx=int(centerX(r.target))+ox,cy=int(centerY(r.target))+oy;
  if(r.golden){
   plus(c,cx,cy,int(16*s),int(8*s),gold);
   const int k=int(11*s);
   for(int sx:{-1,1})for(int sy:{-1,1})c.fillRect(cx+sx*k-1,cy+sy*k-1,3,3,gold);
  }else plus(c,cx,cy,int(13*s),int(6*s),enemy);
 }
 // Hit debris: the four arms fly apart and a square ring opens and fades.
 for(const auto& b:fx.bursts){
  if(!b.on)continue;
  const float u=progress(now,b.at,burstMs),e=easeOut(u);
  const uint16_t col=mix(b.gold?gold:enemy,bg,int(230*u));
  const int cx=int(b.x)+ox,cy=int(b.y)+oy;
  const int d=int(6+26*e),l=int(10*(1-u))+2,th=u<0.6f?4:u<0.85f?3:2;
  c.fillRect(cx+d,cy-th/2,l,th,col);c.fillRect(cx-d-l,cy-th/2,l,th,col);
  c.fillRect(cx-th/2,cy+d,th,l,col);c.fillRect(cx-th/2,cy-d-l,th,l,col);
  const int ring=int(12+22*e);
  c.drawRoundRect(cx-ring,cy-ring,2*ring,2*ring,5,mix(col,bg,int(160*u)));
 }
 // Motion trail, smallest and darkest at the back.
 for(int k=fx.ghostN-1;k>=0;--k){
  const int s=cubeSize*(3-k)/4-2;
  cube(c,int(fx.ghost[k][0])+ox,int(fx.ghost[k][1])+oy,s,s,mix(trail,bg,70*k));
 }
 // Cube with squash and stretch.
 float w=cubeSize,h=cubeSize,x=fx.x,y=fx.y;
 if(fx.moving){
  const float t=progress(now,fx.hopAt,hopMs),s=4*t*(1-t);   // 0 -> 1 -> 0 over the hop.
  if(fx.dx){w+=14*s;h-=9*s;}else{h+=14*s;w-=9*s;}
 }else if(fx.landing){
  const float u=progress(now,fx.landAt,landMs),wob=(1-u)*(1-u)*cosf(u*5.2f);
  // Hits the cell like a wall: shorter along the hop, wider across it, then wobbles out.
  if(fx.dx){w-=8*wob;h+=7*wob;}else{h-=8*wob;w+=7*wob;}
 }else if(fx.bumping){
  const float u=progress(now,fx.bumpAt,bumpMs),k=(u<0.3f?u/0.3f:(1-u)/0.7f);
  x+=fx.dx*7*k;y+=fx.dy*7*k;
  if(fx.dx){w-=5*k;h+=4*k;}else{h-=5*k;w+=4*k;}
 }
 cube(c,int(x+0.5f)+ox,int(y+0.5f)+oy,int(w+0.5f),int(h+0.5f),cubeColor);
 // Countdown digits / GO over the board.
 if(fx.countdown>0||fx.showGo){
  const char* label=fx.countdown==3?"3":fx.countdown==2?"2":fx.countdown==1?"1":"GO";
  const int size=fx.countdown>0?6:5,len=int(strlen(label));
  c.setTextSize(size);c.setTextColor(fx.countdown>0?text:accent);
  c.setCursor(canvasW/2-len*3*size+size/2,canvasH/2-4*size);c.print(label);
 }
}

// ---- HUD: score, the big seconds counter, best, combo meter and the time bar ----------
struct Hud { int score=-1,best=-1,seconds=-1,combo=-1,multi=-1,meter=-1; bool late=false,pop=false; uint32_t popAt=0; };
static void field(int x,int y,int w,int size,const char* s,uint16_t color,bool right=false){
 tft.fillRect(x,y,w,size*8,bg);
 const int tw=int(strlen(s))*6*size;
 lettering(tft,right?x+w-tw:x,y,s,size,color,bg);
}
static void drawHud(const SD::Round& r,Hud& h,int best,bool full,uint32_t now){
 char s[16];
 if(full){
  h=Hud{};
  tft.fillRect(0,0,320,canvasY,bg);
  lettering(tft,12,6,"SCORE",1,dim,bg);
  lettering(tft,284,6,"BEST",1,dim,bg);
 }
 const int sec=r.secondsLeft();
 const bool late=sec<=10;
 if(sec!=h.seconds||late!=h.late){
  h.seconds=sec;h.late=late;
  snprintf(s,sizeof(s),"%02d",sec);
  field(136,6,48,4,s,late?accent:text);
 }
 // The score flashes in the accent colour for a moment after every hit.
 if(r.score!=h.score){
  h.pop=!full;h.popAt=now;h.score=r.score;
  snprintf(s,sizeof(s),"%d",r.score);
  field(12,17,104,3,s,h.pop?accent:text);
 }else if(h.pop&&now-h.popAt>=120){
  h.pop=false;
  snprintf(s,sizeof(s),"%d",r.score);
  field(12,17,104,3,s,text);
 }
 if(best!=h.best){h.best=best;snprintf(s,sizeof(s),"%d",best);field(220,17,88,2,s,text,true);}
 // Combo line under the board: count on the left, multiplier on the right, and a short
 // meter in the middle that drains while the combo window runs out.
 const int combo=r.combo>=2?r.combo:0;
 if(combo!=h.combo){
  h.combo=combo;
  if(combo){snprintf(s,sizeof(s),"COMBO %d",combo);field(20,214,96,1,s,text);}
  else field(20,214,96,1,"",text);
 }
 const int multi=r.combo?r.multiplier():1;
 if(multi!=h.multi){
  h.multi=multi;
  if(multi>1){snprintf(s,sizeof(s),"x%d",multi);field(240,214,60,1,s,accent,true);}
  else field(240,214,60,1,"",text,true);
 }
 const int meter=combo?r.comboLeft()*80/256:0;
 if(meter!=h.meter){
  h.meter=meter;
  tft.fillRect(120,217,80,2,combo?barBack:bg);
  if(meter)tft.fillRect(160-meter/2,217,meter,2,text);
 }
}
struct Bar { int width=-1; bool late=false; };
static void drawBar(const SD::Round& r,Bar& b,bool full){
 const int w=int(uint64_t(barW)*r.msLeft()/SD::roundMs);
 const bool late=r.msLeft()<=10000;
 if(full||late!=b.late){
  tft.fillRect(barX,barY,barW,barH,barBack);
  tft.fillRect(barX,barY,w,barH,late?accent:text);
 }else if(w<b.width)tft.fillRect(barX+w,barY,b.width-w,barH,barBack);
 b.width=w;b.late=late;
}

static void blit(GFXcanvas16& c){tft.drawRGBBitmap(canvasX,canvasY,c.getBuffer(),canvasW,canvasH);}
static void drawScreen(GFXcanvas16& c,const SD::Round& r,Hud& h,Bar& b,int best,const Fx& fx,uint32_t now){
 tft.fillScreen(bg);
 drawHud(r,h,best,true,now);
 drawBar(r,b,true);
 drawBoard(c,r,fx,now);blit(c);
}

static void panel(int top,int height){
 tft.fillRoundRect(30,top,260,height,8,panelFill);
 tft.drawRoundRect(30,top,260,height,8,panelLine);
}
static void centerLine(int y,const char* s,int size,uint16_t color=text){
 lettering(tft,(320-int(strlen(s))*6*size)/2,y,s,size,color,panelFill);
}
static void readyPanel(){
 panel(62,116);
 centerLine(76,"SNACK DASH",2);
 centerLine(104,"HIT EVERY + YOU CAN",1,dim);
 centerLine(118,"IN 60 SECONDS",1,dim);
 centerLine(156,"A: START    B: EXIT",1);
}
static void pausePanel(){
 panel(82,76);
 centerLine(96,"PAUSED",3);
 centerLine(138,"A: RESUME    B: EXIT",1);
}
static void resultPanel(const SD::Round& r,int best,bool newBest){
 char s[32];
 panel(34,172);
 centerLine(46,"TIME UP",2,dim);
 snprintf(s,sizeof(s),"%d",r.score);
 centerLine(70,s,5,newBest?accent:text);
 if(newBest)centerLine(118,"NEW BEST!",2,accent);
 else{snprintf(s,sizeof(s),"BEST %d",best);centerLine(118,s,2,dim);}
 snprintf(s,sizeof(s),"HITS %d   BEST COMBO %d",r.hits,r.bestCombo);
 centerLine(148,s,1);
 centerLine(186,"A: AGAIN    B: EXIT",1);
}

// D-pad presses since the last call, in a small queue so fast mashing is never lost.
// No hold repeat: every hop is a fresh press.
constexpr uint16_t kUp=1,kDown=2,kLeft=4,kRight=8;   // Same bits as Controls::Key on the P4.
struct Keys {
 uint16_t prev=0;
 int read(uint16_t* out,int cap){
  int n=0;
#ifdef REAL_P4
  for(uint16_t k:{kUp,kDown,kLeft,kRight})while(n<cap&&Hardware::take(k))out[n++]=k;
#else
  uint16_t held=0;
  if(digitalRead(DPAD_UP)==LOW)held|=kUp;
  if(digitalRead(DPAD_DOWN)==LOW)held|=kDown;
  if(digitalRead(DPAD_LEFT)==LOW)held|=kLeft;
  if(digitalRead(DPAD_RIGHT)==LOW)held|=kRight;
  const uint16_t edges=held&~prev;prev=held;
  for(uint16_t k:{kUp,kDown,kLeft,kRight})if(n<cap&&(edges&k))out[n++]=k;
#endif
  return n;
 }
};

static uint32_t randomWord(){return uint32_t(random(0x7fffffff));}
static GFXcanvas16* boardCanvas(){
 static GameCanvas16* canvas=nullptr;
 static bool tried=false;
 if(!tried){
  tried=true;canvas=new GameCanvas16(canvasW,canvasH);
  if(!canvas->getBuffer()){delete canvas;canvas=nullptr;}
 }
 return canvas;
}

enum Outcome { Again, Quit };

static Outcome play(Preferences& saves){
 GFXcanvas16* canvas=boardCanvas();
 if(!canvas)return Quit;
 GFXcanvas16& cv=*canvas;
 SD::Round r;r.start(randomWord());
 int best=int(saves.getUInt("best",0));
 enum State { Ready, Countdown, Playing, Paused, Result } state=Ready;
 Hud hud;Bar bar;Keys keys;Fx fx;fx.place(r.cube);
 uint32_t last=millis(),lastFrame=last,beatAt=0;
 drawScreen(cv,r,hud,bar,best,fx,last);readyPanel();
 confirmClick();backClick();encDelta();
 uint16_t presses[16];keys.read(presses,16);
 while(true){
  const uint32_t now=millis();
  if(now-lastFrame<frameMs){delay(1);continue;}
  lastFrame=now;
  systemService();
  if(gamesMenuRequested)return Quit;
#ifdef REAL_P4
  Hardware::dialDelta();      // The dial does nothing here; keep it from piling up.
#else
  encDelta();
#endif
  const bool a=confirmClick(),b=backClick();
  const int count=keys.read(presses,16);
  // MENU/POWER can block inside systemService(), either above or within delay(). That time
  // must not run the round clock, so a frame never advances it by more than 100 ms.
  const uint32_t after=millis();
  uint32_t dt=after-last;last=after;
  if(dt>100)dt=100;
  switch(state){
   case Ready:
    if(b)return Quit;
    if(a){
     state=Countdown;beatAt=now;fx.countdown=3;
     drawScreen(cv,r,hud,bar,best,fx,now);
     gameTone(BUZZER,660,50);
    }
    break;
   case Countdown:{
    // Presses during the countdown are dropped so nobody gets a head start.
    if(b){state=Paused;fx.countdown=0;gameNoTone(BUZZER);pausePanel();break;}
    const int n=3-int((now-beatAt)/beatMs);
    if(n<=0){
     state=Playing;fx.countdown=0;fx.showGo=true;fx.goAt=now;fx.appear(now);
     gameTone(BUZZER,1320,90);
    }else if(n!=fx.countdown){fx.countdown=n;gameTone(BUZZER,660,50);}
    fx.update(now);drawBoard(cv,r,fx,now);blit(cv);
    break;
   }
   case Paused:
    if(b)return Quit;
    if(a){state=Countdown;beatAt=now;fx.countdown=3;drawScreen(cv,r,hud,bar,best,fx,now);gameTone(BUZZER,660,50);}
    break;
   case Result:
    if(a)return Again;
    if(b)return Quit;
    break;
   case Playing:{
    if(b){state=Paused;gameNoTone(BUZZER);pausePanel();break;}
    const int secBefore=r.secondsLeft();
    r.advance(dt);
    if(r.over()){
     state=Result;
     const bool newBest=r.score>best;
     if(newBest){best=r.score;saves.putUInt("best",uint32_t(best));}
     drawBar(r,bar,false);drawHud(r,hud,best,false,now);
     hmFun=min(100,hmFun+r.score/4);hmSave();
     if(newBest){gameTone(BUZZER,1319,60);delay(70);gameTone(BUZZER,1760,120);}
     else gameTone(BUZZER,523,150);
     resultPanel(r,best,newBest);
     confirmClick();backClick();
     break;
    }
    // Clock ticks in the last five seconds.
    if(r.secondsLeft()!=secBefore&&r.secondsLeft()<=5)gameTone(BUZZER,1100,12);
    bool changed=false;
    for(int k=0;k<count;++k){
     const uint16_t key=presses[k];
     const int dx=key==kLeft?-1:key==kRight?1:0, dy=key==kUp?-1:key==kDown?1:0;
     const SD::Hop hop=r.hop(dx,dy);
     if(hop==SD::Blocked){fx.bump(dx,dy,now);gameTone(BUZZER,150,14);changed=true;continue;}
     fx.hop(r.cube,dx,dy,now);changed=true;
     if(hop==SD::Hit){
      const bool wasGolden=r.golden;
      fx.hit(centerX(r.cube),centerY(r.cube),wasGolden,r.levelUp,now);
      r.spawn(randomWord());
      const int pitch=r.levelUp?2093:wasGolden?1568:880+50*min(int(r.combo),14);
      gameTone(BUZZER,pitch,r.levelUp?70:35);
     }else gameTone(BUZZER,520,6);
    }
    if(fx.update(now)||changed){drawBoard(cv,r,fx,now);blit(cv);}
    drawHud(r,hud,best,false,now);
    drawBar(r,bar,false);
    break;
   }
  }
 }
}

static const uint16_t* cover(const uint16_t* fallback) {
  static GameCanvas16 canvas(272, 204);
  static bool painted = false;
  if (!canvas.getBuffer()) return fallback;
  if (!painted) {
    drawCover(canvas);
    painted = true;
  }
  return canvas.getBuffer();
}
}

static void runSnackDash(){
 namespace UI=SnackDashUI;
 Preferences saves;saves.begin("snackdash",false);
 gameNoTone(BUZZER);
#ifndef REAL_P4
 nightOwnsDpad=true;   // The D-pad hops the cube instead of turning the menu encoder.
#endif
 while(!gamesMenuRequested&&UI::play(saves)==UI::Again){}
#ifndef REAL_P4
 nightOwnsDpad=false;
#endif
 gameNoTone(BUZZER);
 saves.end();
 confirmClick();backClick();encDelta();
}
