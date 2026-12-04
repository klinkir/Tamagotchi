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

static void entry(GFXcanvas1& c,const Visit& v){
 const float age=v.age;
 if(age<55||age>=1165){
  c.fillScreen(0);
  return;
 }
 bg(c,NightArt::city);
 constexpr Box portal={141,65,257,204};
 const float open=stage(age,85,370)*(1-stage(age,840,1130));
 const float approach=stage(age,105,535);
 const float crossing=stage(age,500,670);
 const float advance=stage(age,650,1040);
 const int x=mix(mix(-54,174,approach)+mix(0,14,crossing),212,advance);
 const int foot=mix(mix(225,208,approach)-mix(0,4,crossing),153,advance);
 const int height=mix(mix(116,73,approach)-mix(0,7,crossing),15,advance);
 const float stride=pi*(3.25f*approach+.72f*crossing+2.35f*advance)+v.id*.27f;
 const float walking=stage(age,140,225)*(1-stage(age,985,1040));
 const int light=1+mix(0,3,stage(age,300,615));

 thresholdLight(c,portal,open);
 // Draw the visitor behind the jamb and door as their feet pass the sill.
 c.fillRect(portal.l,portal.t,portal.r-portal.l,portal.b-portal.t,1);
 c.drawFastHLine(142,145,114,0);
 c.drawLine(177,145,147,203,0);
 c.drawLine(219,145,250,203,0);
 c.drawFastHLine(158,183,81,0);
 c.drawFastHLine(169,162,60,0);
 c.fillRoundRect(217,118,20,20,8,0);
 c.fillRoundRect(219,134,16,19,4,0);
 c.drawFastHLine(222,129,9,1);
 c.drawFastHLine(143,203,113,0);
 if(foot<=portal.b)rearGuest(c,v,x,foot,height,stride,walking,light,portal);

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

static void flexibleArm(GFXcanvas1& c,Point root,Point tip,int bend,int grip=3){
 const Point control={(root.x+tip.x)/2+bend,max(tip.y-22,140)};
 constexpr int segments=20;
 Point centers[segments+1];
 int radii[segments+1];
 for(int i=0;i<=segments;++i){
  const float t=float(i)/segments;
  centers[i]=between(between(root,control,t),between(control,tip,t),t);
  radii[i]=mix(9,grip,t);
 }
 for(int i=0;i<=segments;++i)c.fillCircle(centers[i].x,centers[i].y,radii[i]+1,0);
 for(int i=0;i<=segments;++i)c.fillCircle(centers[i].x,centers[i].y,radii[i],1);
 for(int i=5;i<segments-1;i+=5)c.drawCircle(centers[i].x,centers[i].y,2,0);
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

static void drawMeal(GFXcanvas1& c,uint8_t id){
 // Each meal sprite contains its own rim. Use its central food area over the shared plate.
 static constexpr uint8_t bases[]={26,28,25,27,24,29,25,28};
 const auto& food=NightArt::foods[id];
 const int sourceHeight=bases[id];
 const int height=sourceHeight*plateHeight/22;
 const int width=food.w*plateWidth/48;
 const int left=plateCenter.x-width/2, top=plateCenter.y-5-height;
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

static void pickup(GFXcanvas1& c,uint32_t pickupTime,float sweepAge){
 const float reach=stage(pickupTime,0,gripAge);
 const float lift=stage(pickupTime,gripAge,Night::plateLiftDuration);
 const float down=stage(sweepAge,brushPark,plateSetDown);
 const float withdraw=stage(sweepAge,plateSetDown,2092);
 const Point grip=between(between(plateGrip,raisedPlate,lift),plateGrip,down);
 const Point tip=between(between(armRoot,grip,reach),armRoot,withdraw);
 if(reach>0&&withdraw<1)flexibleArm(c,armRoot,tip,-24,lift>0&&down<1?4:3);
 drawPlate(c,grip);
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
  const int waitX=min(94,plateGrip.x-9-standingHeight*back.w/back.h/2);
  const int x=mix(mix(mix(-164,waitX,arrival),plateCenter.x,sit),500,exit);
  const int h=standingHeight+mix(0,50,sit);
  // Compose the upper body in front of the table, with the legs below the frame.
  const int closeTop=max(screen.b-h*3/5,mix(mix(69,60,arrival),18,sit));
  // The wide-brimmed guest's thin neck would leave the center of the table exposed.
  constexpr uint8_t wideBrimGuest=20;
  const int top=closeTop+mix(0,14,exit)+(v.id==wideBrimGuest&&!v.accountant()?mix(0,39,sit):0);
  const float bite=stage(action,.25f,.35f)*(1-stage(action,.36f,.45f));
  const float chew=stage(action,.44f,.51f)*(1-stage(action,.52f,.62f));
  const int nod=mix(0,12,bite)+mix(0,8,chew);
  // The guest covers the dish from the player's side. Reveal the empty plate as they leave.
  if(action<.25f||action>=.62f)drawPlate(c,plateGrip);
  if(action<.25f)drawMeal(c,v.food);
  rearGuest(c,v,x,top+h,h,0,0,3,screen,nod);
 }else if(v.plate){
  drawPlate(c,plateGrip);
 }else{
  if(sweeping)drawBrush(c,v.age,cleanEdge);
  const uint32_t pickupTime=sweeping?min(Night::plateLiftDuration,v.liftAtSweep+v.age):v.age;
  pickup(c,pickupTime,sweeping?float(v.age):0);
 }

}

static void hall(GFXcanvas1& c,const Visit& v){
 const float age=v.age;
 if(age<55){
  c.fillScreen(0);
  return;
 }
 bg(c,NightArt::hall);
 const float approach=stage(age,70,1330);
 const float exit=stage(age,1990,3270);
 const int x=mix(mix(98,199,approach),160,exit);
 const int foot=mix(mix(360,185,approach),137,exit);
 const int height=mix(mix(119,74,approach),26,exit);
 const float motion=sinf(approach*pi)+sinf(exit*pi);
 constexpr Box farDoor={127,61,193,138};
 const float stride=pi*(5*approach+5*exit)+v.id*.27f;
 rearGuest(c,v,x,foot,height,stride,max(0.0f,motion),2,foot<=farDoor.b?farDoor:screen);

 constexpr uint32_t releaseAge=1530;
 constexpr uint32_t slotAge=1750;
 constexpr Point release={232,136};
 constexpr Point slot={252,118};
 const bool donating=v.correct&&v.served;
 if(donating&&age>=1320&&age<1960){
  const float reach=stage(age,1320,releaseAge)*(1-stage(age,releaseAge,1960));
  const Point shoulder={x+11,foot-29};
  const Point tip=between(shoulder,release,reach);
  shortArm(c,shoulder,{tip.x+3,tip.y+8},tip);
 }

 // The cabinet occludes the guest. The lip occludes the coin as it enters the slot.
 sprite(c,NightArt::hall,0,0,320,240,Box{234,112,282,188});
 NightSceneUI::cabinetDisplay(c,v);
 if(donating&&age>=1430&&age<Night::paymentContactAge){
  const float flight=stage(age,releaseAge,slotAge);
  const float sink=stage(age,slotAge,Night::paymentContactAge);
  const auto& art=(v.age/38)%2?NightArt::coin:NightArt::edge;
  Point pos=between({release.x,release.y-6},{slot.x,slot.y-6},flight);
  pos.y-=lroundf(sinf(3.141593f*flight)*18);
  pos.y+=int(12*sink);
  if(age<releaseAge){
   const Point tip=between({x+11,foot-29},release,stage(age,1320,releaseAge));
   pos={tip.x,tip.y-6};
  }
  sprite(c,art,pos.x-art.w/2,pos.y-art.h/2,art.w,art.h,
    age>=slotAge?Box{slot.x-8,0,slot.x+9,slot.y}:screen);
 }
}

static void rest(GFXcanvas1& c,const Visit& v){
 bg(c,NightArt::sweat);
 const float age=v.age;
 const float wipe=stage(age,115,390)*(1-stage(age,570,820));
 const float cross=stage(age,390,525);
 const Point at=between({207,70},{228,61},cross);
 const Point tip=between({237,247},at,wipe);
 if(wipe>0)flexibleArm(c,{237,247},tip,25);

 if(age<455){
  const int y=mix(51,58,stage(age,85,320));
  c.fillTriangle(207,y,204,y+7,210,y+7,0);
  c.fillCircle(207,y+7,3,0);
  c.drawPixel(206,y+6,1);
 }else if(age<700){
  const float flick=stage(age,455,700);
  const int x=mix(214,265,flick), y=mix(61,74,flick)-lroundf(sinf(flick*3.141593f)*27);
  if(flick<.65f)c.drawLine(x-3,y+1,x,y,0);
  c.drawPixel(x,y,1);
  if(flick<.8f)c.drawPixel(x+6,y-4,1);
 }
 const float close=stage(age,280,410)*(1-stage(age,525,680));
 if(close>0){
  const int pixels=mix(0,8,close);
  for(int x:{105,187}){
   c.fillRect(x,100,44,pixels,1);
   c.drawLine(x+2,100+pixels,x+40,100+pixels,0);
  }
 }
 const float relief=stage(age,590,775);
 if(relief>0){
  const int y=116+mix(0,5,relief);
  c.fillRect(153,112,33,16,1);
  c.drawLine(158,116,169,y,0);
  c.drawLine(169,y,181,116,0);
 }
}

// End of a shift: a report sheet slides up and fills in row by row. Right decisions,
// mistakes and coins earned; three mistakes stamp a reprimand and take the fine.
// The foot of the sheet shows the next shift's admission rule.
static void report(GFXcanvas1& c,const Visit& v){
 using NightSceneUI::Icon;
 using NightSceneUI::icon;
 const float age=v.age;
 c.fillScreen(0);
 const int top=22+mix(218,0,stage(age,0,380));
 constexpr int x=78,w=164,h=206;
 // Paper on a clipboard.
 c.fillRoundRect(x,top,w,h,5,1);
 c.drawRoundRect(x+3,top+3,w-6,h-6,3,0);
 c.fillRoundRect(x+w/2-22,top-7,44,15,4,0);
 c.fillRoundRect(x+w/2-19,top-5,38,11,3,1);
 c.fillRect(x+w/2-8,top-2,16,5,0);
 // Header: the rule of the shift that just ended, and a mark per guest: dot right, cross wrong.
 icon({c,x+14,top+14,26},NightSceneUI::rules[v.reportShift%6]);
 for(int i=0;i<6;++i){
  const int mx=x+60+i*15,my=top+27;
  if(i<v.reportRight)c.fillCircle(mx,my,4,0);
  else if(i<v.reportRight+v.reportWrong){c.drawLine(mx-4,my-4,mx+4,my+4,0);c.drawLine(mx+4,my-4,mx-4,my+4,0);}
  else c.drawCircle(mx,my,4,0);
 }
 c.drawFastHLine(x+10,top+48,w-20,0);
 c.setTextColor(0);c.setTextSize(3);
 char text[8];
 const int rows[]={v.reportRight,v.reportWrong,v.reportEarned};
 for(int i=0;i<3;++i){
  if(age<450+250*i)break;
  const int y=top+56+i*30;
  if(i==0)icon({c,x+14,y,24},Icon::Check);
  if(i==1)icon({c,x+14,y,24},Icon::Reject);
  if(i==2)sprite(c,NightArt::coin,x+15,y+1,22,22);
  snprintf(text,sizeof(text),i==2?"+%d":"%d",rows[i]);
  c.setCursor(x+50,y+2);c.print(text);
 }
 const bool reprimand=v.reportWrong>=Night::reprimandMistakes;
 if(reprimand&&age>=1250){
  // The fine on its own row, and a rubber stamp slammed over the sheet.
  const int y=top+56+3*30;
  sprite(c,NightArt::coin,x+15,y+1,22,22);
  snprintf(text,sizeof(text),"-%d",v.reportFine);
  c.setCursor(x+50,y+2);c.print(text);
  const int cx=x+124,cy=top+120,r=mix(40,27,stage(age,1250,1370));
  for(int ring=0;ring<3;++ring)c.drawCircle(cx,cy,r-ring,0);
  c.drawCircle(cx,cy,r-7,0);
  icon({c,cx-r/2,cy-r/2,r},Icon::Reject);
  icon({c,cx-r/2+1,cy-r/2,r},Icon::Reject);
 }
 // Foot: the next shift's rule, and A to start it once the sheet is filled in.
 if(age>=Night::reportReadyAge){
  const int y=top+h-30;
  c.drawFastHLine(x+10,y-6,w-20,0);
  NightSceneUI::Mark{c,x+14,y,22}.arrow(1,8,14,8);
  icon({c,x+44,y-2,24},NightSceneUI::rules[v.shift%6]);
  if((v.age/400)%2==0){
   c.drawCircle(x+w-24,y+10,8,0);
   c.setTextSize(1);c.setCursor(x+w-26,y+7);c.print('A');
  }
 }
}
}
