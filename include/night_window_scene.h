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

// The street outside is a bigger picture than the screen (NightStreet::margin to spare on
// every side), so even the furthest look round the window stays inside it.
static void street(GFXcanvas1& c,Box hole,const Projection& p){
 const int left=max(0,hole.l),right=min(screenWidth,hole.r);
 uint16_t xMap[screenWidth];
 for(int x=left;x<right;++x)
  xMap[x]=constrain(int(floorf(p.originX+(x+.5f)/p.scale))+NightStreet::margin,0,NightStreet::width-1);
 for(int y=max(0,hole.t);y<min(screenHeight,hole.b);++y){
  auto* row=c.getBuffer()+y*rowBytes;
  const int sy=constrain(int(floorf(p.originY+(y+.5f)/p.scale))+NightStreet::margin,0,NightStreet::height-1);
  // Sparse, world-anchored highlights keep the street behind the face in the one-bit palette.
  for(int x=left;x<right;++x){
   const int sx=xMap[x];
   const bool light=((sx+2*(sy&1))&3)==0&&pixelBit(NightStreet::bits,NightStreet::rowBytes,sx,sy);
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

// The cover is hinged along the top of the opening and swings toward the player.
// It is drawn in perspective from eye level (the middle of the opening): the face the
// player sees while closed foreshortens as it lifts, turns edge-on at about 83 degrees,
// and then the metal back of the cover shows above the opening.
constexpr float flapMaxAngle=1.658f;   // 95 degrees: a little past level; with its thick edge it stays clear of the top 6 rows.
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

// Sideways the near edge grows only a little: the true perspective made the raised cover
// look wider than the opening it closes.
static float flapWidthScale(float perspective){return 1+(perspective-1)*.15f;}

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
  const float scale=flapWidthScale(f/(f-u*e));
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
 // The cover is a thick steel slab: its free edge shows as a band, dark rims, a lit
 // bevel along the outer face, half-tone metal and rivets. It widens as the cover swings
 // up and the edge turns toward the player.
 const int ey=lroundf(edge),thick=max(6,int(lroundf((7+6*s)*near.scale)));
 const float scale=flapWidthScale(f/(f-e));
 const int xl=lroundf(cx+(left-cx)*scale),xr=lroundf(cx+(right-cx)*scale);
 for(int k=0;k<thick;++k){
  const int y=front?ey+k:ey-thick+k;
  if(y<0||y>=screenHeight)continue;
  const bool inside=y>=hinge;
  if(inside&&(y<clip.t||y>=clip.b))continue;
  const int from=max(inside?clip.l:0,xl),to=min(inside?clip.r:screenWidth,xr);
  // A solid steel face, unlike anything in the dithered street behind it, so it reads
  // as the thickness of the plate and not as a gap: white, outlined in black all round,
  // with a groove along it and rivets.
  const int depth=front?k:thick-1-k;           // 0 next to the face, thick-1 at the rim.
  const int groove=thick*2/3;
  for(int x=from;x<to;++x){
   const bool outline=depth==0||depth>=thick-2||x<=xl+1||x>=xr-2;
   c.drawPixel(x,y,!(outline||depth==groove));
  }
  if(thick>=6&&depth==thick/3)for(int x=xl+10;x<xr-8;x+=26)
   if(x>=from&&x+2<to)c.fillRect(x,y,2,2,0);
 }
 // The hinge: a heavy bar with knuckles.
 const int hy=lroundf(hinge);
 c.fillRect(lroundf(left),hy-2,lroundf(right-left),4,0);
 c.drawFastHLine(lroundf(left)+2,hy-1,lroundf(right-left)-4,1);
 for(int x=lroundf(left)+6;x<lroundf(right)-12;x+=40){
  c.fillRoundRect(x,hy-4,12,8,2,0);
  c.drawFastHLine(x+2,hy-2,8,1);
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
  if(visit.special){
   specialAtWindow(c,visit,outside,clip);
   flap(c,near,visit.shutter,shake,clip);
   restoreCorners(c,hole,near);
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
   flap(c,near,visit.shutter,shake,clip);
   restoreCorners(c,hole,near);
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
   flap(c,near,visit.shutter,shake,clip);
   restoreCorners(c,hole,near);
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
 flap(c,near,visit.shutter,shake,clip);
 restoreCorners(c,hole,near);
 if(visit.angry&&visit.phase==Night::Door&&!visit.shutter)angryFist(c,visit,near,shake);
}
}
