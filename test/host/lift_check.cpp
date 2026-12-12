// Host check for the Lift Rush rules: g++ -std=c++17 -Iinclude test/host/lift_check.cpp
#include "lift_core.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using namespace LiftRush;

static void run(Game& g,uint32_t ms,float movePerFrame=0){
 for(uint32_t t=0;t<ms;t+=20)g.advance(20,movePerFrame);
}
static Person* first(Game& g,Where w){for(auto& p:g.people)if(p.where==w)return &p;return nullptr;}

static void checkStart(){
 Game g;g.start(7);
 assert(g.floors==startFloors&&g.hearts==startHearts&&g.carY==0&&g.door==Closed);
 Person* p=first(g,Waiting);
 assert(p&&p->x==Game::doorX(p->side)&&p->to!=p->floor&&p->to<g.floors);
 puts("PASS: start");
}

// Car stops near a floor, glides onto it and opens; cranking with the gate open closes it.
static void checkSnapAndGate(){
 Game g;g.start(3);
 for(auto& p:g.people)p.where=Gone;g.spawnIn=1<<30;
 g.advance(20,floorH-10);
 assert(g.carY==floorH-10&&g.door==Closed);
 run(g,400);
 assert(g.carY==floorH&&(g.door==Opening||g.door==Open)&&g.stop==1);
 run(g,300);
 assert(g.door==Open&&g.gate==1);
 g.advance(20,2);assert(g.door==Open);   // A small wobble keeps it open.
 g.advance(20,4);assert(g.door==Closing);
 run(g,300);assert(g.door==Closed&&g.stop==-1);
 // Between floors far from both: no snapping.
 g.advance(20,30);run(g,600);
 assert(g.door==Closed&&g.carY==floorH+30);
 // The car stays inside the building.
 g.advance(20,-10000);assert(g.carY==0);
 g.advance(20,10000);assert(g.carY==g.top());
 puts("PASS: snapping and gate");
}

// An otter on the ground floor boards, rides to its floor and is delivered for points.
static void checkTrip(){
 Game g;g.start(11);
 for(auto& p:g.people)p.where=Gone;g.spawnIn=1<<30;
 Person& o=g.people[0];
 o=Person();o.where=Waiting;o.floor=0;o.to=2;o.total=o.left=30000;o.seq=++g.seq;o.x=Game::doorX(0);
 run(g,4000);                              // Walk to the shaft; the car is already here.
 assert(g.door==Open&&(o.where==Boarding||o.where==Riding));
 run(g,1000);assert(o.where==Riding&&o.x==Game::slotX(o.slot));
 g.advance(20,2*floorH);                   // Crank: the gate closes first, the car stays.
 assert(g.door==Closing&&g.carY==0);
 run(g,300);
 g.advance(20,2*floorH);assert(g.carY==2*floorH&&o.where==Riding);
 run(g,600);
 assert(o.where==Leaving&&o.floor==2&&g.delivered==1&&g.score>=10&&o.points==g.score);
 run(g,4000);assert(o.where==Gone);
 puts("PASS: a full trip");
}

static void checkAngerAndGameOver(){
 Game g;g.start(5);
 for(auto& p:g.people)p.where=Gone;g.spawnIn=1<<30;
 g.carY=g.top();g.door=Closed;g.idle=0;
 for(int i=0;i<3;++i){
  Person& o=g.people[i];o=Person();o.where=Waiting;o.floor=0;o.to=1;o.total=o.left=1000+500*i;o.seq=++g.seq;o.x=Game::doorX(0);
 }
 run(g,1100);assert(g.hearts==2&&g.people[0].where==Storming&&g.people[0].mad);
 run(g,1000);assert(g.hearts==0&&g.over);
 const uint32_t s=g.score;run(g,1000);assert(g.score==s);   // Frozen after game over.
 puts("PASS: anger costs hearts, three ends the shift");
}

static void checkCapacityAndLevel(){
 Game g;g.start(9);
 for(auto& p:g.people)p.where=Gone;g.spawnIn=1<<30;
 for(int i=0;i<6;++i){
  Person& o=g.people[i];o=Person();o.where=Waiting;o.floor=0;o.to=1;o.total=o.left=60000;o.seq=++g.seq;
  o.side=uint8_t(i&1);o.x=Game::doorX(o.side);
 }
 run(g,8000);
 assert(g.riders()==capacity&&g.waitingAt(0)==2);
 int slots=0;for(auto& p:g.people)if(p.where==Riding)slots|=1<<p.slot;
 assert(slots==15);
 g.door=Closing;run(g,300);g.advance(20,floorH);run(g,800);
 // Bonus: four delivered at one stop score more than four separately (5, 10, 15 extra).
 assert(g.score>=4*10+30);
 puts("PASS: capacity, levels and stop bonus");
}

static void checkSpawns(){
 Game g;g.start(1234);
 g.carY=g.top();
 for(int i=0;i<400;++i){
  g.spawn();
  for(int f=0;f<g.floors;++f)assert(g.waitingAt(f,0)<=queueMax&&g.waitingAt(f,1)<=queueMax);
 }
 for(auto& p:g.people)if(p.where==Waiting)assert(p.to!=p.floor&&p.to<g.floors&&p.floor<g.floors);
 // Friends: over many spawns some come in groups, and they leave the door one by one.
 Game h;h.start(77);int groups=0;
 for(int i=0;i<60;++i){for(auto& p:h.people)p.where=Gone;h.spawn();int n=0;for(auto& p:h.people)n+=p.where==Waiting;if(n>1)++groups;}
 assert(groups>10);
 for(auto& p:h.people)p.where=Gone;
 do{for(auto& p:h.people)p.where=Gone;h.spawn();}while(h.waitingAt(0)+h.waitingAt(1)+h.waitingAt(2)<2);
 Person* a=nullptr;Person* b=nullptr;for(auto& p:h.people)if(p.where==Waiting){if(!a)a=&p;else if(!b)b=&p;}
 assert(a->delay==0&&b->delay>0&&a->floor==b->floor&&a->side==b->side);
 puts("PASS: spawns respect queues and floors");
}

// A sliding otter is faster than a walking one and gets up when it arrives.
static void checkSlide(){
 Game g;g.start(21);
 for(auto& p:g.people)p.where=Gone;g.spawnIn=1<<30;g.carY=g.top();
 Person& a=g.people[0];Person& b=g.people[1];
 for(Person* o:{&a,&b}){*o=Person();o->where=Waiting;o->floor=0;o->to=1;o->total=o->left=60000;o->seq=++g.seq;o->x=Game::doorX(0);}
 b.floor=1;g.startSlide(b);
 run(g,600);
 assert(b.x>a.x&&b.slide&&b.slideAge>=600);
 run(g,800);
 assert(!b.slide&&b.x==Game::queueX(0,0));      // Arrived and standing up.
 run(g,400);assert(b.rise==0);
 // Delivered otters slide out to the door, get up there, then walk off.
 Game h;h.start(8);for(auto& p:h.people)p.where=Gone;h.spawnIn=1<<30;
 Person& c=h.people[0];c=Person();c.where=Leaving;c.side=0;c.floor=0;c.x=Game::slotX(2);c.total=c.left=1000;h.startSlide(c);
 run(h,400);assert(c.slide&&c.x<Game::slotX(2)&&c.x>Game::sideX(0,slideStopD));
 int guard=0;while(c.slide&&guard++<500)h.advance(20,0);
 assert(!c.slide&&c.x==Game::sideX(0,slideStopD)&&c.rise>0);       // Stopped by the door, getting up.
 h.advance(20,0);assert(c.x==Game::sideX(0,slideStopD));            // Doesn't move while getting up.
 run(h,3000);assert(c.where==Gone);
 puts("PASS: belly slides");
}

// The building grows only when time has passed AND the player has been doing well.
static void checkGrowth(){
 Game g;g.start(31);
 for(auto& p:g.people)p.where=Gone;g.spawnIn=1<<30;g.carY=g.top();
 assert(g.floors==startFloors&&g.level==1);
 g.goodRun=growRun;g.goodSum=growRun*0.9f;
 run(g,growEveryMs-200);assert(g.floors==startFloors);           // Not yet: too early.
 run(g,400);assert(g.floors==startFloors+1&&g.level==2&&g.goodRun==0&&g.growMs<1000);
 // Time alone is not enough.
 run(g,growEveryMs+5000);assert(g.floors==startFloors+1);
 // Slow deliveries (little patience left) don't count as doing well.
 g.goodRun=growRun;g.goodSum=growRun*0.2f;run(g,100);assert(g.floors==startFloors+1);
 // A tantrum wipes the run.
 g.goodSum=growRun*0.9f;g.goodRun=growRun-1;
 Person& o=g.people[0];o=Person();o.where=Waiting;o.floor=0;o.to=1;o.total=o.left=40;o.seq=++g.seq;o.x=Game::doorX(0);
 run(g,100);assert(g.goodRun==0&&g.hearts==startHearts-1);
 // One more growth tops the house out on normal: five floors.
 g.goodRun=growRun;g.goodSum=growRun;g.growMs=growEveryMs;g.advance(20,0);
 assert(g.floors==5&&(g.events&EvTopFloor)&&g.hearts==startHearts);
 // After that levels (and hearts) still come, floors don't.
 g.goodRun=growRun;g.goodSum=growRun;g.growMs=growEveryMs;
 const int lv=g.level;g.advance(20,0);
 assert(g.floors==5&&g.level==lv+1&&!(g.events&EvNewFloor));
 // Every stage starts with three floors; the difficulty sets the top: 4, 5, 6.
 for(int k=0;k<stageCount;++k)for(int d=0;d<diffCount;++d){
  Game h;h.start(5,k,d);
  assert(h.stage==k&&h.diff==d&&h.floors==startFloors&&h.level==stages[k].level&&h.topFloors==4+d);
  for(int i=0;i<10;++i){h.goodRun=growRun;h.goodSum=growRun;h.growMs=growEveryMs;h.advance(20,0);}
  assert(h.floors==4+d);
 }
 // Hard brings more otters than easy in the same time.
 int made[2]={};
 for(int d=0;d<2;++d){Game h;h.start(99,0,d*2);for(int i=0;i<300;++i){for(auto& p:h.people)p.where=Gone;h.spawn();for(auto& p:h.people)made[d]+=p.where==Waiting;}}
 assert(made[1]>made[0]*13/10);
 Game e,hd;e.start(1,0,0);hd.start(1,0,2);assert(hd.interval()<e.interval()&&hd.patience(0,1)<e.patience(0,1));
 puts("PASS: the building grows when you play well");
}

// Special guests: a tree takes two places side by side, a gift pays its bonus, and the shift
// counts streaks and guests.
static void checkGuests(){
 Game g;g.start(5,0,1);
 for(auto& p:g.people)p.where=Gone;
 g.stop=0;g.door=Open;
 auto put=[&](int i,uint8_t guest,int side,uint32_t seq){
  Person& p=g.people[i];p=Person();p.where=Waiting;p.floor=0;p.to=1;p.side=uint8_t(side);
  p.x=Game::queueX(side,0);p.guest=guest;p.left=p.total=20000;p.seq=seq;
 };
 put(0,GuestNone,0,1);put(1,GuestTree,1,2);
 assert(g.transfer());g.people[0].where=Riding;g.people[0].x=Game::seatX(g.people[0]);
 assert(g.transfer());
 const Person& t=g.people[1];
 assert(t.slot==1&&g.seats()==3&&Game::seatX(t)==Game::slotX(1)+slotPitch/2);
 g.people[1].where=Riding;
 // Only one place left: a second tree has to wait.
 put(2,GuestTree,0,3);
 assert(!g.transfer()&&g.people[2].where==Waiting);
 // Gift delivery pays the bonus and counts as a special guest and a streak.
 Game h;h.start(5,0,1);for(auto& p:h.people)p.where=Gone;h.stop=1;
 Person& q=h.people[0];q=Person();q.where=Riding;q.to=1;q.guest=GuestGift;q.left=q.total=1000;
 Person& r=h.people[1];r=Person();r.where=Riding;r.to=1;r.slot=1;r.left=r.total=1000;
 h.transfer();   // q first, then r (r gets the +5 for a second delivery at this stop).
 assert(q.points+5==r.points+giftBonus&&h.specials==1&&h.streak==2&&h.bestStreak==2);
 h.loseHeart(h.people[2]);assert(h.streak==0&&h.bestStreak==2);
 puts("PASS: special guests and shift stats");
}

// The lodge's pond: no flood on the house; on the lodge a warning, then water over the
// ground floor that doubles waiting otters' impatience there, then dry again.
static void checkFlood(){
 Game h;h.start(3,0,1);
 for(int i=0;i<200;++i)h.advance(500,0);
 assert(h.floodT<0&&!h.flooded(0));
 Game g;g.start(3,floodStage,1);
 for(auto& p:g.people)p.where=Gone;
 g.spawnIn=1<<30;
 g.floodIn=1000;
 g.advance(1200,0);
 assert(g.floodWarning()&&(g.events&EvFloodWarn)&&!g.flooded(0));
 bool rose=false;
 for(int t=0;t<int(floodWarnMs);t+=100){g.advance(100,0);rose|=(g.events&EvFlood)!=0;}
 assert(rose);
 for(int t=0;t<int(floodRiseMs);t+=100)g.advance(100,0);
 assert(g.floodRise()==1&&g.flooded(0)&&!g.flooded(1)&&g.waterY()>0);
 g.floors=4;g.carY=g.top();g.door=Closed;g.stop=-1;      // The car far away: nobody boards.
 Person& a=g.people[0];a=Person();a.where=Waiting;a.floor=0;a.to=2;a.x=Game::queueX(0,0);a.left=a.total=60000;
 Person& b=g.people[1];b=Person();b.where=Waiting;b.floor=1;b.to=2;b.x=Game::queueX(0,0);b.left=b.total=60000;
 g.advance(1000,0);
assert(60000-a.left==2000&&60000-b.left==1000);
 for(int t=0;t<int(floodRules[1].length+floodDrainMs)+500;t+=100)g.advance(100,0);
 assert(g.floodT<0&&!g.flooded(0)&&g.floodIn>0);
 printf("PASS: the lodge floods and drains\n");
}

// Rush hour: otters come more often as the shift goes on, up to a limit.
static void checkRush(){
 Game g;g.start(9,0,1);
 const int32_t a=g.interval();
 g.age=rushMs/2;const int32_t b=g.interval();
 g.age=rushMs;const int32_t c=g.interval();
 g.age=rushMs*3;const int32_t d=g.interval();
 assert(b<a&&c<b&&c==d&&c>=a*(100-rushMax)/100-1);
 printf("PASS: rush hour ramps up and levels off\n");
}

// Shells: only an otter near the end of its patience with the car away throws, one at a time.
static void checkThrows(){
 Game g;g.start(11,0,1);
 for(auto& p:g.people)p.where=Gone;
 g.spawnIn=1<<30;g.floors=4;g.carY=g.top();
 Person& a=g.people[0];a=Person();a.where=Waiting;a.floor=0;a.to=2;a.x=Game::queueX(0,0);a.total=1000000;a.left=900000;
 for(int i=0;i<600;++i)g.advance(100,0);
 assert(g.throws==0);                               // Calm: never throws.
 a.left=200000;
 int last=-100000;uint32_t seen=0;
 for(int i=0;i<3000;++i){g.advance(100,0);a.left=200000;
  if(g.events&EvThrow){assert(g.thrower==0&&(i-last)*100>=int(throwGapMs));last=i;++seen;}}
 assert(seen>=3&&seen==g.throws);                    // 300 s at 4% a second.
 assert(!g.throwFish);                               // No fish in its paws: shells.
 a.fish=true;g.throwCool=0;
 while(!(g.events&EvThrow)){g.advance(100,0);a.left=200000;}
 assert(g.throwFish&&!a.fish);                       // It threw its fish and has none now.
 printf("PASS: impatient otters throw shells now and then\n");
}

int main(){
 checkThrows();
 checkRush();
 checkFlood();
 checkGuests();
 checkGrowth();
 checkSlide();
 checkStart();checkSnapAndGate();checkTrip();checkAngerAndGameOver();checkCapacityAndLevel();checkSpawns();
 puts("ALL LIFT CHECKS PASSED");
}
