#pragma once

// Included by night_game.h after the common 1-bit drawing helpers.
namespace NightVisitScene {
using Night::Visit;
using NightUI::Box;
using NightUI::bg;
using NightUI::mix;
using NightUI::screen;
using NightUI::sprite;

struct Point {
 int x, y;
};

static float stage(float age,float start,float end){
 return NightUI::ease((age-start)/(end-start));
}

static Point between(Point from,Point to,float t){
 return {mix(from.x,to.x,t),mix(from.y,to.y,t)};
}

constexpr float pi=3.14159265f;

static void floorShadow(GFXcanvas1& c,int x,int foot,int w,Box clip){
 const int radius=max(3,w/3);
 for(int row=0;row<5;++row){
  const int y=foot-2+row;
  if(y<clip.t||y>=clip.b)continue;
  const int spread=radius-abs(2-row)*radius/5;
  for(int dx=max(clip.l,x-spread);dx<min(clip.r,x+spread);++dx)
   if((dx+y)%2==0)c.drawPixel(dx,y,0);
 }
}

static void rearGuest(GFXcanvas1& c,const Visit& v,int x,int foot,int h,
                      float stride,float walking,int light,Box clip=screen,int nod=0){
 const auto& guest=NightUI::guestArt(v);
 const auto& art=guest.back;
 const bool stepping=guest.motion==0||guest.motion==3;
 const float swing=sinf(stride);
 const float pace=fabsf(swing)*walking;
 const int compression=guest.motion==4?lroundf(pace*h*.055f):
     guest.motion==5?lroundf(pace*h*.024f):0;
 h-=compression;
 const int w=max(1,(h+compression)*art.w/art.h);
 if(x+w/2+8<clip.l||x-w/2-8>=clip.r||foot-h-10>=clip.b)return;
 if(walking>0)floorShadow(c,x,foot,w,clip);

 const int lift=guest.motion==1?lroundf(pace*h*.07f):
     guest.motion==2?lroundf((.5f+.5f*swing)*walking*h*.033f):0;
 const int sway=lroundf(cosf(stride)*walking*h*(guest.motion==4?.035f:.023f));
 const int step=stepping?lroundf(pace*h*(guest.motion==3?.068f:.075f)):0;
 const int arm=stepping?lroundf(swing*walking*h*.045f):0;
 const int top=foot-h-lift;
 if(h<32){
  sprite(c,art,x-w/2+sway,top,w,h,clip);
  return;
 }

 const int pitch=(art.w+7)/8;
 for(int dy=max(clip.t,top);dy<min(clip.b,top+h);++dy){
  const int row=dy-top;
  const int headDrop=nod?mix(nod,0,stage(row,h*.1f,min(142.0f,h*.65f))):0;
  const float legs=stage(row,h*.74f,h*.98f);
  const float arms=stage(row,h*.47f,h*.63f)*(1-stage(row,h*.69f,h*.84f));
  const int reach=lroundf(arms*arm);
  const int raised=lroundf(legs*step);
  const int left=x-w/2+lroundf(sway*(1-legs));
  const int lightShift=2*row-h;
  const int shadeStart=art.w/2+lightShift*lightShift*art.w/(2*h*h);
  const int rimWidth=max(1,art.w/w)*light;
  for(int dx=max(clip.l,left);dx<min(clip.r,left+w);++dx){
   const int sx=(dx-left)*art.w/w;
   const bool leftSide=sx<art.w/2;
   int localRow=row-headDrop;
   // Swing the hands opposite the lifting foot and keep the planted foot at floor height.
   if(leftSide==(swing>0))localRow+=raised;
   if(sx<art.w/3)localRow-=reach;
   if(sx>=art.w*2/3)localRow+=reach;
   const int sy=localRow*art.h/h;
   if(localRow<0||sy>=art.h||!NightUI::pixelBit(art.mask,pitch,sx,sy))continue;
   const bool ink=NightUI::pixelBit(art.bits,pitch,sx,sy);
   // Keep the original marks and pick out the lit side of the silhouette in one-bit tones.
   const int rim=sx+rimWidth;
   const bool edge=light&&(rim>=art.w||!NightUI::pixelBit(art.mask,pitch,rim,sy));
   const bool shade=light>=2&&sx>shadeStart&&((sx+sy*2)%8==0);
   c.drawPixel(dx,dy,ink||edge||shade);
  }
 }
}

static void thresholdLight(GFXcanvas1& c,Box door,float open){
 const int near=door.r-mix(116,17,open);
 for(int y=door.b;y<door.b+mix(0,17,open);++y){
  const int spread=(y-door.b)/2;
  for(int x=door.l-spread;x<near+spread;++x)
   if((x+2*y)%5==0)c.drawPixel(x,y,1);
 }
}

// The guest walks up the street to the door, steps over the sill and down the lit corridor.
// Their size follows the floor: height is proportional to how far the feet are below the
// corridor's vanishing line, so they shrink exactly as fast as the floor recedes and stay
// planted on it. Walking pace is even: the stride count matches the distance covered.
constexpr int entryHorizon=105;
constexpr float entryScale=.9f;
constexpr int doorkeeperX=232,doorkeeperFoot=192;
static void doorkeeper(GFXcanvas1& c,float age,Box clip){
 using namespace NightDoorkeeper;
 const Pose pose=age<85?Grip:age<520?Pull:age<1000?Welcome:age<1450?Bow:
    age<2050?(int(age/320)&1?Breathe:Idle):age<2450?Push:Idle;
 const auto& art=frames[pose];
 NightUI::sprite(c,art,doorkeeperX-anchorX[pose],doorkeeperFoot-art.h,art.w,art.h,clip);
}
static void entry(GFXcanvas1& c,const Visit& v){
 const float age=v.age;
 if(age<55||age>=Night::entryDuration-60){
  c.fillScreen(0);
  return;
 }
 bg(c,NightArt::city);
 constexpr Box portal={141,65,257,204};
 const float open=stage(age,85,520)*(1-stage(age,2050,2450));
 const float approach=stage(age,180,1180);
 const float crossing=stage(age,1120,1420);
 const float advance=stage(age,1380,2150);
 const int x=mix(mix(-54,166,approach)+mix(0,6,crossing),176,advance);
 const int foot=mix(mix(226,209,approach)-mix(0,3,crossing),150,advance);
 const int height=max(8,int(lroundf(entryScale*(foot-entryHorizon))));
 const float stride=pi*(4.0f*approach+1.0f*crossing+4.0f*advance)+v.id*.27f;
 const float walking=stage(age,200,330)*(1-stage(age,2080,2200));
 const int light=1+mix(0,3,stage(age,500,1200));

 thresholdLight(c,portal,open);
 // Draw the visitor behind the jamb and door as their feet pass the sill.
 c.fillRect(portal.l,portal.t,portal.r-portal.l,portal.b-portal.t,1);
 c.drawFastHLine(142,145,114,0);
 c.drawLine(177,145,147,203,0);
 c.drawLine(219,145,250,203,0);
 c.drawFastHLine(158,183,81,0);
 c.drawFastHLine(169,162,60,0);
 c.drawFastHLine(143,203,113,0);
 // The doorkeeper stands just inside, pulls the door, welcomes the guest and bows, then
 // pushes the door shut. Whoever's feet are lower on the floor is nearer and drawn last.
 const bool guestBehind=foot<=doorkeeperFoot;
 if(guestBehind)rearGuest(c,v,x,foot,height,stride,walking,light,portal);
 doorkeeper(c,age,portal);
 if(!guestBehind&&foot<=portal.b)rearGuest(c,v,x,foot,height,stride,walking,light,portal);

 const auto& panel=NightArt::panel;
 const int width=mix(116,17,open);
 for(int col=0;col<width;++col){
  const int inset=lroundf(open*(width-1-col)*11/(width-1));
  const int sx=col*panel.w/width;
  for(int row=0;row<139-2*inset;++row){
   const int sy=row*panel.h/(139-2*inset);
   c.drawPixel(portal.r-width+col,portal.t+inset+row,
      NightUI::pixelBit(panel.bits,(panel.w+7)/8,sx,sy));
  }
 }
 if(foot>portal.b)rearGuest(c,v,x,foot,height,stride,walking,light);
}

// The doorkeeper's own tentacle, in his look: dark and soft, rimmed in white so it shows on
// the light table and on the dark wall, a sheen along its top, a row of suckers down its
// underside, and a tip that curls round whatever it is holding.
// light=true: the close-up version, white like his arms in that picture: a black outline,
// dithered shade along the underside and black-ringed suckers.
// arch: how far above the tip the curve bends over (0 = the usual reach); a high arch
// makes the arm go up and hang down to its tip.
static void flexibleArm(GFXcanvas1& c,Point root,Point tip,int bend,int grip=3,bool light=false,int arch=0){
 const Point control={(root.x+tip.x)/2+bend,arch?tip.y-arch:max(tip.y-22,140)};
 constexpr int segments=32;
 Point centers[segments+1];
 int radii[segments+1];
 for(int i=0;i<=segments;++i){
  const float t=float(i)/segments;
  centers[i]=between(between(root,control,t),between(control,tip,t),t);
  radii[i]=int(lroundf(12-(12-(grip+2))*t*t));
 }
 const int ink=light?0:1,body=light?1:0;   // Outline/detail color and fill color.
 if(light){
  // A 2-pixel black outline, so the white arm stands clear of his white head.
  for(int i=0;i<=segments;++i)c.fillCircle(centers[i].x,centers[i].y,radii[i]+2,0);
 }else{
  for(int i=0;i<=segments;++i)c.fillCircle(centers[i].x,centers[i].y,radii[i]+2,0);
  for(int i=0;i<=segments;++i)c.fillCircle(centers[i].x,centers[i].y,radii[i]+1,1);
 }
 for(int i=0;i<=segments;++i)c.fillCircle(centers[i].x,centers[i].y,radii[i],body);
 for(int i=1;i<segments;++i){
  // The side facing up and away gets the sheen, the other side the suckers.
  const float dx=centers[i+1].x-centers[i-1].x,dy=centers[i+1].y-centers[i-1].y;
  const float len=max(1.0f,sqrtf(dx*dx+dy*dy));
  float nx=-dy/len,ny=dx/len;
  if(ny>0){nx=-nx;ny=-ny;}
  const int r=radii[i];
  if(light){
   // Shade: a dither that thickens toward the underside edge, like his body's, and a
   // few specks along the top rim.
   for(int k=0;k<=4;++k){
    const int x=centers[i].x-int(lroundf(nx*(r-1-k))),y=centers[i].y-int(lroundf(ny*(r-1-k)));
    if(k<=1||(k<=3?((x+y)&1)==0:((x&1)==0&&(y&1)==0)))c.drawPixel(x,y,0);
   }
   const int x=centers[i].x+int(lroundf(nx*(r-1))),y=centers[i].y+int(lroundf(ny*(r-1)));
   if((x&1)==0&&(y%3)==0)c.drawPixel(x,y,0);
  }else{
   for(int k=1;k<=2;++k){
    const int x=centers[i].x+int(lroundf(nx*(r-1-k))),y=centers[i].y+int(lroundf(ny*(r-1-k)));
    if(((x+y)&1)==0)c.drawPixel(x,y,1);
   }
  }
  if(i>=4&&i<=segments-3&&i%3==0){
   const int x=centers[i].x-int(lroundf(nx*(r-4))),y=centers[i].y-int(lroundf(ny*(r-4)));
   const int cup=max(1,r/4);
   if(light){
    // Like the suckers on his arms: a black ring, a white rim and a dark middle.
    c.fillCircle(x,y,cup+2,0);
    c.fillCircle(x,y,cup+1,1);
    c.fillCircle(x,y,max(0,cup-1),0);
   }else{
    c.fillCircle(x,y,cup+1,ink);
    c.fillCircle(x,y,max(0,cup-1),body);
   }
  }
 }
 // The curled tip.
 const float dx=tip.x-centers[segments-2].x,dy=tip.y-centers[segments-2].y;
 const float len=max(1.0f,sqrtf(dx*dx+dy*dy));
 const float ux=dx/len,uy=dy/len;
 for(int k=1;k<=7;++k){
  const float a=k*.55f;
  const float px=tip.x+ux*grip*1.6f*sinf(a)+uy*grip*1.6f*(1-cosf(a));
  const float py=tip.y+uy*grip*1.6f*sinf(a)-ux*grip*1.6f*(1-cosf(a));
  const int r=max(1,grip+1-k/2);
  c.fillCircle(lroundf(px),lroundf(py),r+1,light?0:1);
  c.fillCircle(lroundf(px),lroundf(py),r,body);
 }
}

constexpr int plateWidth=74;
constexpr int plateHeight=34;
constexpr Point plateCenter={180,141};
constexpr Point plateGrip={plateCenter.x-plateWidth/2,plateCenter.y};
constexpr Point raisedPlate={32,65};
constexpr Point armRoot={63,247};
constexpr uint32_t gripAge=102;
constexpr int crumbCount=28;
constexpr int brushStart=230;
constexpr int brushReturn=1240;
constexpr int brushPark=1720;
constexpr int plateSetDown=1985;

static void drawPlate(GFXcanvas1& c,Point grip){
 sprite(c,NightArt::plate,grip.x,grip.y-plateHeight/2-1,plateWidth,plateHeight);
}

static void drawMeal(GFXcanvas1& c,uint8_t id,Point center=plateCenter,float scale=1){
 // Each meal sprite contains its own rim. Use its central food area over the shared plate.
 static constexpr uint8_t bases[]={26,28,25,27,24,29,25,28};
 const auto& food=NightArt::foods[id];
 const int sourceHeight=bases[id];
 const int height=lroundf(sourceHeight*plateHeight*scale/22);
 const int width=lroundf(food.w*plateWidth*scale/48);
 if(width<2||height<2)return;
 const int left=center.x-width/2, top=center.y-lroundf(5*scale)-height;
 const int pitch=(food.w+7)/8;
 for(int y=0;y<height;++y){
  const int sy=y*sourceHeight/height;
  const int inset=sy>=sourceHeight-5?width/5:0;
  for(int x=inset;x<width-inset;++x){
   const int sx=x*food.w/width;
   if(NightUI::pixelBit(food.mask,pitch,sx,sy))
    c.drawPixel(left+x,top+y,NightUI::pixelBit(food.bits,pitch,sx,sy));
  }
 }
}

// A whole dish (plate and meal) centred on `center`, `scale` of the served size.
static void drawDish(GFXcanvas1& c,uint8_t id,Point center,float scale,bool meal=true){
 const int w=lroundf(plateWidth*scale),h=lroundf(plateHeight*scale);
 sprite(c,NightArt::plate,center.x-w/2,center.y-h/2-1,w,h);
 if(meal)drawMeal(c,id,center,scale);
}

constexpr uint32_t dishTurnDuration=190;
// The guest's dishes stand on three spots of the table, different ones for every guest.
// Turning the dial while they wait swaps the meals round (each dish pops as it changes).
static Point dishCenter(const Night::DishSpot& s){return {s.x,s.y};}
static void dishes(GFXcanvas1& c,const Visit& v,bool meal){
 const bool choosing=v.phase==Night::Choose;
 const float pop=choosing&&v.foodTurn?1-NightUI::ease(float(v.age-v.foodTurnAge)/dishTurnDuration):0;
 for(int i=0;i<Night::dishCount;++i){
  if(!choosing&&v.phase!=Night::Eating&&!(v.plates&(1<<i)))continue;
  if(v.phase==Night::Clear&&v.carrying==i)continue;
  const auto s=v.spot(i);
  const float scale=s.size/100.0f*(1+.12f*pop);
  drawDish(c,uint8_t((v.food+i)%8),dishCenter(s),scale,meal);
 }
}

// Plates stacked on top of each other, the bottom one centred on `at`.
static void drawStack(GFXcanvas1& c,Point at,int count,float scale){
 for(int i=0;i<count;++i)drawDish(c,0,{at.x,at.y-3*i},scale,false);
}
constexpr float stackScale=.8f;

// The player's tentacle reaches in from the bottom left. Its tip follows the D-pad; over a
// plate it opens into a ring. Grabbed plates hop onto a stack it holds in its claw; after
// the brush it puts the stack back down and draws back.
static void tentacle(GFXcanvas1& c,const Visit& v){
 const int count=v.held();
 if(v.setDown){
  const Point down={lroundf(v.downX),lroundf(v.downY)};
  const Point tip=between(down,{lroundf(Night::tipRestX),lroundf(Night::tipRestY)},
                          NightUI::ease(float(v.setDownAge)/Night::setDownDuration));
  drawStack(c,down,count,stackScale);
  flexibleArm(c,armRoot,tip,-24,3);
  return;
 }
 const Point tip={lroundf(v.tipX),lroundf(v.tipY)};
 flexibleArm(c,armRoot,tip,-24,count?4:3);
 drawStack(c,tip,count,stackScale);
 if(v.carrying!=255){
  // The plate just grabbed hops from its spot onto the top of the stack.
  const auto s=v.spot(v.carrying);
  const float t=NightUI::ease(float(v.carryAge)/Night::carryDuration);
  Point at=between({s.x,s.y},{tip.x,tip.y-3*count},t);
  at.y-=lroundf(14*sinf(3.14159265f*t));
  drawDish(c,0,at,s.size/100.0f+(stackScale-s.size/100.0f)*t,false);
 }
 const bool hint=v.phase==Night::Clear?v.plateUnderTip()>=0:v.canSetDown();
 if(hint&&(v.age/260)%2==0){
  c.drawCircle(tip.x,tip.y+6,9,0);c.drawCircle(tip.x,tip.y+6,10,1);c.drawCircle(tip.x,tip.y+6,11,0);
 }
}

static Point crumbPosition(int index){
 if(index<9)return {plateCenter.x-30+index*23%60,plateCenter.y-7+index*11%19};
 return {37+index*71%246,107+index*31%70};
}

static void crumbs(GFXcanvas1& c,int count,int cleanEdge){
 for(int i=0;i<count;++i){
  const Point p=crumbPosition(i);
  const int radius=i%3==0?2:1;
  if(p.y+radius>cleanEdge)c.fillCircle(p.x,p.y,radius,0);
 }
}

static void drawBrush(GFXcanvas1& c,float age,int edge){
 constexpr Box surface={0,93,320,189};
 const int y=mix(edge,91,stage(age,brushReturn,brushPark));
 const int width=mix(257,312,(y-91)/90.0f);
 sprite(c,NightArt::brush,160-width/2,y-24,width,24,surface);
}

static void shortArm(GFXcanvas1& c,Point shoulder,Point elbow,Point tip){
 c.drawLine(shoulder.x,shoulder.y,elbow.x,elbow.y,0);
 c.drawLine(shoulder.x,shoulder.y+2,elbow.x,elbow.y+2,0);
 c.drawLine(elbow.x,elbow.y,tip.x,tip.y,0);
 c.drawLine(elbow.x,elbow.y+2,tip.x,tip.y+2,0);
 c.drawLine(shoulder.x,shoulder.y+1,elbow.x,elbow.y+1,1);
 c.drawLine(elbow.x,elbow.y+1,tip.x,tip.y+1,1);
 c.fillCircle(tip.x,tip.y,3,0);
 c.drawPixel(tip.x,tip.y,1);
}

// The courier's live parcel, once he is let in: at the first sight of the table it runs off
// left along the floor in front of it and out of view; after that an eye peeks out from
// under the table, blinking now and then, until the visit is over.
constexpr Point parcelFrom={214,236},parcelEye={70,226};
static void parcel(GFXcanvas1& c,const Visit& v){
 namespace Art=NightSpecialArt;
 if(v.special!=Night::Courier||!v.admitted)return;
 constexpr uint32_t runFrom=Night::tableArrivalDuration;
 const bool choosing=v.phase==Night::Choose;
 if(choosing&&v.age<runFrom)return;
 const uint32_t run=choosing?v.age-runFrom:Art::parcelRunMs+Art::parcelEyeDelay+1000;
 if(run<Art::parcelRunMs){
  const auto& box=Art::boxes[3+(run/Art::parcelStepMs)%2];
  const int x=mix(parcelFrom.x,-40,float(run)/Art::parcelRunMs);
  sprite(c,box,x-Art::courier_box_step_l_anchor[0]*3/4,parcelFrom.y-Art::courier_box_step_l_anchor[1]*3/4,
         box.w*3/4,box.h*3/4);
  return;
 }
 if(run<Art::parcelRunMs+Art::parcelEyeDelay)return;
 const bool blink=(v.age+v.serial*977)%2600<Art::parcelBlinkMs;
 const auto& eye=blink?Art::courier_eye_blink:Art::courier_eye_open;
 sprite(c,eye,parcelEye.x-Art::courier_eye_open_anchor[0],parcelEye.y-Art::courier_eye_open_anchor[1],eye.w,eye.h);
}

// A double let in: halfway through his meal he turns round, and for a moment his face fills the
// view, the mark on it plain. The room goes dark behind him and he shudders.
static void doubleFace(GFXcanvas1& c,const Visit& v,float show){
 for(int y=0;y<screen.b;++y)for(int x=0;x<screen.r;++x)
  if(!NightWindow::dither(x,y,int(16*(1-show))))c.drawPixel(x,y,0);
 auto art=NightArt::visitors[v.id].portrait;
 art.mask=NightFace::tableMasks[v.id];
 const int h=int(150+90*show),w=h*art.w/art.h;
 const int jitter=((v.age/40)%3)-1;
 const Box box={160-w/2+jitter*2,250-h,160+w/2+jitter*2,250};
 NightWindow::jellySprite(c,art,box,screen,v.age,1,v.id*1.37f,nullptr,nullptr,false,false,v.id,v.mark);
}

static void table(GFXcanvas1& c,const Visit& v){
 bg(c,NightArt::table);
 NightSceneUI::tablePlate(c,v);
 const bool eating=v.phase==Night::Eating;
 const bool sweeping=v.phase==Night::Sweep;
 const int waiting=eating?Night::tableArrivalDuration-v.arrivalAtServe:0;
 const float travelAge=eating?float(v.age+v.arrivalAtServe):float(v.age);
 const float arrival=stage(travelAge,0,Night::tableArrivalDuration);
 const float action=eating?NightUI::clamp01((float(v.age)-waiting)/(Night::eatingDuration-waiting)):0;
 const float forward=sweeping?stage(v.age,brushStart,Night::sweepCleanAge):0;
 const int cleanEdge=mix(91,181,forward);
 const int dirt=v.dirty?crumbCount:eating?mix(0,crumbCount,stage(action,.65f,.91f)):0;
 crumbs(c,dirt,cleanEdge);

 if(v.phase==Night::Choose||eating){
  const float sit=stage(action,0,.25f);
  const float exit=stage(action,.62f,.99f);
  const auto& back=NightUI::guestArt(v).back;
  const int standingHeight=max(272,192*back.h/back.w);
  // Waits at the left edge, clear of the dishes.
  const int waitX=min(30,62-standingHeight*back.w/back.h/2);
  const int x=mix(mix(mix(-164,waitX,arrival),160,sit),500,exit);
  const int h=standingHeight+mix(0,50,sit);
  // Compose the upper body in front of the table, with the legs below the frame.
  const int closeTop=max(screen.b-h*3/5,mix(mix(69,60,arrival),18,sit));
  // The wide-brimmed guest's thin neck would leave the center of the table exposed.
  constexpr uint8_t wideBrimGuest=20;
  const int top=closeTop+mix(0,14,exit)+(v.id==wideBrimGuest&&!v.accountant()&&!v.angry&&!v.special?mix(0,39,sit):0);
  const float bite=stage(action,.25f,.35f)*(1-stage(action,.36f,.45f));
  const float chew=stage(action,.44f,.51f)*(1-stage(action,.52f,.62f));
  const int nod=mix(0,12,bite)+mix(0,8,chew);
  // The meals are gone by the time the guest gets up; the empty plates stay.
  dishes(c,v,action<.62f);
  rearGuest(c,v,x,top+h,h,0,0,3,screen,nod);
  if(v.evil()){
   const float show=stage(action,.3f,.36f)*(1-stage(action,.56f,.62f));
   if(show>0)doubleFace(c,v,show);
  }
 }else if(v.phase==Night::Clear){
  dishes(c,v,false);
  tentacle(c,v);
 }else if(sweeping){
  drawBrush(c,v.age,cleanEdge);
  tentacle(c,v);
 }
 parcel(c,v);
}

// The pay box, close up: it fills most of the view, hung on a dark wall. A guest who pays
// stops just out of view on the left and reaches in with their hand to push a coin into
// the slot; their body shows only as an edge. Anyone who doesn't pay walks straight past,
// in front of the box, as a big passing body and lower half of a head.
// When a coin goes in the box comes alive: it jolts, the slit flashes, the eye lamp on
// top blinks, the coin is seen dropping down the tube behind the glass onto the stack,
// and the counter flashes the payment.
constexpr Point paySlot={196,71};  // The slit in the slot plate.
constexpr int guestTall=380;       // Height of a guest on this scale: most of it is out of view.
constexpr int guestFoot=312;       // Below the frame: the legs are cut off too.
constexpr int payerEdge=84;        // How far a paying guest's body comes into the frame.
constexpr Box coinTube={119,58,141,147};  // The glass window over the coin tube.
constexpr int tubeX=130,tubeLanding=75;   // Where a new coin settles on the stack.
constexpr Point payLamp={198,47};
// A coin lying flat in the tube, seen edge on through the glass: a stretched hexagon.
static void tubeCoin(GFXcanvas1& c,int cx,int cy,Box clip){
 for(int dy=-5;dy<=5;++dy){
  const int y=cy+dy;
  if(y<clip.t||y>=clip.b)continue;
  const int half=7-max(0,abs(dy)-2);
  for(int dx=-half;dx<=half;++dx){
   const bool edge=abs(dy)==5||abs(dx)==half;
   c.drawPixel(cx+dx,y,edge?0:((cx+dx+y)&1));
  }
 }
}
// A short jolt as the coin drops in.
static int payJolt(const Visit& v,bool donating){
 const float since=float(v.age)-Night::paymentContactAge;
 return donating&&since>=0&&since<180?((int(since)/45)&1?1:-1):0;
}
static void payMachine(GFXcanvas1& c,const Visit& v,bool donating,bool robbed=false){
 const float age=v.age;
 const float since=age-Night::paymentContactAge;
 const bool fed=donating&&since>=0;
 const int jolt=payJolt(v,donating||robbed);
 c.fillScreen(0);
 sprite(c,NightPayMachine::art,jolt,0,320,240);
 if(!fed)return;
 const auto at=[&](Point p){return Point{p.x+jolt,p.y};};
 // The slit flashes as it swallows the coin.
 if(since<120){
  const Point s=at(paySlot);
  c.fillRect(s.x-17,s.y-1,35,4,1);
 }
 // The eye lamp blinks a few times.
 if(since<640&&(int(since)/80)%2==0){
  const Point l=at(payLamp);
  c.fillCircle(l.x,l.y,7,0);
  c.fillCircle(l.x,l.y,5,1);
  for(int k=0;k<8;++k){
   const float a=pi/4*k;
   c.drawLine(l.x+lroundf(cosf(a)*9),l.y+lroundf(sinf(a)*9),
      l.x+lroundf(cosf(a)*12),l.y+lroundf(sinf(a)*12),0);
  }
 }
 // The coin rattles down the tube and settles on the stack.
 const float fall=stage(since,60,300);
 int y=mix(coinTube.t-8,tubeLanding,fall*fall);
 if(since>300&&since<420)y-=lroundf(sinf(stage(since,300,420)*pi)*4);
 const Box glass={coinTube.l+jolt,coinTube.t,coinTube.r+jolt,coinTube.b};
 tubeCoin(c,tubeX+jolt,y,glass);
}

// A coin from out there: a six-sided token with a hole and three marks, spinning about
// its upright axis (turn 1 is face on, 0 edge on). Nothing is drawn below clipBottom.
static void alienCoin(GFXcanvas1& c,int cx,int cy,float r,float turn,int clipBottom=240){
 if(r<1)return;
 static GFXcanvas1 ink(40,40),shape(40,40);
 ink.fillScreen(0);shape.fillScreen(0);
 const int o=20;
 const float sx=max(.14f,fabsf(turn));
 Point p[6],q[6];
 for(int k=0;k<6;++k){
  const float a=pi/3*k+pi/2;
  p[k]={o+int(lroundf(cosf(a)*r*sx)),o+int(lroundf(sinf(a)*r))};
  q[k]={o+int(lroundf(cosf(a)*r*.62f*sx)),o+int(lroundf(sinf(a)*r*.62f))};
 }
 for(int k=0;k<6;++k){
  shape.fillTriangle(o,o,p[k].x,p[k].y,p[(k+1)%6].x,p[(k+1)%6].y,1);
  // A white rim so the coin shows against dark things.
  shape.drawLine(p[k].x,p[k].y,p[(k+1)%6].x,p[(k+1)%6].y,1);
 }
 for(int y=0;y<40;++y)for(int x=0;x<40;++x)
  if(shape.getPixel(x,y)&&(!shape.getPixel(x-1,y)||!shape.getPixel(x+1,y)||
     !shape.getPixel(x,y-1)||!shape.getPixel(x,y+1)))ink.drawPixel(x,y,1);
 if(sx<.3f)ink.drawFastVLine(o,o-int(r)+3,int(r)*2-5,1);
 else{
  for(int k=0;k<6;++k)ink.drawLine(q[k].x,q[k].y,q[(k+1)%6].x,q[(k+1)%6].y,1);
  for(int k=0;k<6;k+=2)ink.drawPixel((p[k].x+q[k+1].x)/2,(p[k].y+q[k+1].y)/2,1);
  ink.fillCircle(o,o,max(1,int(r*.22f)),1);
  ink.drawPixel(o,o,0);
 }
 for(int y=0;y<40;++y){
  const int sy=cy-o+y;
  if(sy<0||sy>=min(240,clipBottom))continue;
  for(int x=0;x<40;++x)if(shape.getPixel(x,y))c.drawPixel(cx-o+x,sy,ink.getPixel(x,y));
 }
}
// Each guest reaches in with an arm of their own kind.
static NightArms::Kind armKind(const Visit& v){
 using namespace NightArms;
 static constexpr Kind kinds[25]={Lobes,ThreeFingers,ThreeFingers,Tentacle,BonyFingers,
    ThreeFingers,ThreeFingers,RobotClaw,Lobes,ThreeFingers,ThreeFingers,RobotClaw,
    ThreeFingers,Tentacle,Lobes,Tentacle,EyeStalk,Tentacle,Tentacle,Lobes,BonyFingers,
    Lobes,RobotClaw,ThreeFingers,BonyFingers};
 if(v.special)return v.special==Night::Courier?Lobes:v.special==Night::Rewind?RobotClaw:ThreeFingers;   // Gloves; the courier's soft paw; the robot's claw.
 return v.angry?RobotClaw:v.accountant()?BonyFingers:kinds[v.id%25];
}
// The arm drawn with its coin point at `coin`; its cut-off end is carried on to the
// left edge of the screen, so it always reads as coming from the body out of view.
static void guestArm(GFXcanvas1& c,const NightArms::Arm& arm,bool holding,Point coin){
 const auto& s=holding?arm.holding:arm.released;
 const int x0=coin.x-arm.pinchX,y0=coin.y-arm.pinchY;
 const int stride=(s.w+7)/8;
 if(x0>0)for(int y=0;y<s.h;++y){
  const int sy=y0+y;
  if(sy<0||sy>=240||!NightUI::pixelBit(s.mask,stride,0,y))continue;
  const bool ink=NightUI::pixelBit(s.bits,stride,0,y);
  c.drawFastHLine(0,sy,min(x0,320),ink);
 }
 sprite(c,s,x0,y0,s.w,s.h);
}

static void hall(GFXcanvas1& c,const Visit& v){
 const float age=v.age;
 if(age<55){
  c.fillScreen(0);
  return;
 }
 const bool donating=v.correct&&v.served;
 // Let in by mistake: he stops at the till too, but reaches in and pulls coins out.
 const bool robbing=v.stealing()&&(v.paid?v.stolen>0:v.money>0);
 const bool stops=donating||robbing;
 payMachine(c,v,donating,robbing);
 NightSceneUI::cabinetDisplay(c,v,162+payJolt(v,stops),108);

 const auto& art=NightUI::guestArt(v).back;
 const int width=guestTall*art.w/art.h;
 const float approach=stage(age,70,1100);
 const float exit=stage(age,2050,3300);
 const float pass=stage(age,70,3300);
 // The payer stops with just an edge of their body in view; they then walk on past the
 // box like everyone else.
 // While reaching in they lean toward the box a little.
 const float lean=stops?stage(age,1100,1450)*(1-stage(age,1900,2100)):0;
 const int x=stops?mix(mix(-width/2-20,payerEdge-width/2,approach),340+width/2,exit)+int(lroundf(lean*14)):
    mix(-width/2-20,340+width/2,pass);
 const float motion=stops?sinf(approach*pi)+sinf(exit*pi):sinf(pass*pi);
 // The thief hurries off.
 const float stride=stops?pi*(2*approach+(robbing?5:3)*exit)+v.id*.27f:pi*5*pass+v.id*.27f;
 // The arm is drawn first and the body over it, so the arm grows out of the body.
 if(robbing&&age>=1150&&age<2050){
  // An empty hand goes into the slit, and comes back out with a coin.
  const auto& arm=NightArms::arms[armKind(v)];
  constexpr Point rest={10,262};
  constexpr int coinR=12;
  const Point hover={paySlot.x,paySlot.y-coinR-12};
  const float reach=stage(age,1150,1540);
  const float sink=stage(age,1540,Night::paymentContactAge);
  const float out=stage(age,Night::paymentContactAge,1900);
  const float back=stage(age,1900,2050);
  const bool holding=age>=Night::paymentContactAge;
  Point coin=between(rest,hover,reach);
  coin.y+=lroundf(sink*(coinR*2+4))-lroundf(sinf(reach*pi)*12);
  if(holding){
   coin={hover.x,hover.y+lroundf((1-out)*(coinR*2+4))};
   coin=between(coin,rest,back*back);
  }
  const NightArms::Kind kind=armKind(v);
  const bool front=kind==NightArms::Lobes||kind==NightArms::ThreeFingers;
  const auto drawCoin=[&]{if(holding)alienCoin(c,coin.x,coin.y,coinR,out<1?.4f+.6f*out:1,out<1?paySlot.y-1:240);};
  if(!front)drawCoin();
  guestArm(c,arm,holding,coin);
  if(front)drawCoin();
 }
 if(donating&&age>=1150&&age<2050){
  // Reach in holding the coin up, turn it edge on over the slit, push it in, open the
  // hand and draw back.
  const auto& arm=NightArms::arms[armKind(v)];
  constexpr Point rest={10,262};
  constexpr int coinR=12;
  const Point hover={paySlot.x,paySlot.y-coinR-12};
  const float reach=stage(age,1150,1540);
  const float turn=1-stage(age,1480,1600);
  const float sink=stage(age,1620,Night::paymentContactAge);
  const float back=stage(age,1900,2050);
  const bool holding=age<Night::paymentContactAge;
  Point coin=between(rest,hover,reach);
  coin.y+=lroundf(sink*(coinR*2+4))-lroundf(sinf(reach*pi)*12);
  if(!holding)coin=between({hover.x,hover.y+coinR*2+4},rest,back*back);
  // Open claws hold the coin between their tips; solid lumps and fat fingers press it
  // against their front.
  const NightArms::Kind kind=armKind(v);
  const bool front=kind==NightArms::Lobes||kind==NightArms::ThreeFingers;
  const auto drawCoin=[&]{
   if(holding)alienCoin(c,coin.x,coin.y,coinR,max(.14f,turn),
       sink>0?paySlot.y-1:240);
  };
  if(!front)drawCoin();
  guestArm(c,arm,holding,coin);
  if(front)drawCoin();
 }
 rearGuest(c,v,x,guestFoot,guestTall,stride,max(0.0f,motion)*.6f,2);
}

// The doorkeeper close up, moved by dx, dy. Rising (dy<0) stretches him a little so his
// body still reaches the bottom of the screen: his chest fills with air.
// The close-up picture ends at its row 210; drawn this much lower, his body reaches the
// bottom of the screen instead of stopping short. Every overlay on the close-up adds it.
constexpr int faceDrop=29;
static void closeUp(GFXcanvas1& c,int dx,int dy){
 c.fillScreen(0);
 sprite(c,NightArt::sweat,dx,dy+faceDrop,320,240);
 // Lifted (a deep breath): the body's last row carries on down to the edge.
 if(dy<0){
  uint8_t* buf=c.getBuffer();
  for(int y=240+dy;y<240;++y)memcpy(buf+y*40,buf+(239+dy)*40,40);
 }
}
// His half-open eyes shut: the lids come down over both of them (0..1).
static void shutEyes(GFXcanvas1& c,int dx,int dy,float close){
 if(close<=0)return;
 const int pixels=mix(0,8,close);
 for(int x:{105,187}){
  c.fillRect(x+dx,100+faceDrop+dy,44,pixels,1);
  c.drawLine(x+2+dx,100+faceDrop+dy+pixels,x+40+dx,100+faceDrop+dy+pixels,0);
 }
}
// A puff of breath drifting off and fading.
static void puff(GFXcanvas1& c,Point from,float t){
 if(t<=0||t>=1)return;
 const int x=from.x-lroundf(t*58),y=from.y+lroundf(t*10)-lroundf(sinf(t*pi)*6);
 const int r=2+lroundf(t*9);
 if(t<.7f){c.fillCircle(x,y,r+1,0);c.fillCircle(x,y,r,1);}
 else{
  // Breaking up: only a few specks of it are left.
  for(int k=0;k<9;++k){
   const float a=k*.7f+t*3;
   c.fillRect(x+lroundf(cosf(a)*r*.8f),y+lroundf(sinf(a)*r*.6f),2,2,((k+int(t*20))&1)?1:0);
  }
 }
}
// The guest has gone: before he clears up, the doorkeeper takes a deep breath, lets it go
// in one long heavy sigh, and pulls himself together.
static void sigh(GFXcanvas1& c,const Visit& v){
 const float age=v.age;
 const float inhale=stage(age,100,700);
 const float exhale=stage(age,850,1450);
 const float recover=stage(age,1450,1850);
 const int dy=mix(mix(mix(0,-6,inhale),4,exhale),0,recover);
 closeUp(c,0,dy);
 shutEyes(c,0,dy,stage(age,200,550)*(1-stage(age,1450,1700)));
 const float open=stage(age,820,950)*(1-stage(age,1380,1560));
 if(open>0){
  // The mouth opens in a long "haaah".
  c.fillRect(150,108+faceDrop+dy,38,20,1);
  const int h=max(1,int(lroundf(open*5)));
  c.fillRoundRect(162,118+faceDrop+dy-h/2,14,h+3,3,0);
 }
 for(int k=0;k<3;++k)puff(c,{158,122+faceDrop+dy},(age-920-k*170)/650);
}
// ---- the sad version, when the guest walked past the box without paying
// Filled ellipse, row by row.
static void ellipse(GFXcanvas1& c,int cx,int cy,int rx,int ry,int color){
 for(int y=-ry;y<=ry;++y){
  const int w=int(lroundf(rx*sqrtf(max(0.f,1-float(y*y)/(ry*ry)))));
  c.drawFastHLine(cx-w,cy+y,2*w+1,color);
 }
}
// One of his eyes redrawn wide open, over the close-up. side: -1 left eye, +1 right.
// lid 0..1 lowers a sad upper lid (higher at the inner corner); brow 0..1 draws the
// worried brow above it.
static void sadEye(GFXcanvas1& c,int cx,int cy,int side,float pupil,Point look,float lid,float brow){
 constexpr int rx=19,ry=9;
 c.fillRect(cx-23,cy-26,47,36,1);           // Wipe his own half-shut eye and lid line.
 ellipse(c,cx,cy,rx,ry,0);
 ellipse(c,cx,cy,rx-2,ry-2,1);
 const int pr=max(1,int(lroundf(pupil)));
 const int px=cx+look.x,py=cy+look.y;
 c.fillCircle(px,py,pr,0);
 if(pr>=3)c.fillRect(px-pr/2-1,py-pr/2-1,2,2,1);
 if(lid>0){
  // The lid line slopes down toward the outer corner: a sad, heavy look.
  const int top=cy-ry,drop=int(lroundf(lid*(2*ry-3)));
  for(int x=cx-rx;x<=cx+rx;++x){
   const int y=top+drop+int(lroundf((x-cx)*side*.18f*lid));
   c.drawFastVLine(x,cy-ry-2,max(0,y-(cy-ry-2)),1);
  }
  for(int t=0;t<2;++t){
   const int y0=top+drop+int(lroundf(-rx*side*.18f*lid)),y1=top+drop+int(lroundf(rx*side*.18f*lid));
   c.drawLine(cx-rx+1,y0+t,cx+rx-1,y1+t,0);
  }
 }
 if(brow>0){
  // Inner end up, outer end down.
  const int lift=int(lroundf(brow*5));
  const int inner=cx-side*13,outer=cx+side*15;
  for(int t=0;t<2;++t)c.drawLine(outer,cy-ry-7+t,inner,cy-ry-7-lift+t,0);
 }
}
static void tear(GFXcanvas1& c,int x,int y,int size){
 c.fillCircle(x,y,size+1,0);
 c.fillTriangle(x-size-1,y-1,x+size+1,y-1,x,y-size*2-3,0);
 c.fillCircle(x,y,size,1);
 c.fillTriangle(x-size+1,y-1,x+size-1,y-1,x,y-size*2-1,1);
 c.drawPixel(x-1,y-1,0);
}
// Hopeful look toward the box, then it sinks in: wide eyes and "...", worried brows and
// heavy lids, he slumps, a tear and a long breath, and he pulls himself together.
// The sad face over the close-up: eyes wide or heavy-lidded, worried brows, a wobbly
// mouth. dx/dy: where the close-up sits.
static void sadFace(GFXcanvas1& c,int dx,int dy,float pupil,Point look,float lid,float sad){
 const int y=133+dy;                        // Screen rows: the close-up already sits faceDrop lower.
 sadEye(c,127+dx,y,-1,pupil,look,lid,sad);
 sadEye(c,210+dx,y,1,pupil,look,lid,sad);
 if(sad>0){
  const int my=158+dy;
  static const int wave[]={0,-1,-2,-1,0,1,2,1,0,-1,-2,-1,0};
  const int n=int(lroundf(sad*12));
  for(int i=0;i<=n;++i)c.fillRect(163+dx+i,my+wave[i],1,2,0);
 }
}
// The limp tentacle hanging at the right edge (hang 0..1 brings it up into view).
static void limpArm(GFXcanvas1& c,float hang,float age,int dy){
 if(hang<=0)return;
 const int sway=int(lroundf(sinf(age*.004f)*3*hang));
 const Point tip={mix(300,274,hang)+sway,mix(262,220,hang)+dy};
 flexibleArm(c,{306,300},tip,12,3,true,mix(20,90,hang));
}
constexpr int slumpDrop=7;
// Hopeful look toward the box, then it sinks in: wide eyes and "...", worried brows and
// heavy lids, he slumps, a tentacle hangs limp, a tear and a long breath. He does not
// pull himself together: he stays like that.
static void sadSigh(GFXcanvas1& c,const Visit& v){
 const float age=v.age;
 const int dy=mix(0,slumpDrop,stage(age,1900,2300));
 closeUp(c,0,dy);
 const float realize=stage(age,700,950);
 const float sad=stage(age,1300,1650);
 const float down=stage(age,1900,2300);
 // Pupils: drift down-left toward the box, snap back to the middle, then sink.
 const float toBox=stage(age,0,350)*(1-realize);
 const Point look={int(lroundf(-6*toBox)),int(lroundf(2*toBox+3*down))};
 sadFace(c,0,dy,mix(4,2,realize)+sad*1.5f,look,sad*.45f+down*.2f,sad);
 // "..." beside his head, one dot at a time.
 if(age>=800&&age<1500)
  for(int k=0;k<3;++k)if(age>=800+k*150)c.fillRect(268+k*10,78,5,5,1);
 limpArm(c,stage(age,1950,2350),age-1950,dy);
 // A tear forms at the inner corner of his right eye and rolls down.
 if(age>=2500){
  const float form=stage(age,2500,2700),run=stage(age,2700,3200);
  if(run<1)tear(c,195,133+dy+8+mix(0,24,run),max(1,int(lroundf(form*2))));
 }
 for(int k=0;k<3;++k)puff(c,{160,152+dy},(age-2650-k*170)/650);
}

// Wiping his brow after the table is done. Then a knock: he looks round to the door and
// waits for A to send him back to the window.
// The next guest at the door: knock bursts at the right edge, "!" over his head and the
// A prompt. heard: ms since the knock.
static void knockCue(GFXcanvas1& c,const Visit& v,float heard){
 // The knocks, from the door off to the right: bursts at the edge of the screen.
 static const int hits[3][4]={{0,190,420,-1},{0,280,-1,-1},{0,120,260,480}};
 for(int hit:hits[(v.id+7)%25%3]){   // The next guest's knock.
  if(hit<0||heard<hit||heard>=hit+150)continue;
  const float t=(heard-hit)/150;
  const int cx=319,cy=104+(hit%3)*10,r0=8+lroundf(t*10),r1=r0+18;
  for(int k=-2;k<=2;++k){
   const float a=pi+k*.42f;
   c.drawLine(cx+lroundf(cosf(a)*r0),cy+lroundf(sinf(a)*r0),cx+lroundf(cosf(a)*r1),cy+lroundf(sinf(a)*r1),1);
   c.drawLine(cx+lroundf(cosf(a)*r0),cy+1+lroundf(sinf(a)*r0),cx+lroundf(cosf(a)*r1),cy+1+lroundf(sinf(a)*r1),1);
  }
 }
 // "!" over his head.
 if(heard<900){
  const int y=34+faceDrop-mix(0,8,stage(heard,0,120));
  c.fillRoundRect(274,y,9,24,3,1);
  c.fillCircle(278,y+32,4,1);
 }
 // A: go to the door.
 if(heard>=500){
  const int x=mix(330,250,stage(heard,500,700)),y=200;
  NightSceneUI::panel(c,x,y,58,28);
  NightSceneUI::icon({c,x+7,y+5,18},NightSceneUI::Icon::Enter);
  c.drawCircle(x+43,y+14,6,0);
  c.setTextSize(1);c.setTextColor(0,1);c.setCursor(x+41,y+11);c.print('A');
 }
}
// After an unpaid visit he has no calm brow-wipe: still slumped and sad, the tentacle
// still hanging, he hears the knock almost at once and turns his sad eyes to the door.
static void sadRest(GFXcanvas1& c,const Visit& v){
 const float age=v.age,heard=age-v.knockAge();
 const int dx=heard>0?mix(0,6,stage(heard,80,320)):0;
 closeUp(c,dx,slumpDrop);
 const float turn=heard>0?stage(heard,60,260):0;
 sadFace(c,dx,slumpDrop,3.5f,{int(lroundf(5*turn)),int(lroundf(3-2*turn))},.65f,1);
 limpArm(c,1,age+400,slumpDrop);
 if(heard>=0)knockCue(c,v,heard);
}
constexpr float wipePace=1.8f;
static void rest(GFXcanvas1& c,const Visit& v){
 if(v.unpaid()){sadRest(c,v);return;}
 const float age=v.age;
 // The wipe runs wipePace times slower than its first version; the knock comes after it.
 const float w=age/wipePace;
 const float heard=age-v.knockAge();
 const int dx=heard>0?mix(0,6,stage(heard,80,320)):0;
 closeUp(c,dx,0);
 const float wipe=stage(w,115,390)*(1-stage(w,570,820));
 const float cross=stage(w,390,525);
 const Point at=between({207,70+faceDrop},{228,61+faceDrop},cross);
 const Point tip=between({237,247+faceDrop},at,wipe);
 if(wipe>0)flexibleArm(c,{237,247+faceDrop},tip,25,3,true);

 if(w<455){
  const int y=mix(51,58,stage(w,85,320))+faceDrop;
  c.fillTriangle(207,y,204,y+7,210,y+7,0);
  c.fillCircle(207,y+7,3,0);
  c.drawPixel(206,y+6,1);
 }else if(w<700){
  const float flick=stage(w,455,700);
  const int x=mix(214,265,flick), y=mix(61,74,flick)-lroundf(sinf(flick*3.141593f)*27)+faceDrop;
  if(flick<.65f)c.drawLine(x-3,y+1,x,y,0);
  c.drawPixel(x,y,1);
  if(flick<.8f)c.drawPixel(x+6,y-4,1);
 }
 shutEyes(c,dx,0,stage(w,280,410)*(1-stage(w,525,680)));
 const float relief=stage(w,590,775)*(1-stage(heard,0,120));
 if(relief>0){
  const int y=116+faceDrop+mix(0,5,relief);
  c.fillRect(153+dx,112+faceDrop,33,16,1);
  c.drawLine(158+dx,116+faceDrop,169+dx,y,0);
  c.drawLine(169+dx,y,181+dx,116+faceDrop,0);
 }
 if(heard<0)return;
 if(heard>=120){
  // Caught off guard: a little round mouth.
  c.fillRect(153+dx,112+faceDrop,33,16,1);
  c.fillCircle(169+dx,119+faceDrop,3,0);
 }
 knockCue(c,v,heard);
}

// End of a shift: a report sheet slides up and fills in row by row. Right decisions,
// mistakes and coins earned; three mistakes stamp a reprimand and take the fine.
// The foot of the sheet shows the next shift's admission rule.
// Text in the subtitle font, each pixel sx wide and sy tall, in the given colour.
static void label(GFXcanvas1& c,int x,int y,const char* s,bool ink,int sx=1,int sy=1){
 while(*s){
  const auto* g=NightSubtitles::glyph(NightSubtitles::next(s));
  if(!g){x+=4*sx;continue;}
  for(int row=0;row<NightSubtitleFont::height;++row){
   const uint16_t bits=pgm_read_word(&NightSubtitleFont::rows[g->at+row]);
   for(int col=0;col<g->width;++col)if(bits&(1u<<col))c.fillRect(x+col*sx,y+row*sy,sx,sy,ink);
  }
  x+=(g->width+1)*sx;
 }
}
static int labelWidth(const char* s,int sx=1){return NightSubtitles::width(s)*sx;}
// The rubber stamp: a thick ring, a thin one inside and one tall word, inked black onto
// the sheet; scale > 1 while it is still coming down.
static void stamp(GFXcanvas1& c,int cx,int cy,const char* word,float scale){
 constexpr int R=38,S=2*R+4;
 static GFXcanvas1 mark(S,S);
 mark.fillScreen(0);
 for(int k=0;k<3;++k)mark.drawCircle(S/2,S/2,R-k,1);
 mark.drawCircle(S/2,S/2,R-6,1);mark.drawCircle(S/2,S/2,R-7,1);
 label(mark,S/2-labelWidth(word)/2,S/2-15,word,1,1,2);
 const float ca=1/scale,sa=0;
 const int reach=int(R*scale)+2;
 for(int y=-reach;y<=reach;++y)for(int x=-reach;x<=reach;++x){
  const int sx=int(lroundf(x*ca+y*sa))+S/2,sy=int(lroundf(-x*sa+y*ca))+S/2;
  if(sx>=0&&sy>=0&&sx<S&&sy<S&&mark.getPixel(sx,sy))c.drawPixel(cx+x,cy+y,0);
 }
}
// End of the shift: a plain report sheet on a clipboard. The rows fill in one by one,
// then a stamp comes down: "ОТЛИЧНО", or "ВЫГОВОР" after three mistakes (with the fine).
static void report(GFXcanvas1& c,const Visit& v){
 const float age=v.age;
 c.fillScreen(0);
 constexpr int x=60,w=200,h=220;
 const bool reprimand=v.reportWrong>=Night::reprimandMistakes;
 const bool slam=age>=Night::reportStampAge&&age<Night::reportStampAge+110;
 const int top=10+mix(230,0,stage(age,0,380))+(slam?2:0);
 c.fillRoundRect(x,top,w,h,4,1);
 // The clip.
 c.fillRoundRect(x+w/2-26,top-5,52,14,5,0);
 c.fillRoundRect(x+w/2-24,top-3,48,10,4,1);
 c.fillRect(x+w/2-9,top-1,18,3,0);
 // Title, shift number.
 const char* title="ОТЧЁТ О СМЕНЕ";
 label(c,x+w/2-labelWidth(title,2)/2+1,top+16,title,0,2,2);
 c.fillRect(x+20,top+46,w-40,1,0);
 char text[40];
 snprintf(text,sizeof(text),"Смена %u, 22:00 - %02u:%02u",unsigned(v.shifts?v.shifts:1),unsigned(v.reportEnd/60),unsigned(v.reportEnd%60));
 label(c,x+w/2-labelWidth(text)/2,top+52,text,0);
 // The rows, with a dotted leader to the number.
 // The rows: right, mistakes, earned, then what thieves took and the fine, when there are any.
 const char* names[]={"Верно","Ошибки","Заработано","Украдено","Штраф"};
 uint8_t order[5];int rows=0;
 order[rows++]=0;order[rows++]=1;order[rows++]=2;
 if(v.reportStolen)order[rows++]=3;
 if(reprimand)order[rows++]=4;
 for(int n=0;n<rows;++n){
  if(age<450+220*n)break;
  const int i=order[n];
  const int y=top+72+n*16;
  if(i==0)snprintf(text,sizeof(text),"%u/%u",unsigned(v.reportRight),unsigned(v.reportRight+v.reportWrong));
  else if(i==1)snprintf(text,sizeof(text),"%u",unsigned(v.reportWrong));
  else if(i==2)snprintf(text,sizeof(text),"%u",unsigned(v.reportEarned));
  else if(i==3)snprintf(text,sizeof(text),"-%u",unsigned(v.reportStolen));
  else snprintf(text,sizeof(text),"-%u",unsigned(v.reportFine));
  const int left=x+22,right=x+w-22,nameEnd=left+labelWidth(names[i]),valueAt=right-labelWidth(text);
  label(c,left,y,names[i],0);
  label(c,valueAt,y,text,0);
  for(int d=nameEnd+5;d<valueAt-4;d+=3)c.drawPixel(d,y+9,0);
 }
 // The stamp: dropped from a little higher and larger, it lands with a thud.
 if(age>=Night::reportStampAge-90){
  const float fall=stage(age,Night::reportStampAge-90,Night::reportStampAge);
  stamp(c,x+w/2,top+166,reprimand?"ВЫГОВОР":"ОТЛИЧНО",1.5f-.5f*fall);
 }
 // A to go on, once the sheet is filled in.
 if(age>=Night::reportReadyAge&&(v.age/400)%2==0){
  const int bx=x+w-30,by=top+h-22;
  label(c,bx,by,"A",0);
  c.fillTriangle(bx+10,by+3,bx+10,by+11,bx+14,by+7,0);
 }
}
}
