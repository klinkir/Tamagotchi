#pragma once
#include <stdint.h>
#include <math.h>
// Lift Rush: crank the lift, carry the otters to their floors before they lose patience.
// Pure logic, no Arduino or display code. People walk in screen pixels (x only); the
// renderer places them vertically on their floor or in the car.
//
// The house (assets/lift/house.png) has the shaft in the middle and a hall on each side,
// each with its door at the far end: otters come out of a door, queue toward the shaft,
// and after their ride leave through either door. Halls mirror around x = centre, so the
// layout below is given as the distance out from the centre.
namespace LiftRush {
// Rush hour (see Game::interval): ramps up over rushMs.
constexpr uint32_t rushMs=300000;constexpr int rushMax=15, rushFriends=6;
constexpr int maxFloors=8, startFloors=3, capacity=4, queueMax=5, maxPeople=48;   // queueMax: per hall.
constexpr int startHearts=3;
// Levels and difficulties, picked in the game's menu. Levels are places, each with its own
// house and twists; only the first ones are built (stagesReady), the rest show as coming
// soon. Every shift starts with startFloors; the difficulty sets how high the house can grow
// and how many otters come. The time of day (mood) is rolled at random for every shift.
constexpr int stageCount=5, stagesReady=2, diffCount=3;
struct Stage { const char* name; const char* about; uint8_t level; };
static const Stage stages[stageCount]={
 {"OTTER HOUSE","A COZY OLD HOUSE",1},{"BEAVER LODGE","THE POND RISES!",1},{"???","COMING SOON",1},
 {"???","COMING SOON",1},{"???","COMING SOON",1}};
struct Difficulty {
 const char* name;
 uint8_t topFloors;
 uint8_t pace;        // Time between arrivals, percent of normal.
 uint8_t friends;     // Percent chance an arrival brings friends.
 uint8_t crowd;       // Percent chance of a bigger crowd when friends come.
 uint8_t maxFriends;
 uint8_t patience;    // Percent of normal.
};
static const Difficulty difficulties[diffCount]={
 {"EASY",  4,170,15,15,1,130},
 {"NORMAL",5,130,30,25,2,110},
 {"HARD",  6, 90,50,40,3, 95}};
// The building grows when the player does well: after growEveryMs of play, at least growRun
// otters delivered since the last growth or tantrum, arriving on average with growPatience
// of their patience left. Every growth is a level: a new floor (up to maxFloors), a heart
// back, and busier, less patient otters.
constexpr uint32_t growEveryMs=40000;
constexpr int growRun=6;
constexpr float growPatience=0.5f;
constexpr float floorH=51;                       // World pixels between two floors.
// Screen x layout shared with the renderer.
constexpr float centre=160;
constexpr float carLeft=139, carW=43;
constexpr float slotX0=148, slotPitch=8;         // Centres of the four places in the car.
constexpr float queueD0=36, queuePitch=13;       // Front of a hall's queue, then outward.
constexpr float doorD=100;                       // The hall doors, where otters come and go.
constexpr float walkSpeed=0.05f, stormSpeed=0.09f, slideSpeed=0.085f; // px per ms.
constexpr int16_t riseMs=300;                    // Getting up after a belly slide.
constexpr float slideStopD=80;                   // Delivered otters slide out to here, by the door.
// Percent chances of a belly slide: mostly after delivery, now and then before.
constexpr int slideChance=75, arriveSlideChance=12, boardSlideChance=10;
constexpr uint32_t doorMs=170, settleMs=140;
constexpr float snapDist=14, snapSpeed=0.15f;    // The car glides to a floor it stops near.
constexpr float closeAfter=3;                    // Crank this far with the gate open to close it.

enum Where : uint8_t { Gone, Waiting, Boarding, Riding, Leaving, Storming };
// Winter's special guests. One with a present is in a hurry (less patience) and pays more;
// one bringing a fir tree pays most and takes two places in the car.
enum Guest : uint8_t { GuestNone, GuestGift, GuestTree };
constexpr int giftChance=10, treeChance=7;       // Percent of otters (not friends, not VIPs).
constexpr int giftPatience=65, giftBonus=20, treeBonus=30;
inline int seatsOf(uint8_t guest){return guest==GuestTree?2:1;}
// The beavers' lodge stands in a pond that now and then rises: ripples warn first, then the
// water climbs over the lowest floors for a while and drains away. Otters waiting on a
// flooded floor lose patience twice as fast. How often, how long and how high go by
// difficulty; on HARD it sometimes reaches the second floor.
constexpr int floodStage=1;
struct Flood { uint32_t every, length; uint8_t highChance; };
static const Flood floodRules[diffCount]={{46000,6000,0},{34000,8000,0},{26000,9000,40}};
constexpr uint32_t floodWarnMs=3000, floodRiseMs=1400, floodDrainMs=1600, floodFirstMs=16000;
constexpr float pondY=-24, floodAbove=13;   // World y of the calm pond, and how far over a flooded floor.
// An otter at the end of its patience, with the car nowhere near, now and then throws a shell
// at the player: the little fish it holds, if it came with one, or else a shell. Just a scare: it costs nothing. Rolled once a second
// per such otter; one throw at a time, then a pause.
constexpr int throwChance=4, fishChance=22;     // Percent; fishChance: otters that come holding a little fish.
constexpr float throwPatience=0.3f;
constexpr uint32_t throwGapMs=6000;
enum Door : uint8_t { Closed, Opening, Open, Closing };
enum Event : uint16_t {
 EvDoorOpen=1, EvDoorClose=2, EvBoard=4, EvDeliver=8, EvAngry=16, EvNewFloor=32,
 EvPassFloor=64, EvGameOver=128, EvLevel=256, EvSpawn=512, EvHeart=1024, EvSlide=2048, EvTopFloor=4096,
 EvFloodWarn=8192, EvFlood=16384, EvThrow=32768
};

struct Person {
 Where where=Gone;
 uint8_t floor=0, to=0, slot=0, look=0;
 uint8_t side=0;              // Hall: 0 left, 1 right.
 bool vip=false, mad=false;
 uint8_t guest=0;             // Special guests: 0 none, GuestGift, GuestTree (see below).
 bool fish=false;             // Holds a little fish (and throws it when fed up).
 int32_t left=0, total=0;     // Patience, ms.
 uint32_t seq=0;
 float x=0;
 uint16_t points=0;           // Last delivery, for the renderer's "+N".
 bool fresh=false;            // Delivered during the last advance().
 bool slide=false;            // Belly-sliding instead of walking (just for fun, and faster).
 uint16_t slideAge=0;         // ms since the slide began.
 int16_t rise=0;              // ms left getting up after a slide.
 int16_t delay=0;             // ms still behind the door: friends come out one after another.
 // Distance out from the shaft toward this otter's door.
 float out()const{return side?x-centre:centre-x;}
 float fraction()const{return total>0?float(left>0?left:0)/float(total):0;}
};

struct Game {
 Person people[maxPeople];
 float carY=0, gate=0, openMove=0;     // gate: 0 closed .. 1 open.
 Door door=Closed;
 int stop=-1;                          // Floor the car is stopped at, -1 while moving.
 int floors=startFloors, hearts=startHearts, level=1;
 int stage=0, diff=1, topFloors=5;
 uint8_t mood=1;                       // Time of day: 0 morning, 1 day, 2 night. Looks only.    // The stage and difficulty played, the highest building.
 uint32_t score=0, delivered=0, seq=0, idle=0, age=0, rng=1;
 uint32_t streak=0, bestStreak=0, specials=0;   // Deliveries in a row without a tantrum; special guests delivered.
 int32_t spawnIn=0;
 bool over=false;
 uint16_t events=0;
 int stopDelivered=0;                  // Deliveries at the current stop, for the bonus.
 uint32_t growMs=0;                    // Play time since the last growth.
 int goodRun=0;float goodSum=0;        // Calm deliveries since then, and their patience sum.
 int32_t floodIn=0;                    // Lodge: ms to the next flood's warning.
 int32_t floodT=-1;                    // ms into the current flood (warning first), -1 when dry.
 uint8_t floodFloors=1;                // How many floors this flood covers.
 int32_t throwCool=0;                  // ms until another throw may come.
 uint32_t throwTick=0, throws=0;       // Second timer; throws so far (the renderer watches it).
 int thrower=-1;bool throwFish=false;  // Who threw last, and what.

 uint32_t rand(){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
 float top()const{return (floors-1)*floorH;}
 static float slotX(int s){return slotX0+s*slotPitch;}
 static float sideX(int side,float d){return side?centre+d:centre-d;}
 static float doorX(int side){return sideX(side,doorD);}
 static float queueX(int side,int i){return sideX(side,queueD0+i*queuePitch);}

 void start(uint32_t seed,int stageIdx=0,int diffIdx=1){
  *this=Game();
  stage=stageIdx<0?0:stageIdx>=stageCount?stageCount-1:stageIdx;
  diff=diffIdx<0?0:diffIdx>=diffCount?diffCount-1:diffIdx;
  floors=startFloors;level=stages[stage].level;
  topFloors=difficulties[diff].topFloors;
  rng=seed?seed:0x9E3779B9u;
  for(int i=0;i<8;++i)rand();
  spawnIn=700;
  floodIn=floodFirstMs;
  spawn();
 }
 bool floods()const{return stage==floodStage;}
 void advanceThrows(uint32_t dt){
  if(throwCool>0)throwCool-=int32_t(dt);
  throwTick+=dt;if(throwTick<1000)return;
  throwTick-=1000;
  if(throwCool>0)return;
  for(auto& p:people){
   if(p.where!=Waiting||p.delay>0||p.mad||p.fraction()>=throwPatience)continue;
   if(p.x!=queueX(p.side,queueIndex(p)))continue;              // Still walking up.
   if(stop==int(p.floor))continue;                              // The car is right here.
   if(int(rand()%100)>=throwChance)continue;
   thrower=int(&p-people);throwFish=p.fish;p.fish=false;
   ++throws;throwCool=int32_t(throwGapMs);events|=EvThrow;
   return;
  }
 }
 // How far the water has risen, 0 calm .. 1 at its height.
 float floodRise()const{
  if(floodT<int32_t(floodWarnMs))return 0;
  const int32_t t=floodT-int32_t(floodWarnMs),len=int32_t(floodRules[diff].length);
  if(t<int32_t(floodRiseMs))return float(t)/floodRiseMs;
  if(t<int32_t(floodRiseMs)+len)return 1;
  const float k=1-float(t-int32_t(floodRiseMs)-len)/floodDrainMs;return k<0?0:k;
 }
 bool floodWarning()const{return floodT>=0&&floodT<int32_t(floodWarnMs);}
 // World y of the water's surface.
 float waterY()const{return pondY+floodRise()*((floodFloors-1)*floorH+floodAbove-pondY);}
 bool flooded(int f)const{return floodT>=0&&waterY()>f*floorH+2;}
 void advanceFlood(uint32_t dt){
  if(!floods())return;
  if(floodT<0){
   floodIn-=int32_t(dt);
   if(floodIn<=0){
    floodT=0;events|=EvFloodWarn;
    floodFloors=uint8_t(floors>1&&int(rand()%100)<floodRules[diff].highChance?2:1);
   }
   return;
  }
  const int32_t before=floodT;floodT+=int32_t(dt);
  const int32_t riseAt=int32_t(floodWarnMs),end=riseAt+int32_t(floodRiseMs+floodRules[diff].length+floodDrainMs);
  if(before<riseAt&&floodT>=riseAt)events|=EvFlood;
  if(floodT>=end){floodT=-1;floodIn=int32_t(floodRules[diff].every)-int32_t(rand()%4000);}
 }
 int riders()const{int n=0;for(auto& p:people)n+=p.where==Riding||p.where==Boarding;return n;}
 int seats()const{int n=0;for(auto& p:people)if(p.where==Riding||p.where==Boarding)n+=seatsOf(p.guest);return n;}
 // Where an otter stands in the car: its place, or between its two for a tree.
 static float seatX(const Person& p){return slotX(p.slot)+(p.guest==GuestTree?slotPitch/2:0);}
 int waitingAt(int f)const{int n=0;for(auto& p:people)n+=p.where==Waiting&&p.floor==f;return n;}
 int waitingAt(int f,int side)const{int n=0;for(auto& p:people)n+=p.where==Waiting&&p.floor==f&&p.side==side;return n;}
 // Place in the hall's queue: 0 is next to the shaft.
 int queueIndex(const Person& q)const{
  int n=0;for(auto& p:people)if(p.where==Waiting&&p.floor==q.floor&&p.side==q.side&&p.seq<q.seq)++n;return n;
 }
 // Most urgent waiting otter on a floor, as a patience fraction (2 when nobody waits).
 float worstAt(int f)const{float w=2;for(auto& p:people)if(p.where==Waiting&&p.floor==f&&p.fraction()<w)w=p.fraction();return w;}
 // Rush hour: the longer the shift runs, the busier it gets, up to rushMax percent more
 // often (and rushFriends more often with friends) after rushMs of play, then it stays so.
 int rush(int top)const{return int(int64_t(age<rushMs?age:rushMs)*top/rushMs);}
 int32_t interval()const{
  // A lively start, then a gentle climb: even late in a long shift otters come at most
  // about twice as often as at the start.
  int32_t v=4000-220*(level-1);if(v<2500)v=2500;
  v=v*(100-rush(rushMax))/100;if(v<2200)v=2200;
  return v*difficulties[diff].pace/100;
 }
 int32_t patience(int from,int to)const{
  int32_t v=27000-700*(level-1);if(v<19000)v=19000;    // Later otters are a little hastier, never frantic.
  v=v*difficulties[diff].patience/100;
  return v+1100*(from>to?from-to:to-from);
 }

 void spawn(){
  Person* p=nullptr;
  for(auto& q:people)if(q.where==Gone){p=&q;break;}
  if(!p)return;
  int from=-1,side=0;
  for(int tries=0;tries<6&&from<0;++tries){
   const int f=rand()%100<40?0:int(1+rand()%uint32_t(floors-1));
   side=int(rand()&1);
   if(waitingAt(f,side)<queueMax)from=f;
   else if(waitingAt(f,1-side)<queueMax){from=f;side=1-side;}
  }
  if(from<0)return;
  int to;
  if(from==0)to=int(1+rand()%uint32_t(floors-1));
  else if(rand()%100<55)to=0;
  else{to=int(rand()%uint32_t(floors-1));if(to>=from)++to;}
  *p=Person();
  p->where=Waiting;p->floor=uint8_t(from);p->to=uint8_t(to);p->look=uint8_t(rand()%6);
  p->vip=level>=2&&rand()%8==0;
  p->total=p->left=patience(from,to)*(p->vip?7:10)/10;
  p->fish=!p->vip&&int(rand()%100)<fishChance;
  if(!p->vip){
   const int r=int(rand()%100);
   if(r<giftChance){p->guest=GuestGift;p->fish=false;p->total=p->left=p->total*giftPatience/100;}
   else if(r<giftChance+treeChance){p->guest=GuestTree;p->fish=false;}
  }
  p->seq=++seq;p->side=uint8_t(side);p->x=doorX(side);
  events|=EvSpawn;
  if(int(rand()%100)<arriveSlideChance)startSlide(*p);
  // Often otters come in twos and threes: friends from the same door, some going where
  // the first one goes, some elsewhere.
  const Difficulty& dd=difficulties[diff];
  int extra=0;
  if(int(rand()%100)<dd.friends+rush(rushFriends)){extra=1;while(extra<dd.maxFriends&&int(rand()%100)<dd.crowd)++extra;}
  for(int k=1;k<=extra&&waitingAt(from,side)<queueMax;++k){
   Person* q=nullptr;
   for(auto& c:people)if(c.where==Gone){q=&c;break;}
   if(!q)break;
   int t=to;
   if(rand()%100>=50){t=int(rand()%uint32_t(floors-1));if(t>=from)++t;}
   *q=Person();
   q->where=Waiting;q->floor=uint8_t(from);q->to=uint8_t(t);q->look=uint8_t(rand()%6);
   q->total=q->left=patience(from,t);
   q->seq=++seq;q->side=uint8_t(side);q->x=doorX(side);q->delay=int16_t(450*k);
  }
 }

 void startSlide(Person& p){p.slide=true;p.slideAge=0;p.rise=0;events|=EvSlide;}
 void endSlide(Person& p){if(p.slide){p.slide=false;p.rise=riseMs;}}

 void loseHeart(Person& p){
  p.mad=true;events|=EvAngry;
  goodRun=0;goodSum=0;                  // A tantrum: the next floor has to be earned again.
  streak=0;
  if(hearts>0&&--hearts==0){over=true;events|=EvGameOver;}
 }

 void deliver(Person& p){
  p.where=Leaving;p.floor=uint8_t(stop);p.rise=0;
  p.side=uint8_t(rand()&1);                      // Out through either door.
  if(p.mad){p.points=0;return;}
  if(int(rand()%100)<slideChance)startSlide(p);  // Happy ones belly-slide to the door.
  uint32_t pts=(p.vip?25:10)+uint32_t(10*p.fraction()+0.5f)+5*stopDelivered;
  if(p.guest==GuestGift)pts+=giftBonus;else if(p.guest==GuestTree)pts+=treeBonus;
  if(p.guest)++specials;
  if(++streak>bestStreak)bestStreak=streak;
  ++stopDelivered;p.points=uint16_t(pts);p.fresh=true;score+=pts;++delivered;
  events|=EvDeliver;
  ++goodRun;goodSum+=p.fraction();
 }
 bool doingWell()const{return goodRun>=growRun&&goodSum>=growPatience*goodRun;}
 // 0..1 toward the next floor: both the time and the good deliveries have to be there.
 float growProgress()const{
  const float t=float(growMs)/growEveryMs, r=float(goodRun)/growRun;
  float v=t<r?t:r;if(v>1)v=1;
  if(goodRun&&goodSum<growPatience*goodRun&&v>0.95f)v=0.95f;   // Too slow on average: not yet.
  return v;
 }
 void grow(){
  ++level;events|=EvLevel;
  if(hearts<startHearts){++hearts;events|=EvHeart;}
  if(floors<topFloors){++floors;events|=EvNewFloor;if(floors==topFloors)events|=EvTopFloor;}
  growMs=0;goodRun=0;goodSum=0;
 }

 // At an open gate: riders for this floor step out together, then the queue boards one
 // at a time. Nobody boards while somebody is still walking in.
 bool transfer(){
  for(auto& p:people)if(p.where==Riding&&(p.to==stop||p.mad))deliver(p);
  for(auto& p:people)if(p.where==Boarding)return true;
  if(seats()>=capacity)return false;
  // The front otter of either hall, whoever came first.
  Person* next=nullptr;
  for(auto& p:people)
   if(p.where==Waiting&&p.floor==stop&&queueIndex(p)==0&&p.out()<=queueD0+1&&(!next||p.seq<next->seq))next=&p;
  if(!next)return false;
  bool used[capacity]={};
  for(auto& p:people)if(p.where==Riding||p.where==Boarding)for(int k=0;k<seatsOf(p.guest);++k)used[p.slot+k]=true;
  // A free place (two side by side for a tree); none: it waits for the next stop.
  const int need=seatsOf(next->guest);int slot=-1;
  for(int s=0;s+need<=capacity&&slot<0;++s){bool ok=true;for(int k=0;k<need;++k)ok=ok&&!used[s+k];if(ok)slot=s;}
  if(slot<0)return false;
  next->slot=uint8_t(slot);
  next->where=Boarding;events|=EvBoard;next->rise=0;
  if(int(rand()%100)<boardSlideChance)startSlide(*next);
  return true;
 }

 static void walk(float& x,float target,float step){
  if(x<target){x+=step;if(x>target)x=target;}else if(x>target){x-=step;if(x<target)x=target;}
 }

 // move: requested car travel in world pixels (+ is up). dt in ms.
 void advance(uint32_t dt,float move){
  events=0;
  for(auto& p:people)p.fresh=false;
  if(over)return;
  age+=dt;
  advanceFlood(dt);
  advanceThrows(dt);
  // ---- Car and gate ----
  if(door==Closed){
   if(move!=0){
    const float before=carY;
    carY+=move;if(carY<0)carY=0;if(carY>top())carY=top();
    if(int(floorf(before/floorH+0.001f))!=int(floorf(carY/floorH+0.001f)))events|=EvPassFloor;
    idle=0;
   }else idle+=dt;
   if(idle>=settleMs){
    const int f=int(floorf(carY/floorH+0.5f));
    const float d=f*floorH-carY;
    if(fabsf(d)<=snapDist){
     const float step=snapSpeed*dt;
     if(fabsf(d)<=step){carY=f*floorH;door=Opening;stop=f;openMove=0;stopDelivered=0;}
     else carY+=d>0?step:-step;
    }
   }
  }else if(door==Opening){
   gate+=float(dt)/doorMs;
   if(gate>=1){gate=1;door=Open;events|=EvDoorOpen;}
  }else if(door==Open){
   openMove+=move;
   const bool busy=transfer();
   if(!busy&&fabsf(openMove)>=closeAfter){door=Closing;events|=EvDoorClose;}
  }else{
   gate-=float(dt)/doorMs;
   if(gate<=0){gate=0;door=Closed;stop=-1;idle=0;}
  }
  // ---- Otters ----
  for(auto& p:people){
   switch(p.where){
    case Gone:break;
    case Waiting:{
     const float spot=queueX(p.side,queueIndex(p));
     if(p.delay>0){p.delay=int16_t(p.delay>int32_t(dt)?p.delay-int32_t(dt):0);break;}
     walk(p.x,spot,(p.slide?slideSpeed:walkSpeed)*dt);
     if(p.slide&&p.x==spot)endSlide(p);
     p.left-=int32_t(flooded(p.floor)?dt*2:dt);
     if(p.left<=0){p.left=0;p.where=Storming;p.slide=false;p.rise=0;loseHeart(p);}
     break;
    }
    case Boarding:
     walk(p.x,seatX(p),(p.slide?slideSpeed:walkSpeed)*dt);
     if(p.x==seatX(p)){p.where=Riding;endSlide(p);}
     break;
    case Riding:
     p.x=seatX(p);
     if(!p.mad){p.left-=int32_t(dt/2);if(p.left<=0){p.left=0;loseHeart(p);}}
     break;
    case Leaving:case Storming:
    {
     const float dir=p.side?1.f:-1.f;
     if(p.where==Leaving&&p.slide){
      // Glide from the car toward the door, slowing down near the end, then get up there.
      const float k=(slideStopD-p.out())/40;
      p.x+=dir*slideSpeed*(k>1?1:k<0.35f?0.35f:k)*dt;
      if(p.out()>=slideStopD){p.x=sideX(p.side,slideStopD);endSlide(p);}
     }else if(p.where==Leaving&&p.rise>0){
      // Standing up before walking out of the door.
     }else p.x+=dir*(p.where==Storming?stormSpeed:walkSpeed)*dt;
     if(p.out()>=doorD-2)p.where=Gone;  // In through the door.
    }
     break;
   }
   if(p.slide&&p.slideAge<60000)p.slideAge=uint16_t(p.slideAge+dt);
   if(p.rise>0)p.rise=int16_t(p.rise>int32_t(dt)?p.rise-int32_t(dt):0);
   if(over)return;
  }
  // ---- Growing ----
  growMs+=dt;
  if(growMs>=growEveryMs&&doingWell())grow();
  // ---- New arrivals ----
  spawnIn-=int32_t(dt);
  if(spawnIn<=0){spawn();spawnIn=interval()*int32_t(80+rand()%41)/100;}
 }
};
}
