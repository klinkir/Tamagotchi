#pragma once
#include "games_menu_art.h"

static void gamesMenuCard(int selected){
  tft.fillScreen(ILI9341_BLACK);
  tft.drawRect(39,17,274,206,tft.color565(69,69,69));
  for(int i=0;i<4;++i){
    tft.fillRect(9,49+i*10,20,3,ILI9341_BLACK);
    tft.fillRoundRect(9,49+i*10,i==selected ? 20 : 10,3,1,
        i==selected ? tft.color565(244,244,244) : tft.color565(85,85,85));
  }
  if(selected>=2){
    GameCanvas1 c(320,240),prev(320,240);GameCanvas16 strip(320,8);
    if(c.getBuffer()&&prev.getBuffer()&&strip.getBuffer()){
      if(selected==2)MidnightArt::cover(c);else NightUI::cover(c);MidnightUI::present(c,prev,strip.getBuffer(),true);
    }
    return;
  }
  const uint16_t* cover=selected==0 ? GamesMenuArt::pour : GamesMenuArt::cato;
#ifdef REAL_P4
  static uint16_t* cache[2]={};static bool tried[2]={};
  if(!tried[selected]){tried[selected]=true;cache[selected]=(uint16_t*)Resources::load(selected==0?"/tamagotchi/pour_cover.tgr":"/tamagotchi/cato_cover.tgr",cover,272*204*2);}
  if(cache[selected])cover=cache[selected];
#endif
  // A small RAM strip uses the display's bulk transfer path.
  uint16_t strip[272*4];
  for(int y=0;y<204;y+=4){
    memcpy(strip,cover+y*272,sizeof(strip));
    tft.drawRGBBitmap(40,18+y,strip,272,4);
  }
}

static int gamesMenuPick(int selected){
  encDelta();confirmClick();backClick();
  tft.fillScreen(ILI9341_BLACK);
  tft.drawRect(39,17,274,206,tft.color565(69,69,69));
  gamesMenuCard(selected);
  while(true){
    delay(1);
    const int delta=encDelta();
    if(delta!=0){
      const int next=((selected+delta%4)%4+4)%4;
      if(next!=selected){selected=next;gamesMenuCard(selected);}
    }
    const bool confirm=confirmClick();
    const bool back=backClick();
    if(back)return -1;
    if(confirm)return selected;
  }
}

static void runGamesMenu(){
  int selected=0;
  while(true){
    selected=gamesMenuPick(selected);
    if(selected<0)return;
    if(selected==0)runGame();else if(selected==1)runFlappyCato();else if(selected==2)runMidnight();else runNightVisitors();
    hmFun=min(100,hmFun+10);
    hmSave();
  }
}
