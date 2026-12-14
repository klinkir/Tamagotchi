// 06. The last car. Coasting, braking and a low-speed reverse winch.
#include "rb_city.h"
namespace rb {
namespace {
constexpr float TARGET=702,BUFFER_X=835;
class Tram : public Room {
  enum Phase { WAIT, ROLL, CLIMB, EXIT } phase=WAIT;
  float car=0,v=0,t=0,bump=0,arm=0;
  bool braking=false,aligned=false,done=false;
  float roof() const { return 116+smooth01((car-150)/415)*32; }
  void seat() {
    auto& b=g->boy;
    b.st=BS::Scripted; b.onGround=true;
    b.x=car; b.y=roof();
    b.fr=bump>0?b.fLand:(braking?b.fPull:(phase==WAIT?b.fIdle:b.fPush));
  }
public:
  const char* name() const override { return "ch2_06_last_car"; }
  void enter(bool) override {
    car=114; v=t=bump=arm=0; phase=WAIT;
    braking=aligned=done=false;
    g->camMinX=0; g->camMaxX=635; g->camMinY=g->camMaxY=g->camY=0;
    g->boy.place(car,roof(),false);
    g->world.reset();
    seat(); g->audio.ambient("wind_loop",.4f,.3f);
  }
  void update(const Pad& p) override {
    Boy& b=g->boy;
    t+=DT;
    bump=approach(bump,0,DT);
    if(phase==WAIT) {
      g->hintB=true;
      if(p.bDown) {
        phase=ROLL; t=0; v=31;
        g->audio.play("latch_pair",.9f);
        g->audio.ambient("lift_loop",.55f,.5f);
      }
    } else if(phase==ROLL) {
      bool brake=p.l || p.knob<-.001f;
      if(brake && !braking) g->audio.play("ratchet",.8f);
      braking=brake;
      float before=v;
      // Light detent: a near-stop on the ladder mark stays put.
      if(!p.r && !brake && v>0 && v<10) v=0;
      // Pressing the brake stops the tram first. Continued pressure then
      // engages reverse; releasing at low speed holds the brake pawl.
      if(brake) {
        if(v>0) { v=approach(v,0,DT*186); arm=.34f; }
        else if(arm>0) arm-=DT;
        else v=approach(v,-37,DT*100);
      } else if(p.r || p.knob>.001f) v=approach(v,124,DT*90);
      else if(v>0) v=approach(v,110,DT*(car<550?30:6));
      else v=approach(v,0,DT*215);
      if(before!=0 && v==0) g->audio.play("ratchet",.65f);
      car+=v*DT;
      if(car>=BUFFER_X || car<111) {
        car=clampf(car,111,BUFFER_X);
        if(bump<=0 && fabsf(v)>5) {
          g->audio.play("land",1); g->audio.play("chain",.85f);
          g->plat->log("tram,buffer"); bump=.42f;
        }
        v=0;
      }
      bool ready=fabsf(car-TARGET)<20 && fabsf(v)<12;
      if(ready && !aligned) g->audio.play("latch_pair",.7f);
      aligned=ready;
      if(ready && (p.u || p.aDown || p.bDown)) {
        phase=CLIMB; t=0; v=0; g->audio.play("chain",.8f);
        g->audio.ambient("wind_loop",.5f,.5f);
        g->plat->log("tram,ladder");
      }
    }
    if(phase==WAIT || phase==ROLL) seat();
    if(phase==CLIMB) {
      b.onGround=false;
      b.x=lerpf(car,TARGET-8,smooth01(t*3));
      b.y=148-91*smooth01(t/1.76f);
      b.fr=fmodf(t,.4f)<.2f?b.fHangChain:b.fReach;
      if(t>.43f) car+=DT*75;
      if(t>=1.76f) { phase=EXIT; t=0; b.x=TARGET+8; b.y=57; b.fr=b.fLand; }
    } else if(phase==EXIT) {
      car+=DT*83;
      if(t>.31f) { b.x+=DT*55; b.fr=b.fWalk[int(t*12)%8]; }
      if(!done && t>1.8f) {
        done=true; g->setFlag(F_DONE); g->writeSave(); g->goRoom(ROOM_COUNT);
      }
    }
  }
  void draw(Gfx& a) override {
    int cx=iround(g->camX),x=iround(car)-cx,y=iround(roof()),ladder=int(TARGET)-cx;
    City city(a,cx+108,g->roomTime);
    city.district(true);
    a.ambient(.73f);
    auto ink=g->cDark,rim=a.col(66,97,123),steel=a.col(33,53,74),red=a.col(132,53,58);
    // Steel arch ribs and amber signals slide by at track speed.
    for(int i=0;i<5;i++) {
      int u=36+212*i-cx;
      if(u< -120 || u>440) continue;
      a.rect(u-7,0,15,222,ink);
      a.rect(u-4,0,2,222,rim);
      for(int d=-1;d<=1;d+=2) for(int j=0;j<6;j++)
        a.line(u,70+j,u+d*96,0,steel);
      for(int j=0;j<210;j+=31) a.rect(u-10,j,21,4,steel);
      a.rect(u-10,46,21,29,ink);
      a.rect(u-6,50,13,9,car>i*212?g->cOrange:g->cHint,true);
      a.addLight(u,54,23,.32f);
    }
    // Rails follow the grade of the street.
    for(int i=0;i<320;++i) {
      int h=184+iround(32*smooth01((i+cx-150)/415.f));
      a.rect(i,h,1,240-h,ink); a.pixel(i,h,rim);
      if((i+cx)%15<7) a.rect(i,h+5,1,4,steel);
    }
    for(int j=0;j<7;j++) a.rect(914-cx+j*4,186,3,30,j%2?ink:g->cOrange);
    // A landing, a hanging ladder and a warm open doorway.
    a.rect(ladder+12,-5,250,62,ink);
    a.rect(ladder+74,1,45,56,g->cCableHi);
    a.rect(ladder+79,5,36,52,g->cSparkHot);
    a.rect(ladder-12,57,232,8,steel);
    a.rect(ladder-12,57,232,2,rim);
    for(int d=-1;d<=1;d+=2) a.rect(ladder+d*10,54,3,49,rim);
    for(int j=0;j<6;++j) a.rect(ladder-9,60+j*8,19,3,j==5?g->cHint:rim,true);
    if(phase==ROLL) {
      g->focus(a,ladder-18,89,38,19,aligned);
      if(aligned) {
        int h=80+iround(2*sinf(t*7));
        a.line(ladder-5,h,ladder,h-5,g->cWhite,true);
        a.line(ladder+5,h,ladder,h-5,g->cWhite,true);
        a.rect(ladder,h-4,1,10,g->cWhite,true);
      }
    }
    for(int j=-1;j<=1;j+=2) {
      int wx=x+51*j;
      for(int k=-10;k<=10;k++) {
        int r=iround(sqrtf(100-k*k));
        a.rect(wx-r,y+58+k,2*r+1,1,ink);
        if(r>2) a.rect(wx-r+2,y+58+k,2*r-3,1,steel);
      }
      a.line(wx,y+58,wx+7*cosf(car*.1f),y+58+7*sinf(car*.1f),rim);
    }
    a.rect(x-83,y,167,55,ink);
    a.rect(x-80,y+4,161,46,red);
    a.rect(x-82,y+1,165,2,rim);
    a.rect(x-81,y+35,163,2,g->cCableHi);
    for(int k=0;k<16;k++) a.rect(x-76+k*10,y+49,2,1,rim);
    a.rect(x-73,y-4,46,4,ink);
    for(int k=0;k<7;k++) a.rect(x-71+6*k,y-4,4,1,rim);
    a.line(x-54,y-5,x-36,y-20,ink);
    a.line(x-36,y-20,x-60,y-38,ink);
    a.rect(x-75,y-40,32,3,rim);
    for(int k=-4;k<=4;k++) {
      int wx=x+k*17;
      a.rect(wx-8,y+7,16,25,ink);
      a.rect(wx-6,y+9,12,21,g->cCableHi);
      a.rect(wx-6,y+10,12,6,g->cSparkHot);
      a.rect(wx-6,y+17,12,1,ink);
      a.rect(wx-6,y+26,12,4,g->cCableDark);
      a.rect(wx-3,y+21,5,5,g->cCableDark);
    }
    a.rect(x-82,y+46,165,2,ink);
    a.rect(x+79,y+36,5,7,g->cWhite,true);
    a.addLight(x+83,y+38,45,.48f);
    a.rect(x-82,y+36,4,6,braking?g->cOrange:g->cCableDark,true);
    a.rect(x+20,y-18,6,18,ink);
    int sx=x+(braking?14:28);
    a.line(x+23,y-13,sx,y-30,rim);
    a.rect(sx-4,y-32,9,5,g->cOrange,true);
    if(phase==WAIT) g->focus(a,sx-8,y-37,17,15,true);
    if(phase==ROLL) {
      // The instrument on the side shows speed and the direction needed.
      a.rect(x-35,y+38,70,6,ink);
      a.rect(x-32,y+40,iround(fabsf(v)*.51f),2,braking?g->cOrange:g->cHint,true);
      if(!aligned && (car>630 || v==0)) {
        int d=(car>TARGET || v>0)?-1:1;
        int ux=x+53,uy=y-23;
        a.rect(ux-12,uy-9,25,19,ink);
        a.line(ux+6*d,uy,ux,uy-6,g->cHint,true);
        a.line(ux+6*d,uy,ux,uy+6,g->cHint,true);
        a.rect(ux-6,uy,13,1,g->cHint,true);
      }
      if(braking && v>15) for(int j=0;j<7;j++) {
        float u=fmodf(t*3+j*.31f,1);
        a.pixel(x-51-iround(27*u),y+67-iround(19*u*(1-u)),g->cSparkHot,true);
      }
    }
    if(phase==ROLL && car<TARGET && car>465 && v>10) {
      // Brake-distance ghost on the rails, derived from the same deceleration.
      int stop=x+iround(v*v/(2*186));
      for(int k=-5;k<=5;k++) a.rect(stop+k,228,1,6-abs(k),g->cHint,true);
      a.rect(ladder-20,225,41,2,g->cCableHi,true);
    }
    g->boy.draw(a,g->camX,0);
    if(g->flag(F_MOTH)) {
      float tm=g->roomTime;
      int mx=iround(g->boy.x)-cx-32,my=iround(g->boy.y)-54+iround(4*sinf(tm*4));
      a.addLight(mx,my,24,.24f);
      for(int d=-1;d<=1;d+=2) a.line(mx,my,mx+6*d,my-4*sinf(tm*18),g->cCableHi,true);
      a.rect(mx-1,my-2,3,5,g->cWhite,true);
    }
    city.weather();
  }
};
}
Room* makeTram(){ return new Tram(); }
} // namespace rb
