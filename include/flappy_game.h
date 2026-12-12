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
// The cat, turned by `angle` (radians, positive = nose down) around its middle and
// ringed by two dark lines, so it reads on the busy dithered backdrop.
// (x, y) is where the upright sprite's top-left corner would be.
static void catoDrawCat(GFXcanvas1 &c,const FlappyArt::Sprite &s,int x,int y,float angle,bool flip){
  constexpr int B=64,H=60;
  static uint8_t m[H][B];  // 0 empty, 1 dark ink, 2 light ink, 3 inner dark ring
  const float cx=s.w*0.5f,cy=s.h*0.5f,ca=cosf(angle),sa=sinf(angle);
  const int ox=x+int(cx)-B/2,oy=y+int(cy)-H/2;
  const int stride=(s.w+7)/8;
  for(int j=0;j<H;++j)for(int i=0;i<B;++i){
    const float dx=i-B/2+0.5f,dy=j-H/2+0.5f;
    const int u=int(floorf(ca*dx+sa*dy+cx)),v0=int(floorf(-sa*dx+ca*dy+cy));
    m[j][i]=0;
    if(u<0||v0<0||u>=s.w||v0>=s.h)continue;
    const int v=flip?s.h-1-v0:v0;
    const int o=v*stride+u/8;const uint8_t bit=0x80>>(u&7);
    if(!(s.mask[o]&bit))continue;
    m[j][i]=(s.bits[o]&bit)?2:1;
  }
  auto touches=[&](int i,int j,int ring){
    for(int b=-1;b<=1;++b)for(int a=-1;a<=1;++a){
      const int ii=i+a,jj=j+b;
      if(ii<0||jj<0||ii>=B||jj>=H)continue;
      const uint8_t v=m[jj][ii];
      if(ring==1? (v==1||v==2) : v!=0)return true;
    }
    return false;
  };
  // Two dark rings: the dithered backdrop never touches the cat's own light lines.
  for(int j=0;j<H;++j)for(int i=0;i<B;++i)if(!m[j][i]&&touches(i,j,1))m[j][i]=3;
  for(int j=0;j<H;++j)for(int i=0;i<B;++i){
    const uint8_t v=m[j][i];
    if(!v){if(touches(i,j,2))c.drawPixel(ox+i,oy+j,0);continue;}
    c.drawPixel(ox+i,oy+j,v==2?1:0);
  }
}
// Light text with a dark rim, centred on cx.
static void catoText(GFXcanvas1 &c,const char* s,int cx,int y,int size){
  const int w=int(strlen(s))*6*size-size,x=cx-w/2,r=size>=3?2:1;
  c.setTextSize(size);c.setTextWrap(false);c.setTextColor(0);
  for(int b=-r;b<=r;++b)for(int a=-r;a<=r;++a)if(a||b){c.setCursor(x+a,y+b);c.print(s);}
  c.setTextColor(1);c.setCursor(x,y);c.print(s);
}
static void catoStar(GFXcanvas1 &c,int cx,int cy,float r,uint16_t color){
  float ox[5],oy[5],ix[5],iy[5];
  for(int k=0;k<5;++k){
    const float a=-1.5708f+k*1.2566f,b=a+0.6283f;
    ox[k]=cx+r*cosf(a);oy[k]=cy+r*sinf(a);ix[k]=cx+0.42f*r*cosf(b);iy[k]=cy+0.42f*r*sinf(b);
  }
  for(int k=0;k<5;++k){
    const int p=(k+4)%5;
    c.fillTriangle(cx,cy,ox[k],oy[k],ix[k],iy[k],color);
    c.fillTriangle(cx,cy,ox[k],oy[k],ix[p],iy[p],color);
  }
}
// Medal for a run: 0 none, 1 bronze (ring), 2 silver (disc), 3 gold (disc with rays).
static int catoMedal(int score){return score>=40?3:score>=20?2:score>=10?1:0;}
static void catoDrawMedal(GFXcanvas1 &c,int cx,int cy,int tier){
  if(!tier){
    for(int a=0;a<360;a+=20){const float r=a*0.01745f;c.fillRect(cx+int(15*cosf(r)),cy+int(15*sinf(r)),2,2,1);}
    return;
  }
  if(tier==3)for(int k=0;k<8;++k){
    const float a=k*0.7854f+0.39f;
    c.drawLine(cx+int(19*cosf(a)),cy+int(19*sinf(a)),cx+int(24*cosf(a)),cy+int(24*sinf(a)),1);
  }
  if(tier==1){
    c.fillCircle(cx,cy,16,1);c.fillCircle(cx,cy,13,0);catoStar(c,cx,cy,10,1);
  }else{
    c.fillCircle(cx,cy,16,1);c.drawCircle(cx,cy,13,0);catoStar(c,cx,cy,10,0);
  }
}
static void runFlappyCato(){
  using namespace FlappyArt;
  activeGame=2;
  GameCanvas1 c(320,240);
  GameCanvas1 previous(320,240);
  GameCanvas16 strip(320,8);
  if(!c.getBuffer() || !previous.getBuffer() || !strip.getBuffer()){activeGame=0;return;}
  const Sprite* pipes[]={&Pipe1,&Pipe2,&Pipe3};
  Preferences saves;saves.begin("flappy",false);
  // Two pipes are on screen at once, PIPE_STEP px apart.
  constexpr int PIPE_STEP=185,CAT_L=99,CAT_R=126;
  struct Pipe{float x;int kind,gap,half;};
  Pipe pipe[2];
  int best=saves.getUInt("best",0), score=0;
  float y=135, speed=0;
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
  unsigned long overAt=0,hitAt=0,plusAt=0;
  int plusY=0;
  // Pipes speed up and the opening narrows a little as the score grows.
  auto halfGap=[&]{return 38-min(8,score/5);};
  // The next opening is at most ~48 px from the one before, so it is always reachable.
  // Roll first: constrain() is a macro and would call random() up to three times,
  // letting an unchecked value through (an opening off the screen).
  auto nextGap=[&](int from){const int shift=int(random(-48,49));return constrain(from+shift,63,176);};
  auto resetPipes=[&]{
    pipe[0]={320,0,112,halfGap()};
    pipe[1]={320.0f+PIPE_STEP,int(random(3)),0,halfGap()};
    pipe[1].gap=nextGap(112);
  };
  resetPipes();
  // Flap puffs: a few specks thrown back from the cat.
  struct Puff{float x,y,vx,vy;unsigned long at;};
  Puff puffs[8]={};int nextPuff=0;
  if(resumeMode==2){
    const auto& k=catoCheckpoint;
    y=k.y;speed=k.speed;phase=Phase(k.phase);score=k.score;best=max(best,int(k.best));jumpAt=millis()-k.jumpAge;resumeMode=0;
    pipe[0]={k.pipeX,int(k.kind),int(k.gap),int(k.half)};pipe[1]={k.pipeX2,int(k.kind2),int(k.gap2),int(k.half2)};
    // Waking up mid-flight would drop the cat straight into a pipe: wait for A instead.
    paused=phase==Flying;landed=phase==Over;
  }
  bool redraw=true;
  auto catAngle=[&]{return speed<0?-0.35f:min(1.1f,-0.35f+speed*0.0065f);};
  auto render=[&](unsigned long now){
    memcpy(c.getBuffer(),catoBackground(phase==Ready),9600);
    if(phase==Ready){
      // Right of the baked-in pipe, on a dark plate so it reads over the hills.
      c.fillRect(176,206,116,26,0);
      if((now/450)%2==0)catoText(c,"A: FLAP",234,211,2);
      if(best){char b[16];snprintf(b,sizeof b,"BEST %d",best);catoText(c,b,284,8,1);}
      return;
    }
    for(const Pipe& p:pipe){
      if(p.x>=320)continue;
      catoSprite(c,*pipes[p.kind],p.x,p.gap-p.half-pipes[p.kind]->h,true);
      catoSprite(c,*pipes[p.kind],p.x,p.gap+p.half);
    }
    for(const Puff& p:puffs){
      const unsigned long age=now-p.at;
      if(!p.at||age>=380)continue;
      const float t=age*0.001f;const int sz=age<190?2:1;
      c.fillRect(int(p.x+p.vx*t),int(p.y+p.vy*t+60*t*t),sz,sz,1);
    }
    const unsigned long jumpElapsed=now-jumpAt;
    const int pose=phase==Over ? 0 : jumpElapsed<480 ? min(63,(int)(jumpElapsed*64/480)) : 0;
    // A crashed cat falls upside down.
    catoDrawCat(c,catoFrame(pose),92,roundf(y),phase==Over?0.6f:catAngle(),phase==Over);
    if(plusAt && now-plusAt<550){
      const unsigned long a=now-plusAt;
      catoText(c,"+1",146,plusY-int(a*18/550),2);
    }
    if(!(phase==Over && landed)){
      char n[8];snprintf(n,sizeof n,"%d",score);catoText(c,n,160,12,3);
    }
    // Crash: a white flash, then the picture shakes for a moment.
    if(hitAt && now-hitAt<60){memset(c.getBuffer(),0xff,9600);return;}
    if(hitAt && now-hitAt<360){
      const int n=int(5*(1-(now-hitAt)/360.0f))*((now/40)%2?1:-1);
      uint8_t* b=c.getBuffer();
      if(n>0)memmove(b+n*40,b,(240-n)*40);
      else if(n<0)memmove(b,b-n*40,(240+n)*40);
    }
    if(phase==Over && landed){
      // The card rises from below, then settles.
      const float t=min(1.0f,(now-overAt)/320.0f),e=1-(1-t)*(1-t)*(1-t);
      const int top=52+int((1-e)*200);
      c.fillRect(64,top,192,124,0);
      c.drawRect(66,top+2,188,120,1);c.drawRect(67,top+3,186,118,1);
      catoText(c,"GAME OVER",160,top+10,2);
      const int tier=catoMedal(score);
      catoDrawMedal(c,110,top+66,tier);
      static const char* names[]={"NO MEDAL","BRONZE","SILVER","GOLD"};
      catoText(c,names[tier],110,top+94,1);
      char n[12];
      catoText(c,"SCORE",200,top+36,1);
      snprintf(n,sizeof n,"%d",score);catoText(c,n,200,top+47,2);
      catoText(c,"BEST",200,top+72,1);
      snprintf(n,sizeof n,"%d",best);catoText(c,n,200,top+83,2);
      if(newBest && (now/300)%2==0){
        c.fillRect(224,top+70,28,11,1);c.setTextSize(1);c.setTextColor(0);c.setCursor(227,top+72);c.print("NEW");
      }
      if(t>=1 && now-overAt>=500 && (now/450)%2==0)catoText(c,"A: RETRY",160,top+132,2);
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
          catoText(c,"PAUSED",160,90,2);
          catoText(c,"A: GO   B: LEAVE",160,150,2);
          catoPresent(c.getBuffer(),previous.getBuffer(),strip.getBuffer(),frame==0);
        }
        continue;
      }
      // A continues the flight from where it stopped, without a flap.
      paused=false;click=false;jumpAt+=now-pausedAt;last=now;
      for(Puff& p:puffs)p.at=0;
      plusAt=0;
    }
    // A captured press starts the next update immediately.
    if(now-last<32 && !click && !redraw)continue;
    float dt=min(0.06f,(now-last)*0.001f);last=now;++frame;
    encDelta();
    // The crashed cat falls first; a press only restarts once GAME OVER has been shown a moment.
    if(phase==Over && click){
      if(landed && now-overAt>=500){
        phase=Ready;y=135;speed=0;score=0;landed=newBest=false;hitAt=plusAt=0;resetPipes();
      }
      click=false;
    }
    if(phase!=Over && click){
      phase=Flying;speed=-146;jumpAt=now;
      gameTone(BUZZER,740,18);
      for(int k=0;k<3;++k){
        Puff& p=puffs[nextPuff++%8];
        p={float(CAT_L+2),y+14+k*3,-40.0f-random(40),float(random(-20,40)),now};
      }
    }
    const float pipeSpeed=92+min(score,30)*1.5f;
    if(phase==Flying){
      speed+=385*dt;y+=speed*dt;
      bool hitPipe=false;
      for(int i=0;i<2;++i){
        Pipe& p=pipe[i];
        const float before=p.x;p.x-=pipeSpeed*dt;
        const int w=pipes[p.kind]->w;
        if(before+w>=CAT_L && p.x+w<CAT_L){
          ++score;plusAt=now;plusY=int(y)-6;
          gameTone(BUZZER,1320,30);
        }
        if(p.x< -w){
          // Respawn behind the other pipe; its opening is the one to stay near.
          const Pipe& o=pipe[1-i];
          p={o.x+PIPE_STEP,int(random(3)),nextGap(o.gap),halfGap()};
        }
        if(p.x<CAT_R && p.x+pipes[p.kind]->w>CAT_L && (y+5<p.gap-p.half || y+21>p.gap+p.half))hitPipe=true;
      }
      if(hitPipe || y<0 || y+24>=240){
        phase=Over;overAt=hitAt=now;landed=false;
        speed=max(speed,0.0f);
        if(score>best){best=score;newBest=true;saves.putUInt("best",best);}
        gameTone(BUZZER,180,220);
      }
    }else if(phase==Over && !landed){
      if(now-hitAt>=120){speed+=520*dt;y=min(216.0f,y+speed*dt);}
      if(y>=216 || now-overAt>=1000){
        landed=true;overAt=now;
        const int tier=catoMedal(score);
        gameTone(BUZZER,tier?988:392,tier?90:140);
      }
    }
    catoCheckpoint={y,speed,pipe[0].x,int(phase),score,pipe[0].kind,pipe[0].gap,best,uint32_t(now-jumpAt),
                    pipe[1].x,pipe[1].kind,pipe[1].gap,pipe[0].half,pipe[1].half};
    redraw=false;
    render(now);
    catoPresent(c.getBuffer(),previous.getBuffer(),strip.getBuffer(),frame==1);
  }
#if defined(ARDUINO_ARCH_ESP32) && !defined(REAL_P4)
  detachInterrupt(digitalPinToInterrupt(BTN3));
#endif
  gameNoTone(BUZZER);saves.end();encDelta();activeGame=0;
}
