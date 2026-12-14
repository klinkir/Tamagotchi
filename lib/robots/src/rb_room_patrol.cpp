// 05. Rain market. The lamp, its shadow and detection use the same coordinates.
#include "rb_city.h"
namespace rb {
namespace {
constexpr int stops[]={72,268,476,664,914};
constexpr int floorY=199, locker=792, cage=365;
struct Watch {
  float x=0,aim=0,alert=0,listen=0;
};
class Patrol : public Room {
  Watch watch[2];
  Solid floor,door;
  float rescue=0;
  int decoy=0;
  float canopy[5]={}, turn=0, gate=0, caught=0, flight=0;
  bool left=false;
  bool safe(float x) const {
    for(int i=0;i<5;i++) if(canopy[i]>.47f && fabsf(stops[i]-x)<38) return true;
    return false;
  }
  bool near(int x) const {
    auto& b=g->boy;
    return b.st==BS::Ground && fabsf(b.x-x)<32;
  }
  float route(int i) const {
    return (i?722:244)+(i?126:112)*sinf(g->roomTime*(i?1.12f:0.94f)+(i?0.45f:2.88f));
  }
  void ring(int i) {
    Watch& w=watch[i];
    w.listen=4.5f;
    w.alert=0;
    g->audio.play("latch_pair",0.9f);
    g->audio.play("chain",0.48f);
    g->plat->log("patrol,bell");
  }
public:
  const char* name() const override { return "ch2_05_umbrellas"; }
  void enter(bool restore) override {
    g->camMinX=0; g->camMaxX=760; g->camMinY=g->camMaxY=g->camY=0;
    floor.set(-32,199,1120,270);
    int index=restore?(g->flag(F_TICKET)?4:g->flag(F_ISLAND)?2:0):0;
    g->boy.place(stops[index],199,false);
    for(int i=0;i<5;++i) canopy[i]=i==index?1:0;
    for(int i=0;i<2;++i) watch[i]={route(i),route(i),0,0};
    turn=gate=g->flag(F_TICKET)?1:0;
    rescue=caught=0; left=false; flight=g->flag(F_MOTH)?1:0;
    g->audio.ambient("wind_loop",.4f,.35f);
  }
  void update(const Pad& p) override {
    auto& b=g->boy;
    World& w=g->world;
    w.reset(); w.xmin=5; w.xmax=1080; w.add(&floor);
    gate=approach(gate,g->flag(F_TICKET)?1:0,DT*1.35f);
    door.set(959,36,983,199-103*smooth01(gate)); w.add(&door);
    if(caught>0 || left) return;
    rescue=approach(rescue,0,DT);
    if(g->flag(F_MOTH)) flight=approach(flight,1,DT*.8f);
    for(int i=0;i<5;++i) {
      bool pressed=b.onGround && fabsf(b.x-stops[i])<38;
      if(pressed && canopy[i]==0) g->audio.play("ratchet",.48f);
      canopy[i]=approach(canopy[i],pressed?1:0,DT*(pressed?6.f:2.8f));
    }
    for(int i=0;i<2;++i) {
      if(near(stops[2*i])) {
        if(watch[i].listen<=0) g->hintB=true;
        if(p.bDown && watch[i].listen<=0) ring(i);
      }
    }
    if(!g->flag(F_MOTH) && near(cage)) {
      g->hintB=true;
      if(p.bDown) {
        g->setFlag(F_MOTH);
        g->writeSave();
        g->audio.play("father_three_notes",.92f);
        g->plat->log("patrol,moth");
      }
    }
    if(!g->flag(F_TICKET)) {
      bool winding=near(locker) && p.b && !p.dir();
      if(near(locker) && !winding) g->hintB=true;
      float old=turn;
      turn=approach(turn,winding?1:0,DT*(winding?0.89f:0.55f));
      if(int(turn*5)>int(old*5)) g->audio.play("ratchet",.62f);
      if(turn>=1) {
        g->setFlag(F_TICKET);
        g->audio.play("shutter",.83f);
        g->checkpoint(914,199);
        g->plat->log("patrol,open");
      }
    }
  }
  void post(const Pad& p) override {
    Boy& b=g->boy;
    if(left) return;
    if(caught>0) {
      caught-=DT;
      if(caught<=0) { left=true; g->respawn(); }
      return;
    }
    if(!g->flag(F_ISLAND) && b.x>=455 && b.onGround) {
      g->setFlag(F_ISLAND); g->checkpoint(476,199);
    }
    if(near(locker) && p.b && !p.dir() && !g->flag(F_TICKET)) {
      b.left=b.x>locker;
      b.x=approach(b.x,locker+(b.left?23:-23),100*DT);
      b.fr=fmodf(turn*3,1)<.5f?b.fPush:b.fPull;
    }
    for(int i=0;i<2;++i) {
      Watch& w=watch[i];
      w.listen=approach(w.listen,0,DT);
      bool distracted=w.listen>0;
      bool sees=!distracted && !safe(b.x) && fabsf(b.x-w.aim)<45 && !g->flag(F_TICKET);
      float before=w.alert;
      w.alert=approach(w.alert,sees?1:0,DT*(sees?1.72f:2.45f));
      if(before==0 && sees) g->audio.play("spark",.38f);
      float target=distracted?stops[2*i]:(sees?b.x:route(i));
      w.x=approach(w.x,target,DT*(distracted?164:118));
      float sweep=distracted||sees?0:32*sinf(g->roomTime*2.35f+i*2);
      w.aim=approach(w.aim,target+sweep,DT*(sees?139:163));
      if(w.alert>=1) {
        if(g->flag(F_MOTH) && !g->flag(F_RESCUE)) {
          g->setFlag(F_RESCUE);
          g->writeSave();
          g->plat->log("patrol,rescue");
          rescue=2.3f; decoy=i;
          w.alert=0; w.listen=3.0f;
          g->audio.play("father_three_notes");
          continue;
        }
        caught=.46f;
        g->audio.play("shutter",.58f);
        g->audio.play("spark",.86f);
        g->plat->log("patrol,caught");
        b.st=BS::Scripted; b.fr=b.fDuck;
        return;
      }
    }
    if(b.x>1030) { left=true; g->goRoom(5); }
  }
  void umbrella(Gfx& a,int i,int cx) {
    int x=stops[i]-cx;
    if(x< -66 || x>386) return;
    float f=canopy[i];
    int half=9+iround(43*smooth01(f));
    auto edge=a.col(66,97,123),cloth=a.col(49,85,99),lining=a.col(132,182,181);
    a.rect(x-2,89,5,109,g->cDark);
    a.rect(x,89,1,109,edge);
    a.rect(x-39,196,78,4,g->cDark);
    for(int j=-35;j<=35;j+=10) a.rect(x+j,197,6,2,f>.47f?g->cHint:lining,true);
    int top=92-iround(8*f);
    a.rect(x-2,top-5,4,8,g->cCableHi);
    for(int j=-half;j<=half;++j) {
      float u=(float)j/half;
      int h=iround(18*(1-sqrtf(1-u*u)));
      int hem=top+25+iround(24*(1-f))+iround(3*cosf(u*12.566f));
      a.rect(x+j,top+h,1,hem-top-h,cosf(u*9)>0?cloth:edge);
      a.pixel(x+j,top+h,lining);
      a.rect(x+j,hem,1,2,f>.47f?g->cHint:lining);
    }
    if(f>0 && f<1) for(int j=0;j<7;j++) for(int d=-1;d<=1;d+=2)
      a.rect(x+d*(half+j),top+28+iround(f*f*52)+j*2,1,3,lining);
    if(i==0 || i==2) {
      float duration=watch[i/2].listen;
      int bx=x+26+iround(3*sinf(duration*23)*(duration>3.7f));
      int by=139;
      a.line(x,122,bx,126,g->cDark);
      a.rect(bx-1,125,3,11,g->cDark);
      for(int j=0;j<11;++j) a.rect(bx-4-j/3,by+j,9+2*(j/3),1,g->cOrange);
      a.rect(bx-9,by+10,19,3,g->cCableHi);
      a.rect(bx-2,by+13,5,3,g->cWhite);
      if(duration<=0) g->focus(a,bx-11,by-4,23,23,near(stops[i]));
      else {
        for(int d=-1;d<=1;d+=2) for(int r=0;r<3;r++) {
          int dist=14+int(duration*20+r*6)%19;
          for(int k=-5;k<=5;k++) a.pixel(bx+d*(dist-k*k/10),by+5+k,g->cHint,true);
        }
        a.rect(bx-11,by+20,iround(22*duration/4.5f),2,g->cHint,true);
      }
    }
  }
  void sentinel(Gfx& a,int i,int cx) {
    const Watch& w=watch[i];
    int x=iround(w.x)-cx,aim=iround(w.aim)-cx;
    if((x< -48 && aim< -55)||(x>368 && aim>375)) return;
    int y=44+iround(3*sinf(3.8f*g->roomTime+i));
    int mode=w.alert>.43f?2:w.alert>0?1:0;
    bool off=g->flag(F_TICKET);
    uint8_t c=off?g->cDark:w.listen>0?g->cHint:mode==2?a.col(255,87,49):mode==1?g->cOrange:a.col(181,223,206);
    uint8_t iron=a.col(33,45,66),rim=a.col(107,138,148),ink=a.col(0,8,16);
    if(!off) {
      for(int j=y+10;j<=199;++j) {
        float u=float(j-y-10)/(189-y);
        int center=iround(lerpf(x,aim,u)),r=5+iround(44*u);
        int lo=center-r,hi=center+r+1;
        if(j>=100) {
          int start=lo;
          for(int k=0;k<5;k++) if(canopy[k]>.47f && stops[k]-cx+38>=lo && stops[k]-cx-38<=hi) {
            a.tintSpan(start,stops[k]-cx-38,j,mode);
            start=stops[k]-cx+38;
          }
          a.tintSpan(start,hi,j,mode);
        } else a.tintSpan(lo,hi,j,mode);
        if(j%3==0) {
          if(j<100 || !safe(lo+cx)) a.pixel(lo,j,c);
          if(j<100 || !safe(hi+cx)) a.pixel(hi,j,c);
        }
      }
      for(int k=-44;k<=44;++k) if(!safe(aim+cx+k)) a.pixel(aim+k,199,c,true);
    }
    a.rect(x-3,16,7,y-16,ink); a.rect(x-1,16,2,y-16,rim);
    a.rect(x-15,12,31,9,ink);
    for(int d=-1;d<=1;d+=2) {
      a.rect(x+d*10-3,12,7,6,iron);
      a.rect(x+d*10-1,13,3,2,rim);
      int wing=x+d*19;
      a.rect(wing-5,y-6,11,15,ink);
      a.rect(wing-4,y-5,9,9,iron);
      for(int j=0;j<3;j++) a.rect(wing-3,y-4+3*j,7,1,rim);
      a.rect(wing-2,y+5,5,2,c,true);
    }
    for(int j=-12;j<=12;j++) {
      int r=iround(16*sqrtf(1-j*j/156.f));
      a.rect(x-r,y+j,2*r+1,1,ink);
      if(r>2) a.rect(x-r+2,y+j,2*r-3,1,j< -6?rim:iron);
    }
    a.rect(x-13,y-5,27,13,ink);
    int eye=x+iround(clampf((aim-x)/6,-7,7));
    a.rect(eye-5,y-4,11,10,c,true);
    a.rect(eye-3,y-2,7,6,ink);
    a.rect(eye-1,y,3,4,c,true);
    a.pixel(eye-3,y-2,g->cWhite,true);
    if(!off) a.addLight(eye,y,23,.32f);
    if(w.alert>0) {
      a.rect(x-16,y-20,32,5,ink);
      a.rect(x-15,y-19,iround(30*w.alert),3,c,true);
      a.rect(x+28,y-8,3,10,c,true);
      a.rect(x+28,y+4,3,3,c,true);
    }
  }
  void draw(Gfx& a) override {
    int cx=iround(g->camX);
    City street(a,cx,g->roomTime);
    street.district(false); street.pavement();
    a.ambient(.73f);
    // Festoon bulbs and patterned canvas above the closed market stalls.
    for(int k=0;k<6;k++) {
      int bx=k*195-65-iround(cx*.9f);
      if(bx>320 || bx< -151) continue;
      auto canvas=a.col(82,49,58),thread=a.col(156,113,90);
      for(int j=0;j<12;j++) {
        int ux=bx+j*12;
        a.rect(ux,107,12,17,j%2?canvas:g->cDark);
        a.rect(ux+1,124,10,3,j%2?canvas:g->cDark);
        a.rect(ux,107,12,1,thread);
        int h=83+(11-j)*j/2;
        a.line(ux,h,ux+12,83+(10-j)*(j+1)/2,g->cDark);
        if(j%2) {
          a.rect(ux-1,h+1,3,4,(j+k)%4?g->cCableHi:thread);
          a.pixel(ux,h+3,g->cWhite,true);
        }
      }
      a.rect(bx,129,4,70,g->cDark);
      a.rect(bx+139,129,4,70,g->cDark);
    }
    for(int j=0;j<2;j++) {
      int x=stops[j*2]-cx;
      a.rect(x,11,408,9,g->cDark);
      a.rect(x,13,408,2,a.col(66,89,107));
      for(int k=0;k<408;k+=15) a.rect(x+k,17,5,2,a.col(49,69,90));
    }
    for(int i=0;i<2;++i) sentinel(a,i,cx);
    for(int i=0;i<5;++i) umbrella(a,i,cx);
    int x=locker-cx;
    a.rect(x-19,120,39,79,g->cDark);
    a.rect(x-16,123,33,69,a.col(33,53,74));
    for(int k=0;k<5;k++) a.rect(x-14+6*k,129,5,5,turn*5>=k+1?g->cHint:g->cDark,true);
    a.rect(x-10,141,21,30,g->cDark);
    a.rect(x-7,146+iround(17*turn),15,4,g->cOrange,true);
    if(!g->flag(F_TICKET)) g->focus(a,x-18,119,37,62,near(locker));
    int dx=958-cx;
    a.rect(dx,68,124,131,g->cDark);
    a.rect(dx+7,83,106,116,a.col(49,69,90));
    for(int j=0;j<8;++j) a.rect(dx+9+j*13,91,9,108,a.col(16,28,41));
    for(int j=iround(door.y1)-7;j>80;j-=7) {
      a.rect(dx,j,122,6,a.col(33,45,66)); a.rect(dx,j,122,1,a.col(66,89,107));
    }
    a.rect(dx+4,76,109,3,gate>0?g->cHint:g->cOrange,true);
    for(int k=0;k<3;k++) {
      int pos=dx-7-k*9,dir=gate>0?1:-1;
      a.line(pos,146,pos-dir*4,141,g->cHint,true);
      a.line(pos,146,pos-dir*4,151,g->cHint,true);
    }
    x=cage-cx;
    a.rect(x-16,185,33,14,g->cDark);
    for(int j=-15;j<=15;j+=5) {
      int len=abs(j)<15?34-iround(31*clampf(flight*6,0,1)):34;
      a.rect(x+j,153,2,len,a.col(107,138,148));
    }
    a.rect(x-17,152,35,3,g->cCableHi);
    if(!g->flag(F_MOTH)) g->focus(a,x-18,150,37,39,near(cage));
    auto& b=g->boy;
    float t=g->roomTime;
    int mx=iround(lerpf(x,b.x-cx+(b.left?29:-29),smooth01(flight)));
    int my=iround(170-54*flight+6*sinf(4*t)-40*sinf(flight*3.14159f));
    if(rescue>0) {
      float u=smooth01((2.3f-rescue)*3)*smooth01(rescue*2);
      mx=iround(lerpf(mx,watch[decoy].x-cx+15*cosf(t*9),u));
      my=iround(lerpf(my,46+14*sinf(t*9),u));
      a.addLight(mx,my,51,0.65f*u);
    }
    a.addLight(mx,my,30,.33f);
    for(int d=-1;d<=1;d+=2) {
      int tip=mx+d*iround(4+3*sinf(t*19));
      a.line(mx,my,tip,my-5,g->cCableHi,true);
      a.line(mx,my+1,tip,my-2,g->cOrange,true);
      a.pixel(tip,my-6,g->cWhite,true);
    }
    a.rect(mx-1,my-2,3,5,g->cSparkHot,true);
    b.draw(a,g->camX,0);
    street.weather();
  }
};
}
Room* makePatrol(){ return new Patrol(); }
} // namespace rb
