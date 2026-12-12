#pragma once
#include "night_subtitle_font.h"
// Subtitles for the unusual guests: what the angry one shouts, what the accountant wants
// solved, what the courier asks of you, the inspector's line and the mime's silence; the
// photographer, the guest on rewind (backwards too) and the puppeteer with his sock. Picked
// from the visit's own clock, so the pause holds them and the camera does not matter.
namespace NightSubtitles {
using namespace Night;
// The next code point of a UTF-8 string.
static uint16_t next(const char*& s){
 const uint8_t a=uint8_t(*s++);
 if(a<0x80)return a;
 if((a&0xe0)==0xc0){const uint8_t b=uint8_t(*s++)&0x3f;return uint16_t(((a&0x1f)<<6)|b);}
 const uint8_t b=uint8_t(*s++)&0x3f,c=uint8_t(*s++)&0x3f;
 return uint16_t(((a&0x0f)<<12)|(b<<6)|c);
}
static const NightSubtitleFont::Glyph* glyph(uint16_t code){
 for(const auto& g:NightSubtitleFont::glyphs)if(g.code==code)return &g;
 return nullptr;
}
static int width(const char* s,const char* end=nullptr){
 int w=0;
 while(*s&&(!end||s<end)){const auto* g=glyph(next(s));w+=g?g->width+1:4;}
 return w>0?w-1:0;
}
static void text(GFXcanvas1& c,int x,int y,const char* s,const char* end,bool white){
 while(*s&&s<end){
  const auto* g=glyph(next(s));
  if(!g){x+=4;continue;}
  for(int row=0;row<NightSubtitleFont::height;++row){
   const uint16_t bits=pgm_read_word(&NightSubtitleFont::rows[g->at+row]);
   for(int col=0;col<g->width;++col)if(bits&(1u<<col))c.drawPixel(x+col,y+row,white);
  }
  x+=g->width+1;
 }
}
// The line for this moment, or nothing.
static const char* line(const Visit& v){
 const bool open=v.shutter>0;
 const uint32_t seen=v.inspected?v.age-v.seenAt:0;
 if(v.angry){
  static const char* const first[3]={"Эй! Открывай, я жрать хочу!","Ты мне окно закрыл?! Совсем страх потерял?",
                                     "Последний раз по-хорошему прошу!"};
  static const char* const again[3]={"Чё уставился? Пускай давай!","Я тебе сейчас дверь вынесу!",
                                     "Ну всё, ты меня достал!"};
  const int t=v.angryTry<2?v.angryTry:2;
  if(v.phase==Refused)return "Ах ты ж!..";
  if(!open||!v.inspected)return nullptr;
  const uint32_t k=seen%7000;
  return seen<2800?first[t]:k>=3500&&k<6000?again[t]:nullptr;
 }
 if(v.accountant()){
  if(v.answered)return v.answerOk?"Верно! Благодарю.":"Неверно! Ну и обслуживание…";
  if(v.phase!=Door||!open||!v.inspected)return nullptr;
  return "Помоги посчитать, а? Сколько будет?";
 }
 switch(v.special){
  case Courier:
   if(v.phase==Refused)return "А посылку-то куда?..";
   if(!open||!v.inspected)return nullptr;
   return seen<1100?"Доставка! Посылка на ваше имя.":seen<4200?"Оставьте её у себя, пожалуйста! Она смирная.":nullptr;
  case Inspector:
   if(v.phase==Refused)return "Я буду жаловаться!";
   if(!open||!v.inspected)return nullptr;
   return seen<260?nullptr:seen<1600?"Санитарная проверка! Вот пропуск.":
          seen<4200?"Э-э… это не та сторона. Так пустите?":nullptr;
  case Mime:
   return open&&v.inspected&&seen<2500?"( молчит )":nullptr;
  case Photographer:
   if(v.phase==Refused)return "Эх, такой кадр пропадает…";
   if(!open)return nullptr;
   if(!v.flashed)return v.inspected?"Улыбочку! Откройте пошире!":nullptr;
   return v.age-v.flashAt<460?nullptr:v.age-v.flashAt<4200?"Вот, это вы. Красавец! Можно войти?":nullptr;
  case Rewind:
   // His words run backwards with him.
   if(v.phase==Refused)return "Ладно, перемотаю и зайду ещё раз.";
   if(!open||!v.inspected)return nullptr;
   return seen<2200?"Добрый вечер! Можно к вам?":seen<3800?nullptr:seen<6000?"?мав к онжоМ !речев йырбоД":
          seen<9000?"Добрый вечер! Можно к вам?":nullptr;
  case Puppeteer:
   if(v.phase==Refused)return "Мы обиделись. Оба.";
   if(!open)return nullptr;
   if(!v.revealed)return v.inspected&&seen<3500?"Р-р-р! Пускай нас, а то укушу!":nullptr;
   return v.age-v.revealAt<200?nullptr:v.age-v.revealAt<870?"( шёпотом ) Тише ты, нас заметили…":
          v.age-v.revealAt<3500?"— Сам ты тише!":nullptr;
  default:return nullptr;
 }
}
// A dark plate across the top of the view, one or two centred lines in white.
static void draw(GFXcanvas1& c,const Visit& v){
 if(v.phase!=Door&&v.phase!=Refused)return;
 const char* s=line(v);
 if(!s)return;
 constexpr int maxWidth=296,lineStep=NightSubtitleFont::height+1;
 const char* end=s+strlen(s);
 const char* split=end;
 if(width(s)>maxWidth){
  // Break at the last space that keeps the first line within the plate.
  for(const char* p=s;*p;++p)if(*p==' '&&width(s,p)<=maxWidth)split=p;
 }
 const int lines=split==end?1:2;
 const int w=max(width(s,split),lines==2?width(split+1,end):0);
 const int h=lines*lineStep+5,x=160-w/2,y=4;
 c.fillRoundRect(x-7,y,w+14,h,4,0);
 c.drawRoundRect(x-7,y,w+14,h,4,1);
 text(c,160-width(s,split)/2,y+3,s,split,true);
 if(lines==2)text(c,160-width(split+1,end)/2,y+3+lineStep,split+1,end,true);
}
}
