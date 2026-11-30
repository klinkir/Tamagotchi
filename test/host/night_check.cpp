#include "Print.h"
#include "../../src/main.cpp"
#include <cassert>
#include <fstream>
#include <set>
static void snapshot(GFXcanvas1& c,const char* name){
 std::ofstream f(name,std::ios::binary);f<<"P4\n320 240\n";f.write(reinterpret_cast<const char*>(c.getBuffer()),9600);
}
static void checkFaces(GFXcanvas1& c){
 for(uint8_t id=0;id<25;++id){
  const auto& art=NightArt::visitors[id].portrait;
  const NightUI::Box bounds{30,20,30+art.w,20+art.h};
  c.fillScreen(0);
  NightUI::portrait(c,id,bounds,{});
  GFXcanvas1 idle(320,240);
  memcpy(idle.getBuffer(),c.getBuffer(),9600);
  for(int expression=0;expression<2;++expression){
   c.fillScreen(0);
   NightUI::portrait(c,id,bounds,{expression==0,expression==1});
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
  }
  for(auto voice:{NightFace::Greeting,NightFace::Mutter,NightFace::Refusal}){
   NightFace::Animation anim;
   anim.reset(id,0);
   anim.speak(id,voice);
   const auto& envelope=NightFace::voices[id][voice];
   bool talked=false;
   for(uint32_t elapsed=0;elapsed<envelope.duration;elapsed+=100){
    assert(anim.pose().talk==bool((envelope.mouth>>(elapsed/100))&1));
    talked|=anim.pose().talk;
    anim.advance(100);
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
 assert(anim.pose().blink);
 anim.advance(114);
 assert(anim.pose().blink);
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
 checkFaces(c);
 auto screen=[&](const char* n){NightUI::draw(c,v,0,0,false);snapshot(c,n);};
 v.age=525;screen("entry.pbm");v.update(0,true);assert(v.phase==Choose);
 screen("table.pbm");v.serve();v.update(1500);assert(v.phase==Clear&&v.dirty&&v.plate&&!v.sweep());
 v.remove();assert(v.age==0);v.update(120);assert(v.sweep()&&v.liftAtSweep==120);v.update(635);screen("sweep.pbm");
 v.update(5000);assert(v.phase==Hall&&!v.dirty);
 v.update(1820);assert(v.money==2);v.pay();assert(v.money==2);v.update(0,true);
 assert(v.phase==Rest);v.age=500;screen("rest.pbm");v.update(0,true);assert(v.phase==Door);
 v.window(100);screen("door.pbm");
 v.id=2;
 for(int position:{0,25,50,75,100}){
  v.shutter=position;
  NightUI::draw(c,v,0,0,false);
  auto label="window_"+std::to_string(position)+".pbm";
  snapshot(c,label.c_str());
 }
 NightUI::draw(c,v,1,0,false);snapshot(c,"zoom.pbm");
 NightUI::draw(c,v,1,0,false,{true,false});snapshot(c,"blink.pbm");
 NightUI::draw(c,v,1,0,false,{false,true});snapshot(c,"speech.pbm");
 v.dirty=true;v.decide(true,true);assert(!v.wasClean);v.update(0,true);v.serve();v.update(1050);v.remove();v.sweep();v.update(2100);v.update(0,true);assert(v.money==3);
 std::set<int> ids;for(int i=0;i<25;i++){ids.insert(v.id);v.next();}
 assert(ids.size()==25);
 puts("PASS: 25 IDs; partial vs full closure; one admit; plate guard; pre-service cleanliness; one payment; skips");
}
