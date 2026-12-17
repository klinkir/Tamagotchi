#pragma once
// Night Visitors: the shift's rules on a sheet of paper. A short press of A at the window
// slides it up over the scene; A or B puts it away. The game writes the rules itself:
// who may come in this shift (the plate's signs), and who never may.
// The clipboard is from ChatGPT (assets/night_rules_prompts.md, include/night_rules_art.h).

#include "night_rules_art.h"

namespace NightRules {
using namespace Night;

// The clipboard (scripts/build_night_rules.py) on the screen, before it slides; the game
// writes inside its paper.
constexpr int sheetX=(320-NightRulesArt::width)/2,sheetY=2;
constexpr int left=sheetX+NightRulesArt::paperLeft+6,right=sheetX+NightRulesArt::paperRight-6;
constexpr int top=sheetY+NightRulesArt::paperTop;

static void say(GFXcanvas1& c,int x,int y,const char* s,bool white=false){
 NightSubtitles::text(c,x,y,s,s+strlen(s),white);
}
static void centred(GFXcanvas1& c,int y,const char* s){
 say(c,(left+right)/2-NightSubtitles::width(s)/2,y,s);
}

static void paper(GFXcanvas1& c,int dy,float shade){
 // The room behind goes dark, as if the doorkeeper looks down at his desk (fading in and out).
 const int level=shade>.66f?3:shade>.33f?2:1;
 for(int y=0;y<240;++y)for(int x=0;x<320;++x){
  const bool off=level==3?((x+y)%2||y%2):level==2?(x+y)%2:((x%2)&&(y%2));
  if(off)c.drawPixel(x,y,0);
 }
 constexpr int bw=(NightRulesArt::width+7)/8;
 for(int y=0;y<NightRulesArt::height;++y){
  const int sy=sheetY+y+dy;
  if(sy<0||sy>=240)continue;
  for(int x=0;x<NightRulesArt::width;++x){
   const int at=y*bw+x/8;const uint8_t bit=0x80>>(x%8);
   if(!(pgm_read_byte(&NightRulesArt::mask[at])&bit))continue;
   c.drawPixel(sheetX+x,sy,(pgm_read_byte(&NightRulesArt::paper[at])&bit)!=0);
  }
 }
}

// t: 0 put away, 1 out.
static void draw(GFXcanvas1& c,const Visit& v,float t){
 if(t<=0)return;
 const float e=1-(1-t)*(1-t);
 const int dy=int(lroundf((1-e)*240));
 paper(c,dy,e);
 int y=top+4+dy;
 char head[48];snprintf(head,sizeof head,"ПРАВИЛА  -  СМЕНА %u",unsigned(v.shifts+1));
 centred(c,y,head);y+=15;
 c.drawFastHLine(left+2,y,right-left-4,0);y+=6;
 say(c,left+2,y,"ВПУСКАТЬ, если у гостя:");y+=16;
 // The shift's sign (or two, either will do), each with its name beside it.
 constexpr int size=24;
 static const char* const names[6]={"один глаз","два глаза","глаза на ножках","робот","шлем или шляпа","две головы"};
 const int signs[2]={v.shift,ruleSecond[v.shift]};
 for(int k=0;k<(v.pairRule()?2:1);++k){
  NightSceneUI::icon({c,left+6,y,size},NightSceneUI::rules[signs[k]]);
  char line[40];snprintf(line,sizeof line,"%s%s",k?"или ":"",names[signs[k]]);
  say(c,left+6+size+8,y+size/2-7,line);
  y+=size+3;
 }
 c.drawFastHLine(left+2,y,right-left-4,0);y+=6;
 say(c,left+2,y,"НЕ ВПУСКАТЬ:");y+=16;
 say(c,left+6,y,"- злого, кто стучит");y+=15;
 if(v.shifts>=impostorShifts){
  say(c,left+6,y,"- двойника: сверь лицо");y+=15;
  say(c,left+14,y,"с фото (влево, влево)");y+=15;
 }
 y+=2;
 say(c,left+2,y,"Бухгалтер: реши пример");
 // How to put it away, on the dark desk beside the board.
 say(c,6,206+dy,"A / B -",true);say(c,6,221+dy,"убрать",true);
}

}  // namespace NightRules
