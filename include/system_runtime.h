#pragma once
#ifdef REAL_P4
#include "standby_screen.h"

struct SavedState {
 uint32_t magic=0x32504754,version=1;
 int32_t game=0,pourState=0,target=70,money=0,best=0,seconds=60,mood=0;
 uint32_t roundAge=0,resultAge=0,overAge=0,gooseAge=0;
 float level=0,foam=0,tilt=0,heights[W_N]={},velocity[W_N]={};
 Drop drop[24]={};Bubble bubbles[28]={};Foam foamParticles[24]={};
 uint8_t spilled=0;char result[24]={};
 CatoCheckpoint cat;
 uint32_t checksum=0;
};
static SavedState saved;
static bool validSaved(const SavedState& s){
 return s.magic==0x32504754&&s.version==1&&s.game>=0&&s.game<=2&&s.pourState>=0&&s.pourState<=3&&s.mood>=0&&s.mood<=7
 &&s.target>=0&&s.target<=160&&isfinite(s.level)&&s.level>=0&&s.level<=160&&isfinite(s.foam)&&s.foam>=0&&s.foam<=160
 &&s.cat.phase>=0&&s.cat.phase<=2&&s.cat.kind>=0&&s.cat.kind<3&&s.cat.gap>=0&&s.cat.gap<=240
 &&isfinite(s.cat.y)&&isfinite(s.cat.speed)&&isfinite(s.cat.pipeX)
 &&s.checksum==Resources::crc((const uint8_t*)&s,offsetof(SavedState,checksum));
}
static void loadCheckpoint(){
 Preferences p;if(!p.begin("system",false))return;
 systemVolume=constrain(p.getUChar("volume",60),0,100);systemMuted=p.getBool("mute",false);
 if(p.getBytesLength("resume")==sizeof(saved)&&p.getBytes("resume",&saved,sizeof(saved))==sizeof(saved)&&validSaved(saved)){resumeMode=saved.game;catoCheckpoint=saved.cat;}
 // Consume a checkpoint once. Persistent pet/records remain independent.
 p.remove("resume");p.end();
}
static bool saveCheckpoint(){
 hmSave();SavedState s={};const uint32_t now=gameMillis();
 s.game=activeGame;s.pourState=gmState;s.target=gTarget;s.money=gMoney;s.best=gBest;s.seconds=gSecs;s.mood=gGooseMood;
 s.roundAge=now-gRoundStart;s.resultAge=now-gResultAt;s.overAge=now-gOverAt;s.gooseAge=now-gGooseSince;
 s.level=wLevel;s.foam=gFoamHeight;s.tilt=gTilt;s.spilled=gSpillOccurred;s.cat=catoCheckpoint;
 memcpy(s.heights,wh,sizeof(wh));memcpy(s.velocity,wv,sizeof(wv));memcpy(s.drop,drops,sizeof(drops));memcpy(s.bubbles,bubs,sizeof(bubs));memcpy(s.foamParticles,foams,sizeof(foams));memcpy(s.result,gResultMessage,sizeof(s.result));
 s.checksum=Resources::crc((const uint8_t*)&s,offsetof(SavedState,checksum));
 Preferences p;if(!p.begin("system",false))return false;
 p.putUChar("volume",systemVolume);p.putBool("mute",systemMuted);bool ok=p.putBytes("resume",&s,sizeof(s))==sizeof(s);p.end();return ok;
}
static void restorePour(){
 if(resumeMode!=1)return;resumeMode=0;
 if(saved.pourState==GM_TITLE)return;
 gmStart();const uint32_t now=gameMillis();
 gTarget=saved.target;gMoney=saved.money;gBest=max(gBest,int(saved.best));gSecs=saved.seconds;
 gRoundStart=now-saved.roundAge;gResultAt=now-saved.resultAge;gOverAt=now-saved.overAge;
 wLevel=saved.level;gFoamHeight=saved.foam;gTilt=saved.tilt;gSpillOccurred=saved.spilled;
 memcpy(wh,saved.heights,sizeof(wh));memcpy(wv,saved.velocity,sizeof(wv));memcpy(drops,saved.drop,sizeof(drops));memcpy(bubs,saved.bubbles,sizeof(bubs));memcpy(foams,saved.foamParticles,sizeof(foams));memcpy(gResultMessage,saved.result,sizeof(gResultMessage));gResultMessage[23]=0;
 gmState=GmState(saved.pourState);gmHud();gmDrawGlass(false,0);gmSetGooseMood(GooseMood(saved.mood));gGooseSince=now-saved.gooseAge;
 if(gmState==GM_RESULT)gmCounterText(gResultMessage,171,2);
 if(gmState==GM_OVER){gmOver();gOverAt=now-saved.overAge;}
 gameNoTone(BUZZER);
}
static void waitReleased(){while(Hardware::rawKeys())delay(2);delay(15);Hardware::clear();}
static bool sleepDevice(){
 gameNoTone(BUZZER);waitReleased();
 if(!saveCheckpoint()){Serial.println("Checkpoint write failed: deep sleep cancelled");return false;}
 Hardware::suspend();
 if(mpuOk)mpu.enableSleep(true);
 tft.sleepPanel(true);
 Resources::suspend();
 esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
 const esp_err_t err=esp_sleep_enable_ext1_wakeup_io(1ULL<<BUTTON_POWER,ESP_EXT1_WAKEUP_ANY_LOW);
 if(err==ESP_OK)esp_deep_sleep_start();
 Serial.printf("Sleep failed: %d\n",int(err));
 if(mpuOk)mpu.enableSleep(false);
 Resources::begin();tft.sleepPanel(false);Hardware::resume();waitReleased();return err==ESP_OK;
}

static bool powerHeld(){
 const uint32_t started=millis();
 while(digitalRead(BUTTON_POWER)==LOW&&millis()-started<1500)delay(2);
 return millis()-started>=1500;
}

static void showStandby(const Standby::DisplayData& data){
 GameCanvas16 scene(320,240);
 const Standby::Wake sleeping;
 if(!scene.getBuffer()){
   Standby::drawScreen(tft,sleeping,data);
   return;
 }
 Standby::drawScreen(scene,sleeping,data);
 const uint32_t started=millis();
 while(true){
   const int progress=UiMotion::ease(millis()-started,160);
   UiMotion::fadeIn(tft,scene.getBuffer(),progress);
   if(progress==UiMotion::full)return;
   delay(UiMotion::frameMs);
 }
}

static void runStandby(){
 if(!tft.ready)return;
 gameNoTone(BUZZER);
 Hardware::clear();
 Standby::Wake wake;
 Standby::EyeMotion motion;
 const auto displayData=Standby::DisplayData::randomExample();
 bool openGames=false;
 showStandby(displayData);
 uint32_t drawnAt=millis(), idleSince=drawnAt;
 while(true){
   if(Hardware::take(Controls::Power)){
     if(powerHeld())sleepDevice();
     wake={};
     motion={};
     openGames=false;
     Standby::drawScreen(tft,wake,displayData);
     drawnAt=idleSince=millis();
     Hardware::clear();
     continue;
   }
   uint16_t pressed=0;
   for(const auto key:{Controls::A,Controls::B,Controls::Down}){
     if(Hardware::take(key))pressed|=key;
   }
   const int steps=wake.awake()?Hardware::menuDelta(false):0;
   if(!wake.awake())Hardware::dialDelta();
   openGames|=wake.update(pressed,steps);
   const uint32_t now=millis();
   // Finish the outgoing pose even when the next button is already queued.
   if(motion.active && now-motion.started>=Standby::EyeMotion::duration)
     Standby::drawEyeMotion(tft,motion.from,motion.to,UiMotion::full);
   const bool changed=motion.update(wake.eyes,now);
   if(changed||(motion.active&&now-drawnAt>=16)){
     const int progress=motion.active?UiMotion::ease(now-motion.started,Standby::EyeMotion::duration):UiMotion::full;
     Standby::drawEyeMotion(tft,motion.from,motion.to,progress);
     drawnAt=now;
   }else if(!wake.eyes&&now-drawnAt>=64){
     const uint32_t phase=(now-idleSince)%1800;
     const int depth=UiMotion::ease(phase<900?phase:1800-phase,900)/4;
     Standby::sleepLetters(tft,UiMotion::full-depth);
     drawnAt=now;
   }
   if(openGames&&!motion.active){
     Hardware::clear();
     gamesMenuRequested=true;
     return;
   }
   delay(motion.active?2:8);
 }
}

static void systemOverlay(){
 uint16_t* frame=(uint16_t*)heap_caps_malloc(320*240*2,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);if(!frame)return;
 auto style=tft.saveStyle();tft.copyFrame(frame);gameNoTone(BUZZER);Hardware::clear();int selected=0;bool repaint=true;
 while(true){
   if(repaint){
     tft.fillRoundRect(36,36,248,170,8,ILI9341_BLACK);tft.drawRoundRect(36,36,248,170,8,ILI9341_WHITE);
     tft.setTextSize(2);tft.setTextColor(ILI9341_WHITE);tft.setCursor(56,48);tft.print("SYSTEM");
     const char* labels[]={"Volume","Mute","Standby","Save & sleep","Return"};
     tft.setTextSize(1);
     for(int i=0;i<5;i++){tft.setCursor(56,80+i*22);tft.setTextColor(i==selected?ILI9341_YELLOW:ILI9341_WHITE);tft.print(i==selected?"> ":"  ");tft.print(labels[i]);if(i==0){tft.print(" ");tft.print(systemVolume);tft.print("%");}if(i==1)tft.print(systemMuted?" ON":" OFF");}
     repaint=false;
   }
   const int d=Hardware::menuDelta();if(d){selected=((selected+d)%5+5)%5;repaint=true;}
   if(Hardware::take(Controls::B)||Hardware::take(Controls::Menu))break;
   if(Hardware::take(Controls::Power)){if(powerHeld())sleepDevice();else runStandby();break;}
   if(Hardware::take(Controls::A)){
     if(selected==0){systemVolume=(systemVolume+10)%110;applyVolume();repaint=true;}
     if(selected==1){systemMuted=!systemMuted;applyVolume();repaint=true;}
     if(selected==2){runStandby();break;}
     if(selected==3){if(!sleepDevice()){repaint=true;}else break;}
     if(selected==4)break;
   }
   delay(2);
 }
 Preferences p;if(p.begin("system",false)){p.putUChar("volume",systemVolume);p.putBool("mute",systemMuted);p.end();}
 if(!gamesMenuRequested)tft.drawRGBBitmap(0,0,frame,320,240);
 tft.restoreStyle(style);free(frame);waitReleased();
}
static void systemService(){
 if(!Hardware::running||gamesMenuRequested)return;
 const uint32_t start=millis();bool handled=false;
 if(Hardware::take(Controls::Power)){
   clockHold=gameMillis();clockPaused=true;handled=true;
   if(powerHeld())sleepDevice();else runStandby();
 }else if(Hardware::take(Controls::Menu)){clockHold=gameMillis();clockPaused=true;handled=true;systemOverlay();}
 if(handled){pausedMs+=millis()-start;clockPaused=false;}
}
#else
static void loadCheckpoint(){}
static void restorePour(){}
static void systemService(){
 // Wokwi retains its rotary input adapter, with independent D-pad directions.
 static Controls::Debounce extra;static uint32_t at=0;static int oldDir=0;
 uint16_t raw=0;const int p[]={DPAD_UP,DPAD_DOWN,DPAD_LEFT,DPAD_RIGHT};for(int i=0;i<4;i++)if(digitalRead(p[i])==LOW)raw|=1<<i;
 extra.update(raw,millis());int dir=extra.y()?extra.y():extra.x();
 if(nightOwnsDpad){oldDir=dir;at=millis()+400;return;}
 if(dir!=oldDir){position+=dir;oldDir=dir;at=millis()+400;}else if(dir&&int32_t(millis()-at)>=0){position+=dir;at=millis()+120;}
}
#endif
static void gameDelay(unsigned long ms){systemService();delay(ms);}
