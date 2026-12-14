#pragma once

namespace NightWindow {
using NightUI::Box;
using NightUI::pixelBit;
using NightUI::screen;
using NightUI::sprite;

constexpr Box opening={45,57,277,164};
constexpr int screenWidth=320,screenHeight=240,rowBytes=40;
// Slow, heavy glances: the guests are close, so the view only needs small, careful moves.
constexpr uint32_t leanDelay=450;
constexpr float glanceRate=5.5f,returnRate=8.0f,leanRate=5.0f;

struct Motion {
 float value=0,velocity=0;

 void move(float target,uint32_t dt,float rate,float tolerance){
  if(value==target&&velocity==0)return;
  const float time=float(dt)*.001f;
  const float offset=value-target;
  const float inertia=velocity+rate*offset;
  const float attenuation=expf(-rate*time);
  value=target+(offset+inertia*time)*attenuation;
  velocity=(velocity-rate*inertia*time)*attenuation;
  if(fabsf(value-target)<=tolerance&&fabsf(velocity)<=rate*tolerance){
   value=target;
   velocity=0;
  }
 }
};

struct Projection {
 float scale,originX,originY;

 int x(float world) const{return lroundf((world-originX)*scale);}
 int y(float world) const{return lroundf((world-originY)*scale);}
 Box box(Box world) const{return {x(world.l),y(world.t),x(world.r),y(world.b)};}
 // Past the edge of the room picture the wall goes on as its mirror image, so a far look
 // never smears the last row or column into stripes.
 static int mirror(int v,int size){
  if(v<0)v=-v-1;
  if(v>=size)v=2*size-1-v;
  return constrain(v,0,size-1);
 }
 int sourceX(int x) const{return mirror(int(floorf(originX+(x+.5f)/scale)),screenWidth);}
 int sourceY(int y) const{return mirror(int(floorf(originY+(y+.5f)/scale)),screenHeight);}
};

static Projection projection(float scale,float x,float y){
 return {scale,160+x-160/scale,110+y-110/scale};
}

static Projection frameProjection(float zoom,float lookX,float lookY){
 return projection(1+.36f*zoom,lookX*21,lookY*12);
}

// Guests stand right at the glass, bigger than the opening: the player has to lean in and
// look around (down for the mouth, up for stalks and helmets) to see them whole.
#ifndef NIGHT_TUNE
constexpr float guestNear=1.7f,guestEyeLine=158,outsideZoom=.12f,outsideReachX=70,outsideReachDown=78,outsideReachUp=72;
#else
static float guestNear=1.7f,guestEyeLine=158,outsideZoom=.12f,outsideReachX=70,outsideReachDown=78,outsideReachUp=72;
#endif
static Projection outsideProjection(float zoom,float lookX,float lookY){
 return projection(1+outsideZoom*zoom,lookX*outsideReachX,lookY*(lookY>0?outsideReachDown:outsideReachUp));
}

static int inset(int y){
 static constexpr uint8_t corners[]={10,7,5,4,3,2,1,1,0};
 const int edge=min(y-opening.t,opening.b-1-y);
 return corners[constrain(edge,0,8)];
}

static void writeBit(uint8_t* line,int x,bool white){
 const uint8_t mask=128>>(x&7);
 if(white)line[x/8]|=mask;else line[x/8]&=~mask;
}

static void frame(GFXcanvas1& c,const Projection& p){
 if(p.scale==1&&p.originX==0&&p.originY==0){NightUI::bg(c,NightArt::overview);return;}
 uint16_t xMap[screenWidth];
 for(int x=0;x<screenWidth;++x)xMap[x]=p.sourceX(x);
 for(int y=0;y<screenHeight;++y){
  auto* row=c.getBuffer()+y*rowBytes;
  const auto* source=NightArt::overview.bits+p.sourceY(y)*rowBytes;
  for(int x=0;x<screenWidth;x+=8){
   uint8_t pixels=0;
   for(int bit=0;bit<8;++bit){
    const uint16_t sx=xMap[x+bit];
    pixels|=((source[sx/8]>>(7-(sx&7)))&1)<<(7-bit);
   }
   row[x/8]=pixels;
  }
 }
}

// The street is quietly alive, never enough to pull the eye from the guest: now and then a
// window goes dark or lights up again, one flickers with a television, the lamp over the
// door blinks and moths circle it, water drips from the pipe by the sign, and once in a
// while a rat scurries along the pavement. All of it comes from the clock alone, in the
// street picture's own pixels (assets/night_street_src.webp).
namespace StreetLife {
struct Rect { int16_t x,y,w,h; bool has(int px,int py) const{return px>=x&&px<x+w&&py>=y&&py<y+h;} };
// Lit windows in the street picture; the fourth one has the television.
static constexpr Rect windows[]={{224,83,16,16},{244,83,21,16},{269,83,16,16},{308,83,25,16},{336,83,17,16},
                                 {410,77,29,20},{412,133,27,17}};
constexpr int windowCount=sizeof(windows)/sizeof(windows[0]),tvWindow=3;
static constexpr Rect doorLamp={271,121,33,8};
constexpr int dripX=177,dripTop=213,dripGround=307;     // The pipe's end and the pavement under it.
constexpr int ratY=305,ratFrom=50,ratTo=440;             // The pavement the rat runs along.

static uint32_t hash(uint32_t a,uint32_t b){
 uint32_t h=a*0x9E3779B1u^(b+0x7F4A7C15u)*0x85EBCA77u;
 h^=h>>15;h*=0x2C1B3C6Du;h^=h>>12;return h;
}

struct State {
 bool windowOn[windowCount];
 bool tvBright,lampOn;
 // Small things drawn over the street: lit or dark points.
 struct Dot { int16_t x,y; bool light; } dots[24];
 int dotCount=0;
 void dot(int x,int y,bool light){if(dotCount<24)dots[dotCount++]={int16_t(x),int16_t(y),light};}
 // A car going by out of sight: its headlights sweep along the street, a lit band.
 bool sweep=false;float sweepX=0;
 // Someone walking past on the far pavement, now and then.
 bool walker=false;float walkerX=0;int8_t walkerDir=1;float walkerStep=0;uint8_t walkerKind=0;
};
constexpr int sweepWidth=110;             // The headlights' band, street pixels.
constexpr int walkerFeet=306,walkerFrom=-30,walkerTo=510;

static void at(State& s,uint32_t t){
 // Every window keeps its own slow clock; at each tick it is mostly lit, sometimes dark.
 for(int i=0;i<windowCount;++i){
  const uint32_t slot=(t+i*4111u)/(9000u+i*1700u);
  s.windowOn[i]=hash(i,slot)%100<74;
 }
 s.tvBright=hash(99,t/170)%4==0;
 // The door lamp: about every twenty seconds a quick double blink.
 const uint32_t lampSlot=t/7300,lampAt=t%7300;
 s.lampOn=!(hash(7,lampSlot)%3==0&&(lampAt<60||(lampAt>=130&&lampAt<210)));
 s.dotCount=0;
 if(s.lampOn){
  // Two moths round the lamp, wings flicking.
  for(int m=0;m<2;++m){
   const float a=t*(m?.0031f:.0024f)+m*2.1f;
   const int x=doorLamp.x+doorLamp.w/2+int(lroundf(cosf(a)*(13+m*4)+sinf(a*2.7f)*3));
   const int y=doorLamp.y+doorLamp.h/2+int(lroundf(sinf(a*1.3f)*(6+m*2)+cosf(a*3.1f)*2));
   s.dot(x,y,true);
   if((t/90+m)%2)s.dot(x+1,y,true);
  }
 }
 // A drop of water every few seconds, then a tiny splash.
 const uint32_t dripAt=t%3400;
 const float fall=dripAt*.001f;
 const int dy=dripTop+int(464*fall*fall);
 if(dy<dripGround){s.dot(dripX,dy,true);s.dot(dripX,dy+1,true);}
 else if(dripAt<600){
  const int k=int((dripAt-(uint32_t)(sqrtf((dripGround-dripTop)/464.0f)*1000))/40);
  if(k>=0&&k<4){s.dot(dripX-1-k,dripGround-1-(k<2),true);s.dot(dripX+1+k,dripGround-1-(k<2),true);}
 }
 // Now and then a rat: a dash, a sniff, another dash. Dark on the pale pavement.
 const uint32_t ratSlot=t/26000,ratAt=t%26000;
 if(hash(13,ratSlot)%2==0&&ratAt<2800){
  const bool back=hash(14,ratSlot)&1;
  float f;
  if(ratAt<1000)f=.45f*ratAt/1000;
  else if(ratAt<1700)f=.45f;
  else f=.45f+.55f*(ratAt-1700)/1100.0f;
  if(back)f=1-f;
  const int x=ratFrom+int(f*(ratTo-ratFrom)),dir=back?-1:1;
  const bool step=(t/70)%2;
  for(int k=-3;k<=3;++k)s.dot(x+k,ratY,false);               // Body.
  for(int k=-2;k<=2;++k)s.dot(x+k,ratY-1,false);
  s.dot(x+3*dir,ratY-1,false);s.dot(x+4*dir,ratY,false);      // Head and nose.
  s.dot(x+2*dir,ratY-2,false);                                // Ear.
  for(int k=4;k<=6;++k)s.dot(x-k*dir,ratY+(k==6&&step?-1:0),false); // Tail.
 }
 // Headlights: about every quarter minute a car passes the end of the street.
 const uint32_t carSlot=t/13000,carAt=t%13000;
 if(hash(21,carSlot)%3!=0&&carAt<1700){
  const bool back=hash(22,carSlot)&1;
  const float f=carAt/1700.0f;
  s.sweep=true;s.sweepX=back?560-f*720:-160+f*720;
 }
 // A passer-by: unhurried, crossing the whole street in about eleven seconds.
 const uint32_t walkSlot=t/19000,walkAt=t%19000;
 if(hash(31,walkSlot)%4!=0&&walkAt<11000){
  const bool back=hash(32,walkSlot)&1;
  const float f=walkAt/11000.0f;
  s.walker=true;s.walkerDir=back?-1:1;
  s.walkerX=back?walkerTo-f*(walkerTo-walkerFrom):walkerFrom+f*(walkerTo-walkerFrom);
  s.walkerStep=walkAt*.0055f;
  s.walkerKind=hash(33,walkSlot)%3;
 }
}

// The passer-by, in street pixels: a dark figure with a thin lit edge so it reads against
// both the dark wall and the lit door. kind 0 a hat, 1 bare head, 2 an umbrella.
static bool walkerPixel(const State& s,int x,int y,bool& light){
 const float dx=x-s.walkerX;
 if(dx<-26||dx>26)return false;
 const float stride=sinf(s.walkerStep*6.2832f);
 const int bob=int(lroundf(fabsf(stride)*2));
 const int feet=walkerFeet,hip=feet-30-bob,shoulder=hip-34,head=shoulder-9;
 const auto inside=[&](float px,float py)->bool{
  // Legs: two swinging strokes from the hip.
  for(const float side:{-1.0f,1.0f}){
   const float swing=side*stride*9,t=(py-hip)/float(feet-hip);
   if(t>=0&&t<=1&&fabsf(px-swing*t)<=3)return true;
  }
  // The coat: wider at the hem.
  if(py>=shoulder&&py<hip+6){const float half=8+(py-shoulder)*.12f;if(fabsf(px)<=half)return true;}
  // Arms swing opposite the legs.
  for(const float side:{-1.0f,1.0f}){
   const float t=(py-shoulder-2)/30.0f;
   if(t>=0&&t<=1&&fabsf(px-side*(9+t*2)+side*stride*6*t)<=2)return true;
  }
  // Head.
  if((px)*(px)+(py-head)*(py-head)<=7*7)return true;
  if(s.walkerKind==0&&py>=head-10&&py<=head-4&&fabsf(px)<=(py>=head-6?11:6))return true;   // Hat.
  if(s.walkerKind==2){
   // An umbrella held over the head.
   const float top=head-30;
   if(py>=top&&py<=top+12&&(px*px)/(26.0f*26)+((py-top-12)*(py-top-12))/(12.0f*12)<=1)return true;
   if(fabsf(px-s.walkerDir*1)<=1&&py>top+12&&py<shoulder)return true;
  }
  return false;
 };
 if(!inside(dx,y))return false;
 // A one-pixel rim on the side the door lamp lights.
 light=!inside(dx-2,y);
 return true;
}
}

// The street outside is a bigger picture than the screen (NightStreet::margin to spare on
// every side), so even the furthest look round the window stays inside it.
// The street's four tones as dither levels out of 16: dimmer than the picture, so it reads
// as a street at night and the pale guest stands out in front of it.
static constexpr uint8_t streetTone[4]={0,1,4,7};

static void street(GFXcanvas1& c,Box hole,const Projection& p,uint32_t now){
 static constexpr uint8_t bayer[4][4]={{0,8,2,10},{12,4,14,6},{3,11,1,9},{15,7,13,5}};
 constexpr int S=NightStreet::scale;
 StreetLife::State life;
 StreetLife::at(life,now);
 const int left=max(0,hole.l),right=min(screenWidth,hole.r);
 // Fine picture pixel for each screen column (the picture has S pixels to a world pixel).
 uint16_t xMap[screenWidth];
 for(int x=left;x<right;++x)
  xMap[x]=constrain(int(floorf((p.originX+(x+.5f)/p.scale+NightStreet::margin)*S)),0,NightStreet::width-1);
 for(int y=max(0,hole.t);y<min(screenHeight,hole.b);++y){
  auto* row=c.getBuffer()+y*rowBytes;
  const int fy=constrain(int(floorf((p.originY+(y+.5f)/p.scale+NightStreet::margin)*S)),0,NightStreet::height-1);
  const int sy=fy/S;   // The same row in the street-life coordinates.
  const uint8_t* source=NightStreet::levels+fy*NightStreet::rowBytes;
  const uint8_t* threshold=bayer[y&3];
  // The windows and the lamp this row crosses, to switch off or flicker.
  int8_t near[StreetLife::windowCount+1];int nearCount=0;
  for(int i=0;i<StreetLife::windowCount;++i)
   if(sy>=StreetLife::windows[i].y&&sy<StreetLife::windows[i].y+StreetLife::windows[i].h)near[nearCount++]=int8_t(i);
  const bool lampRow=!life.lampOn&&sy>=StreetLife::doorLamp.y&&sy<StreetLife::doorLamp.y+StreetLife::doorLamp.h;
  for(int x=left;x<right;++x){
   const int fx=xMap[x],sx=fx/S;
   int tone=(source[fx>>2]>>(6-2*(fx&3)))&3;
   if(life.sweep){
    // The headlights brighten the street a tone, two in the middle of the beam.
    const float d=fabsf(sx-life.sweepX);
    if(d<StreetLife::sweepWidth/2)tone=min(3,tone+(d<StreetLife::sweepWidth/6?2:1));
   }
   bool light=threshold[x&3]<streetTone[tone];
   for(int k=0;k<nearCount;++k){
    const auto& w=StreetLife::windows[near[k]];
    if(sx<w.x||sx>=w.x+w.w)continue;
    if(!life.windowOn[near[k]])light=false;
    else if(near[k]==StreetLife::tvWindow&&life.tvBright)light=tone>=2&&((x+y)&1)==0;
   }
   if(lampRow&&StreetLife::doorLamp.has(sx,sy))light=false;
   bool rim;
   if(life.walker&&StreetLife::walkerPixel(life,sx,sy,rim))light=rim;
   writeBit(row,x,light);
  }
 }
 // The small moving things, as blocks as big as a street pixel is on the screen.
 const int size=max(1,int(ceilf(p.scale)));
 for(int i=0;i<life.dotCount;++i){
  const auto& d=life.dots[i];
  const int x=p.x(d.x-NightStreet::margin),y=p.y(d.y-NightStreet::margin);
  for(int yy=max(hole.t,max(0,y));yy<min(hole.b,min(screenHeight,y+size));++yy)
   for(int xx=max(hole.l,max(0,x));xx<min(hole.r,min(screenWidth,x+size));++xx)
    c.drawPixel(xx,yy,d.light);
 }
}

static void restoreCorners(GFXcanvas1& c,Box hole,const Projection& p){
 for(int y=max(0,hole.t);y<min(screenHeight,hole.b);++y){
  const int sy=p.sourceY(y);
  const int edge=inset(sy);
  if(!edge)continue;
  auto* row=c.getBuffer()+y*rowBytes;
  const int limits[][2]={{hole.l,p.x(opening.l+edge)},{p.x(opening.r-edge),hole.r}};
  for(const auto& span:limits){
   for(int x=max(0,span[0]);x<min(screenWidth,span[1]);++x)
    writeBit(row,x,pixelBit(NightArt::overview.bits,rowBytes,p.sourceX(x),sy));
  }
 }
}

// rise: how much taller (negative, eyes higher in the window) or shorter (positive) the guest
// is than the first one. Tall guests show their eyes at once and hide the top of the head;
// short ones show only the top of the head until the player looks down.
// The giants (rise about -100) tower over the opening: only their chest shows, and the player
// has to look up into the window to find their eyes.
struct Placement {int8_t x;uint8_t eyes,mouth;int8_t rise;};
// Vertical landmarks are in each original portrait's pixel coordinates.
static constexpr Placement visitorsAtWindow[]={
 {-48,73,133,0}, // 0 pear
 {63,83,125,0}, // 1 wavy
 {-63,100,134,6}, // 2 eyeball
 {45,86,123,-12}, // 3 mushroom lady
 {-65,69,119,0}, // 4 angler
 {57,58,111,-112}, // 5 trunk
 {-51,68,108,-16}, // 6 astronaut
 {56,82,121,-10}, // 7 robot
 {-57,114,123,14}, // 8 bunny
 {55,59,133,8}, // 9 stalks
 {-53,96,138,-14}, // 10 rock
 {58,103,122,10}, // 11 jar
 {-47,79,108,-100}, // 12 two heads
 {53,124,141,-4}, // 13 ears
 {-60,107,129,-95}, // 14 mushroom tree
 {47,88,149,-95}, // 15 hairy
 {-50,29,124,14}, // 16 snail
 {56,135,69,-6}, // 17 bulb
 {-57,99,122,0}, // 18 melting
 {50,122,146,-4}, // 19 mouth eye
 {-50,85,99,-108}, // 20 lamp hat
 {54,73,96,-16}, // 21 spacesuit
 {-54,70,138,-12}, // 22 old pair
 {48,100,143,-10}, // 23 crystal
 {-49,68,120,0}, // 24 spotted
};

static constexpr Placement accountantAtWindow={-58,112,145,0};
static constexpr Placement angryAtWindow={8,150,125,0};   // Raised so his mouth shows.

// The angry guest's face: glaring, shouting now and then, a snort of steam. Back again
// after being sent away, he shakes his fist and shouts by turns.
static NightAngryArt::Face angryFace(const Night::Visit& v){
 using namespace NightAngryArt;
 if(v.phase==Night::Refused)return Shout;
 const uint32_t a=v.age;
 if(v.angryTry)return (a/650)%3==1?Shout:Fist;
 const uint32_t cycle=a%3400;
 return cycle<700?Shout:cycle>=2300&&cycle<2900?Snarl:Glare;
}
// While he bangs on the door his fist shows on the wall by the window, hitting and bouncing.
static void angryFist(GFXcanvas1& c,const Night::Visit& v,const Projection& near,int shake){
 const uint32_t since=v.age-v.knockAt;
 if(since>=600)return;
 const int phase=since%110;
 const auto& art=NightAngryArt::fists[phase<35?1:phase<70?2:0];
 const Box at=near.box({258,104,258+art.w,104+art.h});
 sprite(c,art,at.l+(phase<35?3:0)+shake,at.t,at.r-at.l,at.b-at.t);
}

static Box guestBox(const Placement& guest,const NightArt::Sprite& art,const Projection& outside){
 const float shape=min(145.0f/art.h,166.0f/art.w)*guestNear;
 const int height=lroundf(art.h*shape*outside.scale),width=lroundf(art.w*shape*outside.scale);
 const float eyeHeight=guestEyeLine+guest.rise-min(12.0f,abs(int(guest.mouth)-guest.eyes)*.17f);
 const int center=outside.x(160+guest.x);
 const int top=outside.y(eyeHeight-guest.eyes*shape);
 return {center-width/2,top,center-width/2+width,top+height};
}

static Box visitorBox(uint8_t id,const Projection& outside){
 return guestBox(visitorsAtWindow[id],NightArt::visitors[id].portrait,outside);
}

// The accountant pushes his calculator through the opening toward the player: it starts
// small among the street, comes through the window growing, and stops in front of the
// cover with its screen readable. Drawn after the frame and cover. The D-pad types on it.
struct Spot{int x,y;};
// The accountant's arm, holding the calculator out: a sleeve from his body below the window,
// up through the opening and out to the hand on the calculator's left edge. What is still
// behind the window shows only through the opening; the part that has come through is in
// front of everything. The fingers are drawn over the calculator afterwards.
static void accountantArm(GFXcanvas1& c,Box hole,Box guest,Spot hand,float t,float through){
 const Box inside={max(0,hole.l),max(0,hole.t),min(screenWidth,hole.r),min(screenHeight,hole.b)};
 // From under his chin, out over the sill of the opening.
 const int chin=max(inside.l+24,min(hand.x-34,(guest.l+guest.r)/2+(guest.r-guest.l)/5));
 const Spot shoulder={chin-18,hole.b+40};
 const Spot elbow={chin,hole.b-64};
 constexpr int steps=28;
 Spot at[steps+1];int radius[steps+1];bool front[steps+1];
 bool crossed=false;
 // Walk back from the hand: it is in front until the arm meets the opening.
 for(int i=steps;i>=0;--i){
  const float u=float(i)/steps;
  const float a=(1-u)*(1-u),b=2*(1-u)*u,d=u*u;
  at[i]={int(lroundf(a*shoulder.x+b*elbow.x+d*hand.x)),int(lroundf(a*shoulder.y+b*elbow.y+d*hand.y))};
  radius[i]=int(lroundf((4+6*t)*(.75f+.25f*u)));
  const bool in=at[i].x>inside.l&&at[i].x<inside.r&&at[i].y>inside.t&&at[i].y<inside.b;
  if(in)crossed=true;
  front[i]=through>.5f&&!crossed;
 }
 for(int pass=0;pass<3;++pass)for(int i=0;i<=steps;++i){
  const int r=radius[i]+(pass==0?2:pass==1?1:0);
  const bool white=pass==1;
  const int x=at[i].x,y=at[i].y;
  for(int dy=-r;dy<=r;++dy)for(int dx=-r;dx<=r;++dx){
   if(dx*dx+dy*dy>r*r)continue;
   const int px=x+dx,py=y+dy;
   if(px<0||py<0||px>=screenWidth||py>=screenHeight)continue;
   if(!front[i]&&(px<inside.l||px>=inside.r||py<inside.t||py>=inside.b))continue;
   // The sleeve: dark cloth, a white rim round it, a lighter sheen along its top.
   bool ink=pass==1;
   if(pass==2)ink=dy<-r/2?((px+py)&1):((px+2*py)%4==0&&dy<r/3);
   c.drawPixel(px,py,ink);
  }
 }
 // A cuff where the sleeve ends at the wrist.
 const int cuff=steps-3;
 if(front[cuff]||through<=.5f){
  const int r=radius[cuff]+1;
  for(int k=-1;k<=1;++k)c.drawCircle(at[cuff].x+k,at[cuff].y,r,0);
 }
}
// Bony fingers curled round the calculator's left edge, over its front.
static void accountantFingers(GFXcanvas1& c,Spot hand,float scale,Box clip){
 const int len=max(5,int(lroundf(17*scale))),thick=max(3,int(lroundf(6.5f*scale)));
 // The back of the hand, just off the calculator's edge.
 const int palm=max(3,int(lroundf(9*scale)));
 c.fillCircle(hand.x-palm/2,hand.y,palm+1,0);
 c.fillCircle(hand.x-palm/2,hand.y,palm,1);
 c.drawFastVLine(hand.x-palm,hand.y-palm/2,palm,0);
 for(int k=0;k<3;++k){
  const int y=hand.y+int(lroundf((k-1)*(thick+2)));
  const int x=hand.x-thick/2,w=len-k*int(lroundf(2*scale));
  if(y<clip.t||y>=clip.b)continue;
  c.fillRoundRect(x-1,y-thick/2-1,w+2,thick+2,thick/2+1,0);
  c.fillRoundRect(x,y-thick/2,w,thick,thick/2,1);
  // Knuckles.
  c.drawFastVLine(x+w/2,y-thick/2+1,max(1,thick-2),0);
 }
}
static void calculator(GFXcanvas1& c,const Night::Visit& v,Box hole,Box guest){
 namespace Art=NightAccountantArt;
 const float push=NightUI::ease(v.calculatorAge/float(Night::calculatorPushDuration));
 // He pulls it back after showing the result, or at once when the cover shuts on him.
 const float withdraw=v.answered?NightUI::ease((v.answerAge-650.0f)/400):
     v.phase==Night::Refused?NightUI::ease(v.age/350.0f):0;
 const float t=push*(1-withdraw);
 if(t<=0)return;
 const float since=float(v.calculatorAge)-Night::calculatorPushDuration;
 const int bump=since>0&&since<180?lroundf(4*sinf(since/180*3.14159265f)):0;
 const float scale=.42f+(1.35f-.42f)*t;
 const int w=lroundf(Art::calculator.w*scale),h=lroundf(Art::calculator.h*scale);
 const int x=NightUI::mix(214,215,t)-w/2,y=NightUI::mix(96,30,t)+bump;
 // Behind the window plane only the opening shows it; once through, nothing hides it.
 const float through=NightUI::ease((t-.3f)/.45f);
 const Box clip={NightUI::mix(max(0,hole.l),0,through),NightUI::mix(max(0,hole.t),0,through),
                 NightUI::mix(min(screenWidth,hole.r),screenWidth,through),
                 NightUI::mix(min(screenHeight,hole.b),screenHeight,through)};
 const Spot hand={x+int(lroundf(5*scale)),y+h*4/5};
 accountantArm(c,hole,guest,hand,t,through);
 sprite(c,Art::calculator,x,y,w,h,clip);
 accountantFingers(c,hand,scale,through>.5f?screen:clip);
 if(t<.98f)return;   // Text only once it has settled in front of the player.
 const Box glass={x+Art::screenL*w/Art::calculator.w,y+Art::screenT*h/Art::calculator.h,
                  x+Art::screenR*w/Art::calculator.w,y+Art::screenB*h/Art::calculator.h};
 const int size=glass.b-glass.t>=44?3:2,advance=6*size,lineStep=(glass.b-glass.t)/2;
 char lines[2][8];
 if(v.answered)snprintf(lines[0],sizeof(lines[0]),"%s",v.answerOk?"OK":"ERROR");
 else snprintf(lines[0],sizeof(lines[0]),"%d%c%d",v.sumA,v.minus?'-':'+',v.sumB);
 if(v.digits)snprintf(lines[1],sizeof(lines[1]),"=%d",v.guess);else strcpy(lines[1],"=");
 // Left-aligned: a sticky note covers the top right corner of the screen.
 c.setTextSize(size);c.setTextColor(0);
 const int left=glass.l+4;
 for(int i=0;i<2;++i){
  c.setCursor(left,glass.t+1+i*lineStep);
  c.print(lines[i]);
 }
 // A blinking cursor after the typed digits.
 if(v.calculatorReady()&&(v.age/350)%2==0)
  c.fillRect(left+int(strlen(lines[1]))*advance,glass.t+1+lineStep+7*size,5*size,2,0);
 // The keys, drawn over the sprite's blank ones: digits, C, a back arrow and a tall =.
 // The key the D-pad is on is dark.
 static constexpr int keyX[4]={15,39,63,87},keyY[4]={57,78,100,121},keyW=19,keyH=18;
 bool done[13]={};
 c.setTextSize(2);
 for(int r=0;r<4;++r)for(int k=0;k<4;++k){
  const uint8_t key=Night::calculatorKeys[r][k];
  if(done[key])continue;
  done[key]=true;
  int r1=r,k1=k;
  while(k1<3&&Night::calculatorKeys[r][k1+1]==key)++k1;
  while(r1<3&&Night::calculatorKeys[r1+1][k]==key)++r1;
  const int l=x+keyX[k]*w/Art::calculator.w,t=y+keyY[r]*h/Art::calculator.h;
  const int rr=x+(keyX[k1]+keyW)*w/Art::calculator.w,b=y+(keyY[r1]+keyH)*h/Art::calculator.h;
  const bool on=v.calculatorReady()&&key==v.key();
  c.fillRoundRect(l,t,rr-l,b-t,4,on?0:1);
  if(on)c.drawRoundRect(l+1,t+1,rr-l-2,b-t-2,3,1);
  const char label=key<10?char('0'+key):key==Night::ClearKey?'C':key==Night::Back?'<':'=';
  c.setTextColor(on?1:0);
  c.setCursor((l+rr)/2-5,(t+b)/2-7);
  c.print(label);
 }
}

// The cover is a hatch hung on two hinges along the top of the opening. Turning the dial
// swings its bottom edge out toward the player and up: the face shortens toward the hinges
// and widens a little at the bottom as it comes closer, and the dark underside of the hatch
// shows below it. Past level it carries on up over the wall above the window, showing its
// black outer side, and lies back against the wall; a dark band stays along the top.
static bool dither(int x,int y,int level){
 static constexpr uint8_t bayer[4][4]={{0,8,2,10},{12,4,14,6},{3,11,1,9},{15,7,13,5}};
 return bayer[y&3][x&3]<level;
}

constexpr float hatchSpread=.06f;   // How much wider the bottom edge looks, swung right out.
constexpr float hatchUnder=.18f;    // The underside band, swung level, as a share of the hatch.
constexpr float hatchLevelAt=.7f;   // The dial's share at which the hatch is level.
constexpr float hatchMaxAngle=2.0f; // Wide open, about 115 degrees: back against the wall.

// The dial to the swing angle. Up to level the uncovered part grows as evenly as the dial
// turns (a hinged cover uncovers 1-cos of the angle); after that it swings on up evenly.
static float hatchAngle(int shutter){
 const float p=constrain(shutter,0,100)/100.0f;
 if(p<hatchLevelAt)return acosf(1-p/hatchLevelAt);
 return 1.5708f+(p-hatchLevelAt)/(1-hatchLevelAt)*(hatchMaxAngle-1.5708f);
}

static void flap(GFXcanvas1& c,const Projection& near,int shutter,int shake,Box clip){
 const auto& art=NightArt::shutter;
 const int pad=3,stride=(art.w+7)/8;
 const float sc=near.scale,angle=hatchAngle(shutter);
 const float s=sinf(angle),co=cosf(angle);
 const float hinge=near.y(opening.t-pad)+(shutter?0:shake);
 const float left=near.x(opening.l-pad),right=near.x(opening.r+pad),cx=(left+right)/2;
 const float length=(opening.b-opening.t+2*pad)*sc;
 const float face=length*max(0.0f,co),up=length*max(0.0f,-co),under=length*hatchUnder*s;
 const auto span=[&](float u,int& xl,int& xr){
  const float k=1+hatchSpread*s*u;
  xl=max(clip.l,int(lroundf(cx+(left-cx)*k)));xr=min(clip.r,int(lroundf(cx+(right-cx)*k)));
 };
 // Swung past level: the outer side, solid black, over the wall above the window, wider
 // toward its free edge, which has a lit bevel and a row of bolts.
 if(up>=1){
  const int o0=max(0,int(floorf(hinge-up))),o1=min(screenHeight,int(ceilf(hinge)));
  for(int y=o0;y<o1;++y){
   const float u=(hinge-(y+.5f))/up;
   const float k=1+hatchSpread*s*u;
   const int xl=max(0,int(lroundf(cx+(left-cx)*k))),xr=min(screenWidth,int(lroundf(cx+(right-cx)*k)));
   const bool bevel=y==o0+2;
   const bool bolts=y==o0+5||y==o0+6;
   for(int x=xl;x<xr;++x){
    const bool lit=bevel&&x>xl+2&&x<xr-3;
    const bool bolt=bolts&&up>=10&&(x-xl)%36>=17&&(x-xl)%36<19;
    c.drawPixel(x,y,lit||bolt);
   }
  }
 }
 // The face, squeezed toward the hinges.
 const int f0=max(clip.t,int(floorf(hinge))),f1=min(clip.b,int(ceilf(hinge+face)));
 for(int y=f0;y<f1;++y){
  const float u=(y+.5f-hinge)/max(face,1.0f);
  const int sy=constrain(int(u*art.h),0,art.h-1);
  int xl,xr;span(u,xl,xr);
  const float k=1+hatchSpread*s*u,w=(right-left)*k,x0=cx-w/2;
  for(int x=xl;x<xr;++x){
   const int sx=constrain(int((x-x0)*art.w/w),0,art.w-1);
   if(art.mask&&!pixelBit(art.mask,stride,sx,sy))continue;
   bool white=pixelBit(art.bits,stride,sx,sy);
   c.drawPixel(x,y,white);
  }
 }
 // The hinges: a knuckle at the top of the opening and a leaf screwed to the face, which
 // shortens with it.
 const float hingeW=28*sc,leaf=9*sc*co;
 for(const float at:{.2f,.8f}){
  const int hx=int(lroundf(left+(right-left)*at-hingeW/2)),hw=int(lroundf(hingeW)),hy=int(lroundf(hinge));
  if(leaf>=2){
   const int lt=hy+2,lh=int(lroundf(leaf));
   c.fillRect(hx+3,lt,hw-6,lh,0);
   c.fillRect(hx+4,lt,hw-8,max(0,lh-1),1);
   if(lh>=5)for(const int sxp:{hx+8,hx+hw-10})c.fillRect(sxp,lt+lh/2-1,2,2,0);
  }
  c.fillRect(hx,hy-3,hw,6,0);
  c.drawFastHLine(hx+1,hy-2,hw-2,1);
  for(int x=hx+hw/4;x<hx+hw;x+=hw/4)c.drawFastVLine(x,hy-3,6,0);
 }
 if(!shutter)return;
 // The underside: solid dark steel, with the lit rim of the far edge along its bottom.
 const int u0=max(clip.t,int(floorf(max(hinge-3,hinge+face)))),u1=min(clip.b,int(ceilf(hinge+face+under)));
 int xl,xr;span(1,xl,xr);
 for(int y=u0;y<u1;++y){
  const bool rim=y==u1-3||y==u1-2;
  for(int x=xl;x<xr;++x)c.drawPixel(x,y,rim);
 }
 // A soft shadow under it on what is behind.
 for(int k=0;k<3;++k){
  const int y=u1+k;
  if(y>=clip.b)break;
  for(int x=xl;x<xr;++x)if(dither(x,y,k==0?8:k==1?4:2))c.drawPixel(x,y,0);
 }
}

// Guests at the window are never quite still: their bodies wobble like jelly. The figure
// breathes (stretches up and narrows, then settles), sways from side to side with the top
// moving most, and a soft ripple runs down it. Each syllable they speak gives a little
// bounce. The bottom stays put, as if they were standing on it.
static void jellySprite(GFXcanvas1& c,const NightArt::Sprite& s,Box box,Box clip,float t,
                        uint8_t mouthLevel,float seed,const NightFace::Patch* lids=nullptr,
                        const NightFace::Patch* mouth=nullptr,bool repeatFoot=false,bool tileFoot=false){
 const int w=box.r-box.l,h=box.b-box.t;
 if(w<=0||h<=0)return;
 constexpr float tau=6.2831853f;
 const float breath=sinf(t*tau/1300+seed);
 const float stretch=.014f*breath+.01f*mouthLevel;
 const float height=h*(1+stretch),width=w*(1-.7f*stretch);
 const float top=box.b-height,center=(box.l+box.r)*.5f;
 const float swayPhase=sinf(t*tau/2100+seed*1.7f);
 const int stride=(s.w+7)/8;
 // The portraits end at the chest. Below that the body carries on down to the bottom of
 // the window in the outline of its lowest row, shaded column by column as light as the
 // lowest band of the picture, with a dark edge down each side.
 const int t0=max(int(ceilf(top)),clip.t),t1=clip.b;
 // The lowest row of the picture with any of the figure in it (some have empty rows).
 int foot=s.h-1;
 if(s.mask)while(foot>0){
  bool any=false;
  for(int b=0;b<stride&&!any;++b)any=s.mask[foot*stride+b]!=0;
  if(any)break;
  --foot;
 }
 // Painted portraits often end in a light cut line; the shaded body starts above it.
 if(!repeatFoot&&!tileFoot)foot=max(0,foot-3);
 const float bodyEnd=top+(foot+1)*height/s.h;
 const auto inFigure=[&](int x,int y){return x>=0&&x<s.w&&(!s.mask||NightUI::pixelBit(s.mask,stride,x,y));};
 // A picture cut straight across wide clothes (a coat, a sweater) carries on as that cloth;
 // narrower bodies get the shaded column below.
 // Clean flat art (repeatFoot) repeats its last row; a knitted sweater (tileFoot) tiles its
 // last band of rows; everything else gets the shaded body below.
 static uint8_t shade[256];
 const int n=min(s.w,256);
 int from=n,to=-1;                       // The body's span in its lowest row.
 // A picture cut off straight across its clothes just carries on: its last rows repeat.
 if(bodyEnd<t1&&!repeatFoot&&!tileFoot){
  constexpr int band=12;
  static uint16_t lit[256],seen[256];
  for(int x=0;x<n;++x){
   lit[x]=seen[x]=0;
   for(int y=max(0,foot-band);y<foot-1;++y)if(inFigure(x,y)){++seen[x];lit[x]+=NightUI::pixelBit(s.bits,stride,x,y);}
   if(inFigure(x,foot)){from=min(from,x);to=max(to,x);}
  }
  // Smoothed sideways so it reads as one surface, and darker toward the sides so it
  // looks round.
  const int reach=max(2,s.w/10);
  for(int x=0;x<n;++x){
   int l=0,m=0;
   for(int k=max(0,x-reach);k<=min(n-1,x+reach);++k){l+=lit[k];m+=seen[k];}
   const float across=to>from?(x-from)/float(to-from)*2-1:0;
   const float round=sqrtf(max(0.0f,1-across*across));
   shade[x]=uint8_t(lroundf((m?16.0f*l/m:8)*(.45f+.55f*round)));
  }
 }
 for(int dy=t0;dy<t1;++dy){
  const bool below=dy>=bodyEnd;
  const float u=below?1:(dy-top)/height;   // 0 at the top of the figure, 1 at its foot.
  const float loose=1-u;
  const float sway=w*(.009f*swayPhase*loose*sqrtf(loose)+
      .003f*sinf(t*tau/430-u*5+seed)*loose);
  const float rowWidth=width*(1+.008f*sinf(t*tau/700-u*6+seed));
  const float left=center-rowWidth*.5f+sway;
  const int sy=below?foot:min(s.h-1,int(u*s.h));
  const int l=max(int(ceilf(left)),clip.l),r=min(int(left+rowWidth),clip.r);
  for(int dx=l;dx<r;++dx){
   const int sx=min(s.w-1,int((dx-left)*s.w/rowWidth));
   if(below&&(repeatFoot||tileFoot)){
    constexpr int band=10;
    const int ry=repeatFoot?max(0,foot-1-(int(dy-bodyEnd)&1)):max(0,foot-band+int(dy-bodyEnd)%band);
    if(!inFigure(sx,ry))continue;
    c.drawPixel(dx,dy,NightUI::pixelBit(s.bits,stride,sx,ry));
    continue;
   }
   if(below){
    if(sx<from||sx>to)continue;
    // The picture's last band fades into the shaded body over the first rows, so there is
    // no seam, and the body darkens as it goes down into the shadow under the window.
    constexpr int band=10,fade=16;
    const int k=int(dy-bodyEnd);
    if(k<fade&&dither(dx,dy,16-16*k/fade)){
     const int ry=max(0,foot-band+k%band);
     if(inFigure(sx,ry)){c.drawPixel(dx,dy,NightUI::pixelBit(s.bits,stride,sx,ry));continue;}
    }
    const int edge=max(2,s.w/40);
    const bool rim=sx<from+edge||sx>to-edge;
    const float deep=t1>bodyEnd?(dy-bodyEnd)/(t1-bodyEnd):0;
    c.drawPixel(dx,dy,!rim&&dither(dx,dy,int(shade[sx]*(1-.55f*deep)+.5f)));
    continue;
   }
   if(!inFigure(sx,sy))continue;
   bool white=NightUI::pixelBit(s.bits,stride,sx,sy);
   if((lids&&NightFace::changes(*lids,sx,sy))||(mouth&&NightFace::changes(*mouth,sx,sy)))white=!white;
   c.drawPixel(dx,dy,white);
  }
 }
}

// The special guests at the window. Each scene runs from the moment the guest is first
// seen through the opening, on game time, so the pause holds it and the camera can move
// freely: props hang on a point of the portrait and are cut by the opening like it.
// The kit's placements frame the eyes at the regulars' height, which leaves the mouths and
// the props below the sill; raised by specialLift portrait pixels so the scene shows.
constexpr int specialLift=62;
static Placement specialPlacement(const int16_t p[4]){
 return {int8_t(p[0]),uint8_t(p[1]+specialLift),uint8_t(p[2]),int8_t(p[3])};
}
// A prop with its anchor on the portrait point (px,py), at the portrait's scale.
static void portraitProp(GFXcanvas1& c,const NightArt::Sprite& prop,const int16_t anchor[2],Box portrait,
                         const NightArt::Sprite& art,int px,int py,Box clip){
 const float scale=float(portrait.r-portrait.l)/art.w;
 const int w=max(1,int(lroundf(prop.w*scale))),h=max(1,int(lroundf(prop.h*scale)));
 const int x=portrait.l+int(lroundf((px-anchor[0])*scale)),y=portrait.t+int(lroundf((py-anchor[1])*scale));
 sprite(c,prop,x,y,w,h,clip);
}
// The step of a scene that holds at time t.
template<size_t n>
static const NightEventArt::Beat& beatAt(const NightEventArt::Beat (&beats)[n],uint32_t t){
 size_t k=0;
 for(size_t i=0;i<n;++i)if(t>=beats[i].at)k=i;
 return beats[k];
}
static constexpr uint8_t noProp=255;
// The event guests: the photographer, the guest on rewind, the puppeteer.
static void eventAtWindow(GFXcanvas1& c,const Night::Visit& v,const Projection& outside,Box clip){
 namespace Art=NightEventArt;
 const uint32_t seen=v.inspected?v.age-v.seenAt:0;
 const float seed=1.9f+v.special;
 if(v.special==Night::Photographer){
  // Ready with the camera; from the flash on: squeezes the shutter, beams, a print slides
  // out back first, then he holds it up: the doorkeeper at the door.
  uint8_t face=0,prop=0;
  if(v.flashed){const auto& b=beatAt(Art::photographerShot,v.age-v.flashAt);face=b.portrait;prop=b.prop;}
  const auto& art=Art::photographerPortraits[face];
  const Box box=guestBox(specialPlacement(Art::photographerPlacement),art,outside);
  jellySprite(c,art,box,clip,v.age,0,seed,nullptr,nullptr,true);
  portraitProp(c,Art::photographerProps[prop],Art::photographer_camera_anchor,box,art,
               Art::photographerPropAnchor[0],Art::photographerPropAnchor[1],clip);
  return;
 }
 if(v.special==Night::Rewind){
  // Plays his visit forward, the same backwards, then greets once more and stays so.
  uint8_t face=0,prop=noProp;
  if(v.inspected&&seen<2*Art::rewindMs){
   const uint32_t t=seen<Art::rewindMs?seen:Art::rewindMs-1-(seen-Art::rewindMs);
   const auto& b=beatAt(Art::rewindTrack,t);face=b.portrait;prop=b.prop;
  }
  const auto& art=Art::rewindPortraits[face];
  Box box=guestBox(specialPlacement(Art::rewindPlacement),art,outside);
  if(v.inspected&&seen<2*Art::rewindMs){
   // A tape's wobble while it winds.
   const int wobble=int(lroundf(sinf(v.age*.11f)*1.2f));
   box.l+=wobble;box.r+=wobble;
  }
  jellySprite(c,art,box,clip,v.age,0,seed,nullptr,nullptr,true);
  if(prop!=noProp)portraitProp(c,Art::rewindProps[prop],Art::rewind_fist_draw_anchor,box,art,
                               Art::rewindPropAnchor[0],Art::rewindPropAnchor[1],clip);
  return;
 }
 // The puppeteer: until he shows himself only his sock is seen, arguing; after that the
 // reveal plays out and he stays on his last look.
 const auto& first=Art::puppeteerPortraits[0];
 const Box hidden=guestBox(specialPlacement(Art::puppeteerPlacement),first,outside);
 if(!v.revealed){
  const uint32_t chat=v.age-v.chatAt;
  const bool barking=v.chatAt&&chat<600;
  const bool arguing=v.inspected&&seen%2600<900;
  const bool open=(barking||arguing)&&(v.age/120)%2;
  portraitProp(c,Art::puppeteerProps[open?Art::sockTalk:Art::sockShut],Art::puppeteer_sock_front_shut_anchor,
               hidden,first,Art::puppetAnchor[0],Art::puppetAnchor[1],clip);
  return;
 }
 const auto& b=beatAt(Art::puppeteerReveal,v.age-v.revealAt);
 const auto& art=Art::puppeteerPortraits[b.portrait];
 const Box box=guestBox(specialPlacement(Art::puppeteerPlacement),art,outside);
 jellySprite(c,art,box,clip,v.age,0,seed,nullptr,nullptr,true);
 portraitProp(c,Art::puppeteerProps[b.prop],Art::puppeteer_sock_front_shut_anchor,box,art,
              Art::puppetAnchor[0],Art::puppetAnchor[1],clip);
}
static void specialAtWindow(GFXcanvas1& c,const Night::Visit& v,const Projection& outside,Box clip){
 namespace Art=NightSpecialArt;
 if(v.special>=Night::Photographer){eventAtWindow(c,v,outside,clip);return;}
 const uint32_t seen=v.inspected?v.age-v.seenAt:0;
 const float seed=1.9f+v.special;
 if(v.special==Night::Inspector){
  // Talks, shows the pass (his two stamps take turns between visits), holds it there a
  // moment, then turns it over by mistake: the soup menu on its back. Caught out.
  const int face=!v.inspected||seen<Art::inspectorGlareAt?1:seen<Art::inspectorCaughtAt?0:
      seen<Art::inspectorSheepishAt?2:3;
  const auto& art=Art::inspectorPortraits[face];
  const Box box=guestBox(specialPlacement(Art::inspectorPlacement),art,outside);
  jellySprite(c,art,box,clip,v.age,0,seed,nullptr,nullptr,true);
  if(!v.inspected||seen<Art::inspectorGlareAt)return;
  const int card=seen<Art::inspectorFlipAt?(v.inspectorVisits%2?0:3):seen<Art::inspectorCaughtAt?1:2;
  portraitProp(c,Art::cards[card],Art::inspector_card_triangle_anchor,box,art,
               Art::inspectorPropAnchor[0],Art::inspectorPropAnchor[1],clip);
  return;
 }
 if(v.special==Night::Courier){
  // Holds the parcel up to the window; it twitches, and a finger pokes out of the lid.
  int step=0;
  if(v.inspected)for(int i=0;i<int(sizeof(Art::courierReveal)/sizeof(Art::courierReveal[0]));++i)
   if(seen>=Art::courierReveal[i].at)step=i;
  const auto& art=Art::courierPortraits[Art::courierReveal[step].portrait];
  const Box box=guestBox(specialPlacement(Art::courierPlacement),art,outside);
  jellySprite(c,art,box,clip,v.age,0,seed,nullptr,nullptr,true);
  portraitProp(c,Art::boxes[Art::courierReveal[step].box],Art::courier_box_held_anchor,box,art,
               Art::courierPropAnchor[0],Art::courierPropAnchor[1],clip);
  return;
 }
 // The mime mouths the cover: the wider it opens, the wider his mouth. Once, when it opens
 // again after being pulled partly shut, he leans in, his eyes staying where they were.
 int mouth=0;
 for(const auto& m:Art::mimeMouth)if(v.shutter>=m[0]&&v.shutter<=m[1])mouth=m[2];
 const auto& art=Art::mimePortraits[mouth];
 const Placement place=specialPlacement(Art::mimePlacement);
 Box box=guestBox(place,art,outside);
 if(v.mimeLeaned){
  const float k=NightUI::ease(float(v.age-v.mimeLeanAt)/Art::mimeLeanMs);
  const float s=1+(Art::mimeLeanScale-1)*k;
  const float cx=(box.l+box.r)*.5f,ey=box.t+float(place.eyes)*(box.b-box.t)/art.h;
  box={int(lroundf(cx-(cx-box.l)*s)),int(lroundf(ey-(ey-box.t)*s)),
       int(lroundf(cx+(box.r-cx)*s)),int(lroundf(ey+(box.b-ey)*s))};
 }
 jellySprite(c,art,box,clip,v.age,0,seed,nullptr,nullptr,true);
}

// Where the room picture has a door lever, the doorkeeper has a big round button that lets
// the guest in: a riveted plate and a cap in a bezel. Drawn over the lever in room-picture
// coordinates, so it zooms and pans with the wall; press 0..1 pushes the cap in.
constexpr Box buttonArea={204,185,284,231};
constexpr int buttonX=252,buttonY=207;

// One pixel of the button at room-picture (x,y): 1 paper, 0 ink.
static bool buttonPixel(int x,int y,float press){
 const int dx=x-buttonX,dy=y-buttonY;
 constexpr int halfW=22,halfH=19,corner=5;
 // Outside the plate: bare wall where the lever was, and the plate's shadow.
 const int ox=max(0,abs(dx)-(halfW-corner)),oy=max(0,abs(dy)-(halfH-corner));
 const float edge=sqrtf(float(ox*ox+oy*oy));
 if(edge>corner){
  const int sx=dx-1,sy=dy-1;
  const int sox=max(0,abs(sx)-(halfW-corner)),soy=max(0,abs(sy)-(halfH-corner));
  const bool shadow=sqrtf(float(sox*sox+soy*soy))<=corner+.5f;
  return !(shadow&&dither(x,y,8));
 }
 if(edge>corner-1)return false;                                  // The plate's outline.
 for(const int sx:{-16,16})for(const int sy:{-13,13})
  if((dx-sx)*(dx-sx)+(dy-sy)*(dy-sy)<=2)return false;            // Rivets.
 const float r=sqrtf(float(dx*dx+dy*dy));
 if(r>=12)return !(dx+dy>14&&dither(x,y,4));                    // Plate, a little shade low right.
 if(r>=10.5f)return false;                                       // Bezel rim.
 // The cap sinks into the bezel: smaller, lower, darker.
 const float sink=press*1.5f,cr=sqrtf(float(dx*dx)+(dy-sink)*(dy-sink)),capR=9.2f-press;
 if(cr>=capR)return r<9.5f-press*1.5f?false:true;               // The gap round the cap.
 if(cr>=capR-1)return false;                                     // The cap's outline.
 if(cr>=capR-3&&dx+dy-sink<-5)return true;                       // Its lit top-left rim.
 const int shade=10+int(press*4)+(dx+dy-sink>4?2:0);   // A dark cap, darker pressed in.
 return !dither(x,y,shade);
}

static void doorButton(GFXcanvas1& c,const Projection& p,float press){
 const Box b=p.box(buttonArea);
 for(int y=max(0,b.t-1);y<min(screenHeight,b.b+1);++y){
  const int sy=p.sourceY(y);
  if(sy<buttonArea.t||sy>=buttonArea.b)continue;
  for(int x=max(0,b.l-1);x<min(screenWidth,b.r+1);++x){
   const int sx=p.sourceX(x);
   if(sx<buttonArea.l||sx>=buttonArea.r)continue;
   c.drawPixel(x,y,buttonPixel(sx,sy,press));
  }
 }
}

// A moth round the caged lamp on the wall: it flits about the lamp, then settles on the
// cage for a few seconds, then flits again. Ink on the pale wall, wings beating in flight.
static void lampMoth(GFXcanvas1& c,const Projection& p,uint32_t t){
 constexpr float lampX=28,lampY=41,restX=33,restY=33;
 const uint32_t cycle=t%9000;
 const float a=t*.0042f;
 const float flyX=lampX+3+cosf(a)*15+sinf(a*2.3f)*4,flyY=lampY+sinf(a*1.7f)*12+cosf(a*3.1f)*3;
 // 0 flying, 1 resting; it glides in to land and lifts off again.
 const float rest=cycle<5400?0:cycle<6000?NightUI::ease((cycle-5400)/600.0f):cycle<8600?1:1-NightUI::ease((cycle-8600)/400.0f);
 const float x=flyX+(restX-flyX)*rest,y=flyY+(restY-flyY)*rest;
 const bool open=rest>=1||(t/60)%2;
 const int size=max(1,int(ceilf(p.scale)));
 const auto put=[&](float px,float py){
  const int sx=p.x(px),sy=p.y(py);
  if(sx+size<=0||sy+size<=0||sx>=screenWidth||sy>=screenHeight)return;
  c.fillRect(sx,sy,size,size,0);
 };
 put(x,y);put(x,y+1);
 if(open){put(x-1,y);put(x+1,y);put(x-2,y-1);put(x+2,y-1);}
 else{put(x-1,y-1);put(x+1,y-1);}
}

// ---- The close view (B at the window) --------------------------------------------------
// The doorkeeper simply comes up to the window: the same wall, nearer, until the opening
// fills nearly the whole screen, with a strip of wall round it. The hatch is then seen
// as on this side, hinged along the top, with the shift's rule painted on it; opened, it
// hangs overhead and shows as a dark band along the top.
// close: 0 the usual view, 1 the close view; in between the camera moves in.
constexpr float closeScale=2.0f;
// Up against the opening the eye takes in more of the street: the guest is a little bigger
// than in the usual view, but the opening is much bigger, so the face fits in it whole.
constexpr float closeOutsideScale=1.4f,closeOutsideY=33;  // Screen row of the street's row 110.
constexpr int closeTop=10;                                 // The opening's top edge, close up.
constexpr float openingX=(opening.l+opening.r)/2.0f,openingY=(opening.t+opening.b)/2.0f;
// Screen row the opening's middle sits on in the close view.
constexpr float closeMiddle=closeTop+(openingY-opening.t)*closeScale;

static Projection centered(float scale,float worldX,float worldY,float screenX,float screenY){
 return {scale,worldX-screenX/scale,worldY-screenY/scale};
}
static float mix(float a,float b,float k){return a+(b-a)*k;}

static Projection nearProjection(float zoom,float lookX,float lookY,float close){
 if(close<=0)return frameProjection(zoom,lookX,lookY);
 // Close up the frame stays put; only a glance sideways shifts it a little.
 return centered(mix(1+.36f*zoom,closeScale*(1+.05f*zoom),close),
                 mix(160+lookX*21,openingX+lookX*8,close),mix(110+lookY*12,openingY,close),
                 160,mix(110,closeMiddle,close));
}
static Projection farProjection(float zoom,float lookX,float lookY,float close){
 if(close<=0)return outsideProjection(zoom,lookX,lookY);
 const float reachY=lookY*(lookY>0?outsideReachDown:outsideReachUp);
 // The street and the guest stay where they are; the guest's eyes come up into the opening.
 const float scale=closeOutsideScale*(1+.05f*zoom);
 return centered(mix(1+outsideZoom*zoom,scale,close),160+lookX*outsideReachX,110+reachY,
                 160,mix(110,closeOutsideY,close));
}
// The street is well behind the guest: smaller than he is, and it slides less when the
// doorkeeper looks round (parallax), so the guest stands in front of it, not on it.
constexpr float streetDepth=.72f,streetParallax=.45f;
static Projection streetProjection(float zoom,float lookX,float lookY,float close){
 const Projection guest=farProjection(zoom,lookX,lookY,close);
 const float reachY=lookY*(lookY>0?outsideReachDown:outsideReachUp);
 return centered(guest.scale*streetDepth,160+lookX*outsideReachX*streetParallax,110+reachY*streetParallax,
                 160,mix(110,closeOutsideY,close));
}

// The hatch's face as the player sees it closed: painted steel with the shift's rule in a ring.
static GFXcanvas1* hatchFace(const Night::Visit& v,int w,int h){
 static GFXcanvas1* face=nullptr;
 static int drawnW=0,drawnH=0,drawnShift=-1;
 if(!face){face=new GFXcanvas1(screenWidth,screenHeight);if(!face->getBuffer())return nullptr;}
 if(drawnW==w&&drawnH==h&&drawnShift==v.shift)return face;
 drawnW=w;drawnH=h;drawnShift=v.shift;
 face->fillScreen(1);
 // Worn edges: a little shade along the rim.
 for(int y=0;y<h;++y)for(int x=0;x<w;++x){
  const int edge=min(min(x,w-1-x),min(y,h-1-y));
  if(edge<6&&dither(x,y,edge<2?6:edge<4?3:1))face->drawPixel(x,y,0);
 }
 // A painted frame, a little crooked, like the one in the picture.
 const int fx=w/6,fy=h/5,fw=w-2*fx,fh=h-2*fy;
 for(int k=0;k<2;++k){
  face->drawLine(fx,fy+k+2,fx+fw,fy+k,0);face->drawLine(fx+fw,fy+k,fx+fw-2,fy+fh+k,0);
  face->drawLine(fx+fw-2,fy+fh+k,fx+1,fy+fh+k+2,0);face->drawLine(fx+1,fy+fh+k+2,fx,fy+k+2,0);
 }
 // The rule in a ring, bold enough to read through the squeeze.
 const int size=min(fw,fh)*3/5,ix=w/2-size/2,iy=h/2-size/2;
 for(int k=0;k<2;++k)face->drawCircle(w/2,h/2,size*3/4+k,0);
 for(int dx=0;dx<2;++dx)for(int dy=0;dy<2;++dy)
  NightSceneUI::icon({*face,ix+dx,iy+dy,size},NightSceneUI::rules[v.shift]);
 // Rivets in the corners.
 for(const int x:{8,w-9})for(const int y:{8,h-9})face->fillCircle(x,y,1,0);
 return face;
}

static void closeHinges(GFXcanvas1& c,int left,int right,int top,int leaf){
 for(const float at:{.22f,.78f}){
  const int w=44,x=int(lroundf(left+(right-left)*at))-w/2;
  // The knuckle along the top edge, then the leaf screwed to the hatch.
  c.fillRect(x,top-8,w,10,0);c.fillRect(x+1,top-7,w-2,8,1);
  for(int k=x+4;k<x+w-3;k+=3)c.drawFastVLine(k,top-6,6,0);
  for(const int s:{x+5,x+w-7})c.fillRect(s,top-6,2,2,0);
  if(leaf>=3){
   c.fillRect(x+4,top+2,w-8,leaf,0);c.fillRect(x+5,top+2,w-10,leaf-1,1);
   if(leaf>=7)for(const int s:{x+9,x+w-11})c.fillRect(s,top+2+leaf/2-1,2,2,0);
  }
 }
}

// The hatch close up, over the visible part of the opening. Opening it swings the free edge
// toward the player and up: the face shortens toward the hinges and darkens as it tips away
// from the light, until it hangs overhead as a dark band with a lit edge.
static void closeHatch(GFXcanvas1& c,const Night::Visit& v,Box area,int shutter,int shake){
 const int w=area.r-area.l,full=area.b-area.t;
 if(w<=0||full<=0)return;
 const float p=constrain(shutter,0,100)/100.0f;
 constexpr int band=24;
 const int top=area.t+(shutter?0:shake);
 const int h=int(lroundf(band+(full-band)*(1-p)));
 const int thick=shutter?3:0,faceH=h-thick;
 const int shade=p<.35f?0:int(lroundf(min(1.0f,(p-.35f)/.55f)*14));
 GFXcanvas1* face=hatchFace(v,w,full);
 for(int y=max(0,top);y<min(screenHeight,top+faceH);++y){
  const int sy=constrain(int((y-top+.5f)*full/max(faceH,1)),0,full-1);
  for(int x=area.l;x<area.r;++x){
   bool white=face?face->getPixel(x-area.l,sy):true;
   if(white&&shade&&dither(x,y,shade))white=false;
   c.drawPixel(x,y,white);
  }
 }
 // The free edge: its thickness, with a lit rim when it hangs open overhead.
 for(int y=max(0,top+faceH);y<min(screenHeight,top+h);++y)
  for(int x=area.l;x<area.r;++x)c.drawPixel(x,y,p>.6f&&y==top+faceH+1&&x>area.l+2&&x<area.r-3);
 // A soft shadow below it on the guest.
 if(shutter)for(int k=0;k<3;++k){
  const int y=top+h+k;
  if(y>=area.b||y>=screenHeight)break;
  for(int x=area.l;x<area.r;++x)if(dither(x,y,k==0?8:k==1?4:2))c.drawPixel(x,y,0);
 }
 // The hinges along the top edge; their leaves shorten as it swings up.
 closeHinges(c,area.l,area.r,area.t+(shutter?0:shake),int(lroundf(12*(1-p))));
}

// The button's middle on the screen and how much the wall is zoomed, for the tentacle.
static void buttonOnScreen(float zoom,float lookX,float lookY,int& x,int& y,float& scale,float close=0){
 const Projection near=nearProjection(zoom,lookX,lookY,close);
 x=near.x(buttonX);y=near.y(buttonY);scale=near.scale;
}

// The hatch for the current view: the usual one swinging out, or the one close up. While
// the camera moves, one dissolves into the other through an ordered dither, so nothing pops.
static void hatch(GFXcanvas1& c,const Night::Visit& v,const Projection& near,int shake,Box clip,float close){
 if(close<=.03f){flap(c,near,v.shutter,shake,clip);return;}
 if(close>=.97f){closeHatch(c,v,clip,v.shutter,shake);return;}
 constexpr size_t size=rowBytes*screenHeight;
 static uint8_t before[size],usual[size];
 uint8_t* bits=c.getBuffer();
 memcpy(before,bits,size);
 flap(c,near,v.shutter,shake,clip);
 memcpy(usual,bits,size);
 memcpy(bits,before,size);
 closeHatch(c,v,clip,v.shutter,shake);
 const int level=int(lroundf(close*16));
 for(int y=0;y<screenHeight;++y){
  // The dither repeats every four pixels, so one byte of it serves the whole row.
  uint8_t mask=0;
  for(int bit=0;bit<8;++bit)if(dither(bit,y,level))mask|=128>>bit;
  uint8_t* row=bits+y*rowBytes;const uint8_t* old=usual+y*rowBytes;
  for(int i=0;i<rowBytes;++i)row[i]=(row[i]&mask)|(old[i]&~mask);
 }
}

static void draw(GFXcanvas1& c,const Night::Visit& visit,float zoom,float lookX,float lookY,
                 int shake,NightFace::Pose face,float press=0,float close=0){
 const Projection near=nearProjection(zoom,lookX,lookY,close);
 const Box hole=near.box(opening);
 const Box clip={max(0,hole.l),max(0,hole.t),min(screenWidth,hole.r),min(screenHeight,hole.b)};
 // Every way out of the scene ends the same: the opening's rounded corners.
 const auto finish=[&]{restoreCorners(c,hole,near);};
 frame(c,near);
 doorButton(c,near,press);
 lampMoth(c,near,millis());
 const Box sign=near.box({46,179,139,230});
 NightSceneUI::windowPlate(c,visit,sign.l,sign.t,sign.r-sign.l,sign.b-sign.t);
 if(visit.shutter>0){
  const Projection outside=farProjection(zoom,lookX,lookY,close);
  street(c,clip,streetProjection(zoom,lookX,lookY,close),millis());
  if(visit.special){
   specialAtWindow(c,visit,outside,clip);
   hatch(c,visit,near,shake,clip,close);
   finish();
   return;
  }
  if(visit.angry){
   const auto face=angryFace(visit);
   const auto& art=NightAngryArt::portraits[face];
   Box guest=guestBox(angryAtWindow,art,outside);
   // Shaking with rage.
   const int tremble=int(lroundf(sinf(visit.age*.09f)*1.5f));
   guest.l+=tremble;guest.r+=tremble;
   jellySprite(c,art,guest,clip,visit.age,face==NightAngryArt::Shout?1:0,3.3f,nullptr,nullptr,true);
   hatch(c,visit,near,shake,clip,close);
   finish();
   return;
  }
  if(visit.accountant()){
   const auto& art=NightAccountantArt::portrait;
   Box guest=guestBox(accountantAtWindow,art,outside);
   if(visit.phase==Night::Refused&&visit.answered){
    // Wrong answer: a huffy shake, then he waddles off out of the window to the left.
    const float age=visit.age;
    const float go=NightUI::ease((age-300)/1200.0f);
    const int huff=age<300?int(lroundf(sinf(age/300*18.85f)*3*(1-age/300))):0;
    const int bob=go>0&&go<1?int(lroundf(fabsf(sinf(age/120.0f))*5)):0;
    const int shift=huff-int(lroundf(go*(guest.r-clip.l+8)));
    guest={guest.l+shift,guest.t-bob,guest.r+shift,guest.b-bob};
   }
   jellySprite(c,art,guest,clip,visit.age,0,2.1f);
   hatch(c,visit,near,shake,clip,close);
   finish();
   if(visit.inspected)calculator(c,visit,hole,guest);
   return;
  }
  const Box guest=visitorBox(visit.id,outside);
  auto art=NightArt::visitors[visit.id].portrait;
  art.mask=NightFace::tableMasks[visit.id];
  // The two-headed guest's sweater carries on as knit; the others get the shaded body.
  constexpr uint8_t twoHeads=12;
  jellySprite(c,art,guest,clip,visit.age,face.mouthLevel,visit.id*1.37f,
         NightUI::visitorLids(visit.id,face),NightUI::visitorMouth(visit.id,face),false,visit.id==twoHeads);
 }
 hatch(c,visit,near,shake,clip,close);
 finish();
 if(close<.5f&&visit.angry&&visit.phase==Night::Door&&!visit.shutter)angryFist(c,visit,near,shake);
}
}
