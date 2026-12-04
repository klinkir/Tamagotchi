#include "Print.h"
#include "../../src/main.cpp"
#include <cassert>
#include <fstream>
#include <set>
static void snapshot(GFXcanvas1& c,const char* name){
 std::ofstream f(name,std::ios::binary);f<<"P4\n320 240\n";f.write(reinterpret_cast<const char*>(c.getBuffer()),9600);
}
static void drawTestPortrait(GFXcanvas1& c,uint8_t id,NightUI::Box bounds,NightFace::Pose face){
 const auto& art=NightArt::visitors[id].portrait;
 const int w=min(bounds.r-bounds.l,art.w*(bounds.b-bounds.t)/art.h);
 const int h=w*art.h/art.w;
 NightUI::sprite(c,art,(bounds.l+bounds.r-w)/2,bounds.b-h,w,h,bounds,
    NightUI::visitorLids(id,face),NightUI::visitorMouth(id,face));
}
static void checkPrivateMeal(GFXcanvas1& c){
 Night::Visit guest;
 uint8_t seated[9600];
 for(guest.id=0;guest.id<25;++guest.id){
  guest.enter(Night::Choose);
  guest.age=Night::tableArrivalDuration;
  guest.food=0;
  guest.serve();
  guest.age=370;
  NightUI::draw(c,guest,0,0,false);
  if(guest.id==0){
   int covered=0;
   for(int x=60;x<300;++x)covered+=!c.getPixel(x,170);
   assert(covered>150);
   int backAtFrameEdge=0;
   for(int x=152;x<208;++x)backAtFrameEdge+=!c.getPixel(x,238);
   assert(backAtFrameEdge>40);
  }
  memcpy(seated,c.getBuffer(),sizeof(seated));
  guest.food=7;
  NightUI::draw(c,guest,0,0,false,{true,true});
  assert(memcmp(seated,c.getBuffer(),sizeof(seated))==0);
  guest.age=433;
  NightUI::draw(c,guest,0,0,false);
  assert(memcmp(seated,c.getBuffer(),230*40)!=0);
  assert(memcmp(seated+230*40,c.getBuffer()+230*40,10*40)==0);
  guest.update(Night::eatingDuration-guest.age);
  assert(guest.phase==Night::Clear&&guest.dirty&&guest.plate);
  NightUI::draw(c,guest,0,0,false);
  assert(memcmp(seated,c.getBuffer(),sizeof(seated))!=0);
 }
 puts("PASS: close rear view, subtle meal motion for all 25 guests, obscured food and plate reveal");
}
static void checkPlantedFeet(GFXcanvas1& c){
 Night::Visit guest;
 auto stance=[&](float stride){
  c.fillScreen(1);
  NightVisitScene::rearGuest(c,guest,160,206,120,stride,1,1);
  int left=0,right=0;
  for(int y=195;y<203;++y){
   for(int x=120;x<160;++x)left+=!c.getPixel(x,y);
   for(int x=160;x<200;++x)right+=!c.getPixel(x,y);
  }
  return left-right;
 };
 assert(stance(NightVisitScene::pi*.5f)<0);
 assert(stance(NightVisitScene::pi*1.5f)>0);
 puts("PASS: the doorway walk alternates the planted foot");
}
static void checkSceneEdges(GFXcanvas1& c){
 Night::Visit guest;
 guest.shutter=100;
 NightUI::draw(c,guest,0,0,false);
 assert(memcmp(c.getBuffer(),NightArt::overview.bits,16*40)==0);
 assert(memcmp(c.getBuffer()+232*40,NightArt::overview.bits+232*40,8*40)==0);
 std::set<uint32_t> plaques;
 for(guest.shift=0;guest.shift<6;++guest.shift){
  NightUI::draw(c,guest,0,0,false);
  uint32_t hash=2166136261u;
  for(int y=179;y<230;++y)for(int x=46;x<139;++x)hash=(hash^c.getPixel(x,y))*16777619u;
  plaques.insert(hash);
 }
 assert(plaques.size()==6);
 guest.shift=0;
 guest.enter(Night::Choose);
 NightUI::draw(c,guest,0,0,false);
 assert(memcmp(c.getBuffer(),NightArt::table.bits,16*40)==0);
 assert(memcmp(c.getBuffer()+224*40,NightArt::table.bits+224*40,16*40)==0);
 guest.enter(Night::Hall);
 guest.age=3300;
 guest.paid=guest.correct=guest.served=true;
 guest.money=23;
 NightUI::draw(c,guest,0,0,false);
 assert(memcmp(c.getBuffer(),NightArt::hall.bits,16*40)==0);
 assert(memcmp(c.getBuffer()+224*40,NightArt::hall.bits+224*40,16*40)==0);
 uint8_t cabinet[14*5];
 for(int y=0;y<14;++y)memcpy(cabinet+y*5,c.getBuffer()+(128+y)*40+29,5);
 guest.money=24;
 NightUI::draw(c,guest,0,0,true);
 bool changed=false;
 for(int y=0;y<14;++y)changed|=memcmp(cabinet+y*5,c.getBuffer()+(128+y)*40+29,5)!=0;
 assert(changed);
 assert(memcmp(c.getBuffer()+224*40,NightArt::hall.bits+224*40,16*40)==0);
 snapshot(c,"pause.pbm");
 puts("PASS: scene edges, six rule plaques, local coin counter and pause card");
}
static void checkSideLook(GFXcanvas1& c){
 Night::Visit guest;
 guest.shutter=100;
 guest.age=700;
 NightUI::draw(c,guest,0,0,false);
 uint8_t settled[9600];
 memcpy(settled,c.getBuffer(),sizeof(settled));
 guest.age=0;
 NightUI::draw(c,guest,0,0,false);
 assert(memcmp(settled,c.getBuffer(),sizeof(settled))==0);
 guest.age=700;
 uint8_t frameTop[1600];
 memcpy(frameTop,c.getBuffer(),sizeof(frameTop));
 NightUI::draw(c,guest,0,0,false,{},1);
 assert(memcmp(frameTop,c.getBuffer(),sizeof(frameTop))!=0);
 NightUI::draw(c,guest,0,0,false,{},0,1);
 assert(memcmp(frameTop,c.getBuffer(),sizeof(frameTop))!=0);
 for(guest.id=0;guest.id<25;++guest.id){
  const auto box=NightWindow::visitorBox(guest.id,NightWindow::outsideProjection(0,0,0));
  const auto side=NightWindow::visitorBox(guest.id,NightWindow::outsideProjection(0,1,0));
  assert(abs(side.l-box.l)<=48);
  assert(box.t<NightWindow::opening.b&&box.b>NightWindow::opening.b);
  assert(box.r>NightWindow::opening.l&&box.l<NightWindow::opening.r);
  const auto down=NightWindow::visitorBox(guest.id,NightWindow::outsideProjection(0,0,1));
  assert(down.t<box.t&&down.b-down.t==box.b-box.t);
  const auto close=NightWindow::visitorBox(guest.id,NightWindow::outsideProjection(1,0,1));
  assert(close.r-close.l>box.r-box.l);
 }
 guest.id=2;
 const auto mouth=[](float lookY){
  const auto b=NightWindow::visitorBox(2,NightWindow::outsideProjection(0,0,lookY));
  return b.t+(b.b-b.t)*134/200;
 };
 assert(mouth(0)>=NightWindow::opening.b);
 const auto hole=NightWindow::frameProjection(0,0,1).box(NightWindow::opening);
 assert(mouth(1)>hole.t&&mouth(1)<hole.b);
 guest.shutter=0;
 NightUI::draw(c,guest,0,0,false,{},.5f,.5f);
 uint8_t closed[9600];
 memcpy(closed,c.getBuffer(),sizeof(closed));
 guest.id=23;
 NightUI::draw(c,guest,0,0,false,{true,true},.5f,.5f);
 assert(memcmp(closed,c.getBuffer(),sizeof(closed))==0);
 NightWindow::Motion motion;
 motion.move(1,80,NightWindow::glanceRate,.004f);
 assert(motion.value<.32f);
 const float before=motion.value;
 motion.move(-1,1,NightWindow::glanceRate,.004f);
 assert(fabsf(motion.value-before)<.05f);
 motion.move(-1,800,NightWindow::glanceRate,.004f);
 assert(motion.value==-1&&motion.velocity==0);
 puts("PASS: layered horizontal and vertical view, 25 cropped portraits, opaque shutter, continuous reversal");
}
static void checkLookControls(){
 for(auto& pin:pins)pin=HIGH;
 Preferences::m["nightvis/progress"]=2;
 auto visible=[](){
  uint32_t hash=2166136261u;
  for(int y=0;y<48;++y)for(int x=0;x<320;++x)hash=(hash^tft.getPixel(x,y))*16777619u;
  return hash;
 };
 const auto start=millis();
 uint32_t straight=0,side=0;
 tick=[&](){
  const auto elapsed=millis()-start;
  if(elapsed==100)position+=13;
  const bool both=elapsed>=2830&&elapsed<3250;
  pins[DPAD_LEFT]=((elapsed>=1080&&elapsed<1520)||both)?LOW:HIGH;
  pins[DPAD_RIGHT]=both?LOW:HIGH;
  pins[DPAD_DOWN]=(elapsed>=2200&&elapsed<2640)?LOW:HIGH;
  pins[BTN1]=((elapsed>=3300&&elapsed<3340)||elapsed>=3650)?LOW:HIGH;
  if(elapsed==960)straight=visible();
  if(elapsed==1472){side=visible();assert(side!=straight);}
  if(elapsed==2070||elapsed==3200){
   if(visible()!=straight)fprintf(stderr,"Gaze still moving at %lu ms (%08x != %08x)\n",elapsed,visible(),straight);
   assert(visible()==straight);
  }
  if(elapsed==2560)assert(visible()!=straight&&visible()!=side);
  assert(elapsed<3800);
 };
 runNightVisitors();
 tick={};
 assert(!nightOwnsDpad);
 pins[BTN1]=HIGH;
 const int before=position;
 pins[DPAD_RIGHT]=LOW;
 for(int i=0;i<3;++i)gameDelay(20);
 pins[DPAD_RIGHT]=HIGH;
 for(int i=0;i<3;++i)gameDelay(20);
 assert(position==before+1);
 puts("PASS: horizontal and vertical buttons, return to center, opposing buttons cancel");
}
static void checkFaces(GFXcanvas1& c){
 for(uint8_t id=0;id<25;++id){
  const auto& art=NightArt::visitors[id].portrait;
  const NightUI::Box bounds{30,20,30+art.w,20+art.h};
  c.fillScreen(0);
  drawTestPortrait(c,id,bounds,{});
  GFXcanvas1 idle(320,240);
  memcpy(idle.getBuffer(),c.getBuffer(),9600);
  for(int expression=0;expression<2;++expression){
   c.fillScreen(0);
   drawTestPortrait(c,id,bounds,{expression==0,expression==1});
   int changed=0;
   for(int y=0;y<240;++y)for(int x=0;x<320;++x){
    if(c.getPixel(x,y)==idle.getPixel(x,y))continue;
    const int sx=x-bounds.l,sy=y-bounds.t;
    assert(sx>=0&&sx<art.w&&sy>=0&&sy<art.h);
    assert(!art.mask||NightUI::pixelBit(art.mask,(art.w+7)/8,sx,sy));
    assert(NightFace::changes(NightFace::patches[id][expression],sx,sy));
    ++changed;
   }
   assert(changed>0||(id==21&&expression==0));
   NightFace::Pose intermediate{};
   if(expression==0)intermediate.lidLevel=1;else intermediate.mouthLevel=1;
   const auto* patch=expression==0?NightFace::lidPatch(id,intermediate):NightFace::mouthPatch(id,intermediate);
   assert(patch||(id==21&&expression==0));
   if(!patch)continue;
   GFXcanvas1 partial(320,240);
   drawTestPortrait(partial,id,bounds,intermediate);
   assert(memcmp(partial.getBuffer(),idle.getBuffer(),9600)!=0);
   assert(memcmp(partial.getBuffer(),c.getBuffer(),9600)!=0);
  }
  for(auto voice:{NightFace::Greeting,NightFace::Mutter,NightFace::Refusal}){
   NightFace::Animation anim;
   anim.reset(id,0);
   anim.speak(id,voice);
   const auto& envelope=NightFace::voices[id][voice];
   bool talked=false;
   for(uint32_t elapsed=0;elapsed<envelope.duration;elapsed+=10){
    assert(anim.pose().mouthLevel==NightFace::mouthLevelAt(envelope,elapsed));
    talked|=anim.pose().talk;
    anim.advance(10);
   }
   assert(talked&&!anim.pose().talk);
  }
 }
 assert(NightFace::changes(NightFace::patches[2][0],120,81));
 NightFace::Animation anim;
 anim.reset(0,0);
 anim.advance(2999);
 assert(!anim.pose().blink);
 int start=3000;
 anim.advance(1);
 while(!anim.pose().blink&&start<7000){++start;anim.advance(1);}
 assert(anim.pose().lidLevel==1);
 anim.advance(36);assert(anim.pose().lidLevel==2);
 anim.advance(43);assert(anim.pose().lidLevel==1);
 anim.advance(35);assert(anim.pose().lidLevel==1);
 anim.advance(1);
 assert(!anim.pose().blink);
 puts("PASS: registered face patches for 25 visitors; 75 voice envelopes; blink timing");
}
int main(){
 using namespace Night;
 Visit v;
 v.window(-100);v.finishClosing(true);assert(v.phase==Door);
 v.window(50);assert(v.inspected&&v.greeting);
 auto id=v.id;v.zoom=true;v.window(-49);v.finishClosing(true);assert(v.phase==Door&&v.id==id);
 v.window(-1);assert(v.phase==Door&&!v.refusal);
 v.finishClosing(true);assert(v.phase==Refused&&v.refusal&&!v.zoom);
 v.decide(true,true);assert(v.phase==Refused);
 v.update(600,false);assert(v.id==id);
 v.update(1,true);assert(v.id!=id&&v.phase==Door);
 v.window(100);v.decide(true,true);v.decide(true,true);assert(v.phase==Entry);
 GFXcanvas1 c(320,240);
 checkSceneEdges(c);
 checkPrivateMeal(c);
 checkPlantedFeet(c);
 checkSideLook(c);
 checkFaces(c);
 auto screen=[&](const char* n){NightUI::draw(c,v,0,0,false);snapshot(c,n);};
 v.age=525;screen("entry.pbm");v.update(0,true);assert(v.phase==Choose);
 screen("table.pbm");v.update(500);v.serve();v.update(360);screen("eating.pbm");
 v.update(1140);assert(v.phase==Clear&&v.dirty&&v.plate&&!v.sweep());
 v.remove();assert(v.age==0);v.update(120);assert(v.sweep()&&v.liftAtSweep==120);v.update(635);screen("sweep.pbm");
 v.update(5000);assert(v.phase==Hall&&!v.dirty);
 v.update(paymentContactAge-100);screen("coin_in_flight.pbm");
 v.update(99);assert(v.money==0);
 v.update(1);assert(v.money==2);screen("paid.pbm");v.pay();assert(v.money==2);v.update(0,true);
 assert(v.phase==Rest);v.age=500;screen("rest.pbm");v.update(0,true);assert(v.phase==Door);
 v.window(100);screen("door.pbm");
 v.id=2;
 v.age=700;
 for(int position:{0,25,50,75,100}){
  v.shutter=position;
  NightUI::draw(c,v,0,0,false);
  auto label="window_"+std::to_string(position)+".pbm";
  snapshot(c,label.c_str());
 }
 NightUI::draw(c,v,1,0,false);snapshot(c,"zoom_straight.pbm");
 NightUI::draw(c,v,1,0,false,{},-1);snapshot(c,"zoom.pbm");
 NightUI::draw(c,v,1,0,false,{},1);snapshot(c,"zoom_other_side.pbm");
 NightUI::draw(c,v,0,0,false,{},0,-1);snapshot(c,"look_up.pbm");
 NightUI::draw(c,v,0,0,false,{},0,1);snapshot(c,"look_down.pbm");
 NightUI::draw(c,v,0,0,false,{},-1,.55f);snapshot(c,"look_toward_guest.pbm");
 NightUI::draw(c,v,1,0,false,{true,false},-1);snapshot(c,"blink.pbm");
 NightUI::draw(c,v,1,0,false,{false,true},-1);snapshot(c,"speech.pbm");
 v.dirty=true;v.decide(true,true);assert(!v.wasClean);v.update(0,true);v.serve();v.update(1050);v.remove();v.sweep();v.update(2100);v.update(0,true);assert(v.money==3);
 std::set<int> ids;for(int i=0;i<25;i++){ids.insert(v.id);v.next();}
 assert(ids.size()==25);
 {
  Visit right;right.inShift=accountantTurn;right.problem();
  const int sum=right.answer();assert(right.accountant()&&sum>0&&sum<=20);
  right.window(100);assert(right.inspected&&!right.calculatorReady());
  right.submit();assert(!right.answered);
  right.update(calculatorPushDuration);assert(right.calculatorReady());
  right.press(0,-1);assert(right.guess==1);
  right.press(-1,0);right.press(0,1);assert(right.guess==91);
  right.press(1,0);right.press(0,1);assert(right.guess==90);
  right.guess=sum;right.submit();assert(right.answered&&right.answerOk);
  right.update(answerShowDuration);assert(right.phase==Entry&&right.correct);
  Visit wrong;wrong.inShift=accountantTurn;wrong.problem();
  wrong.window(100);wrong.update(calculatorPushDuration);
  wrong.guess=wrong.answer()+1;wrong.submit();wrong.update(answerShowDuration);
  assert(wrong.phase==Refused&&!wrong.correct);
 }
 {
  Visit shift;shift.inShift=5;shift.money=10;shift.shiftRight=3;shift.shiftWrong=2;shift.shiftEarned=6;
  shift.next();
  assert(shift.phase==Report&&shift.reportRight==3&&shift.reportWrong==2&&shift.reportEarned==6);
  assert(shift.reportFine==0&&shift.money==10&&shift.shiftRight==0&&shift.shiftWrong==0);
  shift.update(reportReadyAge-1,true);assert(shift.phase==Report);
  shift.update(1,true);assert(shift.phase==Door&&shift.inShift==0);
  Visit fined;fined.inShift=5;fined.money=2;fined.shiftWrong=3;fined.next();
  assert(fined.reportFine==2&&fined.money==0);
 }
 checkLookControls();
 puts("PASS: 25 IDs; partial vs full closure; one admit; plate guard; pre-service cleanliness; one payment; skips");
}
