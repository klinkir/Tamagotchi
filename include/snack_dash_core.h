#pragma once
#include <stdint.h>
// Snack Dash: a cube hops between five cells and knocks out "+" targets against the clock.
// Pure logic, no Arduino or display code; random numbers are passed in.
//
//   . # #      a 2x2 square plus one cell to the lower left,
//   # # #      cell index = y*3+x
namespace SnackDash {
constexpr int cols=3, rows=2, cellCount=cols*rows;
constexpr uint8_t cellMask=0x3E;               // Bits 1,2,3,4,5.
constexpr uint8_t startCell=4;                 // Lower middle.
constexpr uint32_t roundMs=60000;
constexpr uint32_t comboWindowMs=750;          // The next hit within this keeps the combo.
constexpr int comboStep=10;                    // Every 10 combo hits raise the multiplier.
constexpr int maxMultiplier=4;
constexpr int goldenChance=12;                 // About one target in 12 is golden.
constexpr int goldenPoints=3;

inline bool cell(int x,int y){
 if(x<0||y<0||x>=cols||y>=rows)return false;
 return cellMask&(1u<<(y*cols+x));
}
inline bool cellAt(int i){return i>=0&&i<cellCount&&(cellMask&(1u<<i));}
inline int cellsUsed(){int n=0;for(int i=0;i<cellCount;++i)n+=cellAt(i);return n;}
inline int multiplierFor(int combo){
 const int m=1+(combo>0?(combo-1)/comboStep:0);
 return m>maxMultiplier?maxMultiplier:m;
}

enum Hop : uint8_t { Blocked, Moved, Hit };
struct Round {
 uint8_t cube=startCell, target=0, from=startCell;
 bool golden=false;
 uint16_t score=0, hits=0, combo=0, bestCombo=0;
 uint8_t lastPoints=0;     // Points of the last hit, multiplier included.
 bool levelUp=false;       // The last hit raised the multiplier.
 bool anyHit=false;
 uint32_t age=0, lastHit=0;

 void start(uint32_t rnd){
  cube=from=startCell;
  score=hits=combo=bestCombo=0;lastPoints=0;levelUp=anyHit=false;age=lastHit=0;
  spawn(rnd);golden=false;   // The first target is always a plain one.
 }
 int multiplier()const{return multiplierFor(combo);}
 // New target on a random cell that is neither the cube's cell nor the cell the cube just
 // left, so it never ping-pongs between two cells.
 void spawn(uint32_t rnd){
  const bool avoidFrom=from!=cube;
  int count=0;
  for(int i=0;i<cellCount;++i)if(cellAt(i)&&i!=cube&&!(avoidFrom&&i==from))++count;
  if(!count)return;
  int pick=int(rnd%uint32_t(count));
  for(int i=0;i<cellCount;++i){
   if(!cellAt(i)||i==cube||(avoidFrom&&i==from))continue;
   if(pick--==0){target=uint8_t(i);break;}
  }
  golden=(rnd>>16)%goldenChance==0;
 }
 // One press = one hop to the neighbouring cell. The caller spawns a new target after Hit.
 Hop hop(int dx,int dy){
  if(over()||(dx&&dy)||(!dx&&!dy))return Blocked;
  const int x=cube%cols+dx, y=cube/cols+dy;
  if(!cell(x,y))return Blocked;
  from=cube;cube=uint8_t(y*cols+x);
  if(cube!=target)return Moved;
  const int before=multiplier();
  combo=(anyHit&&age-lastHit<=comboWindowMs)?combo+1:1;
  anyHit=true;lastHit=age;++hits;
  levelUp=multiplier()>before;
  lastPoints=uint8_t((golden?goldenPoints:1)*multiplier());
  score+=lastPoints;
  if(combo>bestCombo)bestCombo=combo;
  return Hit;
 }
 // Play time passes only through here; the combo lapses after the window.
 void advance(uint32_t dt){
  age+=dt;
  if(combo&&age-lastHit>comboWindowMs)combo=0;
 }
 // How much of the combo window is left, 0..256, for the combo meter.
 int comboLeft()const{
  if(!combo)return 0;
  const uint32_t gone=age-lastHit;
  return gone>=comboWindowMs?0:int(256*(comboWindowMs-gone)/comboWindowMs);
 }
 bool over()const{return age>=roundMs;}
 uint32_t msLeft()const{return age>=roundMs?0:roundMs-age;}
 int secondsLeft()const{return int((msLeft()+999)/1000);}
};
}
