#pragma once
#include <stdint.h>
namespace Night {
// A visit: look through the window, let in, the guest walks in and eats, pays at the box on
// the way out; then the doorkeeper sighs, clears the table and wipes his brow until the next
// guest knocks and A sends him back to the window.
enum Phase { Door, Refused, Entry, Choose, Eating, Clear, Sweep, Hall, Rest, Report, Sigh };
constexpr uint32_t tableArrivalDuration=480;
constexpr uint32_t entryDuration=2600;     // The guest walks in through the street door.
constexpr uint32_t eatingDuration=1050;
constexpr uint32_t plateLiftDuration=260;
constexpr uint32_t sweepCleanAge=1200;
constexpr uint32_t paymentContactAge=1820;
constexpr uint32_t hallDuration=3450;
constexpr uint32_t sighDuration=1900;      // The doorkeeper's heavy sigh before he clears up.
constexpr uint32_t sadSighDuration=3900;   // Longer when the guest left without paying.
constexpr uint32_t sadKnockAge=500;        // Unpaid: no calm brow-wipe, the next guest knocks at once.
constexpr uint32_t sighSkipAge=500;
constexpr uint32_t restKnockAge=1800;      // Wiping his brow (slowly), he hears the next guest knock.
// The accountant pushes a calculator into the window instead of being checked against the rule.
constexpr uint8_t accountantTurn=3;          // Fourth guest of a shift...
constexpr uint8_t accountantEvery=3;         // ...of every third shift only (the second, fifth, eighth...).
constexpr uint32_t calculatorPushDuration=700;
constexpr uint32_t answerShowDuration=1100;  // Result on the screen, then the calculator withdraws.
constexpr uint32_t accountantLeaveDuration=1700;  // A wrong answer: he turns away and walks off.
// Now and then an angry guest turns up between two others. No rule ever lets him in; turned
// away, he bangs on the door at once and is back at the window. He gives up after the
// second time, rarely only after the third.
constexpr uint8_t angryChance=5;           // About one visit in this many.
constexpr uint8_t angryStubborn=4;         // One angry guest in this many comes a third time.
// Three special guests also drop in between the regulars now and then, each with a little
// scene of their own: the fake inspector, the courier with a live parcel, and the mime.
// They are judged by the shift's rule like anyone else. Three more bring an event with them:
// the photographer's flash, the guest who rewinds himself, the puppeteer behind his sock.
enum Special : uint8_t { NoSpecial, Inspector, Courier, Mime, Photographer, Rewind, Puppeteer };
constexpr uint8_t specialKinds=6;
constexpr int puppeteerReveal=50;          // Pull the open cover down past this and he shows himself.
constexpr uint8_t specialChance=8;         // About one visit in this many.
constexpr uint8_t mimePartialClose=15;     // How far the cover must come back down to count.
// After ten shifts some regulars are not themselves: an evil double comes in their place.
// He looks just like the guest, but for one mark (fangs, a scar, a third eye, a stitched mouth)
// that shows when he is held up to the guest's photo in the archive (left twice at the window).
// No rule lets a double in; let in, he shows his face at the table and empties the till.
constexpr uint16_t impostorShifts=10;
constexpr uint8_t impostorChance=4;        // About one regular visit in this many.
enum Mark : uint8_t { Fangs, Scar, ThirdEye, Stitches };
constexpr uint8_t impostorMarks=4;
constexpr int impostorTheft=5;
// From the third shift worked on, every rule gets a second sign: a guest with either sign
// may come in, so each face has to be checked for both. Pairs where one sign never shows
// without the other (stalks, the robot and two heads all have two eyes) are left out.
constexpr uint16_t pairShifts=2;
constexpr int shiftStart=22*60;              // The night starts at 22:00 and ends with its sixth guest.
constexpr uint32_t minuteMs=2000;           // A minute of the night at the window.
constexpr uint32_t awayFast=12;             // While nobody is at the door the clock runs this much faster.
constexpr uint32_t awayMin=4000,awayMax=10000;  // Empty street after a guest is sent away, ms.
constexpr uint8_t ruleSecond[6]={4,0,5,4,2,0};   // Eye|Helmet, Eyes|Eye, Stalk|Pair, Robot|Helmet, Helmet|Stalk, Pair|Eye.
// After the sixth guest of a shift a report sums it up. Three mistakes earn a reprimand and a fine.
constexpr uint8_t reprimandMistakes=3;
constexpr int reprimandFine=3;
constexpr uint32_t reportStampAge=1250;     // The stamp comes down on the sheet.
constexpr uint32_t reportReadyAge=1500;     // The report finishes filling in; A goes on from here.
constexpr uint32_t reportDuration=12000;    // Goes on by itself after this.
// The calculator's keys, row by row on its 4x4 grid: a wide 0 along the bottom, a tall = on the right.
enum Key : uint8_t { ClearKey=10, Back=11, Equals=12 };
constexpr uint8_t calculatorKeys[4][4]={{7,8,9,ClearKey},{4,5,6,Back},{1,2,3,Equals},{0,0,0,Equals}};
// Dishes stand on three of these spots, a different three for every guest. x, y of the plate's
// middle and its size in percent (the back row is further away).
struct DishSpot {int16_t x,y;uint8_t size;};
constexpr DishSpot dishSpots[6]={{96,116,80},{180,114,80},{262,116,80},{88,158,100},{180,160,100},{268,158,100}};
constexpr int dishCount=3;
constexpr uint32_t carryDuration=240;       // A grabbed plate hops onto the stack in the claw.
constexpr uint32_t sweepDoneAge=1720;       // The brush is parked again: the stack may go back down.
constexpr uint32_t setDownDuration=450;     // The stack is put down and the tentacle draws back.
constexpr float tipRestX=70,tipRestY=204;   // Where the tentacle's tip waits, under the table edge.
constexpr float tipSpeed=150;               // Pixels per second while the D-pad is held.
struct Visit {
 Phase phase=Door;
 uint8_t id=0, shift=0, food=0, inShift=0, visits=0;
 uint32_t age=0, serial=0, arrivalAtServe=0, liftAtSweep=0;
 int shutter=0, money=0;
 bool inspected=false, zoom=false, admitted=false, paid=false;
 bool dirty=false, wasClean=true, correct=false, served=false, plate=false;
 bool greeting=false, mutter=false, refusal=false, knock=true;
 bool angry=false;
 uint8_t angryLeft=0, angryTry=0;   // Returns still to come, and how many times he was sent away.
 uint32_t knockAt=0;                // When the last knock began (for the fist on the door).
 uint8_t special=NoSpecial;
 uint8_t inspectorVisits=0;         // His two stamps take turns from one visit to the next.
 uint32_t seenAt=0;                 // When the guest was first seen through the window.
 // The mime leans in once when the cover opens again after being pulled partly shut.
 uint8_t mimePeak=0;
 bool mimePartial=false, mimeLeaned=false;
 uint32_t mimeLeanAt=0;
 // The photographer fires once the cover is first all the way open; the puppeteer shows himself
 // once the open cover is pulled down past half. Both once a visit.
 bool flashed=false, revealed=false;
 uint32_t flashAt=0, revealAt=0;
 uint32_t chatAt=0;                 // When a special guest last spoke up (the sock's jaw).
 uint8_t sumA=0, sumB=0;
 bool minus=false, answered=false, answerOk=false;
 int guess=0;
 uint8_t keyRow=1, keyCol=1, digits=0;   // The key the D-pad is on, and how many digits are typed.
 uint32_t calculatorAge=0, answerAge=0;
 // The dishes on the table turn like a lazy Susan: which way the last turn went, and when.
 int8_t foodTurn=0;
 uint32_t foodTurnAge=0;
 // Clearing the table: which plates are still on it, the one just grabbed (hopping onto the
 // stack in the claw), and the tentacle's tip. After the brush the stack goes back down.
 uint8_t plates=0, carrying=255;
 uint32_t carryAge=0, setDownAge=0;
 float tipX=tipRestX, tipY=tipRestY, downX=0, downY=0;
 bool setDown=false;
 int held()const{int n=0;for(int i=0;i<dishCount;++i)n+=served&&!(plates&(1<<i))&&carrying!=i;return n;}
 // The running shift, and the report of the shift that just ended.
 uint8_t shiftRight=0, shiftWrong=0, shiftEarned=0, shiftStolen=0;
 uint8_t reportRight=0, reportWrong=0, reportEarned=0, reportFine=0, reportShift=0, reportStolen=0;
 // A guest let in by mistake does not pay: on his way past the till he takes coins out of it.
 uint8_t stolen=0;
 uint16_t shifts=0;                          // Shifts worked so far: the report's number.
 uint32_t met=0;                             // Regulars seen at the window: their photos are in the archive.
 bool impostor=false;                        // This regular is an evil double (see evil()).
 uint8_t mark=Fangs;                         // The double's tell.
 // The double stands in for the regular only: the angry, special and accountant turns are themselves.
 bool evil()const{return impostor&&!angry&&!special&&!accountant();}
 bool pairRule()const{return shifts>=pairShifts;}
 // The signs that let a guest in this shift, one bit per rule (as in the guests' tags).
 uint8_t ruleMask()const{return uint8_t((1u<<shift)|(pairRule()?1u<<ruleSecond[shift]:0));}
 // Bangs on the hatch instead of knocking: the angry guest, and an evil double who gives
 // himself away by it (a heavy fist, louder, with the hatch shaking where it lands).
 bool hardKnock()const{return angry||evil();}
 // The night's clock: from 22:00, a minute every 2 s, faster while the street is empty.
 // Stops at 06:00 if a shift drags on, and stands still while the report is out.
 uint32_t nightMs=0;      // Night time gone this shift, in ms of the clock at normal pace.
 uint16_t reportEnd=0;    // The clock when the reported shift ended.
 int clockMinutes()const{return (shiftStart+min(480,int(nightMs/minuteMs)))%1440;}
 void tick(uint32_t dt){if(phase!=Report)nightMs+=away?dt*awayFast:dt;}
 // Nobody at the door yet: the last guest was sent away, the next one comes in this many ms.
 // Open the hatch meanwhile and there is only the street.
 uint32_t away=0;
 void wait(uint32_t dt){
   if(phase!=Door||!away)return;
   away=dt>=away?0:away-dt;
   if(!away&&shutter>=34)look();   // Comes up to the open window: seen at once.
 }
 bool accountantTurnNow()const{return inShift==accountantTurn&&shifts%accountantEvery==1;}
 bool accountant()const{return accountantTurnNow()&&!angry&&!special;}
 int answer()const{return minus?sumA-sumB:sumA+sumB;}
 // The sum depends only on saved progress, so a reloaded game shows the same one.
 void problem(){
   uint32_t h=(id+25u*shift+150u*visits)*0x9e3779b9u+0x7f4a7c15u;
   h^=h>>16;h*=0x85ebca6bu;h^=h>>13;h*=0xc2b2ae35u;h^=h>>16;
   const int limit=shift<2?20:50;
   minus=h&1;
   if(minus){sumA=2+(h>>1)%(limit-1);sumB=1+(h>>9)%(sumA-1);}
   else{sumA=1+(h>>1)%(limit-1);sumB=1+(h>>9)%(limit-sumA);}
   guess=0;answered=answerOk=false;calculatorAge=answerAge=0;keyRow=keyCol=1;digits=0;
   // Whether this regular is a double, also from saved progress only.
   uint32_t e=(h^(shifts*0x27d4eb2du))*0x165667b1u;e^=e>>15;
   impostor=shifts>=impostorShifts&&!accountantTurnNow()&&e%impostorChance==0;
   mark=uint8_t((e>>8)%impostorMarks);
 }
 bool calculatorReady()const{
   return accountant()&&phase==Door&&inspected&&!answered&&calculatorAge>=calculatorPushDuration;
 }
 uint8_t key()const{return calculatorKeys[keyRow][keyCol];}
 // D-pad on the calculator: moves to the next key in that direction (a wide key counts once).
 // dy follows the pad: -1 is up.
 void moveKey(int dx,int dy){
   if(!calculatorReady())return;
   const uint8_t from=key();
   int r=keyRow,c=keyCol;
   while(true){
     r+=dy;c+=dx;
     if(r<0||r>3||c<0||c>3)return;
     if(calculatorKeys[r][c]!=from)break;
   }
   keyRow=uint8_t(r);keyCol=uint8_t(c);
 }
 // A on the calculator: types the key under the cursor. Returns the key.
 uint8_t pressKey(){
   if(!calculatorReady())return 255;
   const uint8_t k=key();
   if(k<10){if(digits<2){guess=digits?guess*10+k:k;++digits;}}
   else if(k==ClearKey){guess=0;digits=0;}
   else if(k==Back){if(digits){guess/=10;--digits;}}
   else submit();
   return k;
 }
 void submit(){
   if(!calculatorReady())return;
   answered=true;answerOk=guess==answer();answerAge=0;
 }
 void enter(Phase next){phase=next;age=0;}
 void next(){
   // After the rest the next guest has already knocked; one sent away leaves the street empty a while.
   const bool sentAway=phase==Refused;
   ++serial;
   if(special){special=NoSpecial;atDoor();return;}   // The regular whose turn it was.
   if(angry){
     // Turned away with returns left: he is back at once. Otherwise the guest whose turn it
     // was comes now.
     if(angryLeft&&!admitted){--angryLeft;++angryTry;}
     else angry=false;
     atDoor();
     return;
   }
   id=(id+7)%25;
   const bool shiftOver=++inShift==6;
   if(shiftOver){reportEnd=uint16_t(clockMinutes());nightMs=0;}
   if(shiftOver){inShift=0;reportShift=shift;shift=(shift+1)%6;++shifts;}
   atDoor();
   problem();
   // The report is break enough: a new shift opens at 22:00 with a guest already there.
   if(sentAway&&!shiftOver)away=awayMin+(serial*2654435761u>>8)%(awayMax-awayMin);
   if(shiftOver){report();return;}
   uint32_t h=serial*2654435761u^0x5bd1e995u;h^=h>>15;h*=0x2c1b3c6du;h^=h>>12;
   if(accountantTurnNow())return;
   if(h%angryChance==0)summonAngry((h>>8)%angryStubborn==0?2:1);
   else if((h>>12)%specialChance==0)summonSpecial(Special(Inspector+(h>>20)%specialKinds));
 }
 void atDoor(){
   inspected=zoom=admitted=paid=served=plate=false;
   greeting=mutter=refusal=false;knock=true;shutter=0;stolen=0;enter(Door);
   seenAt=0;mimePeak=0;mimePartial=mimeLeaned=false;mimeLeanAt=0;
   flashed=revealed=false;flashAt=revealAt=chatAt=0;
 }
 void summonSpecial(Special kind){special=kind;if(kind==Inspector)++inspectorVisits;}
 void summonAngry(uint8_t returns){angry=true;angryLeft=returns;angryTry=0;}
 // Closes the shift's books: the counts move to the report and the new shift starts at zero.
 void report(){
   reportRight=shiftRight;reportWrong=shiftWrong;reportEarned=shiftEarned;reportStolen=shiftStolen;reportFine=0;
   if(reportWrong>=reprimandMistakes){reportFine=money<reprimandFine?money:reprimandFine;money-=reportFine;}
   shiftRight=shiftWrong=shiftEarned=shiftStolen=0;
   enter(Report);
 }
 void decide(bool admit,bool eligible){
   if(phase!=Door||!inspected||admitted)return;
   correct=admit==eligible;
   // Sending the angry guest away is expected, not scored; letting him in is a mistake.
   if(angry&&correct){}
   else if(correct){if(shiftRight<255)++shiftRight;}else if(shiftWrong<255)++shiftWrong;
   if(admit){admitted=true;wasClean=!dirty;enter(Entry);}
   else {refusal=true;zoom=false;enter(Refused);}
 }
 void look(){
   inspected=true;greeting=true;seenAt=age;
   if(!angry&&!special&&!accountant())met|=1u<<id;
 }
 void window(int step){
   if(phase!=Door||!step)return;
   const int was=shutter;
   shutter+=step;
   if(shutter>100)shutter=100;
   if(shutter<0)shutter=0;
   if(special==Puppeteer&&!revealed&&was>puppeteerReveal&&shutter<=puppeteerReveal&&shutter>0){revealed=true;revealAt=age;}
   if(shutter>=34&&!inspected&&!away)look();
   if(special==Mime&&inspected){
     if(!mimePartial&&shutter>mimePeak)mimePeak=uint8_t(shutter);
     if(step<0&&shutter>0&&shutter+mimePartialClose<=mimePeak)mimePartial=true;
     if(step>0&&mimePartial&&!mimeLeaned){mimeLeaned=true;mimeLeanAt=age;}
   }
 }
 // The cover, as the player sees it, has come all the way open.
 void fullyOpen(){if(phase==Door&&special==Photographer&&!flashed){flashed=true;flashAt=age;}}
 void finishClosing(bool eligible){if(shutter==0)decide(false,eligible);}
 void turnFood(int step){
   if(phase!=Choose||!step)return;
   food=uint8_t(((food+step)%8+8)%8);foodTurn=step>0?1:-1;foodTurnAge=age;
 }
 // The three spots this guest's dishes stand on, picked from the visit's serial.
 DishSpot spot(int i)const{
   uint8_t order[6]={0,1,2,3,4,5};
   uint32_t h=(serial+1)*2654435761u^id*40503u;
   for(int k=5;k>0;--k){h=h*1103515245u+12345u;const int j=(h>>16)%(k+1);const uint8_t t=order[k];order[k]=order[j];order[j]=t;}
   return dishSpots[order[i]];
 }
 void serve(){
   if(phase!=Choose)return;
   arrivalAtServe=age>tableArrivalDuration?tableArrivalDuration:age;
   served=true;plate=true;plates=(1<<dishCount)-1;carrying=255;setDown=false;mutter=true;enter(Eating);
 }
 // The tentacle: the D-pad moves its tip over the table, A grabs the plate under it and adds
 // it to the stack in the claw. It keeps holding the stack while the brush sweeps.
 bool tipFree()const{return (phase==Clear||phase==Sweep)&&!setDown;}
 void moveTip(int dx,int dy,uint32_t dt){
   if(!tipFree())return;
   tipX+=dx*tipSpeed*dt*.001f;tipY+=dy*tipSpeed*dt*.001f;
   tipX=tipX<20?20:tipX>300?300:tipX;
   tipY=tipY<96?96:tipY>tipRestY?tipRestY:tipY;
 }
 int plateUnderTip()const{
   for(int i=0;i<dishCount;++i){
     if(!(plates&(1<<i)))continue;
     const DishSpot s=spot(i);
     const float hw=37*s.size/100.0f,hh=17*s.size/100.0f+4;
     if(tipX>=s.x-hw&&tipX<=s.x+hw&&tipY>=s.y-hh&&tipY<=s.y+hh)return i;
   }
   return -1;
 }
 bool grab(){
   if(phase!=Clear||carrying!=255)return false;
   const int i=plateUnderTip();
   if(i<0)return false;
   plates&=~(1<<i);carrying=uint8_t(i);carryAge=0;return true;
 }
 // A once the table is swept: the stack goes back down where the tip is.
 bool canSetDown()const{return phase==Sweep&&!setDown&&age>=sweepDoneAge&&tipY<=190;}
 bool putDown(){
   if(!canSetDown())return false;
   setDown=true;setDownAge=0;downX=tipX;downY=tipY;return true;
 }
 // All plates at once, already put back (used by tests and by skipping).
 void remove(){if(phase==Clear&&plate){plate=false;plates=0;carrying=255;setDown=true;setDownAge=setDownDuration;age=0;}}
 bool sweep(){
   if(phase!=Clear||plate)return false;
   liftAtSweep=age>plateLiftDuration?plateLiftDuration:age;
   enter(Sweep);return true;
 }
 void pay(){
   if(phase!=Hall||paid)return;
   paid=true;
   if(correct&&served){money+=payment();shiftEarned+=payment();}
   else if(stealing()){
    stolen=uint8_t(money<theft()?money:theft());
    money-=stolen;
    shiftStolen=uint8_t(shiftStolen+stolen>255?255:shiftStolen+stolen);
   }
 }
 // The sigh after an unpaid visit is the slow, sad one.
 bool unpaid()const{return !(correct&&served);}
 // Let in by mistake: he robs the till instead of paying (the angry one takes more).
 bool stealing()const{return admitted&&!correct;}
 int theft()const{return evil()?impostorTheft:angry?3:2;}
 uint32_t sighLength()const{return unpaid()?sadSighDuration:sighDuration;}
 uint32_t knockAge()const{return unpaid()?sadKnockAge:restKnockAge;}
 int payment()const{return (wasClean?2:1)+(accountant()?1:0);}
 void update(uint32_t dt,bool skip=false){
   age+=dt;
   switch(phase){
    case Door:
      if(!accountant()||!inspected)break;
      calculatorAge+=dt;
      // A right answer lets him in; a wrong one and he leaves without paying.
      if(answered&&(answerAge+=dt)>=answerShowDuration)decide(answerOk,true);
      break;
    case Refused: if(age>=(answered?accountantLeaveDuration:650)||skip)next();break;
    case Entry: if(age>=entryDuration||skip)enter(Choose);break;
    case Eating: if(age>=eatingDuration){dirty=true;enter(Hall);}break;
    case Sigh: if(age>=sighLength()||(skip&&age>=sighSkipAge)){tipX=tipRestX;tipY=tipRestY;enter(Clear);}break;
    case Clear:
      if(carrying==255)break;
      if((carryAge+=dt)>=carryDuration){
        carrying=255;
        // The last plate is in the claw: the brush comes out by itself.
        if(!plates){plate=false;age=0;sweep();}
      }
      break;
    case Sweep:
      if(age>=sweepCleanAge)dirty=false;
      if(setDown&&setDownAge<setDownDuration)setDownAge+=dt;
      if(setDown&&setDownAge>=setDownDuration&&age>=2100)enter(Rest);
      break;
    case Hall:
      if(age>=paymentContactAge||skip)pay();
      if(age>=hallDuration||skip){++visits;enter(Sigh);}
      break;
    case Rest: if(skip&&age>=knockAge())next();break;   // Waits for A once the knock is heard.
    case Report: if(age>=reportDuration||(skip&&age>=reportReadyAge))enter(Door);break;
    default:break;
   }
 }
};
}
