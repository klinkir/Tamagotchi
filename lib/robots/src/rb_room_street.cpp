#include "rb_city.h"

namespace rb {
namespace {
constexpr int PHONE=208, BREAKER=578, DOOR=742;
class Street : public Room {
  Solid floor, caseBox, gate;
  float charge=0, opening=0, call=0, catX=274, lastBell=-10;
  float pet=0;
  bool friendly=false;
  bool running=false, phoneNear=false, switchNear=false;
  bool powered() const { return g->flag(F_POWER); }
public:
  const char* name() const override { return "ch1_01_station"; }
  void enter(bool restore) override {
    g->camMinX=0; g->camMaxX=516;
    g->camMinY=g->camMaxY=g->camY=0;
    floor.set(-32,199,870,270);
    caseBox.set(376,176,414,200);
    charge=opening=powered()?1:0;
    pet=0; friendly=false;
    call=0; lastBell=-10; running=false;
    float x=restore && powered()?548:72;
    catX=powered()?818:274;
    g->boy.place(x,199,false);
    g->audio.ambient("wind_loop",0.48f,0.65f);
    if(!restore && !powered()) g->audio.play("ratchet",0.35f);
  }
  void update(const Pad& p) override {
    Boy& b=g->boy;
    World& w=g->world;
    w.reset(); w.xmin=16; w.xmax=835;
    w.add(&floor); w.add(&caseBox);
    opening=approach(opening,powered()?1:0,DT*0.68f);
    gate.set(DOOR,45,DOOR+22,199-105*smooth01(opening));
    w.add(&gate);
    float t=g->roomTime;
    bool free=b.st==BS::Ground && b.onGround && !p.d && !p.a;
    phoneNear=free && fabsf(b.x-PHONE)<32;
    switchNear=free && fabsf(b.x-BREAKER)<34 && !powered();
    call=approach(call,0,DT);
    if(!g->flag(F_PHONE) && fabsf(b.x-PHONE)<95 && t-lastBell>5) {
      lastBell=t;
      g->audio.play("latch_pair",0.50f);
    }
    if(phoneNear && p.bDown && call<=0) {
      call=3.1f; g->setFlag(F_PHONE); g->writeSave();
      g->audio.play("father_three_notes");
    }
    if(!powered()) {
      if(switchNear && p.b) {
        float old=charge;
        charge=approach(charge,1,DT/0.85f);
        if(int(old*4)!=int(charge*4)) g->audio.play("ratchet",0.6f);
        if(charge>=1) {
          g->setFlag(F_POWER);
          g->audio.play("shutter",0.85f);
          g->checkpoint(548,199);
          running=true;
        }
      } else charge=approach(charge,0,DT*0.75f);
    }
    // A cautious approach lets the player befriend the alley cat.
    pet=approach(pet,0,DT);
    if(!powered() && !running && fabsf(b.x-catX)<95 && p.d && !p.dir()) {
      catX=approach(catX,b.x+(catX>b.x?25:-25),DT*46);
      if(!friendly && fabsf(b.x-catX)<29) {
        friendly=true;
        pet=2;
        g->audio.play("father_three_notes",0.48f);
      }
    } else if(b.x>catX-36 && catX<492 && !friendly) running=true;
    if(friendly && !powered() && !running && !p.d) {
      catX=approach(catX,clampf(b.x-35,12,538),DT*114);
    }
    if(running) {
      catX=approach(catX,powered()?840:492,DT*132);
      if(catX==(powered()?840:492)) running=false;
    }
    if(b.x>809) { g->setFlag(F_STREET); g->goRoom(1); }
  }
  void post(const Pad& p) override {
    Boy& b=g->boy;
    if(b.st!=BS::Ground) return;
    if((phoneNear || switchNear) && p.b && !p.dir()) {
      float item=phoneNear?PHONE:BREAKER;
      float target=item+(b.x>item?23:-23);
      b.x=approach(b.x,target,DT*115);
      b.vx=0;
    }
    if((phoneNear || switchNear) && !p.b && call<=0) g->hintB=true;
    if(switchNear && !p.dir() && !p.b) b.left=b.x>BREAKER;
    if(!p.dir() && ((call>0 && phoneNear) || (p.b && switchNear))) {
      b.left=b.x>(phoneNear?PHONE:BREAKER);
      b.fr=phoneNear ? (call>2.65f?b.fPalm:b.fLook) : (charge<0.5f?b.fPush:b.fPull);
    } else if(!p.any() && g->roomTime<1.12f && b.x==72) {
      b.fr=g->roomTime<0.35f?b.fLand:(g->roomTime<0.58f?b.fBlink:b.fLook);
    }
  }

  void shelter(Gfx& a,int x) {
    auto ink=g->cDark, rim=a.col(66,89,107), metal=a.col(33,45,66);
    // Riveted iron canopy, timetable and a slatted bench.
    for(int k=0;k<2;k++) {
      int u=x+9+k*133;
      a.rect(u,87,7,112,ink); a.rect(u+2,91,1,106,rim);
      a.rect(u-3,185,13,14,ink);
      for(int j=0;j<3;j++) a.line(u+3,119+j,u+3+(k?-28:28),91+j,ink);
    }
    for(int j=0;j<14;j++) a.rect(x+12-j,69+j,133+j*2,1,j%4?metal:rim);
    // Enamel route plaque above the platform.
    a.rect(x+28,49,42,23,ink);
    a.rect(x+30,51,38,19,g->cCableHi);
    a.rect(x+31,52,36,17,metal);
    for(int k=0;k<2;k++) {
      int n=x+36+15*k;
      a.rect(n,55,10,11,g->cWhite);
      a.rect(n+2,57,6,k?2:7,metal);
      if(k) a.rect(n,61,8,3,metal);
    }
    a.rect(x-4,83,166,9,ink);
    a.rect(x-4,84,166,1,rim);
    for(int i=0;i<16;++i) a.rect(x+i*10,88,7,6,ink);
    a.rect(x+37,93,76,3,g->cWhite,true);
    a.addLight(x+75,100,66,0.28f+0.03f*sinf(g->roomTime*8));
    a.rect(x+19,110,28,40,ink); a.rect(x+21,112,24,36,rim);
    for(int i=0;i<6;i++) a.rect(x+24,117+i*5,12+(i*3)%8,2,i?metal:g->cWhite);
    for(int i=0;i<4;i++) {
      a.rect(x+18,160+i*6,101,5,ink);
      a.rect(x+18,160+i*6,101,1,rim);
    }
    for(int k=0;k<3;k++) a.rect(x+23+k*44,183,5,16,ink);
    // Station clock
    for(int j=-15;j<=15;j++) {
      int r=iround(sqrtf(225-j*j));
      a.rect(x+120-r,119+j,2*r+1,1,ink);
      if(r>2) a.rect(x+122-r,119+j,2*r-3,1,g->cCableHi);
      if(r>4) a.rect(x+123-r,119+j,2*r-5,1,metal);
    }
    a.line(x+120,119,x+114,115,g->cWhite);
    a.line(x+120,119,x+122,109,g->cWhite);
    float angle=floorf(g->roomTime)*0.10472f;
    a.line(x+120,119,x+10*sinf(angle)+120,119-10*cosf(angle),g->cOrange);
  }
  void cat(Gfx& a,int cx) {
    int x=iround(catX)-cx;
    float t=g->roomTime;
    float u=clampf(1-fabsf(catX-395)/52,0,1);
    bool trot=running || (friendly && g->boy.speedAbs()>3);
    int y=198-iround(36*u*(2-u))-(trot?iround(2+2*sinf(t*25)):0);
    uint8_t c=a.col(0,8,16);
    int dir=running || g->boy.x>catX?1:-1;
    if(pet>0) {
      int top=y-26-iround((2-pet)*9);
      a.rect(x-3,top,3,3,g->cOrange,true);
      a.rect(x+1,top,3,3,g->cOrange,true);
      for(int j=0;j<4;j++) a.rect(x-3+j,top+2+j,7-j*2,1,g->cOrange,true);
    }
    int hx=x+7*dir;
    a.rect(hx-5,y-15,11,8,a.col(66,97,123));
    a.addLight(x,y-8,19,0.22f);
    a.rect(x-7,y-10,15,2,a.col(66,97,123));
    a.rect(x-7,y-9,15,7,c);
    a.rect(hx-4,y-15,9,9,c);
    a.rect(hx-3,y-16,7,1,a.col(66,97,123));
    a.rect(hx-3,y-7,7,1,g->cOrange,true);
    a.rect(hx-2,y-6,5,3,a.col(140,170,181));
    for(int side=-1;side<=1;side+=2) {
      a.rect(hx+3*side,y-17,2,3,c);
      if(fmodf(t,4)>0.12f) a.pixel(hx+2*side,y-12,g->cSparkHot,true);
      int foot=x+5*side+(trot?iround(3*side*sinf(24*t)):0);
      a.line(x+side*5,y-4,foot,y,c);
      a.line(x+side*5+1,y-4,foot+1,y,c);
    }
    for(int i=0;i<14;i++) a.rect(x-dir*(7+i/2+iround(2*sinf(t*3+i*.3f))),y-6-i,2,2,c);
  }
  void draw(Gfx& a) override {
    int cx=iround(g->camX);
    float t=g->roomTime;
    City city(a,cx,t);
    city.district(powered() || call>0);
    city.pavement();
    uint8_t ink=g->cDark, edge=a.col(66,89,107), blue=a.col(33,53,74);
    shelter(a,5-cx);
    city.lamp(297-cx,true);
    city.lamp(478-cx,powered()||call>0);
    city.lamp(663-cx,powered());
    // Telephone with hanging receiver and dial.
    int px=PHONE-cx;
    a.rect(px-4,133,9,66,ink);
    a.rect(px-10,194,21,5,ink);
    a.rect(px-13,130,27,42,ink);
    a.rect(px-11,132,23,38,blue);
    a.rect(px-13,128,27,4,edge);
    a.rect(px-8,135,17,5,call>0?g->cWhite:g->cHint,true);
    for(int j=0;j<3;j++) for(int i=0;i<3;i++) a.rect(px+i*3,147+j*4,2,2,g->cWhite);
    int hook=px-7+((t-lastBell<0.5f)?iround(2*sinf(t*50)):0);
    a.rect(hook,144,3,14,ink);
    for(int j=0;j<2;j++) a.rect(hook-2,143+j*12,6,5,g->cCableHi);
    if(call<=0) g->focus(a,px-14,129,29,44,phoneNear);
    else a.addLight(px,142,60,0.22f);
    // Luggage on the platform.
    int bx=376-cx;
    a.rect(bx,176,38,23,ink); a.rect(bx+2,178,34,19,a.col(99,73,66));
    a.rect(bx,176,38,2,g->cCableHi);
    for(int i=0;i<2;++i) a.rect(bx+6+i*23,177,3,21,ink);
    a.rect(bx+14,173,10,3,ink);
    if(g->boy.x>324 && g->boy.x<373 && g->boy.y>=198) {
      int y=160+iround(sinf(t*6)*2);
      a.line(bx+14,y+5,bx+19,y,g->cWhite,true);
      a.line(bx+19,y,bx+24,y+5,g->cWhite,true);
    }
    int sx=BREAKER-cx, dx=DOOR-cx;
    a.rect(sx-3,117,6,82,ink);
    a.rect(sx,118,dx-sx,5,ink);
    a.rect(sx,119,iround(charge*164),1,g->cHint,true);
    a.rect(sx-17,132,35,47,ink);
    a.rect(sx-14,135,29,41,blue);
    for(int i=0;i<4;++i) a.rect(sx-11+i*6,139,5,4,charge*4>=i+1?g->cHint:ink,true);
    int lever=149+iround(20*charge);
    a.rect(sx-3,147,7,25,ink);
    a.rect(sx-10,lever,21,5,powered()?edge:g->cOrange,true);
    if(!powered()) {
      g->focus(a,sx-17,132,35,47,switchNear);
      a.rect(sx-8,lever+1,17,1,g->cHint,true);
    }
    if(powered() && opening<1) a.addLight(sx,150,60,0.42f*(1-opening));
    a.rect(dx-6,43,114,156,ink);
    a.rect(dx+7,85,90,114,blue);
    for(int i=0;i<8;i++) a.rect(dx+11+i*11,87,5,112,ink);
    a.rect(dx-8,64,114,9,edge);
    for(int i=0;i<4;i++) a.rect(dx-4+i*25,76,22,3,powered()?g->cHint:g->cOrange,true);
    int bottom=iround(gate.y1);
    for(int j=bottom-7;j>=82;j-=7) {
      a.rect(dx,j,100,7,ink); a.rect(dx,j,100,5,blue); a.rect(dx,j,100,1,edge);
    }
    for(int i=0;i<10;i++) a.line(dx+i*10,bottom-1,dx+i*10+5,bottom-6,g->cOrange);
    if(!powered() && g->boy.x>636) {
      for(int i=0;i<3;i++) {
        int x=dx-30+i*10;
        a.line(x,149,x+4,145,g->cHint,true); a.line(x,149,x+4,153,g->cHint,true);
      }
    }
    // Wet stone below the control box reflects the running lights.
    for(int i=0;i<8;i++) {
      int x=sx+iround(5*sinf(i*13+t*3));
      a.rect(x-6,203+3*i,13-i,1,i%3?edge:(powered()?g->cHint:g->cCableDark));
    }
    cat(a,cx);
    g->boy.draw(a,g->camX,0);
    city.weather();
    if(g->boy.onGround && g->boy.speedAbs()>8 && g->boy.y>=198) {
      float u=fmodf(t*5,1.f);
      int x=iround(g->boy.x)-cx;
      for(int sign=-1;sign<=1;sign+=2)
        a.rect(x+sign*iround(7+7*u),199-iround(13*u*(1-u)),2,1,a.col(107,162,156));
    }
  }
};
}
Room* makeStreet() { return new Street(); }
} // namespace rb
