#pragma once
#include "night_album_art.h"
// Night Visitors: the archive room. Left twice at the window turns the doorkeeper to the room
// behind him, where a photo of every regular hangs on the wall, five rows of five. A guest's
// photo is only there once he has been seen at the window; until then the frame is empty.
// The pad picks a frame; A on a photo moves the view up to it, the little lamp over it comes on,
// and his description is written large on the left. B steps back from the photo, and from the
// wall back to the window. The guest at the window waits meanwhile.
// The photos are the real guests, so an evil double gives himself away by what his photo lacks.
namespace NightAlbum {
using NightWindow::dither;
constexpr int columns=5,rows=5;
constexpr int thumb=24;                   // A photo on the wall.
constexpr int cellW=56,cellH=38,gridL=20,gridT=32;
constexpr int bigL=184,bigT=46,bigSize=112;
constexpr uint32_t zoomMs=420;

struct Note{const char* name;const char* text;};
static constexpr Note notes[25]={
 {"Груша","Три глаза, и все косят врозь. Вежливый, приходит одним из первых."},
 {"Лапша","Голова из складок, глаза на коротких стебельках. Смеётся беззубым ртом."},
 {"Ёжик","Один большой сонный глаз и шишечки на макушке. Вечно не выспался."},
 {"Опёнок","Грибная шляпка, глазки с прищуром. Пахнет сырым лесом."},
 {"Усач","Два глаза один над другим, на голове усики. Ходит в пиджаке и галстуке."},
 {"Нюхач","Нос-хобот и тяжёлые веки. Обнюхивает всё на столе."},
 {"Пилот","Похож на человека в скафандре. Улыбается чуть шире, чем надо."},
 {"Болт","Железная голова на заклёпках. Говорит ровно и без пауз."},
 {"Зайка","Белый, мягкий, светится в темноте. Очень тихий."},
 {"Глядун","Глаза на длинных стебельках, рот до ушей."},
 {"Булыжник","Голова из камней, мохнатые брови. Ест медленно и долго."},
 {"Банка","Живёт в банке с водой. Пускает пузыри, когда говорит."},
 {"Двойня","Две головы на одной шее, у каждой усики. Всё время спорят."},
 {"Ушан","Огромные уши-лопухи. Слышит, о чём вы думаете."},
 {"Мухомор","Пятнистая шляпа, бахрома вместо рук. Лучше не трогать."},
 {"Лохмач","Весь в шерсти, видны только нос и глаза."},
 {"Улитка","Глаза на рожках, домик на спине. Никуда не торопится."},
 {"Капля","Голова-капля, а глаза внизу, у самого подбородка."},
 {"Тающий","Лицо стекает, как свечной воск. Всё время утирается."},
 {"Капюшон","Под капюшоном только рот, а во рту глаз."},
 {"Блюдце","Плоская голова-тарелка на тонкой шее. Ходит осторожно."},
 {"Пустой","Пустой скафандр, машет рукой. Внутри никого."},
 {"Старик","Седой и усталый. На плече сидит его маленькая копия."},
 {"Кристалл","Голова из граней, глаз посередине. Тихо звенит."},
 {"Пятнистый","Длинный нос, весь в пятнах, хвост обмотан вокруг шеи."},
};

// A portrait drawn flat into a square, each screen pixel the majority of the picture pixels
// under it; outside the figure the photo's dark background.
static void photo(GFXcanvas1& c,int id,int l,int t,int size){
 const auto& art=NightArt::visitors[id].portrait;
 const uint8_t* mask=NightFace::tableMasks[id];
 const int stride=(art.w+7)/8;
 const int side=max(art.w,art.h);
 const int ox=(side-art.w)/2,oy=side-art.h;     // Square it up, figure at the bottom.
 for(int y=0;y<size;++y)for(int x=0;x<size;++x){
  const int x0=x*side/size-ox,x1=(x+1)*side/size-ox,y0=y*side/size-oy,y1=(y+1)*side/size-oy;
  int lit=0,all=0;
  for(int sy=y0;sy<max(y0+1,y1);++sy)for(int sx=x0;sx<max(x0+1,x1);++sx){
   ++all;
   if(sx<0||sy<0||sx>=art.w||sy>=art.h)continue;
   if(mask&&!NightUI::pixelBit(mask,stride,sx,sy))continue;
   lit+=NightUI::pixelBit(art.bits,stride,sx,sy);
  }
  c.drawPixel(l+x,t+y,lit*2>all||(lit*2==all&&dither(l+x,t+y,8)));
 }
}

// The wall's photos are small and many: worked out once.
static uint8_t thumbs[25][thumb][(thumb+7)/8];
static bool thumbsReady=false;
static void makeThumbs(){
 if(thumbsReady)return;
 GFXcanvas1 tmp(thumb,thumb);
 for(int id=0;id<25;++id){
  tmp.fillScreen(0);photo(tmp,id,0,0,thumb);
  for(int y=0;y<thumb;++y)for(int x=0;x<thumb;++x){
   uint8_t& b=thumbs[id][y][x/8];
   if(tmp.getPixel(x,y))b|=128>>(x&7);else b&=~(128>>(x&7));
  }
 }
 thumbsReady=true;
}
// A small photo, scaled from the stored thumbnail to any size (while the view moves in).
static void scaledThumb(GFXcanvas1& c,int id,int l,int t,int size){
 for(int y=0;y<size;++y)for(int x=0;x<size;++x){
  const int sx=x*thumb/size,sy=y*thumb/size;
  c.drawPixel(l+x,t+y,(thumbs[id][sy][sx/8]&(128>>(sx&7)))!=0);
 }
}

// Text in the subtitles' font, scale times as large.
static void big(GFXcanvas1& c,int x,int y,const char* s,int scale,bool white){
 while(*s){
  const auto* g=NightSubtitles::glyph(NightSubtitles::next(s));
  if(!g){x+=4*scale;continue;}
  for(int row=0;row<NightSubtitleFont::height;++row){
   const uint16_t bits=pgm_read_word(&NightSubtitleFont::rows[g->at+row]);
   for(int col=0;col<g->width;++col)if(bits&(1u<<col))c.fillRect(x+col*scale,y+row*scale,scale,scale,white);
  }
  x+=(g->width+1)*scale;
 }
}
// Words wrapped to a width, one line under another. Returns the y under the last line.
static int wrapped(GFXcanvas1& c,int x,int y,int width,const char* s,int lineStep){
 while(*s){
  const char* end=s;const char* fit=nullptr;
  while(true){
   const char* word=end;
   while(*word==' ')++word;
   const char* after=word;
   while(*after&&*after!=' ')++after;
   if(NightSubtitles::width(s,after)>width&&fit)break;
   fit=after;end=after;
   if(!*after)break;
  }
  NightSubtitles::text(c,x,y,s,fit,false);
  y+=lineStep;s=fit;
  while(*s==' ')++s;
 }
 return y;
}

// What to press, small, along the bottom.
static void hint(GFXcanvas1& c,const char* s){
 const int w=NightSubtitles::width(s);
 c.fillRect(2,223,w+8,16,1);c.drawRect(2,223,w+8,16,0);
 NightSubtitles::text(c,6,224,s,s+strlen(s),false);
}

static bool wallPixel(int x,int y){
 return pgm_read_byte(&NightAlbumArt::wall[y*(NightAlbumArt::width/8)+x/8])&(128>>(x&7));
}
// The wall from ChatGPT; once the view moves in, the prints fade off it and only the lamp at the
// top and the lit wall stay.
static void wall(GFXcanvas1& c,bool bare){
 for(int y=0;y<240;++y)for(int x=0;x<320;++x){
  if(!bare||y<34){c.drawPixel(x,y,wallPixel(x,y));continue;}
  const float dx=(x-160)/175.0f,dy=(y-90)/150.0f,r=dx*dx+dy*dy;
  c.drawPixel(x,y,!dither(x,y,int(max(0.0f,(r-.75f)*14))));
 }
}
// The square a guest's photo takes in a print's picture area.
static void square(int k,int& l,int& t,int& size){
 const auto& h=NightAlbumArt::holes[k];
 size=min(h.w,h.h);l=h.l+(h.w-size)/2;t=h.t+(h.h-size)/2;
}
// A print up close: thick white border, wider at the bottom, a thin outline, a dotted shadow and
// a strip of tape over the top edge.
static void print(GFXcanvas1& c,int l,int t,int size,float z){
 const int side=int(2+6*z),bottom=int(4+18*z),shadow=int(1+3*z);
 const int pl=l-side,pt=t-side,pw=size+2*side,ph=size+side+bottom;
 for(int y=pt+shadow;y<pt+ph+shadow;++y)for(int x=pl+shadow;x<pl+pw+shadow;++x)
  if(((x+y)&1)==0)c.drawPixel(x,y,0);
 c.fillRect(pl,pt,pw,ph,1);c.drawRect(pl,pt,pw,ph,0);
 c.fillRect(l,t,size,size,0);
 const int tw=int(8+14*z),th=int(3+4*z),tx=l+size/2-tw/2,ty=pt-th/2;
 for(int y=ty;y<ty+th;++y)for(int x=tx;x<tx+tw;++x)c.drawPixel(x,y,dither(x,y,11));
 c.drawRect(tx,ty,tw,th,0);
}

// pick: the print chosen; zoom: 0 the whole wall, 1 right up at the picked photo; t: ms.
static void draw(GFXcanvas1& c,const Night::Visit& v,int pick,float zoom,uint32_t t){
 makeThumbs();
 const float z=zoom*zoom*(3-2*zoom);
 wall(c,z>.5f);
 if(z<=.5f){
  for(int k=0;k<25;++k){
   if(z>0&&k==pick)continue;
   int l,top,size;square(k,l,top,size);
   const auto& h=NightAlbumArt::holes[k];
   if(v.met&(1u<<k)){
    // Only inside the print's black picture area, which can sit a little crooked.
    for(int y=0;y<size;++y)for(int x=0;x<size;++x){
     if(wallPixel(l+x,top+y))continue;
     const int sx=x*thumb/size,sy=y*thumb/size;
     c.drawPixel(l+x,top+y,(thumbs[k][sy][sx/8]&(128>>(sx&7)))!=0);
    }
   }else big(c,h.l+h.w/2-3,h.t+h.h/2-7,"?",1,true);   // Nobody's photo yet.
  }
 }
 if(z==0){
  const auto& h=NightAlbumArt::holes[pick];
  const bool on=(t/300)&1;
  c.drawRect(h.l-7,h.t-7,h.w+14,h.h+19,on);
  c.drawRect(h.l-8,h.t-8,h.w+16,h.h+21,!on);
  hint(c,"A - фото    B - к окну");
 }
 if(z>0){
  // The view moves up to the picked print: it grows from its place on the wall to the right
  // half of the screen; the guest's name and description are written beside it.
  int x0,y0,s0;square(pick,x0,y0,s0);
  const int size=int(s0+(bigSize-s0)*z);
  const int l=int(x0+(bigL-x0)*z),top=int(y0+(bigT-y0)*z);
  print(c,l,top,size,z);
  if(z<1)scaledThumb(c,pick,l,top,size);else photo(c,pick,l,top,size);
  if(z>=1){
   const Note& n=notes[pick];
   big(c,10,bigT-2,n.name,2,false);
   wrapped(c,10,bigT+32,158,n.text,15);
   char label[8];snprintf(label,sizeof label,"No %d",pick+1);
   NightSubtitles::text(c,l+size/2-NightSubtitles::width(label)/2,top+size+5,label,label+strlen(label),false);
   hint(c,"B - назад");
  }
 }
}
}
