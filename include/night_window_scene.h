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

static constexpr Placement accountantAtWindow={-58,112,145};

static Box guestBox(const Placement& guest,const NightArt::Sprite& art,const Projection& outside){
 const float shape=min(145.0f/art.h,166.0f/art.w);
 const int height=lroundf(art.h*shape*outside.scale),width=lroundf(art.w*shape*outside.scale);
 const float eyeHeight=148-min(12.0f,abs(int(guest.mouth)-guest.eyes)*.17f);
 const int center=outside.x(160+guest.x);
 const int top=outside.y(eyeHeight-guest.eyes*shape);
 return {center-width/2,top,center-width/2+width,top+height};
}

static Box visitorBox(uint8_t id,const Projection& outside){
 return guestBox(visitorsAtWindow[id],NightArt::visitors[id].portrait,outside);
}

// The accountant's calculator rises from below the sill into the right of the opening,
// bumps the glass, and shows his sum. The dial enters the answer on its second line.
static void calculator(GFXcanvas1& c,const Night::Visit& v,const Projection& near,Box clip){
 namespace Art=NightAccountantArt;
 const float push=NightUI::ease(v.calculatorAge/float(Night::calculatorPushDuration));
 const float withdraw=v.answered?NightUI::ease((v.answerAge-650.0f)/400):0;
 const float rise=push*(1-withdraw);
 if(rise<=0)return;
 const float since=float(v.calculatorAge)-Night::calculatorPushDuration;
 const float bump=since>0&&since<160?3*sinf(since/160*3.14159265f):0;
 const float worldTop=opening.b+2+(opening.t+9-opening.b-2)*rise+bump;
 const int x=near.x(150),y=near.y(worldTop);
 const int w=lroundf(Art::calculator.w*near.scale),h=lroundf(Art::calculator.h*near.scale);
 sprite(c,Art::calculator,x,y,w,h,clip);
 const Box glass={x+Art::screenL*w/Art::calculator.w,y+Art::screenT*h/Art::calculator.h,
                  x+Art::screenR*w/Art::calculator.w,y+Art::screenB*h/Art::calculator.h};
 // Text is not clipped, so write only once the whole screen is inside the opening.
 if(glass.t<clip.t||glass.b>clip.b||glass.l<clip.l||glass.r>clip.r)return;
 char lines[2][8];
 if(v.answered)snprintf(lines[0],sizeof(lines[0]),"%s",v.answerOk?"OK":"ERROR");
 else snprintf(lines[0],sizeof(lines[0]),"%d%c%d",v.sumA,v.minus?'-':'+',v.sumB);
 if(v.calculatorAge>=Night::calculatorPushDuration)snprintf(lines[1],sizeof(lines[1]),"=%d",v.guess);
 else lines[1][0]=0;
 c.setTextSize(2);c.setTextColor(0);
 const int lineStep=(glass.b-glass.t)/2;
 for(int i=0;i<2;++i){
  const int width=strlen(lines[i])*12;
  c.setCursor(glass.r-3-width,glass.t+1+i*lineStep);
  c.print(lines[i]);
 }
 // A blinking cursor under the number while he waits for the answer.
 if(v.calculatorReady()&&(v.age/350)%2==0){
  const int digits=strlen(lines[1])-1;
  c.fillRect(glass.r-3-digits*12,glass.t+1+lineStep+14,digits*12-2,2,0);
 }
}

// The cover is hinged along the top of the opening and swings toward the player.
// It is drawn in perspective from eye level (the middle of the opening): the face the
// player sees while closed foreshortens as it lifts, turns edge-on at about 83 degrees,
// and then the metal back of the cover shows above the opening.
constexpr float flapMaxAngle=1.658f;   // 95 degrees: a little past level, clear of the top 16 rows.
constexpr float flapFocal=450;         // Distance to the opening in pixels; smaller exaggerates depth.

// Shutter 0..100 to the swing angle. A hinged cover reveals the opening as 1-cos(angle),
// so this keeps the uncovered part growing about as evenly as the dial turns.
static float flapAngle(int shutter){
 const float p=constrain(shutter,0,100)/100.0f;
 return acosf(1-p)*flapMaxAngle/1.5708f;
}

static bool dither(int x,int y,int level){
 static constexpr uint8_t bayer[4][4]={{0,8,2,10},{12,4,14,6},{3,11,1,9},{15,7,13,5}};
 return bayer[y&3][x&3]<level;
}

static void flapBack(GFXcanvas1& c,int x,int y,float u,float across){
 // Riveted steel: half-tone plate, two ribs and a darker band near the hinge.
 bool white=dither(x,y,u<.12f?5:8);
 const float rib=fmodf(u*3,1);
 if(rib<.08f)white=false;else if(rib<.14f)white=true;
 if((across<.05f||across>.95f)&&fmodf(u*8,1)<.25f)white=false;
 c.drawPixel(x,y,white);
}

static void flap(GFXcanvas1& c,const Projection& near,int shutter,int shake,Box clip){
 const auto& art=NightArt::shutter;
 const int pad=3,stride=(art.w+7)/8;
 const float angle=flapAngle(shutter),s=sinf(angle),co=cosf(angle);
 const float f=flapFocal*near.scale;
 const float cx=near.x(160),cy=near.y((opening.t+opening.b)/2.0f);
 const float hinge=near.y(opening.t-pad)+(shutter?0:shake);
 const float left=near.x(opening.l-pad),right=near.x(opening.r+pad);
 const float length=(opening.b-opening.t+2*pad)*near.scale;
 // A point at u (0 at the hinge, 1 at the free edge) lies at height hinge+u*length*cos
 // and depth f-u*length*sin; project it to y = cy + (a+u*b)*f/(f-u*e).
 const float a=hinge-cy,b=length*co,e=length*s;
 const bool front=a*s+f*co>0;                 // Still facing the player, not yet past edge-on.
 const float edge=cy+(a+b)*f/(f-e);
 const int top=max(0,int(floorf(min(hinge,edge)))),bottom=min(screenHeight,int(ceilf(max(hinge,edge)))+1);
 // The front darkens as it turns away from the room light.
 const int shade=front?constrain(int(16*angle/1.45f)-6,0,8):0;
 for(int y=top;y<bottom;++y){
  const float t=(y+.5f-cy)/f,denom=b+t*e;
  if(fabsf(denom)<1e-4f)continue;
  const float u=(t*f-a)/denom;
  if(u<0||u>1)continue;
  const float scale=f/(f-u*e);
  const int xl=lroundf(cx+(left-cx)*scale),xr=lroundf(cx+(right-cx)*scale);
  // Below the hinge the cover is seen through the opening; above it, over the wall.
  const bool inside=y>=hinge;
  if(inside&&(y<clip.t||y>=clip.b))continue;
  const int from=max(inside?clip.l:0,xl),to=min(inside?clip.r:screenWidth,xr);
  const int sy=min(art.h-1,int(u*art.h));
  for(int x=from;x<to;++x){
   const float across=float(x-xl)/max(1,xr-xl);
   if(!front){flapBack(c,x,y,u,across);continue;}
   const int sx=min(art.w-1,int(across*art.w));
   if(art.mask&&!pixelBit(art.mask,stride,sx,sy))continue;
   bool white=pixelBit(art.bits,stride,sx,sy);
   if(white&&shade&&dither(x,y,shade))white=false;
   c.drawPixel(x,y,white);
  }
 }
 if(!shutter)return;
 // The cover's thickness along its free edge, and the hinge bar.
 const int ey=lroundf(edge),thick=max(1,int(2+3*s));
 for(int y=ey-(front?0:thick);y<ey+(front?thick:0);++y){
  if(y<0||y>=screenHeight)continue;
  const bool inside=y>=hinge;
  if(inside&&(y<clip.t||y>=clip.b))continue;
  const float scale=f/(f-e);
  const int xl=lroundf(cx+(left-cx)*scale),xr=lroundf(cx+(right-cx)*scale);
  c.drawFastHLine(max(inside?clip.l:0,xl),y,min(inside?clip.r:screenWidth,xr)-max(inside?clip.l:0,xl),y==ey?1:0);
 }
 const int hy=lroundf(hinge);
 c.drawFastHLine(lroundf(left),hy-1,lroundf(right-left),0);
 c.drawFastHLine(lroundf(left),hy,lroundf(right-left),0);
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
  if(visit.accountant()){
   const auto& art=NightAccountantArt::portrait;
   const Box guest=guestBox(accountantAtWindow,art,outside);
   sprite(c,art,guest.l,guest.t,guest.r-guest.l,guest.b-guest.t,clip);
   if(visit.inspected)calculator(c,visit,near,clip);
   flap(c,near,visit.shutter,shake,clip);
   restoreCorners(c,hole,near);
   return;
  }
  const Box guest=visitorBox(visit.id,outside);
  auto art=NightArt::visitors[visit.id].portrait;
  art.mask=NightFace::tableMasks[visit.id];
  sprite(c,art,guest.l,guest.t,guest.r-guest.l,guest.b-guest.t,clip,
         NightUI::visitorLids(visit.id,face),NightUI::visitorMouth(visit.id,face));
 }
 flap(c,near,visit.shutter,shake,clip);
 restoreCorners(c,hole,near);
}
}
