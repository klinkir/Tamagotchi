#pragma once
#include "midnight_core.h"
#include "midnight_art.h"
namespace MidnightUI {
static Midnight::State state;
static bool loaded=false,saveOk=true;
static uint32_t frame=0;
static const char* titles[]={"КРУГ ОДНОГЛАЗЫХ","БЕЗ РОГОВ - БЕЗ ЗАБОТ","МНОГОГЛАЗЫЕ БЕССОННИЦЫ","КЛУБ ГРУСТНЫХ ЛИЦ","РОГАТЫЕ И ЗАСТЕНЧИВЫЕ","ТИХИЙ КРУГ ПОДДЕРЖКИ"};
static const char* rules[]={"Ровно один глаз.","Ни одного рога.","Три или четыре глаза.","Только грустные лица.","Есть рога. Не более двух глаз.","Грустное лицо и нет рогов."};
static const char* foods[]={"ЧАЙ: +4 сек. терпения","ПЕЧЕНЬЕ: меньше крошек","ЖЕЛЕ: больше пожертвований"};
static const char* posters[]={"РАДИО: +0 сек.","АФИШИ: +3 сек.","ПИСЬМА: +6 сек."};
static const char* names[]={"Плюм","Ворк","Мип","Шурш","Огго","Тиль","Нюкс","Бриль","Юп","Эмми","Флип","Буб"};
static const char* speech[]={"Я долго искал это место.","Мне сказали: здесь поймут.","Надеюсь, я не слишком рано?","Можно просто посидеть?","Сегодня был трудный день.","Я принёс с собой тишину."};
static void save(){
 Preferences p;saveOk=p.begin("midnight",false);
 if(!saveOk)return;
 uint32_t slot=p.getUInt("slot",0)^1u;slot&=1;
 const char* key=slot?"state1":"state0";const char* crc=slot?"crc1":"crc0";
 saveOk=p.putBytes(key,&state,sizeof(state))==sizeof(state);
 if(saveOk)saveOk=p.putUInt(crc,Midnight::checksum(state))==sizeof(uint32_t);
 if(saveOk)saveOk=p.putUInt("slot",slot)==sizeof(uint32_t);
 p.end();
}
static void load(){
 if(loaded)return;loaded=true;Preferences p;if(!p.begin("midnight",true))return;
 unsigned slot=p.getUInt("slot",0)&1;
 for(int i=0;i<2;i++,slot^=1){Midnight::State s;const char*k=slot?"state1":"state0";
  if(p.getBytesLength(k)==sizeof(s)&&p.getBytes(k,&s,sizeof(s))==sizeof(s)&&Midnight::valid(s)&&p.getUInt(slot?"crc1":"crc0",0)==Midnight::checksum(s)){state=s;break;}
 }p.end();
}
static void txt(GFXcanvas1&c,int x,int y,const char*s,int scale=1,int ink=1){MidnightArt::text(c,x,y,s,scale,ink);}
static void number(GFXcanvas1&c,int x,int y,int n){char b[16];snprintf(b,sizeof(b),"%d",n);txt(c,x,y,b);}
static void button(GFXcanvas1&c,int y,const char*label,bool selected){
 c.fillRoundRect(12,y,296,21,3,selected?1:0);if(!selected)c.drawRoundRect(12,y,296,21,3,1);txt(c,21,y+3,label,1,selected?0:1);
 if(selected){c.fillTriangle(294,y+7,294,y+15,300,y+11,0);}
}
static void header(GFXcanvas1&c,const char* title){
 c.fillRect(0,0,320,23,1);txt(c,8,5,title,1,0);
 char b[24];snprintf(b,sizeof(b),"%d/6  %03d",state.night+1,int(state.credits));txt(c,222,5,b,1,0);
}
static void footer(GFXcanvas1&c,const char*label){c.fillRect(0,222,320,18,0);c.drawFastHLine(0,220,320,1);txt(c,8,225,label);}
static void meter(GFXcanvas1&c,int x,int y,int w,int value,int full){c.drawRect(x,y,w,7,1);int v=value>w?value:value;v=(w-4)*value/full;if(v<0)v=0;if(v>w-4)v=w-4;c.fillRect(x+2,y+2,v,3,1);}
static void room(GFXcanvas1&c){
 c.drawRect(6,28,308,186,1);c.drawRect(10,32,300,178,1);MidnightArt::bolts(c,10,32,300,178);
 for(int y=41;y<210;y+=22){c.drawFastHLine(11,y,298,1);for(int x=12+((y/22)%2)*23;x<308;x+=46)c.drawFastVLine(x,y,22,1);}
 c.fillRoundRect(43,42,234,164,7,0);c.drawRoundRect(43,42,234,164,7,1);
}
static void drawPlan(GFXcanvas1&c,int selected){
 header(c,"ПОДГОТОВКА");
 txt(c,16,31,titles[state.night]);txt(c,16,50,rules[state.night]);
 c.drawFastHLine(12,70,296,1);
 button(c,82,foods[state.food],selected==0);button(c,108,posters[state.poster],selected==1);
 button(c,134,"УЛУЧШИТЬ ЦЕНТР",selected==2);button(c,160,"ОТКРЫТЬ ДВЕРИ",selected==3);
 txt(c,17,191,"12 гостей. Сначала осмотр, потом вход.");
 footer(c,"A: выбрать   ВРАЩЕНИЕ: пункт   B: выход");
}
static void drawDoor(GFXcanvas1&c,int selected){
 header(c,"ЦЕНТР ПОДДЕРЖКИ / НОЧЬ");
 // Industrial door, hanging invitation and sliding shutter.
 c.drawRoundRect(9,29,167,173,6,1);MidnightArt::bolts(c,9,29,167,173);
 MidnightArt::stipple(c,16,37,153,153,8);
 c.fillRect(25,51,135,48,1);txt(c,31,56,"СЕГОДНЯ",1,0);
 txt(c,31,76,state.night==0?"ОДНОГЛАЗЫЕ":state.night==1?"БЕЗ РОГОВ":state.night==2?"МНОГОГЛАЗЫЕ":state.night==3?"ГРУСТНЫЕ":state.night==4?"РОГАТЫЕ":"ТИХИЙ КРУГ",1,0);
 c.fillRoundRect(25,115,135,37,3,0);c.drawRoundRect(25,115,135,37,3,1);
 for(int y=121;y<146;y+=5)c.drawFastHLine(31,y,122,1);
 c.fillCircle(150,178,7,1);c.fillCircle(149,177,2,0);
 char b[30];snprintf(b,sizeof(b),"ГОСТЬ %02d / 12",state.visitor+1);txt(c,188,34,b);
 const char* labels[]={"ОСМОТРЕТЬ","ВПУСТИТЬ","ОТКАЗАТЬ","СТОЛ / УБОРКА","ПРАВИЛО"};
 for(int i=0;i<5;i++){int y=59+i*27;c.fillRoundRect(183,y,129,23,3,selected==i);if(selected!=i)c.drawRoundRect(183,y,129,23,3,1);txt(c,190,y+5,labels[i],1,selected==i?0:1);}
 meter(c,14,207,158,Midnight::limit(state)-state.patience,Midnight::limit(state));
 txt(c,185,200,"ЕДА");number(c,216,200,state.stock);txt(c,246,200,"ГРЯЗЬ");number(c,284,200,state.dirt);
 footer(c,"СТУК...   A: действие    B: сохранить");
}
static void drawInspect(GFXcanvas1&c,int lens){
 header(c,"СМОТРОВОЕ ОКНО");room(c);
 auto g=Midnight::guest(state,state.visitor);
 MidnightArt::alien(c,g,160,127,112,frame);
 // Occlude the face after drawing: the same guest is seen at every height.
 int slit=53+lens*24;
 c.fillRect(44,43,232,slit-43,0);c.fillRect(44,slit+43,232,204-(slit+43),0);
 c.fillRect(44,204,232,16,0);c.drawFastHLine(44,205,232,1);
 c.drawRect(44,slit,232,43,1);c.drawFastHLine(46,slit+2,228,1);c.drawFastHLine(46,slit+40,228,1);
 txt(c,54,slit<105?178:51,slit<105?"НИЖЕ: ГЛАЗА И РОТ":"ВЫШЕ: ГЛАЗА И РОГА");
 c.drawFastVLine(291,55,130,1);c.fillRect(287,55+lens*27,9,14,1);
 footer(c,"ВРАЩЕНИЕ: щель   A/B: к решению");
}
static void drawTable(GFXcanvas1&c,int selected,int sponge){
 header(c,"УГОЩЕНИЯ И УБОРКА");
 // Window and seated guests behind the serving counter.
 c.drawRect(204,32,102,60,1);MidnightArt::moon(c,269,58);c.drawLine(255,33,255,90,1);
 for(int i=0;i<3;i++){auto g=Midnight::guest(state,i);MidnightArt::alien(c,g,49+i*65,87,38,frame);}
 c.fillRect(0,113,320,72,1);c.fillRect(5,118,310,61,0);c.drawFastHLine(0,184,320,1);
 for(int i=0;i<state.stock;i++){int x=20+i*23;if(state.food==0){c.drawRoundRect(x,127,15,21,3,1);c.drawCircle(x+16,134,4,1);c.drawLine(x+4,122,x+7,117,1);}else if(state.food==1){c.fillCircle(x+7,138,9,1);for(int k=0;k<3;k++)c.fillCircle(x+3+k*3,135+k%2*5,1,0);}else{c.fillRoundRect(x,128,17,19,5,1);c.drawFastHLine(x+3,133,11,0);}}
 for(int i=0;i<(state.dirt+2)/3;i++){uint32_t z=Midnight::hash(i+state.seed);int x=10+z%296,y=151+(z>>10)%23;c.drawCircle(x,y,1+z%3,1);c.drawPixel(x+4,y+2,1);}
 if(selected==0){c.fillRoundRect(10+sponge*14,154,34,15,3,1);for(int i=0;i<5;i++)c.drawPixel(14+sponge*14+i*5,158+(i%2)*6,0);}
 char b[60];snprintf(b,sizeof(b),"ЕДА %d    ГРЯЗЬ %d%%    ГОСТЕЙ %d",state.stock,state.dirt,state.admitted);txt(c,13,189,b);
 const char*labels[]={"ТЕРЕТЬ","ДОБАВИТЬ","К ДВЕРИ"};for(int i=0;i<3;i++){c.fillRect(9+i*104,207,99,12,selected==i);txt(c,14+i*104,207,labels[i],1,selected==i?0:1);}
 footer(c,selected==0?"КРУТИ: тереть   A: сменить инструмент":"КРУТИ: пункт   A: действие   B: дверь");
}
static void drawFeedback(GFXcanvas1&c){
 header(c,"ЖУРНАЛ ПОСЕТИТЕЛЕЙ");auto g=Midnight::guest(state,state.visitor?state.visitor-1:0);
 MidnightArt::alien(c,g,73,116,85,frame);
 const char* msg[]={"ВЕРНО!","ОШИБКА ДОПУСКА","КОНЧИЛАСЬ ЕДА","ГОСТЬ УШЁЛ"};txt(c,135,53,msg[state.feedback]);
 txt(c,135,78,names[g.seed%12],2);
 txt(c,135,112,state.feedback==0?"Спасибо за заботу.":state.feedback==1?"Посмотри правило.":state.feedback==2?"Я очень голоден...":"Не смог дождаться.");
 txt(c,135,143,eligible(g,state.night)?"Подходит для встречи.":"Нужна другая встреча.");
 txt(c,18,191,speech[g.seed%6]);footer(c,"A: следующий посетитель");
}
static void drawReport(GFXcanvas1&c){
 header(c,"СМЕНА ЗАКРЫТА");txt(c,16,36,titles[state.night]);
 int stars=state.correct>=11?3:state.correct>=8?2:state.correct>=5?1:0;
 for(int i=0;i<3;i++){int x=94+i*66;for(int j=0;j<5;j++){float a=j*6.2831853f/5-1.5707963f,b=(j+2)*6.2831853f/5-1.5707963f;c.drawLine(x+int(cos(a)*21),83+int(sin(a)*21),x+int(cos(b)*21),83+int(sin(b)*21),1);}if(i<stars)c.fillCircle(x,83,7,1);}
 char b[70];snprintf(b,sizeof(b),"ВЕРНЫХ РЕШЕНИЙ: %d / 12",state.correct);txt(c,40,119,b);
 snprintf(b,sizeof(b),"ПОЛУЧИЛИ УГОЩЕНИЕ: %d",state.served);txt(c,40,140,b);
 snprintf(b,sizeof(b),"В КОПИЛКЕ ЦЕНТРА: %d",int(state.credits));txt(c,40,161,b);
 button(c,190,state.night==5?"ЗАВЕРШИТЬ НЕДЕЛЮ":"ГОТОВИТЬ СЛЕДУЮЩУЮ НОЧЬ",true);footer(c,"A: продолжить     B: сохранить и выйти");
}
static void drawUpgrades(GFXcanvas1&c,int selected){
 header(c,"МАСТЕРСКАЯ ЦЕНТРА");txt(c,16,36,"МАЛЕНЬКИЕ ВЕЩИ. БОЛЬШАЯ ЗАБОТА.");
 const char*labels[]={"СКАМЕЙКА / 8","БОЛЬШОЙ ПОДНОС / 12","ХОРОШАЯ ГУБКА / 16","НАЗАД"};
 for(int i=0;i<4;i++)button(c,64+i*31,(i<3&&(state.upgrades&(1<<i)))?"УЖЕ УСТАНОВЛЕНО":labels[i],selected==i);
 const char*desc[]={"Очередь ждёт на 10 секунд дольше.","На подносе помещается 12 порций.","Грязь исчезает вдвое быстрее.","Вернуться к подготовке."};txt(c,16,196,desc[selected]);footer(c,"A: купить    B: назад");
}
static void drawHelp(GFXcanvas1&c){
 header(c,"ПРАВИЛО ЭТОЙ НОЧИ");txt(c,17,39,titles[state.night]);txt(c,17,67,rules[state.night]);
 txt(c,17,103,"Крути щель: осмотри рога, глаза и рот.");txt(c,17,124,"Впусти подходящих. Остальным откажи.");txt(c,17,145,"Гости едят и оставляют крошки.");txt(c,17,166,"На столе: пополни еду, вытри грязь.");txt(c,17,187,"Полоска у двери - терпение очереди.");footer(c,"A/B: вернуться   Здесь время не идёт");
}
static void drawEnding(GFXcanvas1&c){
 header(c,"ВНЕЗЕМНОЕ СПАСИБО");txt(c,20,35,"ТЫ ДАЛ ИМ МЕСТО",2);txt(c,20,64,"БЫТЬ СОБОЙ.",2);
 for(int i=0;i<5;i++){auto g=Midnight::guest(state,i);MidnightArt::alien(c,g,35+i*62,142,40,frame);}
 txt(c,20,183,"Шесть ночей. Очень много разных лиц.");footer(c,"A: новая неделя    B: домой");
}
static void present(GFXcanvas1&c,GFXcanvas1&previous,uint16_t*strip,bool first){
 const uint8_t*src=c.getBuffer();uint8_t*old=previous.getBuffer();
 for(int y=0;y<240;y+=8){int left=40,right=-1;for(int row=0;row<8;row++)for(int col=0;col<40;col++)if(first||src[(y+row)*40+col]!=old[(y+row)*40+col]){if(col<left)left=col;if(col>right)right=col;}
  if(right<left)continue;int width=(right-left+1)*8;int at=0;
  for(int row=0;row<8;row++)for(int col=left;col<=right;col++){uint8_t b=src[(y+row)*40+col];for(int bit=128;bit;bit>>=1)strip[at++]=(b&bit)?0xe739:0x1082;}
  tft.drawRGBBitmap(left*8,y,strip,width,8);memcpy(old+y*40,src+y*40,320);
 }
}
}
static void midnightSave(){if(MidnightUI::loaded)MidnightUI::save();}
static void runMidnight(){
 using namespace Midnight;using namespace MidnightUI;
 load();GameCanvas1 c(320,240),previous(320,240);GameCanvas16 strip(320,8);
 if(!c.getBuffer()||!previous.getBuffer()||!strip.getBuffer()){tft.fillScreen(ILI9341_BLACK);tft.setCursor(12,100);tft.setTextSize(2);tft.print("Not enough memory");delay(1200);return;}
 activeGame=3;if(resumeMode==3)resumeMode=0;
 int selected=state.phase==Plan?3:0,lens=2,mode=0,sub=0,sponge=8;
 bool first=true,quit=false;uint32_t last=millis(),drawAt=last,feedbackAt=last;
 confirmClick();backClick();encDelta();
 while(!quit){
  delay(2);uint32_t now=millis();uint32_t elapsed=now-last;last=now;
  Phase before=state.phase;if(mode==0)Midnight::tick(state,now,elapsed);
  if(before!=state.phase){save();feedbackAt=now;gameTone(BUZZER,196,100);}
  int d=encDelta();bool a=confirmClick(),b=backClick();
  if(mode==3){if(d)sub=1-sub;if(b||(a&&sub==1)){mode=0;}else if(a){save();quit=true;}}
  else if(mode==2){if(d)sub=((sub+(d>0?1:3))%4);if(b){mode=0;selected=2;}else if(a){if(sub==3){mode=0;selected=2;}else {bool ok=upgrade(state,sub);save();gameTone(BUZZER,ok?880:160,90);}}}
  else if(mode==1){if(a||b)mode=0;}
  else if(state.phase==Plan){
   if(d)selected=(selected+(d>0?1:3))%4;
   if(b){mode=3;sub=1;}else if(a){if(selected==0){state.food=(state.food+1)%3;save();}else if(selected==1){state.poster=(state.poster+1)%3;save();}else if(selected==2){mode=2;sub=0;}else {start(state,state.food,state.poster);selected=0;save();gameTone(BUZZER,523,100);}}
  }else if(state.phase==Door){
   if(d)selected=(selected+(d>0?1:4))%5;
   if(b){mode=3;sub=1;}else if(a){if(selected==0){state.phase=Inspect;lens=2;gameTone(BUZZER,440,30);}else if(selected==1||selected==2){decide(state,selected==1);save();feedbackAt=now;gameTone(BUZZER,state.feedback==0?784:196,100);}else if(selected==3){state.phase=Table;selected=0;}else mode=1;}
  }else if(state.phase==Inspect){if(d){lens+=d>0?1:-1;if(lens<0)lens=0;if(lens>4)lens=4;gameTone(BUZZER,330+lens*55,15);}if(a||b){state.phase=Door;selected=1;}}
  else if(state.phase==Table){
   if(b){state.phase=Door;selected=0;save();}else if(a){if(selected==0)selected=1;else if(selected==1){restock(state);save();gameTone(BUZZER,660,60);selected=2;}else {state.phase=Door;selected=0;save();}}
   else if(d){if(selected==0){clean(state,d>0?d:-d);sponge=(sponge+(d>0?1:19))%20;gameTone(BUZZER,220+(sponge%5)*40,12);}else selected=(selected+(d>0?1:2))%3;}
  }else if(state.phase==Feedback){
   if((a&&now-feedbackAt>250)||now-feedbackAt>4500){if(state.visitor>=12){finish(state);}else state.phase=Door;selected=0;save();}
   else if(b){mode=3;sub=1;}
  }else if(state.phase==Report){if(a){nextNight(state);selected=3;save();}else if(b){save();quit=true;}}
  else if(state.phase==Ending){if(a){int campaign=state.campaign+1;state=State{};state.campaign=campaign%10000;state.seed=hash(91273+campaign);selected=3;save();}else if(b){save();quit=true;}}
  if(now-drawAt<65&&!first&&!a&&!b&&!d)continue;drawAt=now;frame++;
  c.fillScreen(0);
  if(mode==1)drawHelp(c);else if(mode==2)drawUpgrades(c,sub);
  else if(mode==3){header(c,"СОХРАНИТЬ И ВЫЙТИ?");txt(c,22,63,"Смена продолжится с этого места.");button(c,113,"ДА, В МЕНЮ ИГР",sub==0);button(c,147,"НЕТ, ПРОДОЛЖИТЬ",sub==1);footer(c,"A: выбрать   B: продолжить");}
  else switch(state.phase){case Plan:drawPlan(c,selected);break;case Door:drawDoor(c,selected);break;case Inspect:drawInspect(c,lens);break;case Table:drawTable(c,selected,sponge);break;case Feedback:drawFeedback(c);break;case Report:drawReport(c);break;case Ending:drawEnding(c);break;}
  if(!saveOk){c.fillRect(0,222,320,18,1);txt(c,8,225,"ОШИБКА СОХРАНЕНИЯ",1,0);}
  present(c,previous,strip.getBuffer(),first);first=false;
 }
 gameNoTone(BUZZER);activeGame=0;encDelta();confirmClick();backClick();
}
