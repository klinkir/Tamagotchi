#include "flappy_art.h"
#include "flappy_motion.h"
#include "flappy_scene.h"

static const uint8_t* catoBackground(bool title){
#ifdef REAL_P4
 static uint8_t* cache[2]={};static bool tried[2]={};int i=title?1:0;
 const uint8_t* source=title?CatoScene::title:CatoScene::backdrop;
 if(!tried[i]){tried[i]=true;cache[i]=(uint8_t*)Resources::load(title?"/tamagotchi/cato_title.tgr":"/tamagotchi/cato_backdrop.tgr",source,9600);}
 return cache[i]?cache[i]:source;
#else
 return title?CatoScene::title:CatoScene::backdrop;
#endif
}
static const FlappyArt::Sprite& catoFrame(int pose){
#ifdef REAL_P4
 static FlappyArt::Sprite frames[64];static bool tried=false;static uint8_t* cache=nullptr;
 if(!tried){tried=true;constexpr size_t one=sizeof(CatoMotion::bits0);uint8_t* source=(uint8_t*)heap_caps_malloc(one*128,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
  if(source){for(int i=0;i<64;i++){memcpy(source+2*i*one,CatoMotion::frames[i].bits,one);memcpy(source+(2*i+1)*one,CatoMotion::frames[i].mask,one);}
   cache=(uint8_t*)Resources::load("/tamagotchi/cato_motion.tgr",source,one*128);free(source);
   if(cache)for(int i=0;i<64;i++){frames[i]=CatoMotion::frames[i];frames[i].bits=cache+2*i*one;frames[i].mask=cache+(2*i+1)*one;}
  }
 }
 if(cache)return frames[pose];
#endif
 return CatoMotion::frames[pose];
}

// Render to a monochrome canvas so the entire scene fits in 9,600 bytes.
static void catoSprite(GFXcanvas1 &c,const FlappyArt::Sprite &s,int x,int y,bool flip=false){
  const int stride=(s.w+7)/8;
  // Align source and destination bytes once per sprite. The last source
  // byte's padding is transparent in the generated mask.
  const int shift=((x%8)+8)%8;
  const int origin=(x-shift)/8;
  const int begin=max(0,-origin-(shift!=0));
  const int end=min(stride,40-origin);
  for(int row=max(0,-y);row<min(s.h,240-y);++row){
    const int offset=(flip?s.h-1-row:row)*stride;
    uint8_t* dst=c.getBuffer()+(y+row)*40;
    for(int col=begin;col<end;++col){
      const int dest=origin+col;
      const uint8_t mask=s.mask[offset+col];
      const uint8_t ink=s.bits[offset+col]&mask;
      if(dest>=0)dst[dest]=(dst[dest]&~(mask>>shift))|(ink>>shift);
      if(shift && dest+1<40)
        dst[dest+1]=(dst[dest+1]&~(mask<<(8-shift)))|(ink<<(8-shift));
    }
  }
}

// A band may contain the cat on the left and a pipe on the right.
 // Keep separated changed spans in separate LCD windows.
static void catoPresent(const uint8_t* scene,uint8_t* previous,
                        uint16_t* strip,bool first){
  constexpr uint16_t light=0xc616, dark=0x2944;
  for(int y=0;y<240;y+=8){
    const uint8_t* band=scene+y*40;
    uint8_t* last=previous+y*40;
    if(!first && memcmp(band,last,320)==0)continue;
    uint8_t changed[40]={};
    if(first)memset(changed,1,sizeof(changed));
    else for(int row=0;row<8;++row)
      for(int col=0;col<40;++col)
        changed[col]|=band[row*40+col]^last[row*40+col];
    for(int left=0;left<40;){
      if(!changed[left]){++left;continue;}
      int end=left+1;
      while(end<40 && (changed[end] || (end+1<40 && changed[end+1])))++end;
      uint16_t* out=strip;
      for(int row=0;row<8;++row)
        for(int col=left;col<end;++col){
          const uint8_t bits=band[row*40+col];
          for(int bit=128;bit;bit>>=1)*out++=(bits&bit)?light:dark;
        }
      int width=(end-left)*8;
#if defined(ARDUINO_ARCH_ESP32) && !defined(REAL_P4)
      tft.startWrite();
      tft.setAddrWindow(left*8,y,width,8);
      tft.writePixels(strip,width*8);
      tft.endWrite();
#else
      tft.drawRGBBitmap(left*8,y,strip,width,8);
#endif
      left=end;
    }
    memcpy(last,band,320);
  }
}
// Capture presses even while the LCD transfer blocks the game loop.
#if defined(ARDUINO_ARCH_ESP32) && !defined(REAL_P4)
static portMUX_TYPE catoInputMux=portMUX_INITIALIZER_UNLOCKED;
static volatile bool catoPressPending=false;
static volatile unsigned long catoPressAt=0;
static void IRAM_ATTR catoButtonInterrupt(){
  const unsigned long now=millis();
  portENTER_CRITICAL_ISR(&catoInputMux);
  if(now-catoPressAt>=20){
    catoPressAt=now;
    catoPressPending=true;
  }
  portEXIT_CRITICAL_ISR(&catoInputMux);
}
#endif
static void runFlappyCato(){
  using namespace FlappyArt;
  activeGame=2;
  GameCanvas1 c(320,240);
  GameCanvas1 previous(320,240);
  GameCanvas16 strip(320,8);
  if(!c.getBuffer() || !previous.getBuffer() || !strip.getBuffer()){activeGame=0;return;}
  const Sprite* pipes[]={&Pipe1,&Pipe2,&Pipe3};
  Preferences saves;saves.begin("flappy",false);
  int best=saves.getUInt("best",0), score=0, kind=0, gap=112;
  float y=135, speed=0, pipeX=320;
  unsigned long jumpAt=0;
  bool buttonWas=digitalRead(BTN3)==LOW;
  unsigned long lastButton=millis()-20;
#if defined(ARDUINO_ARCH_ESP32) && !defined(REAL_P4)
  portENTER_CRITICAL(&catoInputMux);
  catoPressPending=false;
  catoPressAt=lastButton;
  portEXIT_CRITICAL(&catoInputMux);
  attachInterrupt(digitalPinToInterrupt(BTN3),catoButtonInterrupt,FALLING);
#endif
  gameNoTone(BUZZER);
  enum Phase{Ready,Flying,Over};Phase phase=Ready;
  if(resumeMode==2){y=catoCheckpoint.y;speed=catoCheckpoint.speed;pipeX=catoCheckpoint.pipeX;phase=Phase(catoCheckpoint.phase);score=catoCheckpoint.score;kind=catoCheckpoint.kind;gap=catoCheckpoint.gap;best=max(best,int(catoCheckpoint.best));jumpAt=millis()-catoCheckpoint.jumpAge;resumeMode=0;}
  int lastPhase=-1;
  encDelta();confirmClick();backClick();
  unsigned long last=millis(),frame=0;
  for(;;){
    delay(1);
    unsigned long now=millis();
    if(gamesMenuRequested||backClick())break;
    bool click=false;
#if defined(ARDUINO_ARCH_ESP32) && !defined(REAL_P4)
    portENTER_CRITICAL(&catoInputMux);
    click=catoPressPending;
    catoPressPending=false;
    portEXIT_CRITICAL(&catoInputMux);
#else
#ifdef REAL_P4
    click=confirmClick();
#else
    bool pressed=digitalRead(BTN3)==LOW;
    click=pressed && !buttonWas && now-lastButton>=20;
    if(click)lastButton=now;
    buttonWas=pressed;
#endif
#endif
    // A captured press starts the next update immediately.
    if(now-last<32 && !click)continue;
    float dt=min(0.06f,(now-last)*0.001f);last=now;++frame;
    encDelta();
    if(phase==Over && click){
      phase=Ready;y=135;speed=0;score=0;pipeX=320;gap=112;kind=0;click=false;
    }
    if(phase!=Over && click){
      phase=Flying;speed=-146;jumpAt=now;
    }
    if(phase==Flying){
      speed+=385*dt;y+=speed*dt;
      float previous=pipeX;pipeX-=92*dt;
      if(pipeX< -pipes[kind]->w){pipeX=320;gap=random(63,177);kind=random(3);}
      bool hitPipe=pipeX<126 && pipeX+pipes[kind]->w>99 && (y+5<gap-38 || y+21>gap+38);
      if(hitPipe || y<0 || y+24>=240){
        phase=Over;
        if(score>best){best=score;saves.putUInt("best",best);}
      }else if(previous+pipes[kind]->w>=99 && pipeX+pipes[kind]->w<99){++score;}
    }
    catoCheckpoint={y,speed,pipeX,int(phase),score,kind,gap,best,uint32_t(now-jumpAt)};
    if(phase!=Flying && phase==lastPhase)continue;
    lastPhase=phase;
    memcpy(c.getBuffer(),catoBackground(phase==Ready),9600);
    if(phase!=Ready){
      catoSprite(c,*pipes[kind],pipeX,gap-38-pipes[kind]->h,true);
      catoSprite(c,*pipes[kind],pipeX,gap+38);
      const unsigned long jumpElapsed=now-jumpAt;
      const int pose=phase==Over ? 0 : jumpElapsed<480 ? min(63,(int)(jumpElapsed*64/480)) : 0;
      catoSprite(c,catoFrame(pose),92,roundf(y));
      c.setTextSize(2);c.setTextColor(0,1);c.setCursor(6,6);c.print(score);
      if(phase==Over){
        c.setCursor(96,75);c.print("GAME OVER");
        c.setCursor(92,102);c.print("BEST ");c.print(best);
        c.setCursor(66,165);c.print("A: RETRY");
      }
    }
    catoPresent(c.getBuffer(),previous.getBuffer(),strip.getBuffer(),frame==1);
  }
#if defined(ARDUINO_ARCH_ESP32) && !defined(REAL_P4)
  detachInterrupt(digitalPinToInterrupt(BTN3));
#endif
  gameNoTone(BUZZER);saves.end();encDelta();activeGame=0;
}
