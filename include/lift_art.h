#pragma once
#include <string.h>
#include "lift_core.h"
#include "lift_otter_art.h"
#include "lift_house_art.h"
#include "lift_lodge_art.h"
#include "lift_cover_art.h"
// Lift Rush look: palette, the otter sprite and the games-menu cover. Shared by the game
// and the menu; drawing goes through any Adafruit_GFX target.
namespace LiftRushUI {
namespace LR=LiftRush;
constexpr uint16_t rgb(uint8_t r,uint8_t g,uint8_t b){return ((r&248)<<8)|((g&252)<<3)|(b>>3);}
static uint16_t mix(uint16_t a,uint16_t b,int t){
 if(t<=0)return a;if(t>=256)return b;
 const int r=((a>>11)*(256-t)+(b>>11)*t)>>8;
 const int g=(((a>>5)&63)*(256-t)+((b>>5)&63)*t)>>8;
 const int bl=((a&31)*(256-t)+(b&31)*t)>>8;
 return uint16_t((r<<11)|(g<<5)|bl);
}

// ---- Palette ---------------------------------------------------------------------------
// One bright colour per floor: the plaque, the otter's wish bubble and the minimap agree.
static const uint16_t floorColor[LR::maxFloors]={
 rgb(236,92,96), rgb(246,152,64), rgb(232,196,58), rgb(112,190,92),
 rgb(64,182,178), rgb(84,134,230), rgb(156,104,222), rgb(232,112,178)};
constexpr uint16_t cream=rgb(252,242,222), wood=rgb(150,98,66), woodLight=rgb(186,132,90),
 woodDark=rgb(104,66,46), brick=rgb(206,124,104), brickDark=rgb(168,92,80),
 shaft=rgb(58,52,72), rail=rgb(92,86,108), cable=rgb(34,30,40),
 carRed=rgb(206,66,78), carDark=rgb(150,40,56), cabin=rgb(255,228,176), brass=rgb(230,186,84),
 brassDark=rgb(170,128,52), grass=rgb(118,184,96), soil=rgb(122,88,64),
 hud=rgb(48,40,64), hudLine=rgb(84,72,108), ink=rgb(44,34,46), white=rgb(255,252,246),
 heartOn=rgb(240,84,108), heartOff=rgb(94,80,110), textDim=rgb(176,164,196),
 good=rgb(110,206,96), warn=rgb(244,196,60), bad=rgb(240,80,80), gold=rgb(250,204,64),
 panelFill=rgb(255,244,226), panelLine=rgb(206,66,78);
// Otter colours, and one scarf colour per otter "look".
constexpr uint16_t otLine=rgb(84,52,36), otBody=rgb(156,100,64), otCream=rgb(244,220,180),
 otEye=rgb(30,22,22), otNose=rgb(60,36,30), otCheek=rgb(244,146,150), otPaw=rgb(110,70,46),
 otShell=rgb(255,196,206), otShellLine=rgb(226,140,160);
static const uint16_t scarf[6]={rgb(232,72,84),rgb(72,140,232),rgb(96,190,104),rgb(250,196,52),rgb(170,110,230),rgb(60,190,196)};

static uint16_t patienceColor(float f){
 if(f>0.5f)return mix(warn,good,int((f-0.5f)*2*256));
 return mix(bad,warn,int(f*2*256));
}
// Sky behind the windows and the roof: day, then sunset, then night as levels go up.
static uint16_t skyAt(int level,int y){
 static const uint16_t top[3]={rgb(118,186,236),rgb(108,92,176),rgb(22,26,64)};
 static const uint16_t low[3]={rgb(206,232,246),rgb(250,170,122),rgb(64,58,112)};
 const int phase=level<=2?0:level<=4?1:2;
 return mix(top[phase],low[phase],y*256/240);
}

// ---- The otter -------------------------------------------------------------------------
// Side-view sprite from assets/lift/otter_sheet.webp (scripts/build_lift_otters.py), facing
// right. Every otter has a slightly different fur tint so a queue doesn't look cloned.
using Pose=LiftOtterArt::Frame;
constexpr int otterW=LiftOtterArt::width, otterH=LiftOtterArt::height;
static const uint16_t* otterPalette(int look){
 static uint16_t pal[6][16];static bool ready=false;
 if(!ready){
  static const uint8_t tint[6][3]={{0,0,0},{230,140,70},{120,110,120},{90,60,40},{200,170,130},{150,90,70}};
  static const int amount[6]={0,46,52,60,54,40};
  for(int k=0;k<6;++k)for(int i=1;i<16;++i){
   const uint8_t* c=LiftOtterArt::palette[i];
   const uint16_t base=rgb(c[0],c[1],c[2]);
   // Only the fur (brown, mid brightness) is tinted; eyes, outline, cream and pink stay.
   const bool fur=c[0]>c[2]+40&&c[1]<c[0]&&c[0]<205&&c[0]>90;
   pal[k][i]=fur?mix(base,rgb(tint[k][0],tint[k][1],tint[k][2]),amount[k]):base;
  }
  ready=true;
 }
 return pal[look%6];
}
// Snow on the next otter drawn: 0 none, up to 255 a full cap on its head (fewer columns as
// it is shaken off). Set by the renderer just before the call, cleared by it.
static int otterSnow=0;
// (cx, foot): centre bottom of the sprite. flip: face left.
template<class D> static void otter(D& d,int cx,int foot,int look,Pose f,bool flip,bool vip,uint32_t now=0){
 const uint16_t* pal=otterPalette(look);
 const int x0=cx-otterW/2,y0=foot-otterH;
 for(int y=0;y<otterH;++y){
  const uint8_t* row=LiftOtterArt::pixels[f][y];
  for(int x=0;x<otterW;++x){
   const uint8_t v=row[x];if(!v)continue;
   d.drawPixel(flip?x0+otterW-1-x:x0+x,y0+y,pal[v]);
  }
 }
 if(otterSnow>0){
  // A cap on the head: the topmost pixel of each column near the top of the head turns
  // white with one more on top; as it's shaken off, columns go one by one.
  int headTop=otterH;
  for(int x=0;x<otterW;++x)for(int y=0;y<otterH;++y)if(LiftOtterArt::pixels[f][y][x]){if(y<headTop)headTop=y;break;}
  for(int x=0;x<otterW;++x){
   if(((x*37)%11)*24>=otterSnow)continue;
   int y=0;while(y<otterH&&!LiftOtterArt::pixels[f][y][x])++y;
   if(y>=otterH||y>headTop+4)continue;
   const int sx=flip?x0+otterW-1-x:x0+x;
   d.drawPixel(sx,y0+y,rgb(240,246,255));
   if(y>headTop+1||(x&1))d.drawPixel(sx,y0+y-1,rgb(214,226,246));
  }
 }
 if(vip){   // A twinkling golden star over the head.
  const int sx=cx+(flip?-5:5),sy=foot-27,r=(now/250)&1?3:2;
  d.drawFastHLine(sx-r,sy,2*r+1,gold);d.drawFastVLine(sx,sy-r,2*r+1,gold);d.drawPixel(sx,sy,white);
 }
}
// Belly-slide frames (dive, slide 1/2, get up), same palette and tint as the otter.
template<class D> static void otterSlide(D& d,int cx,int foot,int look,LiftOtterArt::Slide f,bool flip){
 const uint16_t* pal=otterPalette(look);
 constexpr int w=LiftOtterArt::slideWidth,h=LiftOtterArt::slideHeight;
 const int x0=cx-w/2,y0=foot-h;
 for(int y=0;y<h;++y){
  const uint8_t* row=LiftOtterArt::slidePixels[f][y];
  for(int x=0;x<w;++x){
   const uint8_t v=row[x];if(!v)continue;
   d.drawPixel(flip?x0+w-1-x:x0+x,y0+y,pal[v]);
  }
 }
}
// Wish bubble over the head: the floor number in that floor's colour, patience above it.
template<class D> static void bubble(D& d,int cx,int foot,int floor,float patience,bool mad,bool blink,bool vip){
 const int y=foot-(vip?40:36);
 const uint16_t fill=mad?bad:floorColor[floor];
 d.fillRoundRect(cx-6,y,13,11,3,fill);
 d.drawRoundRect(cx-6,y,13,11,3,blink?white:mix(fill,ink,110));
 d.drawPixel(cx,y+11,fill);d.drawPixel(cx-1,y+11,fill);
 d.setTextSize(1);d.setTextColor(white);d.setCursor(cx-2,y+2);
 if(mad)d.print('!');else d.print(char('1'+floor));
 if(!mad){
  d.fillRect(cx-6,y-4,13,3,ink);
  const int w=int(11*patience+0.5f);
  if(w>0)d.fillRect(cx-5,y-3,w,1,patienceColor(patience));
 }
}
// ---- The house ----------------------------------------------------------------------
// Pieces of assets/lift/house.png (scripts/build_lift_house.py): roof, three storeys that
// stack in any number, the foundation, and the cabin. All opaque, one shared palette.
// The light of the stage's time of day: 0 morning, 1 day, 2 night. The palettes come from
// assets/lift/house_moods.webp (scripts/build_lift_house.py); lights glow at night.
static int houseMood=1;
// The buildings, one per location: the otters' house and the beavers' lodge. Same grid
// (width, storey height, roof and base rows), each with its own pieces and palettes. The
// lift cabin is the house's and is always drawn in the house's palette.
struct HouseArt {
 int colours; const uint8_t* palette; const uint8_t* moods;   // moods: [3][colours][3]
 const uint8_t *roof,*band0,*band1,*band2,*base;
 bool stairs;    // Stairs, wing windows, a cornice: snow caps, frost and the garland go there.
 int water;      // Palette index of the pond under it, -1 for none.
};
static_assert(LiftLodgeArt::width==LiftHouseArt::width&&LiftLodgeArt::bandH==LiftHouseArt::bandH&&
              LiftLodgeArt::roofH==LiftHouseArt::roofH&&LiftLodgeArt::baseH==LiftHouseArt::baseH,"same grid");
static const HouseArt houseArts[2]={
 {LiftHouseArt::colours,&LiftHouseArt::palette[0][0],&LiftHouseArt::moods[0][0][0],&LiftHouseArt::roof[0][0],
  &LiftHouseArt::band0[0][0],&LiftHouseArt::band1[0][0],&LiftHouseArt::band2[0][0],&LiftHouseArt::base[0][0],true,-1},
 {LiftLodgeArt::colours,&LiftLodgeArt::palette[0][0],&LiftLodgeArt::moods[0][0][0],&LiftLodgeArt::roof[0][0],
  &LiftLodgeArt::band0[0][0],&LiftLodgeArt::band1[0][0],&LiftLodgeArt::band2[0][0],&LiftLodgeArt::base[0][0],false,LiftLodgeArt::water}};
static int houseKind=0;                         // Which of houseArts is drawn.
static const HouseArt& houseArt(){return houseArts[houseKind<0||houseKind>1?0:houseKind];}
static const uint16_t* housePalette(){
 static uint16_t pal[2][3][256];static bool ready=false;
 if(!ready){
  for(int h=0;h<2;++h)for(int m=0;m<3;++m)for(int i=0;i<houseArts[h].colours;++i){
   const uint8_t* c=houseArts[h].moods+(m*houseArts[h].colours+i)*3;pal[h][m][i]=rgb(c[0],c[1],c[2]);
  }
  ready=true;
 }
 return pal[houseKind<0||houseKind>1?0:houseKind][houseMood<0?0:houseMood>2?2:houseMood];
}
// The cabin belongs to the house's art: draw it with that palette whatever the location.
struct HouseCabinPalette { int saved; HouseCabinPalette():saved(houseKind){houseKind=0;} ~HouseCabinPalette(){houseKind=saved;} };
template<class D> static void housePiece(D& d,int x0,int y0,int w,int h,const uint8_t* px,int clipH){
 const uint16_t* pal=housePalette();
 for(int y=0;y<h;++y){
  const int sy=y0+y;if(sy<0||sy>=clipH)continue;
  const uint8_t* row=px+y*w;
  for(int x=0;x<w;++x)d.drawPixel(x0+x,sy,pal[row[x]]);
 }
}
// A canvas gets whole rows written straight into its buffer: the house covers the screen.
static void housePiece(GFXcanvas16& d,int x0,int y0,int w,int h,const uint8_t* px,int clipH){
 const uint16_t* pal=housePalette();
 uint16_t* buf=d.getBuffer();const int W=d.width(),H=d.height()<clipH?d.height():clipH;
 const int xa=x0<0?-x0:0,xb=x0+w>W?W-x0:w;
 for(int y=0;y<h;++y){
  const int sy=y0+y;if(sy<0||sy>=H)continue;
  const uint8_t* row=px+y*w;uint16_t* out=buf+sy*W+x0;
  for(int x=xa;x<xb;++x)out[x]=pal[row[x]];
 }
}
// The whole house with its ground floor surface on screen row groundY. Storeys cycle
// through the three painted ones, ground storey first.
template<class D> static void drawHouse(D& d,int groundY,int floors,int clipH){
 namespace H=LiftHouseArt;
 const HouseArt& a=houseArt();
 housePiece(d,0,groundY+1,H::width,H::baseH,a.base,clipH);
 for(int f=0;f<floors;++f){
  const int top=groundY-f*H::bandH-(H::bandH-1);
  if(top>clipH||top+H::bandH<0)continue;
  const uint8_t* band=f%3==0?a.band0:f%3==1?a.band1:a.band2;
  housePiece(d,0,top,H::width,H::bandH,band,clipH);
 }
 const int roofTop=groundY-(floors-1)*H::bandH-(H::bandH-1)-(H::roofH-7);
 housePiece(d,0,roofTop,H::width,H::roofH,a.roof,clipH);
}
// Floor numbers on the inner columns, beside the shaft on both halls.
static const uint16_t digit3x5[10]={0x7B6F,0x2C97,0x73E7,0x73CF,0x5BC9,0x79CF,0x79EF,0x7249,0x7BEF,0x7BCF};
template<class D> static void tinyNumber(D& d,int x,int y,uint32_t n,uint16_t c,int scaleX=1){
 char s[12];snprintf(s,sizeof(s),"%lu",(unsigned long)n);
 for(int i=0;s[i];++i,x+=4*scaleX){
  const uint16_t g=digit3x5[s[i]-'0'];
  for(int r=0;r<5;++r)for(int k=0;k<3;++k)if(g&(1<<(14-r*3-k)))d.fillRect(x+k*scaleX,y+r,scaleX,1,c);
 }
}
static int tinyWidth(uint32_t n,int scaleX=1){char s[12];snprintf(s,sizeof(s),"%lu",(unsigned long)n);return int(strlen(s))*4*scaleX-scaleX;}
template<class D> static void floorPlaque(D& d,int cx,int y,int floor){
 const uint16_t c=floorColor[floor];
 d.fillRoundRect(cx-4,y,9,9,2,c);d.drawRoundRect(cx-4,y,9,9,2,mix(c,ink,130));
 tinyNumber(d,cx-1,y+2,uint32_t(floor+1),white);
}
template<class D> static void miniHeart(D& d,int x,int y,uint16_t c){
 static const uint8_t rows[5]={0x50,0xF8,0xF8,0x70,0x20};
 for(int r=0;r<5;++r)for(int b=0;b<5;++b)if(rows[r]&(0x80>>b))d.drawPixel(x+b,y+r,c);
}
template<class D> static void heart(D& d,int x,int y,uint16_t c){
 static const uint8_t rows[7]={0x66,0xFF,0xFF,0xFF,0x7E,0x3C,0x18};
 for(int r=0;r<7;++r)for(int b=0;b<8;++b)if(rows[r]&(0x80>>b))d.drawPixel(x+b,y+r,c);
}
template<class D> static void shadowText(D& d,int x,int y,const char* s,int size,uint16_t fg,uint16_t sh){
 d.setTextSize(size);d.setTextColor(sh);d.setCursor(x+1,y+1);d.print(s);
 d.setTextColor(fg);d.setCursor(x,y);d.print(s);
}
static int textW(const char* s,int size){return int(strlen(s))*6*size-size;}

// ---- Games-menu cover, 272 x 204 -------------------------------------------------------
// The cover picture with its title (assets/lift/cover.png, scripts/build_lift_cover.py).
template<class D> static void drawCover(D& d){
 uint16_t pal[128];
 for(int i=0;i<128;++i){const uint8_t* k=LiftCoverArt::palette[i];pal[i]=rgb(k[0],k[1],k[2]);}
 for(int y=0;y<LiftCoverArt::height;++y)for(int x=0;x<LiftCoverArt::width;++x)d.drawPixel(x,y,pal[LiftCoverArt::pixels[y][x]]);
}
}
