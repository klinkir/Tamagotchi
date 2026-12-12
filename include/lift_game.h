#pragma once
#include <math.h>
#include "lift_core.h"
#include "lift_art.h"
#include "lift_menu_art.h"
#include "lift_reception_art.h"
#include "lift_fish_art.h"
#include "lift_report_art.h"
// Lift Rush: rendering, sound, input and the game loop. Included from main.cpp after
// snack_dash_game.h, so tft, the input helpers and gameTone are visible.
//
// Every frame is drawn whole into a 320x240 canvas and copied to the screen in one go;
// the P4 display only sends the pixels that changed.
namespace LiftRushUI {
constexpr uint32_t frameMs=20;
constexpr float pxPerUnit=1.7f;          // Dial units (32 a turn) to world pixels: ~1 floor a turn.
constexpr float padSpeed=0.11f;          // D-pad: world pixels per ms.
// Where things are on the house art (assets/lift/house.png, 320 x 240 for three storeys).
constexpr int columnL=135, columnR=185;  // Inner columns by the shaft: the floor numbers.
constexpr int plaqueRow=14;              // Plaque height down from the top of a storey.
constexpr int cabinFloor=40;             // Cabin art row the riders stand on.
constexpr int gateX0=5, gateX1=38, gateY0=10, gateY1=39;   // Cabin opening, for the gate.

// World y (0 = ground floor line, up is +) to screen y.
struct View {
 float cam=-53;      // Ground floor surface on row 201, as in the painting.
 // Car motion as the riders feel it: smoothed speed (world px per ms) and when it stopped.
 float lastY=0,speed=0; uint32_t stoppedAt=0; bool moving=false;
 int sy(float wy)const{return int(240-(wy-cam)+0.5f);}
 void track(const LR::Game& g,uint32_t now,uint32_t dt){
  if(dt){const float s=(g.carY-lastY)/float(dt);speed+=(s-speed)*0.35f;}
  lastY=g.carY;
  const bool m=fabsf(speed)>0.01f;
  if(moving&&!m)stoppedAt=now;
  moving=m;
 }
};

struct Popup { bool on=false; float x=0,wy=0; uint32_t at=0; char text[8]={}; uint16_t color=0; };
struct Fx {
 Popup pops[6];
 uint32_t bannerAt=0; char banner[24]={}; bool bannerOn=false;
 uint32_t hurtAt=0; bool hurt=false;
 void pop(float x,float wy,const char* s,uint16_t c,uint32_t now){
  Popup* slot=&pops[0];
  for(auto& p:pops){if(!p.on){slot=&p;break;}if(p.at<slot->at)slot=&p;}
  // Several at once from the same spot (riders stepping out together): stack them upward.
  int above=0;for(auto& p:pops)if(p.on&&&p!=slot&&now-p.at<200&&p.wy>wy-1&&p.wy<wy+60&&fabsf(p.x-x)<30)++above;
  slot->on=true;slot->x=x;slot->wy=wy+10.f*above;slot->at=now;slot->color=c;
  strncpy(slot->text,s,sizeof(slot->text)-1);slot->text[sizeof(slot->text)-1]=0;
 }
 void say(const char* s,uint32_t now){strncpy(banner,s,sizeof(banner)-1);banner[sizeof(banner)-1]=0;bannerAt=now;bannerOn=true;}
 // A second banner that follows when the first one is done.
 char next[24]={}; uint32_t nextAt=0;
 void sayLater(const char* s,uint32_t at){strncpy(next,s,sizeof(next)-1);next[sizeof(next)-1]=0;nextAt=at;}
};

// A short queue of notes so chimes play one after another without blocking the frame.
struct Beeper {
 uint16_t hz[10]={},ms[10]={};int n=0,i=0;uint32_t at=0;
 void push(uint16_t h,uint16_t m){if(n<10){hz[n]=h;ms[n]=m;++n;}}
 bool busy()const{return i<n;}
 void clear(){n=i=0;}
 void update(uint32_t now){
  if(i>=n){n=i=0;return;}
  if(int32_t(now-at)<0)return;
  gameTone(BUZZER,hz[i],ms[i]);at=now+ms[i]+12;++i;
 }
};

// ---- Building --------------------------------------------------------------------------
// Camera limits: the foundation's bottom on the last row, the roof's top on the first.
// The scene is drawn at the painting's size, then columns zoomX0 .. 319-zoomX0 are widened to
// the whole screen: the blue outer wings are trimmed (the walls' ends, columns 9 and 310,
// stay in view) and the house is a little wider. Only sideways and only by doubling columns
// where the painting is flat (sky, plain wall, the shaft), so no detail gets uneven pixels;
// rows are not touched at all. The beavers' lodge is brought closer: its thick stick walls
// lose more at the sides, and the doubled columns may sit closer together.
constexpr int zoomY0=0;
static int zoomX0(){return houseKind==1?16:6;}
static int zoomGap(){return houseKind==1?6:12;}
constexpr int viewTop=zoomY0, viewBottom=240-zoomY0;
static float camLow(){return -39-zoomY0-10;}   // 10 more rows: the snowy ground.
static float camHigh(const LR::Game& g){return g.floors*LR::floorH+48-240+zoomY0;}
// Camera keeps the car a bit below the middle, inside the building.
static void aim(View& v,const LR::Game& g,bool snap){
 float t=g.carY-96;const float hi=camHigh(g);
 if(t>hi)t=hi;if(t<camLow())t=camLow();
 v.cam+=(t-v.cam)*(snap?1.f:0.25f);
}

// The floor that was just built appears in a cloud of building dust: puffs burst along the
// storey, swell and drift up, then thin out and let the new floor show.
static int newFloorIdx=-1;static uint32_t newFloorAt=0;
// A shell thrown at the player: it flies out of the otter's paw straight at the screen,
// growing and spinning, hits the glass with a crack, sticks a moment and slides off.
struct Throw { uint32_t seen=0, at=0; int who=-1, x0=0, y0=0, x1=0, y1=0; bool fish=false, on=false; };
static Throw shellThrow;
// The little felt fish (assets/lift/fish.webp): s screen pixels per art pixel.
template<class D,int H,int W> static void fishArt(D& d,int x0,int y0,const uint8_t (&px)[H][W],bool flip=false,int s=1){
 static uint16_t pal[4];static bool ready=false;
 if(!ready){for(int i=0;i<4;++i)pal[i]=rgb(LiftFishArt::palette[i][0],LiftFishArt::palette[i][1],LiftFishArt::palette[i][2]);ready=true;}
 for(int y=0;y<H;++y)for(int x=0;x<W;++x){
  const uint8_t v=px[y][flip?W-1-x:x];if(!v)continue;
  if(s==1)d.drawPixel(x0+x,y0+y,pal[v]);else d.fillRect(x0+x*s,y0+y*s,s,s,pal[v]);
 }
}
// Held upright against the chest, now and then wiggling its tail.
template<class D> static void heldFish(D& d,int x,int foot,bool flip,int idx,uint32_t now){
 namespace F=LiftFishArt;
 const uint32_t ph=(now+idx*577)%2400;
 const int fx=x+(flip?-3:3)-F::hold0W/2,fy=foot-F::hold0H-3;
 if(ph<160)fishArt(d,fx,fy,F::hold1,flip);
 else if(ph<320)fishArt(d,fx,fy,F::hold2,flip);
 else fishArt(d,fx,fy,F::hold0,flip);
}
constexpr uint32_t throwFlyMs=420, throwStickMs=1500, throwSlideMs=500;
constexpr uint32_t smokeMs=2200;
template<class D> static void puff(D& d,int cx,int cy,int r,int fade,uint16_t c){
 const int r2=r*r;
 for(int y=-r;y<=r;++y){
  const int sy=cy+y;if(sy<0||sy>=240)continue;
  for(int x=-r;x<=r;++x){
   if(x*x+y*y>r2)continue;
   const int sx=cx+x;if(sx<0||sx>=320)continue;
   // Thinning out: first every other pixel, then one in four.
   if(fade>=1&&((sx+sy)&1))continue;
   if(fade>=2&&(sy&1))continue;
   d.drawPixel(sx,sy,c);
  }
 }
}
template<class D> static void drawBuildSmoke(D& d,const LR::Game& g,const View& v,uint32_t now){
 if(newFloorIdx<0||newFloorIdx>=g.floors||now-newFloorAt>=smokeMs)return;
 const uint32_t age=now-newFloorAt;
 const int floorY=v.sy(newFloorIdx*LR::floorH);
 // Sooty grey at the house; at the beavers' lodge, mud-brown dust with chips flying out.
 const bool lodge=houseKind==1;
 const uint16_t light=lodge?rgb(170,134,96):rgb(150,144,146),shade=lodge?rgb(104,74,48):rgb(84,78,84);
 // Each puff is a little cloud of three blobs: a shadow underneath, the light body on top.
 auto cloud=[&](int x,int y,int r,int fade,uint16_t c,int dy){
  puff(d,x,y+dy,r,fade,c);
  puff(d,x-r*3/4,y+r/3+dy,r*2/3,fade,c);
  puff(d,x+r*3/4,y+r/4+dy,r*3/5,fade,c);
 };
 for(int k=0;k<52;++k){
  const int32_t t0=int32_t(age)-int32_t((k*53)%500);   // Puffs start one after another.
  if(t0<0)continue;
  const float t=float(t0)/float(smokeMs-500);if(t>=1)continue;
  const int x=30+(k*37)%260+int(6*sinf(k*1.7f+t*4));
  const int y=floorY-2-(k*13)%46-int(10*t);
  const int r=3+int(10*sqrtf(t));
  const int fade=t<0.6f?0:t<0.82f?1:2;
  cloud(x,y,r,fade,shade,2);
  cloud(x,y,r,fade,light,0);
 }
 if(!lodge)return;
 // Wood chips and twigs thrown out of the dust, falling in arcs.
 static const uint16_t chip[3]={rgb(252,232,186),rgb(78,46,24),rgb(240,206,150)};
 for(int k=0;k<26;++k){
  const int32_t t0=int32_t(age)-int32_t((k*71)%700);
  if(t0<0||t0>1300)continue;
  const float t=t0/1000.f;
  const float vx=((k*29)%23-11)*9.f,vy=-60-(k*17)%50;
  const int x=40+(k*41)%240+int(vx*t),y=floorY-10-(k*11)%30+int(vy*t+90*t*t);
  const uint16_t c=chip[k%3];
  if(k%3==1){                                   // A dark twig, tumbling end over end.
   const bool flat=((t0/110+k)&1);
   for(int i=0;i<5;++i)d.drawPixel(x+(flat?i:i/2),y+(flat?(i==4):i),c);
  }else{d.fillRect(x,y,2,2,c);d.drawPixel(x+2,y+1,mix(c,ink,90));}   // A fresh pale chip.
 }
}
template<class D> static void drawBuilding(D& d,const LR::Game& g,const View& v,uint32_t now){
 drawHouse(d,v.sy(0),g.floors,240);
 for(int f=0;f<g.floors;++f){
  const int top=v.sy(f*LR::floorH)-(LiftHouseArt::bandH-1);
  if(top>240||top+LiftHouseArt::bandH<0)continue;
  floorPlaque(d,columnL,top+plaqueRow,f);floorPlaque(d,columnR,top+plaqueRow,f);
 }
}

// ---- Winter: snow on the roof, snow falling, steam from the chimneys ----------------------
// All of it kept quiet: thin flakes blended into the picture, faint steam.
struct RoofLine { int8_t top[320]; int chimney[2]; int chimneyTop; bool ready=false; };
static const RoofLine& roofLine(){
 static RoofLine lines[2];
 RoofLine& r=lines[houseKind?1:0];
 if(r.ready)return r;
 namespace H=LiftHouseArt;
 const uint8_t* roof=houseArt().roof;
 // Sky: the colours on the roof picture's top row (the chimneys don't reach it).
 bool sky[256]={};
 for(int x=0;x<H::width;++x)sky[roof[x]]=true;
 int minTop=99;
 for(int x=0;x<320;++x){
  int y=0;while(y<H::roofH&&sky[roof[y*320+x]])++y;
  r.top[x]=int8_t(y>=H::roofH?-1:y);
  if(y<H::roofH&&y<minTop)minTop=y;
 }
 // Chimneys: the two runs of columns that stick up highest.
 r.chimneyTop=minTop;int found=0;
 for(int x=0;x<320&&found<2;){
  if(r.top[x]>=0&&r.top[x]<=minTop+2){int e=x;while(e<320&&r.top[e]>=0&&r.top[e]<=minTop+2)++e;r.chimney[found++]=(x+e)/2;x=e+4;}
  else ++x;
 }
 if(found<2)r.chimney[1]=320-r.chimney[0];
 if(houseKind==1){r.chimney[0]=57;r.chimney[1]=262;}   // The lodge's air vents: the stick tufts.
 r.ready=true;return r;
}
static uint16_t snowWhite(){return houseMood==2?rgb(200,210,236):houseMood==0?rgb(246,238,240):rgb(242,246,252);}
static uint16_t snowShade(){return houseMood==2?rgb(138,150,190):rgb(186,198,224);}
static void drawRoofSnow(GFXcanvas16& c,const LR::Game& g,const View& v){
 namespace H=LiftHouseArt;
 const RoofLine& r=roofLine();
 const int roofTop=v.sy(0)-(g.floors-1)*H::bandH-(H::bandH-1)-(H::roofH-7);
 if(roofTop+H::roofH<0||roofTop>240)return;
 const uint16_t w=snowWhite(),sh=snowShade();
 uint16_t* buf=c.getBuffer();
 for(int x=0;x<320;++x){
  if(r.top[x]<0)continue;
  // On slopes (the edge jumps between neighbours) only a thin line holds.
  const int l=x>0&&r.top[x-1]>=0?r.top[x-1]:r.top[x],rr=x<319&&r.top[x+1]>=0?r.top[x+1]:r.top[x];
  const bool steep=abs(l-r.top[x])>1||abs(rr-r.top[x])>1;
  // A blanket: thicker on the flat top, its lower edge lumpy; thin where it is steep.
  const bool chim=r.top[x]<=r.chimneyTop+2;
  const int lump=((x*7)%11<3)+((x*13)%17<4)+int(1.5f+1.5f*sinf(x*0.21f));
  const int thick=steep?2:chim?3:3+lump;
  const int y0=roofTop+r.top[x]-1;
  for(int k=0;k<thick;++k){const int y=y0+k;if(y>=0&&y<240)buf[y*320+x]=k==thick-1?sh:w;}
 }
}
// Snow on the stairs and the side ledges (every top edge of the foundation picture with sky
// above it gets a cap), and a snowy ground with drifts against the house where the sky
// shows under the stairs.
// The pond under the lodge goes on below the picture: water with a few light streaks.
static void drawPondBelow(GFXcanvas16& c,const View& v,uint32_t now){
 namespace H=LiftHouseArt;
 const HouseArt& a=houseArt();
 const uint16_t water=housePalette()[a.water],hi=mix(water,rgb(220,236,248),70);
 const int y0=v.sy(0)+1+H::baseH;
 uint16_t* buf=c.getBuffer();
 for(int y=y0;y<y0+14;++y){if(y<0||y>=240)continue;for(int x=0;x<320;++x)buf[y*320+x]=water;}
 for(int k=0;k<14;++k){
  const int y=y0+2+(k*5)%11,x=(k*53+int(now/90)%320)%320;
  for(int i=0;i<6;++i)if(y>=0&&y<240&&x+i<320)buf[y*320+x+i]=hi;
 }
}
static void drawGroundSnow(GFXcanvas16& c,const View& v){
 namespace H=LiftHouseArt;
 const HouseArt& a=houseArt();
 static bool skies[2][256],readies[2]={};
 bool* sky=skies[houseKind?1:0];
 if(!readies[houseKind?1:0]){for(int x=0;x<H::width;++x){sky[a.roof[x]]=true;if(a.water<0)sky[a.base[(H::baseH-1)*320+x]]=true;}readies[houseKind?1:0]=true;}
 const int y0=v.sy(0)+1;                       // The foundation's top row on screen.
 if(y0>240||y0+H::baseH<0)return;
 const uint16_t w=snowWhite(),sh=snowShade();
 uint16_t* buf=c.getBuffer();
 auto put=[&](int x,int y,uint16_t col){if(x>=0&&x<320&&y>=0&&y<240)buf[y*320+x]=col;};
 auto base=[&](int y,int x)->uint8_t{return a.base[y*320+x];};
 if(!a.stairs){
  // The lodge: snow on the mud bank wherever the sky is right above it.
  for(int y=1;y<H::baseH;++y)for(int x=0;x<320;++x){
   if(sky[base(y,x)]||!sky[base(y-1,x)]||base(y,x)==a.water)continue;
   put(x,y0+y-1,w);if(((x*7)%5)<2)put(x,y0+y-2,w);put(x,y0+y,sh);
  }
  return;
 }
 // Ground: the lowest rows where it's sky become snow, rising into drifts by the stairs.
 constexpr int groundRow=H::baseH-5;
 for(int x=0;x<320;++x){
  const int edge=x<160?x:319-x;                 // Distance from the screen's side.
  const int drift=edge<40?int(3.f*sinf(float(edge)/40.f*3.1416f)):0;
  const int lump=((x*13)%17<3)?1:0;
  const int top=groundRow-drift-lump;
  for(int y=top;y<H::baseH;++y){
   if(!sky[base(y,x)])continue;
   put(x,y0+y,y==top?w:((x+y)%7==0?sh:w));
  }
  for(int y=H::baseH;y<H::baseH+14;++y)put(x,y0+y,(x*5+y*3)%23==0?sh:w);   // Below the picture.
 }
 // Caps on the steps and the stair walls' ledges, by the stairs on both sides: wherever a
 // light surface starts under a dark outline, its top two rows turn to snow (a third here and
 // there), with a blue-grey line under it.
 static uint8_t light[256];static bool lr=false;
 if(!lr){for(int i=0;i<256;++i){const uint8_t* k=i<a.colours?a.palette+i*3:a.palette;const int l=(k[0]*3+k[1]*6+k[2])/10;light[i]=l>=180?2:l>=120?1:0;}lr=true;}
 for(int y=3;y<groundRow+2;++y)for(int x=0;x<320;++x){
  if(x>=56&&x<264)continue;
  const uint8_t k=base(y,x),up=base(y-1,x);
  if(sky[k]||sky[up]||!light[k]||light[up])continue;
  const int deep=2+(((x*7)%9)<2?1:0);
  for(int d=0;d<deep;++d){
   const uint8_t kk=base(y+d,x);
   if(sky[kk]||!light[kk])break;
   put(x,y0+y+d,w);
   if(d==deep-1&&y+d+1<H::baseH&&light[base(y+d+1,x)])put(x,y0+y+d+1,sh);
  }
 }
}
// A garland of little lights along the cornice under the roof, sagging between hooks; each
// bulb twinkles on its own, and at night they glow.
static void drawGarland(GFXcanvas16& c,const LR::Game& g,const View& v,uint32_t now){
 namespace H=LiftHouseArt;
 const int roofTop=v.sy(0)-(g.floors-1)*H::bandH-(H::bandH-1)-(H::roofH-7);
 const int wy=roofTop+50;                       // The dark line just under the roof tiles.
 if(wy<-6||wy>246)return;
 uint16_t* buf=c.getBuffer();
 const uint16_t wire=rgb(40,52,40);
 static const uint8_t bulbs[4][3]={{236,64,64},{250,206,72},{90,206,110},{90,150,246}};
 constexpr int x0=12,x1=308,span=24;
 int bulb=0;
 for(int x=x0;x<=x1;++x){
  const int u=(x-x0)%span;
  const float t=float(u)/span;
  const int y=wy+int(4.f*4*t*(1-t)+0.5f);       // Sagging between the hooks.
  if(y>=0&&y<240)buf[y*320+x]=wire;
  if(u%6!=3)continue;
  const uint8_t* k=bulbs[bulb%4];++bulb;
  const float tw=0.55f+0.45f*sinf(now*0.0021f+bulb*1.7f);
  const uint16_t col=rgb(int(k[0]*tw+40*(1-tw)),int(k[1]*tw+40*(1-tw)),int(k[2]*tw+40*(1-tw)));
  const int by=y+1;
  if(houseMood==2){                              // Glow around it at night.
   for(int gy=-2;gy<=2;++gy)for(int gx=-2;gx<=2;++gx){
    const int px=x+gx,py=by+gy;if(px<0||px>=320||py<0||py>=240)continue;
    const int dd=gx*gx+gy*gy;if(dd>5)continue;
    uint16_t& p=buf[py*320+px];p=mix(p,rgb(k[0],k[1],k[2]),int((dd<=1?70:35)*tw));
   }
  }
  for(int dy=0;dy<2;++dy){const int py=by+dy;if(py>=0&&py<240&&x<320)buf[py*320+x]=col;}
  if(by>=0&&by<240&&x+1<320)buf[by*320+x+1]=mix(col,rgb(255,255,255),60);
 }
}
// Frost in the corners of the windows on the blue side wings.
static void drawFrost(GFXcanvas16& c,const LR::Game& g,const View& v){
 static const int8_t spots[][2]={{0,15},{1,15},{2,15},{3,15},{0,14},{1,14},{2,14},{0,13},{1,13},{0,12},
  {0,0},{1,0},{2,0},{0,1},{1,1},{0,2},{0,7},{1,7},{2,7},{0,6},{1,6}};
 constexpr int px0=19,pw=14,py0=22;
 uint16_t* buf=c.getBuffer();
 const uint16_t ice=houseMood==2?rgb(170,186,220):rgb(228,238,252);
 for(int f=0;f<g.floors;++f){
  const int top=v.sy(f*LR::floorH)-(LiftHouseArt::bandH-1);
  if(top>240||top+LiftHouseArt::bandH<0)continue;
  for(int side=0;side<2;++side)for(int corner=0;corner<2;++corner)for(const auto& sp:spots){
   int x=corner?px0+pw-1-sp[0]:px0+sp[0];
   if(side)x=319-x;
   const int y=top+py0+sp[1];
   if(y<0||y>=240)continue;
   uint16_t& p=buf[y*320+x];p=mix(p,ice,sp[0]+sp[1]%8<2?200:140);
  }
 }
}
// Breath clouds from the otters waiting on the ground floor (the door to the street lets
// the cold in): a little puff now and then in front of the mouth.
static void drawBreath(GFXcanvas16& c,const LR::Game& g,const View& v,uint32_t now){
 uint16_t* buf=c.getBuffer();
 const int foot=v.sy(0)+1;
 if(foot<0||foot-30>240)return;
 const uint16_t tint=houseMood==2?rgb(190,196,220):rgb(246,248,252);
 for(const auto& p:g.people){
  if(p.where!=LR::Waiting||p.floor!=0||p.delay>0||p.slide||p.rise>0)continue;
  const uint32_t t=(now+p.seq*733)%2300;if(t>=1000)continue;
  const float f=t/1000.f;
  const int dir=p.side==1?-1:1;                  // Facing the shaft.
  const int cx=int(p.x)+dir*(9+int(f*5)),cy=foot-14-int(f*4);
  const int r=1+int(f*2.5f);
  const int a=int(150*(1-f));
  for(int y=-r;y<=r;++y)for(int x=-r;x<=r;++x){
   if(x*x+y*y>r*r)continue;const int sx=cx+x,sy=cy+y;
   if(sx<0||sx>=320||sy<0||sy>=240)continue;
   uint16_t& q=buf[sy*320+sx];q=mix(q,tint,a);
  }
 }
}
static void drawSteam(GFXcanvas16& c,const LR::Game& g,const View& v,uint32_t now){
 namespace H=LiftHouseArt;
 const RoofLine& r=roofLine();
 const int roofTop=v.sy(0)-(g.floors-1)*H::bandH-(H::bandH-1)-(H::roofH-7);
 const int y0=roofTop+r.chimneyTop-2;
 if(y0<-40||y0>260)return;
 const uint16_t tint=houseMood==2?rgb(176,182,206):rgb(232,232,238);
 uint16_t* buf=c.getBuffer();
 constexpr uint32_t life=3600;constexpr int puffs=5;
 for(int ch=0;ch<2;++ch)for(int k=0;k<puffs;++k){
  const uint32_t t=(now+k*(life/puffs)+ch*900)%life;const float f=float(t)/life;
  const int cx=r.chimney[ch]+int(f*10+2*sinf(f*6+k+ch*2)),cy=y0-int(f*34);
  const int rad=2+int(f*5);
  const int a=int(95*(1-f)*(f<0.15f?f/0.15f:1));   // Fade in, then thin away.
  for(int y=-rad;y<=rad;++y){
   const int sy=cy+y;if(sy<0||sy>=240)continue;
   for(int x=-rad;x<=rad;++x){
    if(x*x+y*y>rad*rad)continue;const int sx=cx+x;if(sx<0||sx>=320)continue;
    uint16_t& p=buf[sy*320+sx];p=mix(p,tint,a);
   }
  }
 }
}
static void drawSnowfall(GFXcanvas16& c,const View& v,uint32_t now){
 uint16_t* buf=c.getBuffer();
 const uint16_t w=snowWhite();
 for(int k=0;k<70;++k){
  const bool near=k%3==0;                    // A third of the flakes are nearer: faster, brighter.
  const float speed=near?0.024f:0.014f;
  const int span=260;
  const float fy=fmodf(k*47.f+now*speed+v.cam*(near?1.f:0.7f),float(span));
  const int y=int(fy)-10;
  const float fx=fmodf(k*61.f+now*0.004f+6*sinf(now*0.0011f+k),320.f);
  const int x=int(fx);
  if(y<0||y>=240||x<0||x>=320)continue;
  const int a=near?200:140;
  uint16_t& p=buf[y*320+x];p=mix(p,w,a);
  if(near&&x+1<320){uint16_t& q=buf[y*320+x+1];q=mix(q,w,a*3/4);}
  if(near&&y+1<240){uint16_t& q=buf[(y+1)*320+x];q=mix(q,w,a*3/4);if(x+1<320){uint16_t& z=buf[(y+1)*320+x+1];z=mix(z,w,a/2);}}
 }
}
// Widen the middle of the picture to the whole screen (see zoomX0 above). Which columns
// are doubled is worked out once from the house painting: those that match their right
// neighbour on the most rows of every piece, kept apart from each other.
static void zoomView(GFXcanvas16& c){
 static uint16_t sxs[2][320];static bool readies[2]={};
 uint16_t* sx=sxs[houseKind?1:0];bool& ready=readies[houseKind?1:0];
 if(!ready){
  namespace H=LiftHouseArt;
  const HouseArt& a=houseArt();
  uint16_t same[320]={};
  auto score=[&](const uint8_t* px,int h){for(int y=0;y<h;++y)for(int x=0;x<319;++x)same[x]+=px[y*320+x]==px[y*320+x+1];};
  score(a.roof,H::roofH);score(a.band0,H::bandH);score(a.band1,H::bandH);
  score(a.band2,H::bandH);score(a.base,H::baseH);
  bool dup[320]={};
  const int x0=zoomX0(),gap=zoomGap();
  for(int k=0;k<2*x0;++k){
   int best=-1;
   for(int x=x0+4;x<320-x0-4;++x){
    bool nearOther=false;for(int d=-gap;d<=gap;++d)if(x+d>=0&&x+d<320&&dup[x+d])nearOther=true;
    if(nearOther)continue;
    if(best<0||same[x]>same[best])best=x;
   }
   if(best<0)break;
   dup[best]=true;
  }
  int o=0;
  for(int x=x0;x<320-x0&&o<320;++x){sx[o++]=uint16_t(x);if(dup[x]&&o<320)sx[o++]=uint16_t(x);}
  while(o<320){sx[o]=sx[o-1];++o;}
  ready=true;
 }
 static uint16_t line[320];
 uint16_t* buf=c.getBuffer();
 for(int y=0;y<240;++y){
  uint16_t* row=buf+y*320;
  memcpy(line,row,sizeof(line));
  for(int x=0;x<320;++x)row[x]=line[sx[x]];
 }
}

// Score and hearts on the cabin's header, and eight bulbs on its sill that light up on the
// way to the next floor.
template<class D> static void drawCarUi(D& d,const LR::Game& g,int x,int y,uint32_t now){
 static uint32_t shown=0,popAt=0;
 if(g.score!=shown){shown=g.score;popAt=now;}
 d.fillRect(x+3,y+2,LiftHouseArt::cabinW-6,7,carDark);
 for(int i=0;i<LR::startHearts;++i)miniHeart(d,x+5+i*6,y+3,i<g.hearts?heartOn:heartOff);
 const int w=tinyWidth(g.score);
 tinyNumber(d,x+LiftHouseArt::cabinW-5-w,y+3,g.score,now-popAt<180?white:gold);
 const int lit=int(g.growProgress()*8+0.001f);
 for(int i=0;i<8;++i){
  const uint16_t c=i<lit?(lit==8?((now/150)&1?white:gold):gold):mix(carDark,ink,90);
  d.fillRect(x+6+i*4,y+44,2,2,c);
 }
}
template<class D> static void drawCar(D& d,const LR::Game& g,const View& v,uint32_t now){
 const int x=int(LR::carLeft),y=v.sy(g.carY)-cabinFloor;
 // Cable up to the top of the shaft.
 const int top=max(0,v.sy((g.floors-1)*LR::floorH)-(LiftHouseArt::bandH-1));
 if(y>top){d.drawFastVLine(int(LR::centre)-1,top,y-top,cable);d.drawFastVLine(int(LR::centre),top,y-top,mix(cable,rail,120));}
 {HouseCabinPalette keep;housePiece(d,x,y,LiftHouseArt::cabinW,LiftHouseArt::cabinH,&LiftHouseArt::cabin[0][0],240);}
 drawCarUi(d,g,x,y,now);
}
// Folding brass gate across the cabin opening; it squeezes to the right as it opens and
// is see-through, so the riders show.
template<class D> static void drawGate(D& d,const LR::Game& g,const View& v){
 const int x=int(LR::carLeft),y=v.sy(g.carY)-cabinFloor;
 const int span=gateX1-gateX0,shown=int(span*(1-g.gate)+3*g.gate+0.5f);
 const int left=x+gateX1-shown;
 auto put=[&](int px,int py,uint16_t c){if(py>=0&&py<240)d.drawPixel(px,py,mix(c,d.getPixel(px,py),110));};
 for(int k=0;k<=6;++k){
  const int bx=left+k*shown/6;
  for(int yy=gateY0;yy<gateY1;++yy)put(bx,y+yy,(k&1)?brassDark:brass);
 }
 for(int k=0;k<6;++k){                         // Diagonal lattice between the bars.
  const int a=left+k*shown/6,b=left+(k+1)*shown/6;if(b-a<2)continue;
  for(int yy=gateY0+2;yy<gateY1-2;yy+=6){
   const int mid=yy+3;
   for(int px=a+1;px<b;++px){const int t=(px-a)*3/(b-a);put(px,y+mid-3+t,brass);put(px,y+mid+3-t,brassDark);}
  }
 }
 for(int px=left;px<=x+gateX1;++px){put(px,y+gateY0,brass);put(px,y+gateY1-1,brass);}
}

static bool blinking(const LR::Person& p,uint32_t now){return (now+p.seq*773)%3400<140;}
// Walking: step, pass, other step, pass, one phase every few pixels so the feet keep pace
// with the ground; the body lifts a pixel while passing, so it reads as steps, not a glide.
static int stepBob=0;
static Pose walkPose(float x){
 const int ph=int(x/3.5f)&3;
 stepBob=ph&1;
 return ph==0?LiftOtterArt::Walk1:ph==2?LiftOtterArt::Walk2:LiftOtterArt::Idle;
}
// Riders' wishes go on top of the gate: a little number tag each, blinking when they're
// running out of patience. drawPeople leaves where to put them here.
static int riderFoot[LR::capacity],riderX[LR::capacity];
template<class D> static void drawRiderTags(D& d,const LR::Game& g,uint32_t now){
 for(const auto& p:g.people)if(p.where==LR::Riding){
  const float f=p.fraction();
  const int x=riderX[p.slot],y=riderFoot[p.slot]-30-(p.slot&1)*4;   // Staggered: four tags in a narrow cabin.
  const uint16_t c=p.mad?bad:floorColor[p.to];
  d.fillRoundRect(x-4,y,9,9,2,c);
  d.drawRoundRect(x-4,y,9,9,2,f<0.3f&&((now/180)&1)?white:mix(c,ink,130));
  if(p.mad)d.fillRect(x,y+2,1,3,white),d.drawPixel(x,y+6,white);
  else tinyNumber(d,x-1,y+2,uint32_t(p.to+1),white);
 }
}
// What special guests carry: a present (red box, gold ribbon) or a little fir tree, held in
// front at (cx, foot) = the prop's bottom centre.
template<class D> static void giftProp(D& d,int cx,int foot,uint32_t now){
 // 9 x 8 box with a lid, a gold ribbon both ways and a big bow on top.
 const uint16_t red=rgb(226,48,56),shade=rgb(170,30,44),dark=rgb(90,16,30),rib=rgb(255,214,84),ribD=rgb(200,140,40);
 d.fillRect(cx-4,foot-7,9,7,red);d.fillRect(cx+1,foot-7,4,7,shade);
 d.drawRect(cx-4,foot-7,9,7,dark);
 d.fillRect(cx-5,foot-9,11,3,red);d.drawRect(cx-5,foot-9,11,3,dark);   // Lid.
 d.drawFastVLine(cx,foot-9,9,rib);d.drawFastHLine(cx-4,foot-4,9,rib);d.drawPixel(cx,foot-4,ribD);
 // Bow.
 d.drawPixel(cx-1,foot-10,rib);d.drawPixel(cx-2,foot-11,rib);d.drawPixel(cx-3,foot-11,ribD);d.drawPixel(cx-2,foot-10,ribD);
 d.drawPixel(cx+1,foot-10,rib);d.drawPixel(cx+2,foot-11,rib);d.drawPixel(cx+3,foot-11,ribD);d.drawPixel(cx+2,foot-10,ribD);
 d.drawPixel(cx,foot-10,ribD);
 if((now/250)%5==0){d.drawPixel(cx+5,foot-11,white);d.drawPixel(cx+6,foot-12,white);d.drawPixel(cx+4,foot-12,white);}
}
template<class D> static void treeProp(D& d,int cx,int foot){
 const uint16_t line=rgb(22,48,36),mid=rgb(52,128,72),lit=rgb(92,168,92);
 d.drawFastVLine(cx,foot-2,2,rgb(96,58,34));
 static const int8_t half[13]={0,1,1,2,2,1,2,3,3,2,3,4,4};
 for(int y=0;y<13;++y){
  const int hw=half[y],yy=foot-15+y;
  for(int x=-hw;x<=hw;++x)d.drawPixel(cx+x,yy,(x==-hw||x==hw)?line:x<0?lit:mid);
 }
 d.drawPixel(cx,foot-16,rgb(250,206,80));
 d.drawPixel(cx-1,foot-8,rgb(230,60,60));d.drawPixel(cx+2,foot-5,rgb(90,150,246));d.drawPixel(cx+1,foot-11,rgb(250,206,80));
 d.drawPixel(cx-1,foot-13,rgb(236,242,250));d.drawPixel(cx-2,foot-6,rgb(236,242,250));
}
template<class D> static void guestProp(D& d,const LR::Person& p,int x,int foot,bool flip,uint32_t now){
 const int dir=flip?-1:1;
 if(p.guest==LR::GuestGift)giftProp(d,x+dir*8,foot-3,now);
 else if(p.guest==LR::GuestTree)treeProp(d,x+dir*9,foot);
}
// Otters that walk in on the ground floor come in from the street with snow on their heads;
// after a while they shake it off (a wobble and a few flakes falling).
constexpr uint32_t snowyMs=2600, shakeMs=450;
static uint32_t seenSeq[LR::maxPeople], seenAt[LR::maxPeople];
static bool cameInSnowy[LR::maxPeople];
// On a flooded floor otters out of the car swim: how deep the water stands over their floor
// (world px), or <= 0 when they can walk. Ankle-deep water is still walked through.
static float swimDepth(const LR::Game& g,const LR::Person& p){
 if(!g.floods()||g.floodT<0||p.where==LR::Riding)return 0;
 const float d=g.waterY()-p.floor*LR::floorH;
 return d>6?d:0;
}
static bool swimMoving(const LR::Game& g,const LR::Person& p){
 if(p.where==LR::Waiting)return fabsf(p.x-LR::Game::queueX(p.side,g.queueIndex(p)))>0.5f;
 return p.where==LR::Leaving||p.where==LR::Storming||p.where==LR::Boarding;
}
template<class D> static void drawPeople(D& d,const LR::Game& g,const View& v,uint32_t now){
 const int carFoot=v.sy(g.carY)+1;
 for(const auto& p:g.people){
  if(p.where==LR::Gone||(p.where==LR::Waiting&&p.delay>0))continue;
  const int idx=int(&p-g.people);
  if(seenSeq[idx]!=p.seq||!seenAt[idx]){seenSeq[idx]=p.seq;seenAt[idx]=now?now:1;cameInSnowy[idx]=p.where==LR::Waiting&&p.floor==0;}
  const uint32_t inside=now-seenAt[idx];
  int shakeDx=0;otterSnow=0;
  if(cameInSnowy[idx]&&inside<snowyMs+shakeMs){
   if(inside<snowyMs)otterSnow=255;
   else{const uint32_t t=inside-snowyMs;otterSnow=int(255*(shakeMs-t)/shakeMs);shakeDx=((t/50)&1)?1:-1;}
  }
  stepBob=0;
  const bool inCar=p.where==LR::Riding;
  int foot=inCar?carFoot:v.sy(p.floor*LR::floorH)+1;
  if(foot<0||foot-44>240)continue;
  int x=int(p.x+0.5f);
  const float f=p.fraction();
  Pose pose=blinking(p,now)?LiftOtterArt::Blink:LiftOtterArt::Idle;
  bool flip=p.side==1;          // Waiting and riding: facing the shaft (or away from the hall they came from).
  switch(p.where){
   case LR::Waiting:{
    const float spot=LR::Game::queueX(p.side,g.queueIndex(p));
    if(fabsf(p.x-spot)>0.5f)pose=walkPose(p.x);
    else if(f<0.12f)pose=LiftOtterArt::Angry;
    else if(f<0.3f)pose=LiftOtterArt::Impatient;
    break;
   }
   case LR::Boarding:pose=walkPose(p.x);flip=p.x>LR::Game::slotX(p.slot);break;
   case LR::Riding:{
    // Riding: a little sway while the car moves, "wheee" at speed, a hop when it stops.
    const int phase=int((now/95+p.slot*3)%6);
    if(v.moving){
     foot-=phase<2?1:0;
     if(fabsf(v.speed)>0.09f){
      pose=LiftOtterArt::Happy;
      foot-=int(2.f*fabsf(sinf((now+p.slot*90)*0.012f)));
     }
    }else{
     const uint32_t t=now-v.stoppedAt-p.slot*45;
     if(t<300){foot-=int(4*sinf(3.1416f*t/300));if(t<200)pose=LiftOtterArt::Happy;}
    }
    if(p.mad)pose=LiftOtterArt::Angry;
    break;
   }
   case LR::Leaving:
    flip=p.side==0;
    // A happy hop on the way out of the car, then off they go.
    pose=!p.mad&&p.out()<28?LiftOtterArt::Happy:walkPose(p.x);
    break;
   case LR::Storming:flip=p.side==0;pose=((now/160)&1)?LiftOtterArt::Angry:walkPose(p.x);break;
   default:break;
  }
  if(const float depth=swimDepth(g,p)){
   // Swimming: on the belly paddling while on the move, otherwise treading water with the
   // head and shoulders out; both bob with the waves. In deep water they swim under it.
   const int surf=foot-int(depth<18?depth:18);
   const int bob=int(1.2f*sinf(now*0.006f+idx*1.7f));
   if(swimMoving(g,p)||p.slide){
    if(p.where==LR::Leaving)flip=p.side==0;
    const int sf=surf+5+bob;
    otterSlide(d,x,sf,p.look,((now/150+idx)&1)?LiftOtterArt::Slide1:LiftOtterArt::Slide2,flip);
    guestProp(d,p,x,sf+4,flip,now);
    if(p.where==LR::Waiting||p.where==LR::Boarding)bubble(d,x+(flip?-4:4),sf+12,p.to,f,p.mad,false,p.vip);
   }else{
    if(pose==LiftOtterArt::Idle&&((now/700+idx)%4)==0)pose=LiftOtterArt::Impatient;   // Wet and not amused.
    const int sf=surf+8+bob;
    otter(d,x,sf,p.look,pose,flip,p.vip,now);
    guestProp(d,p,x,sf,flip,now);
    if(p.fish)heldFish(d,x,sf,flip,idx,now);
    bubble(d,x+(flip?-3:3),sf,p.to,f,p.mad,f<0.3f&&((now/180)&1),p.vip);
   }
   otterSnow=0;
   continue;
  }
  if(p.slide||p.rise>0){
   // Belly slide: a dive, then gliding with dust behind, then getting back up.
   LiftOtterArt::Slide sf=LiftOtterArt::Getup;
   if(p.slide)sf=p.slideAge<150?LiftOtterArt::Dive:((now/90)&1)?LiftOtterArt::Slide1:LiftOtterArt::Slide2;
   otterSlide(d,x,foot,p.look,sf,flip);
   guestProp(d,p,x,foot+4,flip,now);
   if(p.slide&&p.slideAge>=150)for(int k=0;k<3;++k){
    const int age=int((now/60+k*2)%6);
    const int dx=(flip?1:-1)*(LiftOtterArt::slideWidth/2+2+age*2);
    d.fillRect(x+dx,foot-2-(age>>1),2,2,mix(cream,ink,40+age*25));
   }
   if(p.where==LR::Waiting||p.where==LR::Boarding)
    bubble(d,x+(flip?-4:4),foot+(p.slide?12:6),p.to,f,p.mad,false,p.vip);
   else if(p.where==LR::Riding){riderFoot[p.slot]=foot;riderX[p.slot]=x;}
   continue;
  }
  if(shellThrow.on&&shellThrow.who==idx&&now-shellThrow.at<350){     // The throw: up on its toes.
   pose=LiftOtterArt::Angry;foot-=int(3*sinf(3.1416f*(now-shellThrow.at)/350));
  }
  foot-=stepBob;
  otter(d,x+shakeDx,foot,p.look,pose,flip,p.vip,now);
  guestProp(d,p,x+shakeDx,foot,flip,now);
  if(p.fish&&p.where!=LR::Gone)heldFish(d,x+shakeDx,foot,flip,idx,now);
  if(shakeDx){                                   // Flakes flying off.
   const uint32_t t=inside-snowyMs;
   for(int k=0;k<5;++k){
    const int fx=x+((k*7)%13)-6+int((k&1?1:-1)*int(t)/60),fy=foot-22+int(t*t/9000)+(k*3)%5;
    d.drawPixel(fx,fy,rgb(236,242,255));
   }
  }
  otterSnow=0;
  const int bx=x+(flip?-3:3);
  if(p.where==LR::Waiting||p.where==LR::Boarding)
   bubble(d,bx,foot,p.to,f,p.mad,f<0.3f&&((now/180)&1),p.vip);
  else if(p.where==LR::Riding){riderFoot[p.slot]=foot;riderX[p.slot]=x;}
 }
}

// Floors out of sight with otters waiting: an arrow at the top or bottom edge, in the
// colour of the most impatient one there.
template<class D> static void drawEdgeCalls(D& d,const LR::Game& g,const View& v,uint32_t now){
 float above=2,below=2;
 for(int f=0;f<g.floors;++f){
  const int y=v.sy(f*LR::floorH);
  const float w=g.worstAt(f);
  if(y-30<viewTop&&w<above)above=w;
  if(y>viewBottom&&w<below)below=w;
 }
 auto arrow=[&](int y,int dir,float w){
  if(w>1.5f)return;
  const uint16_t c=w<0.3f&&((now/200)&1)?white:patienceColor(w);
  for(int side=0;side<2;++side){
   const int cx=side?columnR:columnL;
   d.fillTriangle(cx-6,y,cx+6,y,cx,y-6*dir,ink);
   d.fillTriangle(cx-4,y-dir,cx+4,y-dir,cx,y-5*dir,c);
  }
 };
 arrow(viewTop+9,1,above);arrow(viewBottom-9,-1,below);
}

template<class D> static void drawFx(D& d,Fx& fx,const View& v,uint32_t now){
 for(auto& p:fx.pops){
  if(!p.on)continue;
  const uint32_t age=now-p.at;if(age>900){p.on=false;continue;}
  const int y=v.sy(p.wy)-30-int(age/30);
  shadowText(d,int(p.x)-textW(p.text,1)/2,y,p.text,1,p.color,ink);
 }
 if(fx.nextAt&&int32_t(now-fx.nextAt)>=0){fx.say(fx.next,now);fx.nextAt=0;}
 if(fx.bannerOn){
  const uint32_t age=now-fx.bannerAt;
  if(age>1700)fx.bannerOn=false;
  else{
   const int w=textW(fx.banner,2)+24,slide=age<200?int((200-age)/4):0;
   d.fillRoundRect(160-w/2,96-slide,w,28,8,panelFill);
   d.drawRoundRect(160-w/2,96-slide,w,28,8,panelLine);
   shadowText(d,160-textW(fx.banner,2)/2,103-slide,fx.banner,2,carRed,mix(panelFill,ink,60));
  }
 }
 if(fx.hurt){
  const uint32_t age=now-fx.hurtAt;
  if(age>300)fx.hurt=false;
  else for(int k=0;k<3;++k)d.drawRect(k,k,320-2*k,240-2*k,bad);
 }
}

// The lodge's pond: rings on the water while it is about to rise, then the water itself over
// the lowest floors, see-through, with a wavy light surface and drifting glints.
static void drawFlood(GFXcanvas16& c,const LR::Game& g,const View& v,uint32_t now){
 if(!g.floods()||g.floodT<0||houseArt().water<0)return;
 uint16_t* buf=c.getBuffer();
 const uint16_t water=housePalette()[houseArt().water];
 const uint16_t foam=mix(water,houseMood==2?rgb(170,196,230):rgb(232,246,255),190);
 const int pond=v.sy(LR::pondY);
 if(g.floodWarning()){
  // Rings spreading on the pond by the lodge's foot, faster as the warning runs out.
  const uint32_t t=uint32_t(g.floodT),period=t<2000?700:420;
  static const int cx[5]={40,100,160,220,280};
  for(int i=0;i<5;++i){
   const uint32_t a=(t+i*137)%period;const int r=2+int(a*14/period);
   for(int dx=-r;dx<=r;++dx){
    const int y=pond+2-int(sqrtf(float(r*r-dx*dx))*0.3f),x=cx[i]+dx;
    if(x>=0&&x<320&&y>=0&&y<240)buf[y*320+x]=foam;
   }
  }
  return;
 }
 const float rise=g.floodRise();if(rise<=0)return;
 const int top=v.sy(g.waterY());
 for(int x=0;x<320;++x){
  const int wave=int(1.6f*sinf(x*0.09f+now*0.004f)+0.8f*sinf(x*0.23f-now*0.006f));
  const int y0=top+wave;
  // Down through the painted pond too, so the two waters are one (over water it stays water).
  for(int y=y0<0?0:y0;y<240;++y){
   uint16_t& px=buf[y*320+x];
   px=y<=y0+1?foam:mix(px,water,y<y0+4?120:165);
  }
 }
 // Foam rings around the swimmers at the surface, and a wake behind the ones on the move.
 for(const auto& p:g.people){
  if(p.where==LR::Gone||(p.where==LR::Waiting&&p.delay>0))continue;
  const float depth=swimDepth(g,p);if(depth<=0||depth>=18)continue;
  const int x=int(p.x+0.5f),y=v.sy(p.floor*LR::floorH)+1-int(depth);
  if(y<0||y>=240)continue;
  const int idx=int(&p-g.people);
  const int w=7+int(1.5f*sinf(now*0.008f+idx));
  for(int dx=-w;dx<=w;++dx){if(abs(dx)<w-2)continue;const int xx=x+dx;if(xx>=0&&xx<320)buf[y*320+xx]=foam;}
  if(swimMoving(g,p)){
   const int back=(p.where==LR::Leaving||p.where==LR::Storming)?(p.side?-1:1):(p.side?1:-1);
   for(int k=0;k<3;++k){
    const int age=int((now/80+k*3)%9);
    const int xx=x+back*(w+2+age*2),yy=y+(age>4?1:0);
    for(int i=0;i<3;++i)if(xx+i>=0&&xx+i<320&&yy<240)buf[yy*320+xx+i]=mix(buf[yy*320+xx+i],foam,200-age*18);
   }
  }
 }
 for(int k=0;k<12;++k){                        // Glints drifting on the flood.
  const int y=top+4+(k*7)%max(1,pond-top-4),x=(k*61+int(now/70)+k*k*9)%320;
  if(y>top+3&&y<pond)for(int i=0;i<4;++i)if(y>=0&&y<240&&x+i<320)buf[y*320+x+i]=mix(buf[y*320+x+i],foam,150);
 }
}

// A scallop shell, s screen pixels per art pixel; mirrored while it spins.
static void shellSprite(GFXcanvas16& c,int cx,int cy,int s,bool flip){
 static const char* art[11]={
  "....ooooo....",
  "..oobpbpboo..",
  ".obpbpbpbpbo.",
  "obpbpbpbpbpbo",
  "obpbpbpbpbpbo",
  "obpbpbpbpbpbo",
  ".obpbpbpbpbo.",
  "..obpbpbpbo..",
  "oooorrrrroooo",
  "orrrorrrorrro",
  "ooooooooooooo"};
 const uint16_t col[4]={rgb(104,52,48),rgb(254,226,200),rgb(230,150,128),rgb(222,128,112)};   // o b p r
 const int x0=cx-13*s/2,y0=cy-11*s/2;
 for(int y=0;y<11;++y)for(int x=0;x<13;++x){
  const char k=art[y][flip?12-x:x];if(k=='.')continue;
  const uint16_t cc=k=='o'?col[0]:k=='b'?col[1]:k=='p'?col[2]:col[3];
  c.fillRect(x0+x*s,y0+y*s,s,s,cc);
 }
}
// Drawn on the finished (zoomed) screen: it's on the glass, not in the house.
static void drawThrow(GFXcanvas16& c,const LR::Game& g,const View& v,uint32_t now){
 Throw& t=shellThrow;
 if(g.throws!=t.seen){
  t.seen=g.throws;
  if(g.thrower>=0){
   const LR::Person& p=g.people[g.thrower];
   const int x0=zoomX0();
   t.on=true;t.at=now;t.who=g.thrower;t.fish=g.throwFish;
   t.x0=int((p.x-x0)*320/(320-2*x0));t.y0=v.sy(p.floor*LR::floorH)-18;
   t.x1=110+int((g.throws*67)%100);t.y1=70+int((g.throws*41)%60);
  }
 }
 if(!t.on)return;
 const uint32_t a=now-t.at;
 if(a>=throwFlyMs+throwStickMs+throwSlideMs){t.on=false;return;}
 if(a<throwFlyMs){
  // In flight: an arc toward the glass, growing as it comes, spinning.
  const float k=float(a)/throwFlyMs;
  const int x=t.x0+int((t.x1-t.x0)*k),y=t.y0+int((t.y1-t.y0)*k-40*sinf(3.1416f*k));
  if(t.fish){                                  // The fish tumbles: sideways, upside down.
   namespace F=LiftFishArt;const int s=k<0.4f?1:2;const bool side=((a/90)&1)!=0;
   if(side)fishArt(c,x-F::flyW*s/2,y-F::flyH*s/2,F::fly,t.x1<t.x0,s);
   else fishArt(c,x-F::flipW*s/2,y-F::flipH*s/2,F::flip,false,s);
  }else shellSprite(c,x,y,k<0.4f?1:2,((a/70)&1)!=0);
  return;
 }
 // On the glass: a crack star behind the shell, which then slides down and drops away.
 const uint32_t b=a-throwFlyMs;
 int dy=0;
 if(b>throwStickMs){const float k=float(b-throwStickMs)/throwSlideMs;dy=int(60*k*k);}
 uint16_t* buf=c.getBuffer();
 const uint16_t crack=rgb(250,252,255),crackShade=rgb(70,80,100);
 for(int r=0;r<7;++r){
  const float ang=r*0.9f+0.3f;const int len=14+(r*7)%12;
  for(int i=14;i<len+14;++i){
   const int x=t.x1+int(cosf(ang+0.08f*sinf(i*0.7f))*i),y=t.y1+int(sinf(ang)*i);
   if(x>=0&&x<320&&y>=0&&y<240){buf[y*320+x]=crack;if(y+1<240)buf[(y+1)*320+x]=mix(buf[(y+1)*320+x],crackShade,140);}
  }
 }
 if(b<90){                                       // The moment of the hit: a white flash ring.
  for(int dx=-14;dx<=14;++dx)for(int dy2=-14;dy2<=14;++dy2){
   const int d=dx*dx+dy2*dy2;if(d<150||d>196)continue;
   const int x=t.x1+dx,y=t.y1+dy2;if(x>=0&&x<320&&y>=0&&y<240)buf[y*320+x]=white;
  }
 }
 if(t.fish){                                   // Squashed face on the glass, then dizzy as it slides.
  namespace F=LiftFishArt;
  if(b<700)fishArt(c,t.x1-F::splatW,t.y1-F::splatH+dy,F::splat,false,2);
  else fishArt(c,t.x1-F::dizzyW,t.y1-F::dizzyH+dy,F::dizzy,false,2);
 }else shellSprite(c,t.x1,t.y1+dy,b<60?4:3,false);
}
static void drawScene(GFXcanvas16& c,const LR::Game& g,const View& v,Fx& fx,uint32_t best,uint32_t now){
 houseMood=g.mood;houseKind=g.stage==LR::floodStage?1:0;
 drawBuilding(c,g,v,now);
 drawRoofSnow(c,g,v);
 if(houseArt().water>=0)drawPondBelow(c,v,now);
 drawGroundSnow(c,v);
 if(houseArt().stairs){drawFrost(c,g,v);drawGarland(c,g,v,now);}
 drawSteam(c,g,v,now);
 drawCar(c,g,v,now);
 drawPeople(c,g,v,now);
 drawBreath(c,g,v,now);
 drawFlood(c,g,v,now);
 drawGate(c,g,v);
 drawRiderTags(c,g,now);
 drawBuildSmoke(c,g,v,now);
 drawEdgeCalls(c,g,v,now);
 drawSnowfall(c,v,now);
 drawFx(c,fx,v,now);
 zoomView(c);
 drawThrow(c,g,v,now);
 (void)best;
}

static void panel(GFXcanvas16& c,int top,int h){
 c.fillRoundRect(36,top,248,h,10,panelFill);
 c.drawRoundRect(36,top,248,h,10,panelLine);c.drawRoundRect(37,top+1,246,h-2,9,panelLine);
}
static void center(GFXcanvas16& c,int y,const char* s,int size,uint16_t col){
 c.setTextSize(size);c.setTextColor(col);c.setCursor(160-textW(s,size)/2,y);c.print(s);
}
// The game's menu: pick a stage. Each row: number and name, its floors (start to top),
// the best score there; stages not opened yet show a padlock.
// ---- Menu ------------------------------------------------------------------------------
// Saved progress: stages open, best score per stage and difficulty, and which of those
// have had their house built to the top (a star each).
struct Progress {
 int open=1; uint32_t best[LR::stageCount][LR::diffCount]={}; uint16_t done=0;
 bool built(int s,int d)const{return done&(1u<<(s*LR::diffCount+d));}
};
// Menu art from assets/lift/menu_kit.webp and menu_towers.webp (scripts/build_lift_menu.py).
template<int H,int W> static void menuArt(GFXcanvas16& c,int x0,int y0,const uint8_t (&px)[H][W]){
 static uint16_t pal[sizeof(LiftMenuArt::palette)/3];static bool ready=false;
 if(!ready){for(size_t i=0;i<sizeof(LiftMenuArt::palette)/3;++i){const uint8_t* k=LiftMenuArt::palette[i];pal[i]=rgb(k[0],k[1],k[2]);}ready=true;}
 for(int y=0;y<H;++y){
  const int sy=y0+y;if(sy<0||sy>=240)continue;
  for(int x=0;x<W;++x)if(px[y][x])c.drawPixel(x0+x,sy,pal[px[y][x]]);
 }
}
namespace MA=LiftMenuArt;
namespace RA=LiftReceptionArt;
// ---- The menu: a hotel reception ---------------------------------------------------------
// The sign says what's picked; a key for every level hangs on the rack below it (padlocks for
// places not built yet); the three panels on the counter are the difficulties; ringing the
// bell starts the shift. The otter at the desk blinks, looks at what you pick and cheers.
template<int H,int W> static void receptionArt(GFXcanvas16& c,int x0,int y0,const uint8_t (&px)[H][W],bool flip=false){
 static uint16_t pal[128];static bool ready=false;
 if(!ready){for(int i=0;i<128;++i){const uint8_t* k=RA::palette[i];pal[i]=rgb(k[0],k[1],k[2]);}ready=true;}
 for(int y=0;y<H;++y){
  const int sy=y0+y;if(sy<0||sy>=240)continue;
  for(int x=0;x<W;++x){const uint8_t k=px[y][flip?W-1-x:x];if(k)c.drawPixel(x0+x,sy,pal[k]);}
 }
}
static void receptionBackground(GFXcanvas16& c){
 static uint16_t pal[256];static bool ready=false;
 if(!ready){for(int i=0;i<256;++i){const uint8_t* k=RA::bgPalette[i];pal[i]=rgb(k[0],k[1],k[2]);}ready=true;}
 uint16_t* buf=c.getBuffer();
 for(int y=0;y<240;++y)for(int x=0;x<320;++x)buf[y*320+x]=pal[RA::bg[y][x]];
}
constexpr int rackX=52, rackY=84;
static uint16_t receptionColor(uint8_t i){const uint8_t* k=RA::palette[i];return rgb(k[0],k[1],k[2]);}
// A key (or padlock) hanging by its ring from hook i. swing: sideways sway of the bottom,
// in pixels; the ring stays on the hook. The hook's curl is drawn again over the ring so the
// ring looks threaded on it.
template<int H,int W> static void hangOnHook(GFXcanvas16& c,int i,const uint8_t (&px)[H][W],int ringX,int ringY,float swing){
 const int tipX=rackX+RA::hookFirst+i*RA::hookGap+RA::hookTipDx, tipY=rackY+RA::hookTipY;
 const int x0=tipX-ringX,y0=tipY-2-ringY;
 for(int y=0;y<H;++y){
  const int sy=y0+y;if(sy<0||sy>=240)continue;
  const int dx=int(swing*float(y)/float(H)+(swing>=0?0.5f:-0.5f));
  for(int x=0;x<W;++x)if(px[y][x])c.drawPixel(x0+x+dx,sy,receptionColor(px[y][x]));
 }
 // The curl over the ring: bright (brass) pixels of the rack around the tip.
 const int hx=rackX+RA::hookFirst+i*RA::hookGap-RA::hookW/2;
 for(int y=RA::hookTipY-1;y<=RA::hookTipY;++y)for(int x=0;x<RA::hookW;++x){
  const uint8_t k=RA::rack[y][hx-rackX+x];
  if(k&&RA::palette[k][0]>150&&RA::palette[k][1]>100)c.drawPixel(hx+x,rackY+y,receptionColor(k));
 }
}
// The picked key: a warm glow from behind, the key swinging gently on its hook, and now and
// then a glint running over the tag.
static void pickedKeyGlow(GFXcanvas16& c,int i,uint32_t now){
 const int cx=rackX+RA::hookFirst+i*RA::hookGap,cy=rackY+RA::hookTipY+15;
 const int pulse=70+int(35*sinf(now*0.005f));
 uint16_t* buf=c.getBuffer();
 for(int y=cy-22;y<=cy+18;++y)for(int x=cx-20;x<=cx+20;++x){
  if(y<0||y>=240||y>=125)continue;           // Stops at the counter.
  const float dx=(x-cx)/20.f,dy=(y-cy)/(y<cy?22.f:18.f),d=dx*dx+dy*dy;
  if(d>=1)continue;
  buf[y*320+x]=mix(buf[y*320+x],rgb(255,214,140),int(pulse*(1-d)));
 }
}
static void keyGlint(GFXcanvas16& c,int i,float swing,uint32_t now){
 const uint32_t t=now%1600;if(t>420)return;
 const int tipX=rackX+RA::hookFirst+i*RA::hookGap+RA::hookTipDx,tipY=rackY+RA::hookTipY;
 const int x=tipX-RA::key0RingX+12+int(swing*0.7f),y=tipY+8+int(t/30);
 if(y>tipY+26)return;
 const int r=t<100||t>320?1:2;
 c.drawFastHLine(x-r,y,2*r+1,white);c.drawFastVLine(x,y-r,2*r+1,white);
}
static int keyX(int i){return rackX+RA::hookFirst+i*RA::hookGap;}
static const int deskX[LR::diffCount]={73,160,247};
// A little Christmas tree on the counter: three tiers of fir with an outline and a lit side,
// baubles, lights that twinkle one by one, a star on top and a red pot. (cx, base): the
// pot's bottom centre.
static void drawDeskTree(GFXcanvas16& c,int cx,int base,uint32_t now){
 const uint16_t line=rgb(22,48,36),dark=rgb(34,92,58),mid=rgb(52,128,72),lit=rgb(92,168,92);
 uint16_t* buf=c.getBuffer();
 auto put=[&](int x,int y,uint16_t col){if(x>=0&&x<320&&y>=0&&y<240)buf[y*320+x]=col;};
 // Shadow on the counter.
 for(int x=-9;x<=9;++x){uint16_t& p=buf[(base+1)*320+cx+x];p=mix(p,rgb(40,20,16),110);}
 // Pot with a gold rim.
 for(int y=0;y<6;++y){const int w=5-(y>3?1:0);for(int x=-w;x<=w;++x)put(cx+x,base-y,(x==-w||x==w||y==0)?rgb(80,20,28):x<-1?rgb(196,58,58):rgb(160,40,46));}
 for(int x=-6;x<=6;++x){put(cx+x,base-6,rgb(232,178,72));put(cx+x,base-7,x==-6||x==6?rgb(120,80,30):rgb(250,206,110));}
 put(cx-1,base-8,rgb(96,58,34));put(cx,base-8,rgb(96,58,34));put(cx+1,base-8,rgb(70,40,24));
 // Fir: three tiers, each a triangle wider than the one above.
 struct Tier{int top,h,w;};
 static const Tier tiers[3]={{base-36,11,6},{base-29,11,8},{base-21,12,11}};
 for(const Tier& t:tiers)for(int y=0;y<t.h;++y){
  const int hw=1+(t.w-1)*y/(t.h-1),yy=t.top+y;
  for(int x=-hw;x<=hw;++x){
   uint16_t col=x<-hw/3?lit:x<hw/3?mid:dark;
   if(x==-hw||x==hw||y==t.h-1)col=line;
   else if(y==t.h-2&&((x+y)&1))col=dark;    // Ragged hem of each tier.
   put(cx+x,yy,col);
  }
 }
 // A sprinkle of snow on the tiers' tops.
 static const int8_t snow[][2]={{-1,-36},{0,-36},{-3,-28},{-2,-29},{2,-27},{-5,-19},{-4,-20},{4,-18},{-1,-24}};
 for(const auto& sn:snow)put(cx+sn[0],base+sn[1],rgb(236,242,250));
 // Baubles and twinkling lights.
 static const int8_t balls[][3]={{-3,-27,0},{3,-22,1},{-5,-16,2},{2,-14,0},{6,-11,1},{-1,-19,2},{-7,-10,1}};
 static const uint16_t ballCol[3]={rgb(230,60,60),rgb(250,200,70),rgb(90,150,246)};
 for(const auto& b:balls){put(cx+b[0],base+b[1],ballCol[b[2]]);put(cx+b[0]+1,base+b[1],mix(ballCol[b[2]],rgb(255,255,255),90));}
 static const int8_t lights[][2]={{1,-31},{-2,-25},{4,-25},{0,-21},{-6,-13},{5,-16},{-3,-12},{8,-10}};
 for(int i=0;i<8;++i){
  const float tw=0.5f+0.5f*sinf(now*0.004f+i*2.1f);
  put(cx+lights[i][0],base+lights[i][1],mix(rgb(120,110,60),rgb(255,240,170),int(255*tw)));
 }
 // Star.
 const int sy=base-38;const uint16_t star=((now/400)&1)?rgb(255,226,96):rgb(250,200,60);
 put(cx,sy-2,star);put(cx,sy-1,star);put(cx,sy,rgb(255,250,210));put(cx,sy+1,star);
 put(cx-2,sy,star);put(cx-1,sy,star);put(cx+1,sy,star);put(cx+2,sy,star);
 put(cx-1,sy-1,rgb(200,140,40));put(cx+1,sy+1,rgb(200,140,40));put(cx+1,sy-1,rgb(200,140,40));put(cx-1,sy+1,rgb(200,140,40));
}
// Fairy lights along the counter's front edge, sagging between little hooks.
static void drawSignGarland(GFXcanvas16& c,uint32_t now){
 uint16_t* buf=c.getBuffer();
 static const uint8_t bulbs[4][3]={{236,64,64},{250,206,72},{90,206,110},{90,150,246}};
 constexpr int x0=4,x1=314,span=31,wy=165;
 int bulb=0;
 for(int x=x0;x<=x1;++x){
  const int u=(x-x0)%span;const float t=float(u)/span;
  const int y=wy+int(20*t*(1-t)+0.5f);
  buf[y*320+x]=rgb(40,52,40);
  if(u%6!=3)continue;
  const uint8_t* k=bulbs[bulb%4];++bulb;
  const float tw=0.55f+0.45f*sinf(now*0.0021f+bulb*1.7f);
  const uint16_t col=rgb(int(k[0]*tw+40*(1-tw)),int(k[1]*tw+40*(1-tw)),int(k[2]*tw+40*(1-tw)));
  for(int gy=-2;gy<=3;++gy)for(int gx=-2;gx<=2;++gx){
   const int dd=gx*gx+(gy-1)*(gy-1);if(dd>5)continue;
   uint16_t& p=buf[(y+gy)*320+x+gx];p=mix(p,rgb(k[0],k[1],k[2]),int((dd<=1?60:28)*tw));
  }
  buf[(y+1)*320+x]=col;buf[(y+2)*320+x]=col;buf[(y+1)*320+x+1]=mix(col,rgb(255,255,255),60);
 }
}
struct Desk { bool onDesk=false; uint32_t lookAt=0, ringAt=0; int lookDir=0; };
static void drawReception(GFXcanvas16& c,int stage,int diff,const Desk& dk,const Progress& pr,uint32_t now){
 receptionBackground(c);
 // Sign: logo, the level picked and how it went.
 menuArt(c,160-MA::logoW/2,14,MA::logo);
 const LR::Stage& st=LR::stages[stage];
 const bool open=stage<LR::stagesReady;
 c.setTextSize(2);c.setTextColor(open?carDark:textDim);c.setCursor(160-textW(st.name,2)/2,52);c.print(st.name);
 char s[40];
 if(open){
  if(dk.onDesk){
   const uint32_t best=pr.best[stage][diff];
   if(best)snprintf(s,sizeof(s),"%s  BEST %lu",LR::difficulties[diff].name,(unsigned long)best);
   else snprintf(s,sizeof(s),"%s",LR::difficulties[diff].name);
  }else snprintf(s,sizeof(s),"%s",st.about);
  c.setTextSize(1);c.setTextColor(mix(ink,cream,60));c.setCursor(160-textW(s,1)/2-(dk.onDesk?0:20),71);c.print(s);
  if(!dk.onDesk)for(int d=0;d<LR::diffCount;++d){
   const int sx=160+textW(s,1)/2-12+d*13;
   if(pr.built(stage,d))menuArt(c,sx,69,MA::starOn);else menuArt(c,sx,69,MA::starOff);
  }
 }else{c.setTextSize(1);c.setTextColor(carRed);c.setCursor(160-textW(st.about,1)/2,71);c.print(st.about);}
 drawSignGarland(c,now);
 // Rack and keys, each hanging by its ring. The picked key glows, swings and glints.
 receptionArt(c,rackX,rackY,RA::rack);
 const int hy=rackY+RA::hookY;
 for(int i=0;i<LR::stageCount;++i){
  if(i>=LR::stagesReady){hangOnHook(c,i,RA::lock,RA::lockRingX,RA::lockRingY,0);continue;}
  const bool picked=i==stage&&!dk.onDesk;
  const float swing=picked?2.5f*sinf(now*0.0045f):0;
  if(picked)pickedKeyGlow(c,i,now);
  hangOnHook(c,i,RA::key0,RA::key0RingX,RA::key0RingY,swing);
  if(picked)keyGlint(c,i,swing,now);
 }
 if(!dk.onDesk&&stage>=LR::stagesReady){       // A picked lock gets a little arrow.
  const int kx=keyX(stage),bob=(now/250)&1;
  c.fillTriangle(kx-4,hy-14+bob,kx+4,hy-14+bob,kx,hy-9+bob,gold);
 }
 // Difficulties on the counter panels.
 for(int d=0;d<LR::diffCount;++d){
  const int cx=deskX[d];const bool on=dk.onDesk&&d==diff;
  if(on)c.fillRect(cx-34,175,69,19,mix(cream,gold,70));
  const char* nm=LR::difficulties[d].name;
  c.setTextSize(1);c.setTextColor(on?carDark:(dk.onDesk?cream:mix(cream,carDark,120)));
  c.setCursor(cx-textW(nm,1)/2,181);c.print(nm);
 }
 // The otter stands behind the counter, waist up, its paws on the edge; the bell is in front.
 // It breathes, blinks (now and then twice), looks about on its own, turns to whatever you
 // pick with a little hop and cheers at the bell.
 const bool ringing=now-dk.ringAt<500&&dk.ringAt;
 constexpr int ox=255,edge=126;            // Counter's back edge is flat here.
 const int oy=edge+3-RA::otterIdleH;
 const uint32_t sincePick=dk.lookAt?now-dk.lookAt:99999;
 const uint32_t bl=now%4100;
 const bool blink=bl<130||(now%12300<4100&&bl>=260&&bl<390);
 const bool breatheIn=sinf(now*0.0033f)>0.35f;
 int lift=0;
 enum { Idle, Blink, Breathe, Left, Right, Happy } face=breatheIn?Breathe:Idle;
 if(ringing){face=Happy;const uint32_t t=now-dk.ringAt;lift=t<120?3:t<240?1:t<360?2:0;}
 else if(sincePick<650){face=Left;lift=sincePick<90?2:sincePick<200?1:0;}
 else{
  // On its own the otter looks about: every beat it picks (from the beat's number, so it is
  // the same on every frame of the beat) to look ahead, to the left or to the right.
  const uint32_t beat=now/1300;uint32_t h=beat*2654435761u;h^=h>>15;
  const int pick=int(h%10);
  if(pick>=3&&pick<=5)face=Left;
  else if(pick>=6&&pick<=8)face=Right;
  else if(blink)face=Blink;
 }
 const int y=oy-lift;
 switch(face){
  case Happy:receptionArt(c,ox,y,RA::otterHappy);break;
  case Left:receptionArt(c,ox,y,RA::otterLeft);break;
  case Right:receptionArt(c,ox,y,RA::otterRight);break;
  case Blink:receptionArt(c,ox,y,RA::otterBlink);break;
  case Breathe:receptionArt(c,ox,y,RA::otterBreathe);break;
  default:receptionArt(c,ox,y,RA::otterIdle);break;
 }
 // Whatever of the otter is below the edge is hidden by the counter: redraw that strip.
 {
  static uint16_t pal[256];static bool ready=false;
  if(!ready){for(int i=0;i<256;++i){const uint8_t* k=RA::bgPalette[i];pal[i]=rgb(k[0],k[1],k[2]);}ready=true;}
  uint16_t* buf=c.getBuffer();
  for(int yy=edge+3;yy<edge+8;++yy)for(int x=ox;x<ox+RA::otterIdleW;++x)buf[yy*320+x]=pal[RA::bg[yy][x]];
 }
 drawDeskTree(c,110,146,now);
 if(ringing)receptionArt(c,64-RA::bellRingW/2,150-RA::bellRingH,RA::bellRing);
 else receptionArt(c,64-RA::bellW/2,150-RA::bellH,RA::bell);
 // Hints on the bar at the bottom.
 const char* hint=dk.onDesk?"TURN: HOW HARD   A: RING!   B: BACK":"TURN: PICK A KEY   A: OK   B: EXIT";
 c.setTextSize(1);c.setTextColor(cream);c.setCursor(160-textW(hint,1)/2,221);c.print(hint);
}

static void pausePanel(GFXcanvas16& c){
 panel(c,78,84);
 shadowText(c,160-textW("PAUSED",3)/2,92,"PAUSED",3,carRed,mix(panelFill,ink,60));
 center(c,136,"A: RESUME   B: MENU",1,ink);
}
// End of the shift: the score counting up, the best, and how the shift went: otters
// delivered, the longest run without a tantrum, special guests, the floors built (a star
// for building to the top).
// ---- End-of-shift report ---------------------------------------------------------------
// A report card on the reception desk (assets/lift/report_bg.webp, parts from
// report_parts.webp). It drops over the house, then: title, the score counting up, the rows
// one by one, the stars, a medal for a new best, the paw stamp for a good shift; the
// receptionist cheers, shows the clipboard or sighs. t: ms since the card began to drop.
namespace RP=LiftReportArt;
constexpr uint32_t reportPauseMs=600, reportDropMs=450;   // The house stays a moment, then the card drops.
static int reportStars(const LR::Game& g){
 return (g.delivered>=10)+(g.floors>=g.topFloors-1)+(g.floors>=g.topFloors&&g.bestStreak>=8);
}
template<int H,int W> static void reportArt(GFXcanvas16& c,int x0,int y0,const uint8_t (&px)[H][W]){
 static uint16_t pal[64];static bool ready=false;
 if(!ready){for(int i=0;i<64;++i)pal[i]=rgb(RP::palette[i][0],RP::palette[i][1],RP::palette[i][2]);ready=true;}
 for(int y=0;y<H;++y){
  const int sy=y0+y;if(sy<0||sy>=240)continue;
  for(int x=0;x<W;++x){const uint8_t v=px[y][x];if(v&&x0+x>=0&&x0+x<320)c.getBuffer()[sy*320+x0+x]=pal[v];}
 }
}
// Moments of the report, ms after the card lands.
constexpr uint32_t repScoreAt=300, repScoreMs=1200, repRowsAt=600, repRowGap=180, repRowMs=700;
constexpr uint32_t repStarsAt=1700, repStarGap=300, repMedalAt=2400, repStampAt=2700, repHintAt=3000;
static void drawReport(GFXcanvas16& c,const LR::Game& g,uint32_t best,bool newBest,uint32_t t,uint32_t now){
 static uint16_t bgPal[64];static bool ready=false;
 if(!ready){for(int i=0;i<64;++i)bgPal[i]=rgb(RP::bgPalette[i][0],RP::bgPalette[i][1],RP::bgPalette[i][2]);ready=true;}
 // The card falls in from above, easing out.
 float k=t>=reportDropMs?1.f:float(t)/reportDropMs;k=1-(1-k)*(1-k)*(1-k);
 const int off=int(-240*(1-k));
 uint16_t* buf=c.getBuffer();
 for(int y=0;y<240;++y){
  const int sy=y-off;if(sy<0||sy>=240)continue;
  const uint8_t* row=RP::bg[sy];uint16_t* out=buf+y*320;
  for(int x=0;x<320;++x)out[x]=bgPal[row[x]];
 }
 if(t<reportDropMs)return;
 const uint32_t T=t-reportDropMs;
 const uint16_t inkRed=rgb(122,22,34),inkDark=rgb(60,34,30),paper=rgb(250,232,196);
 auto centre=[&](int y,const char* s,int size,uint16_t col){c.setTextSize(size);c.setTextColor(col);c.setCursor(160-textW(s,size)/2,y);c.print(s);};
 const int stars=reportStars(g);const bool good=stars>=2;
 auto count=[&](uint32_t v,uint32_t at,uint32_t ms){const float q=T<at?0:T>=at+ms?1:float(T-at)/ms;return uint32_t(v*q+0.5f);};
 char s[40];
 // Title band.
 centre(40,"SHIFT OVER",2,inkDark);
 snprintf(s,sizeof(s),"%s - %s",LR::stages[g.stage].name,LR::difficulties[g.diff].name);centre(57,s,1,inkRed);
 // Score box: the score counting up, the stars under it, the best at the side.
 snprintf(s,sizeof(s),"%lu",(unsigned long)count(g.score,repScoreAt,repScoreMs));
 c.setTextSize(3);c.setTextColor(mix(paper,inkDark,60));c.setCursor(161-textW(s,3)/2,82);c.print(s);
 c.setTextColor(newBest?rgb(214,150,30):inkRed);c.setCursor(160-textW(s,3)/2,81);c.print(s);
 for(int i=0;i<3;++i){
  const int x=140+i*14-6;
  const bool lit=i<stars&&T>=repStarsAt+i*repStarGap;
  if(lit){
   const uint32_t a=T-repStarsAt-i*repStarGap;
   menuArt(c,x,104-(a<120?2:0),MA::starOn);
  }else menuArt(c,x,104,MA::starOff);
 }
 if(!newBest){
  snprintf(s,sizeof(s),"BEST %lu",(unsigned long)best);
  c.setTextSize(1);c.setTextColor(mix(paper,inkDark,170));c.setCursor(238-textW(s,1),108);c.print(s);
 }
 // Rows: icon in its box, label, the number counting up.
 static const char* labels[4]={"OTTERS DELIVERED","BEST STREAK","SPECIAL GUESTS","FLOORS BUILT"};
 static const int lineY[4]={135,150,165,180};
 const uint32_t vals[4]={g.delivered,g.bestStreak,g.specials,uint32_t(g.floors)};
 for(int i=0;i<4;++i){
  const uint32_t at=repRowsAt+i*repRowGap;if(T<at)continue;
  const int y=lineY[i]-9;
  switch(i){
   case 0:reportArt(c,67-RP::iconOtterW/2,lineY[i]-1-RP::iconOtterH/2,RP::iconOtter);break;
   case 1:reportArt(c,67-RP::iconFlameW/2,lineY[i]-1-RP::iconFlameH/2,RP::iconFlame);break;
   case 2:reportArt(c,67-RP::iconGiftW/2,lineY[i]-1-RP::iconGiftH/2,RP::iconGift);break;
   default:reportArt(c,67-RP::iconHouseW/2,lineY[i]-1-RP::iconHouseH/2,RP::iconHouse);break;
  }
  c.setTextSize(1);c.setTextColor(inkDark);c.setCursor(80,y);c.print(labels[i]);
  if(i==3)snprintf(s,sizeof(s),"%lu / %d",(unsigned long)count(vals[i],at,repRowMs),g.topFloors);
  else snprintf(s,sizeof(s),"%lu",(unsigned long)count(vals[i],at,repRowMs));
  c.setTextColor(inkRed);c.setCursor(256-textW(s,1),y);c.print(s);
 }
 if(g.floors>=g.topFloors&&T>=repStarsAt)menuArt(c,258,170,MA::starOn);
 // A new best: the medal on the score box's corner, swinging in.
 if(newBest&&T>=repMedalAt){
  const uint32_t a=T-repMedalAt;
  reportArt(c,240,64-(a<150?int(8-a*8/150):0),RP::medal);
 }
 // A good shift: the paw stamp slammed down (a touch bigger and lifted for a moment).
 if(good&&T>=repStampAt){
  const uint32_t a=T-repStampAt;
  reportArt(c,180+(a<70?-2:0),181+(a<70?-3:0),RP::stamp);
 }
 // The receptionist behind the desk.
 const int ox=279,oy=170;
 if(T<repStarsAt)receptionArt(c,ox,oy,RA::otterIdle);
 else if(stars>=3)reportArt(c,ox,oy,((now/450)&1)?RP::cheer:RP::clap);
 else if(stars==2)reportArt(c,ox,oy,RP::clipboard);
 else reportArt(c,ox,oy,RP::sigh);
 if(T>=repHintAt&&((now/450)&1)){
  const char* h="A: AGAIN   B: MENU";
  c.setTextSize(1);c.setTextColor(rgb(60,24,20));c.setCursor(161-textW(h,1)/2,227);c.print(h);
  c.setTextColor(rgb(252,230,190));c.setCursor(160-textW(h,1)/2,226);c.print(h);
 }
}
// Sounds for the report's moments crossed between two frames (ms since the card began).
static void reportSounds(Beeper& bp,const LR::Game& g,bool newBest,uint32_t from,uint32_t to){
 auto crossed=[&](uint32_t at){at+=reportDropMs;return from<at&&to>=at;};
 if(from<reportDropMs&&to>=reportDropMs){bp.push(150,40);bp.push(110,70);}        // The card lands.
 const int stars=reportStars(g);
 for(int i=0;i<stars;++i)if(crossed(repStarsAt+i*repStarGap)){bp.push(uint16_t(1319+i*262),60);bp.push(uint16_t(1760+i*262),90);}
 if(newBest&&crossed(repMedalAt))for(uint16_t h:{1568,2093,2637})bp.push(h,80);
 if(stars>=2&&crossed(repStampAt)){bp.push(98,50);bp.push(82,90);}                    // Thump.
 // Ticks while the score counts.
 if(to>=reportDropMs+repScoreAt&&from<reportDropMs+repScoreAt+repScoreMs&&(to/90)!=(from/90)&&!bp.busy())gameTone(BUZZER,2400,4);
}

// ---- Input -----------------------------------------------------------------------------
// Crank travel for this frame in world pixels, with the AS5600 noise filtered out.
struct Crank {
 float acc=0;uint32_t movedAt=0;
 float take(uint32_t now){
#ifdef REAL_P4
  acc+=Hardware::dialDelta();
#else
  acc+=float(encDelta());
#endif
  const bool moving=now-movedAt<150;
  if(fabsf(acc)<(moving?0.04f:0.3f)){if(!moving)acc*=0.9f;return 0;}
  const float d=acc;acc=0;movedAt=now;
  return d*pxPerUnit;
 }
 void reset(){
#ifdef REAL_P4
  Hardware::dialDelta();
#else
  encDelta();
#endif
  acc=0;movedAt=0;
 }
};
static int padDir(){
#ifdef REAL_P4
 const uint16_t held=Hardware::snapshot().held;
 return !!(held&Controls::Up)-!!(held&Controls::Down);
#else
 return (digitalRead(DPAD_UP)==LOW)-(digitalRead(DPAD_DOWN)==LOW);
#endif
}

static GFXcanvas16* frame(){
 static GameCanvas16* canvas=nullptr;static bool tried=false;
 if(!tried){tried=true;canvas=new GameCanvas16(320,240);if(!canvas->getBuffer()){delete canvas;canvas=nullptr;}}
 return canvas;
}
static void show(GFXcanvas16& c){tft.drawRGBBitmap(0,0,c.getBuffer(),320,240);}

static void sounds(uint16_t ev,Beeper& bp,Fx& fx,const LR::Game& g,uint32_t now){
 if(ev&LR::EvGameOver){bp.clear();for(uint16_t h:{784,659,523,392})bp.push(h,170);return;}
 if(ev&LR::EvAngry){bp.push(233,90);bp.push(185,170);fx.hurt=true;fx.hurtAt=now;}
 if(ev&LR::EvLevel){
  if(ev&LR::EvNewFloor){bp.push(98,60);bp.push(82,60);bp.push(110,50);}   // Building rumble.
  for(uint16_t h:{1047,1319,1568,2093})bp.push(h,70);
  char s[24];
  if(ev&LR::EvNewFloor){snprintf(s,sizeof(s),"NEW FLOOR %d!",g.floors);newFloorIdx=g.floors-1;newFloorAt=now;}
  if(ev&LR::EvTopFloor){
   char t[24];
   snprintf(t,sizeof(t),"TOP FLOOR!");
   fx.sayLater(t,now+1800);
  }
  else snprintf(s,sizeof(s),"LEVEL %d!",g.level);
  fx.say(s,now);
 }else if(ev&LR::EvDeliver){bp.push(1568,40);bp.push(2093,70);}
 if(ev&LR::EvDoorOpen){bp.push(1319,70);bp.push(1047,110);}
 if(ev&LR::EvBoard)bp.push(988,30);
 if(ev&LR::EvDoorClose)bp.push(660,25);
 if(ev&LR::EvSlide){bp.push(1568,25);bp.push(2093,25);bp.push(2637,40);}
 if((ev&LR::EvPassFloor)&&!bp.busy())gameTone(BUZZER,1800,5);
 if(ev&LR::EvFloodWarn){for(uint16_t h:{523,392,523,392})bp.push(h,90);fx.say("THE POND RISES!",now);}
 if(ev&LR::EvFlood){for(uint16_t h:{147,131,117,110})bp.push(h,110);}
 if(ev&LR::EvThrow){for(uint16_t h:{1760,1480,1240,1040,880})bp.push(h,70);bp.push(196,60);bp.push(147,110);}   // Whoosh, then bonk.
}

enum Outcome { Again, ToMenu, Quit };

// Every shift rolls its time of day: morning, day or night, and says so.
static void startShift(LR::Game& g,Fx& fx,uint32_t now){
 g.mood=uint8_t(random(0,3));
 static const char* names[3]={"GOOD MORNING!","DAY SHIFT!","NIGHT SHIFT!"};
 fx.say(names[g.mood],now);
}

static void bestKey(char* k,int stage,int diff){
 // The very first version kept one score as "best": that is the morning, normal.
 if(stage==0&&diff==1)snprintf(k,8,"best");else snprintf(k,8,"b%d%d",stage,diff);
}
static void loadProgress(Preferences& saves,Progress& pr){
 pr.open=int(saves.getUInt("open",1));if(pr.open<1)pr.open=1;if(pr.open>LR::stageCount)pr.open=LR::stageCount;
 pr.done=uint16_t(saves.getUInt("done",0));
 for(int i=0;i<LR::stageCount;++i)for(int d=0;d<LR::diffCount;++d){char k[8];bestKey(k,i,d);pr.best[i][d]=saves.getUInt(k,0);}
}

// One round: the menu first (unless replaying), then the shift. stage and diff are kept
// between rounds.
static Outcome play(Preferences& saves,int& stage,int& diff,bool menu){
 GFXcanvas16* canvas=frame();
 if(!canvas)return Quit;
 GFXcanvas16& cv=*canvas;
 Progress pr;loadProgress(saves,pr);
 if(stage>=LR::stagesReady)stage=LR::stagesReady-1;
 const uint32_t seed=uint32_t(random(1,0x7fffffff));
 LR::Game g;g.start(seed,stage,diff);
 enum State { Menu, Ringing, Playing, Paused, Result } state=menu?Menu:Playing;
 Desk dk;uint32_t ringEnd=0;
 View v;Fx fx;Beeper bp;Crank crank;
 uint32_t last=millis(),lastFrame=0;
 bool newBest=false,snap=true;uint32_t resultAt=0,reportSeen=0;
 float pick=0;                          // Crank travel toward the next menu row.
 confirmClick();backClick();crank.reset();
 if(!menu){startShift(g,fx,millis());bp.push(1047,60);bp.push(1568,90);}
 while(true){
  const uint32_t now=millis();
  if(now-lastFrame<frameMs){delay(1);continue;}
  lastFrame=now;
  systemService();
  if(gamesMenuRequested){gameNoTone(BUZZER);return Quit;}
  const bool a=confirmClick(),b=backClick();
  float move=crank.take(now);
  const uint32_t after=millis();
  uint32_t dt=after-last;last=after;if(dt>100)dt=100;   // Time spent in the system menu doesn't count.
  move+=padDir()*padSpeed*dt;
  bp.update(now);
  int step=0;
  if(state==Menu){
   pick+=move;
   if(pick>=14){step=-1;pick=0;}else if(pick<=-14){step=1;pick=0;}
  }else pick=0;
  switch(state){
   case Menu:
    if(!dk.onDesk){
     if(b){gameNoTone(BUZZER);return Quit;}
     if(step&&stage+step>=0&&stage+step<LR::stageCount){stage+=step;dk.lookAt=now;bp.push(1319,20);}
     if(a){
      if(stage<LR::stagesReady){dk.onDesk=true;pick=0;g.start(seed,stage,diff);bp.push(1568,30);}
      else{bp.push(196,80);bp.push(165,120);}   // Locked.
     }
    }else{
     if(b){dk.onDesk=false;pick=0;bp.push(988,30);break;}
     if(step&&diff+step>=0&&diff+step<LR::diffCount){diff+=step;g.start(seed,stage,diff);dk.lookAt=now;bp.push(1319,20);}
     if(a){state=Ringing;dk.ringAt=now;ringEnd=now+650;bp.push(2637,40);bp.push(2093,260);}
    }
    break;
   case Ringing:
    if(int32_t(now-ringEnd)>=0){state=Playing;startShift(g,fx,now);bp.push(1047,60);bp.push(1568,90);crank.reset();move=0;}
    break;
   case Paused:
    if(b){gameNoTone(BUZZER);return ToMenu;}
    if(a){state=Playing;crank.reset();move=0;}
    break;
   case Result:{
    // Buttons once the card is down, so a late press from the shift doesn't skip it.
    const uint32_t since=now-resultAt,ready=reportPauseMs+reportDropMs+300;
    if(since>=ready&&a)return Again;
    if(since>=ready&&b){gameNoTone(BUZZER);return ToMenu;}
    const uint32_t cur=since>reportPauseMs?since-reportPauseMs:0;
    if(cur>reportSeen)reportSounds(bp,g,newBest,reportSeen,cur);
    reportSeen=cur;
    break;
   }
   case Playing:{
    if(b){state=Paused;bp.clear();gameNoTone(BUZZER);break;}
    g.advance(dt,move);
    const uint16_t ev=g.events;
    // Every otter delivered this frame gets its own "+N" over its head.
    for(const auto& q:g.people)if(q.fresh){
     char s[8];snprintf(s,sizeof(s),"+%u",unsigned(q.points));
     fx.pop(q.x,q.floor*LR::floorH,s,q.vip||q.guest?gold:white,now);
    }
    sounds(ev,bp,fx,g,now);
    if(ev&LR::EvTopFloor){
     // Built to the top: a star, and the next shift opens.
     pr.done|=uint16_t(1u<<(g.stage*LR::diffCount+g.diff));saves.putUInt("done",pr.done);
    }
    if(g.over){
     state=Result;resultAt=now;reportSeen=0;
     uint32_t& best=pr.best[stage][diff];
     newBest=g.score>best;
     if(newBest){best=g.score;char k[8];bestKey(k,stage,diff);saves.putUInt(k,best);}
    }
    break;
   }
  }
  aim(v,g,snap);snap=false;
  v.track(g,now,state==Playing?dt:0);
  if(state==Menu||state==Ringing)drawReception(cv,stage,diff,dk,pr,now);
  else{
   drawScene(cv,g,v,fx,pr.best[stage][diff],now);
   if(state==Paused)pausePanel(cv);
   else if(state==Result)drawReport(cv,g,pr.best[stage][diff],newBest,now-resultAt>reportPauseMs?now-resultAt-reportPauseMs:0,now);
  }
  show(cv);
 }
}

static const uint16_t* cover(const uint16_t* fallback){
 static GameCanvas16 canvas(272,204);
 static bool painted=false;
 if(!canvas.getBuffer())return fallback;
 if(!painted){drawCover(canvas);painted=true;}
 return canvas.getBuffer();
}
}

static void runLiftRush(){
 namespace UI=LiftRushUI;
 Preferences saves;saves.begin("liftrush",false);
 gameNoTone(BUZZER);
#ifndef REAL_P4
 nightOwnsDpad=true;   // The D-pad drives the lift instead of turning the menu encoder.
#endif
 int stage=0,diff=1;bool menu=true;
 while(!gamesMenuRequested){
  const UI::Outcome o=UI::play(saves,stage,diff,menu);
  if(o==UI::Quit)break;
  menu=o==UI::ToMenu;
 }
#ifndef REAL_P4
 nightOwnsDpad=false;
#endif
 gameNoTone(BUZZER);
 saves.end();
 confirmClick();backClick();encDelta();
}
