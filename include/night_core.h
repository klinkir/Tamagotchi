#pragma once
#include <stdint.h>
namespace Night {
enum Phase { Door, Refused, Entry, Choose, Eating, Clear, Sweep, Hall, Rest };
constexpr uint32_t tableArrivalDuration=480;
constexpr uint32_t eatingDuration=1050;
constexpr uint32_t plateLiftDuration=260;
constexpr uint32_t sweepCleanAge=1200;
constexpr uint32_t paymentContactAge=1820;
struct Visit {
 Phase phase=Door;
 uint8_t id=0, shift=0, food=0, inShift=0, visits=0;
 uint32_t age=0, serial=0, arrivalAtServe=0, liftAtSweep=0;
 int shutter=0, money=0;
 bool inspected=false, zoom=false, admitted=false, paid=false;
 bool dirty=false, wasClean=true, correct=false, served=false, plate=false;
 bool greeting=false, mutter=false, refusal=false, knock=true;
 void enter(Phase next){phase=next;age=0;}
 void next(){
   ++serial; id=(id+7)%25;
   if(++inShift==6){inShift=0;shift=(shift+1)%6;}
   inspected=zoom=admitted=paid=served=plate=false;
   greeting=mutter=refusal=false;knock=true;shutter=0;enter(Door);
 }
 void decide(bool admit,bool eligible){
   if(phase!=Door||!inspected||admitted)return;
   correct=admit==eligible;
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
   if(correct&&served)money+=wasClean?2:1;
 }
 void update(uint32_t dt,bool skip=false){
   age+=dt;
   switch(phase){
    case Refused: if(age>=650||skip)next();break;
    case Entry: if(age>=1220||skip)enter(Choose);break;
    case Eating: if(age>=eatingDuration){dirty=true;enter(Clear);}break;
    case Sweep: if(age>=sweepCleanAge)dirty=false;if(age>=2100)enter(Hall);break;
    case Hall:
      if(age>=paymentContactAge||skip)pay();
      if(age>=3450||skip){++visits;if(visits%4==1)enter(Rest);else next();}
      break;
    case Rest: if(age>=1040||skip)next();break;
    default:break;
   }
 }
};
}
