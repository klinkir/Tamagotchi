#pragma once
#include <stdint.h>
namespace Night {
enum Phase { Door, Refused, Entry, Choose, Eating, Clear, Sweep, Hall, Rest, Report };
constexpr uint32_t tableArrivalDuration=480;
constexpr uint32_t eatingDuration=1050;
constexpr uint32_t plateLiftDuration=260;
constexpr uint32_t sweepCleanAge=1200;
constexpr uint32_t paymentContactAge=1820;
// The accountant pushes a calculator into the window instead of being checked against the rule.
constexpr uint8_t accountantTurn=3;          // Fourth guest of every shift.
constexpr uint32_t calculatorPushDuration=700;
constexpr uint32_t answerShowDuration=1100;  // Result on the screen, then the calculator withdraws.
// After the sixth guest of a shift a report sums it up. Three mistakes earn a reprimand and a fine.
constexpr uint8_t reprimandMistakes=3;
constexpr int reprimandFine=3;
constexpr uint32_t reportReadyAge=1500;     // The report finishes filling in; A goes on from here.
constexpr uint32_t reportDuration=12000;    // Goes on by itself after this.
struct Visit {
 Phase phase=Door;
 uint8_t id=0, shift=0, food=0, inShift=0, visits=0;
 uint32_t age=0, serial=0, arrivalAtServe=0, liftAtSweep=0;
 int shutter=0, money=0;
 bool inspected=false, zoom=false, admitted=false, paid=false;
 bool dirty=false, wasClean=true, correct=false, served=false, plate=false;
 bool greeting=false, mutter=false, refusal=false, knock=true;
 uint8_t sumA=0, sumB=0;
 bool minus=false, answered=false, answerOk=false, tensDigit=false;
 int guess=0;
 uint32_t calculatorAge=0, answerAge=0;
 // The running shift, and the report of the shift that just ended.
 uint8_t shiftRight=0, shiftWrong=0, shiftEarned=0;
 uint8_t reportRight=0, reportWrong=0, reportEarned=0, reportFine=0, reportShift=0;
 bool accountant()const{return inShift==accountantTurn;}
 int answer()const{return minus?sumA-sumB:sumA+sumB;}
 // The sum depends only on saved progress, so a reloaded game shows the same one.
 void problem(){
   uint32_t h=(id+25u*shift+150u*visits)*0x9e3779b9u+0x7f4a7c15u;
   h^=h>>16;h*=0x85ebca6bu;h^=h>>13;h*=0xc2b2ae35u;h^=h>>16;
   const int limit=shift<2?20:50;
   minus=h&1;
   if(minus){sumA=2+(h>>1)%(limit-1);sumB=1+(h>>9)%(sumA-1);}
   else{sumA=1+(h>>1)%(limit-1);sumB=1+(h>>9)%(limit-sumA);}
   guess=0;answered=answerOk=tensDigit=false;calculatorAge=answerAge=0;
 }
 bool calculatorReady()const{
   return accountant()&&phase==Door&&inspected&&!answered&&calculatorAge>=calculatorPushDuration;
 }
 // D-pad on the calculator: left and right pick the tens or units digit, up and down change it.
 // dy follows the pad: -1 is up.
 void press(int dx,int dy){
   if(!calculatorReady())return;
   if(dx<0)tensDigit=true;
   if(dx>0)tensDigit=false;
   if(!dy)return;
   int tens=guess/10,units=guess%10;
   int& digit=tensDigit?tens:units;
   digit=(digit-dy+10)%10;
   guess=tens*10+units;
 }
 void submit(){
   if(!calculatorReady())return;
   answered=true;answerOk=guess==answer();answerAge=0;
 }
 void enter(Phase next){phase=next;age=0;}
 void next(){
   ++serial; id=(id+7)%25;
   const bool shiftOver=++inShift==6;
   if(shiftOver){inShift=0;reportShift=shift;shift=(shift+1)%6;}
   inspected=zoom=admitted=paid=served=plate=false;
   greeting=mutter=refusal=false;knock=true;shutter=0;enter(Door);
   problem();
   if(shiftOver)report();
 }
 // Closes the shift's books: the counts move to the report and the new shift starts at zero.
 void report(){
   reportRight=shiftRight;reportWrong=shiftWrong;reportEarned=shiftEarned;reportFine=0;
   if(reportWrong>=reprimandMistakes){reportFine=money<reprimandFine?money:reprimandFine;money-=reportFine;}
   shiftRight=shiftWrong=shiftEarned=0;
   enter(Report);
 }
 void decide(bool admit,bool eligible){
   if(phase!=Door||!inspected||admitted)return;
   correct=admit==eligible;
   if(correct){if(shiftRight<255)++shiftRight;}else if(shiftWrong<255)++shiftWrong;
   if(admit){admitted=true;wasClean=!dirty;enter(Entry);}
   else {refusal=true;zoom=false;enter(Refused);}
 }
 void window(int step){
   if(phase!=Door||!step)return;
   shutter+=step;
   if(shutter>100)shutter=100;
   if(shutter<0)shutter=0;
   if(shutter>=34&&!inspected){inspected=true;greeting=true;}
 }
 void finishClosing(bool eligible){if(shutter==0)decide(false,eligible);}
 void serve(){
   if(phase!=Choose)return;
   arrivalAtServe=age>tableArrivalDuration?tableArrivalDuration:age;
   served=true;plate=true;mutter=true;enter(Eating);
 }
 void remove(){if(phase==Clear&&plate){plate=false;age=0;}}
 bool sweep(){
   if(phase!=Clear||plate)return false;
   liftAtSweep=age>plateLiftDuration?plateLiftDuration:age;
   enter(Sweep);return true;
 }
 void pay(){
   if(phase!=Hall||paid)return;
   paid=true;
   if(correct&&served){money+=payment();shiftEarned+=payment();}
 }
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
    case Refused: if(age>=650||skip)next();break;
    case Entry: if(age>=1220||skip)enter(Choose);break;
    case Eating: if(age>=eatingDuration){dirty=true;enter(Clear);}break;
    case Sweep: if(age>=sweepCleanAge)dirty=false;if(age>=2100)enter(Hall);break;
    case Hall:
      if(age>=paymentContactAge||skip)pay();
      if(age>=3450||skip){++visits;if(visits%4==1)enter(Rest);else next();}
      break;
    case Rest: if(age>=1040||skip)next();break;
    case Report: if(age>=reportDuration||(skip&&age>=reportReadyAge))enter(Door);break;
    default:break;
   }
 }
};
}
