#pragma once
#include <stdint.h>
namespace Midnight {
enum Phase:uint8_t { Plan,Door,Inspect,Table,Feedback,Report,Ending };
struct Guest {uint8_t eyes,horns,shape;bool sad;uint32_t seed;};
struct State {
 uint32_t magic=0x4d494431,version=1,seed=91273,patience=0;
 int32_t credits=0,campaign=0;
 uint8_t night=0,visitor=0,correct=0,mistakes=0,admitted=0,served=0;
 uint8_t dirt=0,stock=6,upgrades=0,food=0,poster=0,feedback=0;
 Phase phase=Plan;
};
inline uint32_t hash(uint32_t n){n^=n>>16;n*=0x7feb352d;n^=n>>15;n*=0x846ca68b;return n^(n>>16);}
inline bool valid(const State&s){return s.magic==0x4d494431&&s.version==1&&s.night<6&&s.visitor<=12&&s.correct<=12&&s.mistakes<=12&&s.admitted<=12&&s.served<=12&&s.dirt<=100&&s.stock<=12&&s.upgrades<8&&s.food<3&&s.poster<3&&s.feedback<4&&s.phase<=Ending&&s.credits>=0&&s.credits<=100000&&s.campaign>=0&&s.campaign<10000&&s.patience<=60000;}
inline Guest guest(const State&s,int i){
 uint32_t z=hash(s.seed+uint32_t(i)*7919+s.night*919);Guest g={uint8_t(1+z%4),uint8_t((z>>4)%3),uint8_t((z>>8)%4),bool((z>>12)&1),z};
 // Shuffle a balanced invitation list: no fixed admit/reject pattern.
 uint8_t order[12];for(int k=0;k<12;k++)order[k]=k;
 uint32_t shuffle=hash(s.seed+s.night*919);
 for(int k=11;k>0;k--){shuffle=hash(shuffle+uint32_t(k));int j=shuffle%(k+1);uint8_t t=order[k];order[k]=order[j];order[j]=t;}
 bool invited=(order[i%12]<8);
 switch(s.night){
 case 0:g.eyes=invited?1:uint8_t(2+z%3);break;
 case 1:g.horns=invited?0:uint8_t(1+z%2);break;
 case 2:g.eyes=invited?uint8_t(3+z%2):uint8_t(1+z%2);break;
 case 3:g.sad=invited;break;
 case 4:if(invited){g.horns=1+z%2;g.eyes=1+z%2;}else if(z&1)g.horns=0;else g.eyes=3;break;
 case 5:if(invited){g.horns=0;g.sad=true;}else if(z&1)g.horns=1;else g.sad=false;break;
 }return g;
}
inline bool eligible(const Guest&g,int night){switch(night){case 0:return g.eyes==1;case 1:return g.horns==0;case 2:return g.eyes>=3;case 3:return g.sad;case 4:return g.horns>0&&g.eyes<=2;default:return g.sad&&g.horns==0;}}
inline uint32_t limit(const State&s){return 26000+(s.upgrades&1?10000:0)+s.poster*3000+(s.food==0?4000:0)-(s.dirt>=70?6000:0);}
inline void start(State&s,int food,int poster){s.food=food%3;s.poster=poster%3;s.visitor=s.correct=s.mistakes=s.admitted=s.served=s.dirt=0;s.stock=(s.upgrades&2)?12:6;s.patience=0;s.phase=Door;s.feedback=0;}
inline void decide(State&s,bool admit){
 if(s.visitor>=12)return;
 bool ok=eligible(guest(s,s.visitor),s.night)==admit;
 s.feedback=ok?0:1;if(ok)s.correct++;else s.mistakes++;
 if(admit){s.admitted++;if(s.stock){s.stock--;s.served++;}else s.feedback=2;int d=s.dirt+7+(guest(s,s.visitor).seed%9)-(s.food==1?4:0);s.dirt=d>100?100:d;}
 s.visitor++;s.patience=0;s.phase=Feedback;
}
inline void finish(State&s){
 if(s.phase==Report||s.phase==Ending)return;
 int earned=s.correct*2+s.served*(s.food==2?2:1)+(s.dirt<25?5:0)-s.mistakes;
 s.credits+=earned>0?earned:0;if(s.credits>100000)s.credits=100000;s.phase=Report;
}
inline void tick(State&s,uint32_t /*now*/,uint32_t elapsed){
 if(s.phase!=Door&&s.phase!=Inspect&&s.phase!=Table)return;
 if(s.visitor>=12)return;
 s.patience+=elapsed>60000?60000:elapsed;
 if(s.patience>=limit(s)) {s.mistakes++;s.visitor++;s.patience=0;s.feedback=3;s.phase=Feedback;}
}
inline void clean(State&s,int effort){int d=s.dirt-effort*((s.upgrades&4)?6:3);s.dirt=d>0?d:0;}
inline void restock(State&s){s.stock=(s.upgrades&2)?12:6;}
inline bool upgrade(State&s,int which){if(which<0||which>2)return false;int cost=8+which*4;if((s.upgrades&(1<<which))||s.credits<cost)return false;s.credits-=cost;s.upgrades|=1<<which;return true;}
inline void nextNight(State&s){if(s.night==5)s.phase=Ending;else{s.night++;s.phase=Plan;}}
inline uint32_t checksum(const State&s){const uint8_t*p=(const uint8_t*)&s;uint32_t h=2166136261u;for(unsigned i=0;i<sizeof(s);i++){h^=p[i];h*=16777619u;}return h;}
}
