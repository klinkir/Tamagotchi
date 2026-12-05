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
  // paused: B mid-flight. landed: the crashed cat reached the floor and GAME OVER shows.
  bool paused=false,landed=false,newBest=false;
  unsigned long overAt=0;
  if(resumeMode==2){y=catoCheckpoint.y;speed=catoCheckpoint.speed;pipeX=catoCheckpoint.pipeX;phase=Phase(catoCheckpoint.phase);score=catoCheckpoint.score;kind=catoCheckpoint.kind;gap=catoCheckpoint.gap;best=max(best,int(catoCheckpoint.best));jumpAt=millis()-catoCheckpoint.jumpAge;resumeMode=0;
    // Waking up mid-flight would drop the cat straight into a pipe: wait for A instead.
    paused=phase==Flying;landed=phase==Over;}
  int lastPhase=-1;
  bool redraw=true;
  // Pipes speed up and the opening narrows a little as the score grows.
  auto halfGap=[&]{return 38-min(8,score/5);};
  int pipeHalf=halfGap();  // Fixed per pipe, so an opening never changes on screen.
  auto render=[&](unsigned long now){
    memcpy(c.getBuffer(),catoBackground(phase==Ready),9600);
    if(phase==Ready)return;
    const int half=pipeHalf;
    catoSprite(c,*pipes[kind],pipeX,gap-half-pipes[kind]->h,true);
    catoSprite(c,*pipes[kind],pipeX,gap+half);
    const unsigned long jumpElapsed=now-jumpAt;
    const int pose=phase==Over ? 0 : jumpElapsed<480 ? min(63,(int)(jumpElapsed*64/480)) : 0;
    // A crashed cat falls upside down.
    catoSprite(c,catoFrame(pose),92,roundf(y),phase==Over);
    c.setTextSize(2);c.setTextColor(0,1);c.setCursor(6,6);c.print(score);
    if(phase==Over && landed){
      c.setCursor(96,75);c.print("GAME OVER");
      c.setCursor(92,102);
      if(newBest)c.print("NEW BEST!");
      else{c.print("BEST ");c.print(best);}
      c.setCursor(66,165);c.print("A: RETRY");
    }
  };
  encDelta();confirmClick();backClick();
  unsigned long last=millis(),frame=0,pausedAt=millis();
  for(;;){
    delay(1);
    unsigned long now=millis();
    if(gamesMenuRequested)break;
    if(backClick()){
      if(phase!=Flying||paused)break;
      paused=true;pausedAt=now;redraw=true;gameNoTone(BUZZER);
    }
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
    if(paused){
      if(!click){
        if(redraw){
          redraw=false;
          render(pausedAt);
          c.setCursor(124,90);c.print("PAUSED");
          c.setCursor(64,150);c.print("A: GO   B: LEAVE");
          catoPresent(c.getBuffer(),previous.getBuffer(),strip.getBuffer(),frame==0);
        }
        continue;
      }
      // A continues the flight from where it stopped, without a flap.
      paused=false;click=false;jumpAt+=now-pausedAt;last=now;
    }
    // A captured press starts the next update immediately.
    if(now-last<32 && !click && !redraw)continue;
    float dt=min(0.06f,(now-last)*0.001f);last=now;++frame;
    encDelta();
    // The crashed cat falls first; a press only restarts once GAME OVER has been shown a moment.
    if(phase==Over && click){
      if(landed && now-overAt>=500){
        phase=Ready;y=135;speed=0;score=0;pipeX=320;gap=112;kind=0;landed=newBest=false;pipeHalf=halfGap();
      }
      click=false;
    }
    if(phase!=Over && click){
      phase=Flying;speed=-146;jumpAt=now;
      gameTone(BUZZER,740,18);
    }
    const float pipeSpeed=92+min(score,30)*1.5f;
    const int half=pipeHalf;
    if(phase==Flying){
      speed+=385*dt;y+=speed*dt;
      float before=pipeX;pipeX-=pipeSpeed*dt;
      if(pipeX< -pipes[kind]->w){
        pipeX=320;kind=random(3);pipeHalf=halfGap();
        // The next opening is never more than ~70 px from the last one, so it is always reachable.
        gap=constrain(gap+int(random(-70,71)),63,176);
      }
      bool hitPipe=pipeX<126 && pipeX+pipes[kind]->w>99 && (y+5<gap-half || y+21>gap+half);
      if(hitPipe || y<0 || y+24>=240){
        phase=Over;overAt=now;landed=false;
        speed=max(speed,0.0f);
        if(score>best){best=score;newBest=true;saves.putUInt("best",best);}
        gameTone(BUZZER,180,220);
      }else if(before+pipes[kind]->w>=99 && pipeX+pipes[kind]->w<99){
        ++score;
        gameTone(BUZZER,1320,30);
      }
    }else if(phase==Over && !landed){
      speed+=520*dt;y=min(216.0f,y+speed*dt);
      if(y>=216 || now-overAt>=900){landed=true;overAt=now;}
    }
    catoCheckpoint={y,speed,pipeX,int(phase),score,kind,gap,best,uint32_t(now-jumpAt)};
    const bool animating=phase==Flying || (phase==Over && !landed);
    if(!animating && phase==lastPhase && !redraw)continue;
    lastPhase=phase;redraw=false;
    render(now);
    catoPresent(c.getBuffer(),previous.getBuffer(),strip.getBuffer(),frame==1);
  }
#if defined(ARDUINO_ARCH_ESP32) && !defined(REAL_P4)
  detachInterrupt(digitalPinToInterrupt(BTN3));
#endif
  gameNoTone(BUZZER);saves.end();encDelta();activeGame=0;
}
