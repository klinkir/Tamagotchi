#pragma once

namespace NightWindow {
using NightUI::Box;
using NightUI::pixelBit;
using NightUI::screen;
using NightUI::sprite;

constexpr Box opening={45,57,277,164};
constexpr int screenWidth=320,screenHeight=240,rowBytes=40;
constexpr uint32_t leanDelay=260;
constexpr float glanceRate=13.0f,returnRate=19.0f,leanRate=12.0f;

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
 int sourceX(int x) const{return constrain(int(originX+(x+.5f)/scale),0,screenWidth-1);}
 int sourceY(int y) const{return constrain(int(originY+(y+.5f)/scale),0,screenHeight-1);}
};

static Projection projection(float scale,float x,float y){
 return {scale,160+x-160/scale,110+y-110/scale};
}

static Projection frameProjection(float zoom,float lookX,float lookY){
 return projection(1+.36f*zoom,lookX*21,lookY*12);
}

static Projection outsideProjection(float zoom,float lookX,float lookY){
 return projection(1+.27f*zoom,lookX*44,lookY*43);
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

static void street(GFXcanvas1& c,Box hole,const Projection& p){
 const int left=max(0,hole.l),right=min(screenWidth,hole.r);
 uint16_t xMap[screenWidth];
 for(int x=left;x<right;++x)xMap[x]=p.sourceX(x);
 for(int y=max(0,hole.t);y<min(screenHeight,hole.b);++y){
  auto* row=c.getBuffer()+y*rowBytes;
  const int sy=p.sourceY(y);
  // Sparse, world-anchored highlights keep the street behind the face in the one-bit palette.
  for(int x=left;x<right;++x){
   const int sx=xMap[x];
   const bool light=((sx+2*(sy&1))&3)==0&&pixelBit(NightArt::city.bits,rowBytes,sx,sy);
   writeBit(row,x,light);
  }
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

struct Placement {int8_t x;uint8_t eyes,mouth;};
// Vertical landmarks are in each original portrait's pixel coordinates.
static constexpr Placement visitorsAtWindow[]={
 {-48,73,133},{63,83,125},{-63,100,134},{45,86,123},{-65,69,119},
 {57,58,111},{-51,68,108},{56,82,121},{-57,114,123},{55,59,133},
 {-53,96,138},{58,103,122},{-47,79,108},{53,124,141},{-60,107,129},
 {47,88,149},{-50,29,124},{56,135,69},{-57,99,122},{50,122,146},
 {-50,85,99},{54,73,96},{-54,70,138},{48,100,143},{-49,68,120}
};

static Box visitorBox(uint8_t id,const Projection& outside){
 const auto& guest=visitorsAtWindow[id];
 const auto& art=NightArt::visitors[id].portrait;
 const float shape=min(145.0f/art.h,166.0f/art.w);
 const int height=lroundf(art.h*shape*outside.scale),width=lroundf(art.w*shape*outside.scale);
 const float eyeHeight=148-min(12.0f,abs(int(guest.mouth)-guest.eyes)*.17f);
 const int center=outside.x(160+guest.x);
 const int top=outside.y(eyeHeight-guest.eyes*shape);
 return {center-width/2,top,center-width/2+width,top+height};
}

static void draw(GFXcanvas1& c,const Night::Visit& visit,float zoom,float lookX,float lookY,
                 int shake,NightFace::Pose face){
 const Projection near=frameProjection(zoom,lookX,lookY);
 const Box hole=near.box(opening);
 const Box clip={max(0,hole.l),max(0,hole.t),min(screenWidth,hole.r),min(screenHeight,hole.b)};
 frame(c,near);
 const Box sign=near.box({46,179,139,230});
 NightSceneUI::windowPlate(c,visit,sign.l,sign.t,sign.r-sign.l,sign.b-sign.t);
 if(visit.shutter>0){
  const Projection outside=outsideProjection(zoom,lookX,lookY);
  street(c,clip,outside);
  const Box guest=visitorBox(visit.id,outside);
  auto art=NightArt::visitors[visit.id].portrait;
  art.mask=NightFace::tableMasks[visit.id];
  sprite(c,art,guest.l,guest.t,guest.r-guest.l,guest.b-guest.t,clip,
         NightUI::visitorLids(visit.id,face),NightUI::visitorMouth(visit.id,face));
 }
 if(visit.shutter<100){
  const int pad=3,travel=opening.b-opening.t+pad;
  const float bottom=opening.t+travel*(100-visit.shutter)/100.0f+shake;
  const int height=lroundf((opening.b-opening.t+2*pad)*near.scale);
  const int left=near.x(opening.l-pad),right=near.x(opening.r+pad);
  sprite(c,NightArt::shutter,left,near.y(bottom)-height,right-left,height,clip);
 }
 restoreCorners(c,hole,near);
}
}
