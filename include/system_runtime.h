#pragma once
#ifdef REAL_P4
#include "standby_screen.h"
#include "standby_song.h"
#include "standby_song_audio.h"
#include "reward_room.h"
#include "wall_clock.h"

// ---------------------------------------------------------------- clock
// The wall clock is time() plus a stored offset, so setting it never moves time() itself
// (the pet's needs count on time() as a steady clock). time() keeps running through sleep
// and power-off (deep sleep); after a full power loss it starts again from 0, and the
// clock then carries on from the last moment it saved.
namespace Clock {
static int64_t offset=0;
// "Days together" counts the days passed since 27 April 2025 up to the clock's date. The
// start is fixed: a date stored on the console by older firmware is ignored.
static int32_t since=WallClock::daysFromCivil(2025,4,27);
static uint32_t savedAt=0;
inline uint32_t base(){return uint32_t(time(nullptr));}
inline int64_t now(){return int64_t(base())+offset;}
inline WallClock::DateTime local(){return WallClock::fromEpoch(now());}
inline unsigned daysTogether(){return since<0?0:WallClock::daysTogether(since,WallClock::dayOf(now()));}
static void save(){
 Preferences p;if(!p.begin("clock",false))return;
 savedAt=base();
 p.putLong64("off",offset);p.putUInt("base",savedAt);p.putLong64("wall",now());p.putInt("since",since);
 p.end();
}
static void load(){
 const uint32_t t=base();
 savedAt=t;
 offset=WallClock::toEpoch({2026,1,1,12,0})-t;   // Never set: start somewhere sensible.
 Preferences p;if(!p.begin("clock",true))return;
 if(p.isKey("off")){
   const uint32_t at=p.getUInt("base",0);
   offset=t>=at?p.getLong64("off",offset):p.getLong64("wall",0)-t;
 }
 p.end();
}
static void setTo(const WallClock::DateTime& t){
 offset=WallClock::toEpoch(t)-int64_t(base());
 save();
}
// Every 10 minutes, so a power loss costs at most that much.
static void tick(){if(base()-savedAt>=600)save();}
}  // namespace Clock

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
 &&s.cat.kind2>=0&&s.cat.kind2<3&&s.cat.gap2>=0&&s.cat.gap2<=240&&isfinite(s.cat.pipeX2)
 &&s.cat.half>=20&&s.cat.half<=60&&s.cat.half2>=20&&s.cat.half2<=60
 &&s.checksum==Resources::crc((const uint8_t*)&s,offsetof(SavedState,checksum));
}
static void loadCheckpoint(){
 Clock::load();
 Preferences p;if(!p.begin("system",false))return;
 systemVolume=constrain(p.getUChar("volume",60),0,100);systemMuted=p.getBool("mute",false);
 if(p.getBytesLength("resume")==sizeof(saved)&&p.getBytes("resume",&saved,sizeof(saved))==sizeof(saved)&&validSaved(saved)){resumeMode=saved.game;catoCheckpoint=saved.cat;}
 // Consume a checkpoint once. Persistent pet/records remain independent.
 p.remove("resume");p.end();
}
static bool saveCheckpoint(){
 hmSave();Clock::save();SavedState s={};const uint32_t now=gameMillis();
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
 gmInstant=true;gmStart();const uint32_t now=gameMillis();
 gTarget=saved.target;gMoney=saved.money;gBest=max(gBest,int(saved.best));gSecs=saved.seconds;
 gRoundStart=now-saved.roundAge;gResultAt=now-saved.resultAge;gOverAt=now-saved.overAge;
 wLevel=saved.level;gFoamHeight=saved.foam;gTilt=saved.tilt;gSpillOccurred=saved.spilled;
 memcpy(wh,saved.heights,sizeof(wh));memcpy(wv,saved.velocity,sizeof(wv));memcpy(drops,saved.drop,sizeof(drops));memcpy(bubs,saved.bubbles,sizeof(bubs));memcpy(foams,saved.foamParticles,sizeof(foams));memcpy(gResultMessage,saved.result,sizeof(gResultMessage));gResultMessage[23]=0;
 gmState=GmState(saved.pourState);gmHud();gmDrawGlass(false,0);gmSetGooseMood(GooseMood(saved.mood));gGooseSince=now-saved.gooseAge;
 if(gmState==GM_RESULT)gmCounterText(gResultMessage,196,2);
 if(gmState==GM_OVER){gmOver();gOverAt=now-saved.overAge;}
 gmInstant=false;
 gameNoTone(BUZZER);
}
static void waitReleased(){while(Hardware::rawKeys())delay(2);delay(15);Hardware::clear();}
static bool powerDown(){return digitalRead(BUTTON_POWER)==LOW;}
static void waitPowerReleased(){while(powerDown())vTaskDelay(pdMS_TO_TICKS(5));vTaskDelay(pdMS_TO_TICKS(20));}

// ---------------------------------------------------------------- power
// Short POWER press: sleep. The screen, sound and sensors go dark, RAM stays alive and
// the next POWER press brings back the lock screen, then the exact place you were.
// POWER held for powerOffMs: power off. State is saved, everything is shut down and
// the chip enters deep sleep; it turns on again only with POWER held for powerOnMs.
static constexpr uint32_t powerHintMs=400,powerOffMs=2000,powerOnMs=800;
static constexpr uint32_t standbyIdleMs=60000,menuIdleMs=180000;
// Outputs that must stay low while the chip is off: backlight, speaker amp, C6 reset, SD power.
static constexpr gpio_num_t offPins[]={(gpio_num_t)TFT_BL,(gpio_num_t)AUDIO_PA,(gpio_num_t)54,(gpio_num_t)SD_POWER};

static void releasePowerHolds(){
 for(auto pin:offPins)gpio_hold_dis(pin);
#if !SOC_GPIO_SUPPORT_HOLD_SINGLE_IO_IN_DSLP
 gpio_deep_sleep_hold_dis();
#endif
}

[[noreturn]] static void enterDeepSleep(){
 for(auto pin:offPins){gpio_set_direction(pin,GPIO_MODE_OUTPUT);gpio_set_level(pin,0);gpio_hold_en(pin);}
#if !SOC_GPIO_SUPPORT_HOLD_SINGLE_IO_IN_DSLP
 gpio_deep_sleep_hold_en();
#endif
 esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
 esp_sleep_enable_ext1_wakeup_io(1ULL<<BUTTON_POWER,ESP_EXT1_WAKEUP_ANY_LOW);
 esp_deep_sleep_start();
}

// Called first thing at boot. A POWER tap in a pocket must not switch the console on:
// after a wake from power-off the button has to stay down for powerOnMs.
static void powerOnGate(){
 // Either signal means "woken from power-off": some setups report only one of them.
 if(esp_sleep_get_wakeup_cause()==ESP_SLEEP_WAKEUP_EXT1||esp_reset_reason()==ESP_RST_DEEPSLEEP){
   pinMode(BUTTON_POWER,INPUT_PULLUP);
   const uint32_t started=millis();
   while(powerDown()&&millis()-started<powerOnMs)vTaskDelay(pdMS_TO_TICKS(5));
   if(millis()-started<powerOnMs)enterDeepSleep();
 }
 releasePowerHolds();
}

static void centerText(const char* text,int y,uint8_t size,uint16_t color){
 tft.setTextSize(size);tft.setTextColor(color);
 tft.setCursor((320-int(strlen(text))*6*size)/2,y);tft.print(text);
}

// Saves, says goodbye and switches off. Returns only when power-off failed.
static bool powerOff(){
 gameNoTone(BUZZER);
 tft.fillScreen(0);
 centerText("GOODBYE",100,3,0xFFFF);
 centerText("HOLD POWER TO TURN ON",140,1,0x8C51);
 waitPowerReleased();
 if(!saveCheckpoint()){
   Serial.println("Checkpoint write failed: power off cancelled");
   centerText("SAVE FAILED",180,1,0xFB2C);
   delay(1200);
   return false;
 }
 delay(700);
 Hardware::suspend();
 if(mpuOk)mpu.enableSleep(true);
 tft.sleepPanel(true);
 Resources::suspend();
 enterDeepSleep();
}

// Screen off until POWER; RAM, the framebuffer and the paused game stay as they are.
static void sleepScreen(){
 gameNoTone(BUZZER);
 waitPowerReleased();
 Hardware::suspend();
 if(mpuOk)mpu.enableSleep(true);
 tft.sleepPanel(true);
 while(true){
#ifndef WOKWI_SIM
   gpio_wakeup_enable((gpio_num_t)BUTTON_POWER,GPIO_INTR_LOW_LEVEL);
   esp_sleep_enable_gpio_wakeup();
   esp_light_sleep_start();
   gpio_wakeup_disable((gpio_num_t)BUTTON_POWER);
#else
   delay(20);
#endif
   // Ignore glitches: a real press stays down for a moment.
   if(!powerDown())continue;
   delay(30);
   if(powerDown())break;
 }
 esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_GPIO);
 waitPowerReleased();
 if(mpuOk)mpu.enableSleep(false);
 tft.sleepPanel(false);
 Hardware::resume();
}

enum class PowerPress{Short,Long,Cancel};

// Call right after a POWER press was taken. A tap is Short. Holding shows a power-off
// card that fills up; releasing early cancels and puts the screen back.
static PowerPress powerGesture(){
 const uint32_t started=millis();
 uint16_t* under=nullptr;
 while(powerDown()){
   const uint32_t held=millis()-started;
   if(held>=powerOffMs){free(under);return PowerPress::Long;}
   if(held>=powerHintMs){
     if(!under){
       under=(uint16_t*)heap_caps_malloc(320*240*2,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
       if(under)tft.copyFrame(under);
       tft.fillRoundRect(60,84,200,72,8,0x2124);tft.drawRoundRect(60,84,200,72,8,0x8C51);
       centerText("HOLD TO POWER OFF",98,1,0xD69A);
       tft.drawRect(80,122,160,12,0x8C51);
     }
     const int fill=int((held-powerHintMs)*156/(powerOffMs-powerHintMs));
     tft.fillRect(82,124,fill,8,0xD5AD);
   }
   vTaskDelay(pdMS_TO_TICKS(15));
 }
 if(!under&&millis()-started<powerHintMs)return PowerPress::Short;
 if(under){tft.drawRGBBitmap(0,0,under,320,240);free(under);}
 Hardware::clear();
 return PowerPress::Cancel;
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

// Camera pan between two full frames. dir=+1: `to` arrives from the left and `from`
// leaves to the right (walking left); dir=-1 is the way back.
static void panFrames(const uint16_t* from,const uint16_t* to,int dir){
 constexpr uint32_t duration=460;
 const uint32_t started=millis();
 while(true){
   const int progress=UiMotion::ease(millis()-started,duration);
   const int shift=dir*(progress*320/UiMotion::full);
   tft.drawRGBBitmap(shift,0,from,320,240);
   tft.drawRGBBitmap(shift-dir*320,0,to,320,240);
   // Door frame on the seam so the move reads as walking through a doorway.
   const int seam=dir>0?shift:shift+320;
   if(seam>0&&seam<320)tft.fillRect(seam-1,0,2,240,0xFFFF);
   if(progress==UiMotion::full)return;
   delay(UiMotion::frameMs);
 }
}

enum class RoomExit{Back,Power,Games};

// LEFT on the unlocked standby screen: the pet goes into the rewards room and stays
// there until B or RIGHT walks it back.
static RoomExit visitRewards(){
 GameCanvas16 standby(320,240),room(320,240);
 if(!standby.getBuffer()||!room.getBuffer())return RoomExit::Back;
 tft.copyFrame(standby.getBuffer());
 RewardRoom::Room state;
 RewardRoom::draw(room,state);
 panFrames(standby.getBuffer(),room.getBuffer(),1);
 state.enter(millis());
 Hardware::clear();
 RoomExit exit=RoomExit::Back;
 while(true){
   if(gamesMenuRequested)return RoomExit::Games;
   if(Hardware::take(Controls::Power)){exit=RoomExit::Power;break;}
   bool leave=Hardware::take(Controls::B);
   bool moved=false;
   const struct{uint16_t key;int dx,dy;}dirs[]={{Controls::Up,0,-1},{Controls::Down,0,1},{Controls::Left,-1,0},{Controls::Right,1,0}};
   for(const auto& d:dirs){
     if(!Hardware::take(d.key))continue;
     const auto r=state.move(d.dx,d.dy);
     leave|=r==RewardRoom::Input::Leave;
     moved|=r==RewardRoom::Input::Moved;
   }
   Hardware::menuDelta(false);
   Hardware::take(Controls::A);
   if(leave)break;
   const uint32_t now=millis();
   if(moved)state.enter(now);
   if(state.update(now)||moved){
     RewardRoom::draw(room,state);
     tft.drawRGBBitmap(0,0,room.getBuffer(),320,240);
   }
   delay(8);
 }
 if(exit==RoomExit::Back){
   state.cursorOn=false;
   RewardRoom::draw(room,state);
   panFrames(room.getBuffer(),standby.getBuffer(),-1);
 }
 Hardware::clear();
 return exit;
}

// Easter egg on the unlocked lock screen (A A A, B B B): the clock dissolves, the pet
// steps to the right and the song plays, its words typed out on the left in time with
// the voice; during the closing music the pet walks back as the clip fades out. Any key ends
// it early. Returns true if that key was POWER, so the lock screen handles it.
static bool runSongEgg(const Standby::DisplayData& data,const Standby::Wake& wake){
 using namespace StandbySong;
 GameCanvas16 pet(320,240),frame(320,240);
 GameCanvas1 info(320,240);
 if(!pet.getBuffer()||!frame.getBuffer()||!info.getBuffer())return false;
 static const Layout layout;
 Standby::drawPet(pet,wake);
 info.fillScreen(0);
 Standby::drawInfo(info,data);
 isolatePet(pet.getBuffer(),info);  // rays and ground dissolve with the clock
 const Placement place(pet.getBuffer(),layout);
 Hardware::clear();
 // The pet walks back during the clip's last moveMs, so it is home as the music ends.
 const uint32_t started=millis(),songEnd=audioDelayMs+songMs-moveMs;
 uint32_t leaveAt=songEnd;  // when the pet starts walking back
 bool power=false,playing=false;
 int shownAside=-1;uint32_t shownAt=0;
 while(true){
   const uint32_t t=millis()-started;
   bool key=Hardware::menuDelta(false)!=0;
   if(Hardware::take(Controls::Power)){power=true;break;}
   for(const auto k:{Controls::A,Controls::B,Controls::Up,Controls::Down,Controls::Left,Controls::Right,Controls::Menu})
     key|=Hardware::take(k);
   if(key&&t<leaveAt)leaveAt=max(t,moveMs);
   if(t>=leaveAt+moveMs)break;
   const int aside=t<leaveAt?UiMotion::ease(t,moveMs):UiMotion::full-UiMotion::ease(t-leaveAt,moveMs);
#ifdef REAL_P4
   // The clip fades itself in and out; cut short by a key, it fades while the pet walks back.
   if(!playing&&t>=audioDelayMs&&t<leaveAt){
     Speaker::playPCM(StandbySongAudio::pcm,StandbySongAudio::count);
     playing=true;
   }
   if(playing&&leaveAt<songEnd&&t>=leaveAt)
     Speaker::volume=systemVolume*(moveMs-min(moveMs,t-leaveAt))/moveMs;
#endif
   const bool singing=t>=moveMs&&t<leaveAt,texted=t>=moveMs;
   const uint32_t textT=texted?min(t,leaveAt)-audioDelayMs:0;  // ms into the clip, frozen on the way back
   // Effects move all the time while singing: about 30 fps then, every motion step otherwise.
   if(aside!=shownAside||(singing&&t-shownAt>=33)){
     drawFrame(frame,pet.getBuffer(),place,info,aside,texted?&layout:nullptr,textT,singing);
     tft.drawRGBBitmap(0,0,frame.getBuffer(),320,240);
     shownAside=aside;shownAt=t;
   }
   delay(aside>0&&aside<UiMotion::full?UiMotion::frameMs:4);
 }
 gameNoTone(BUZZER);
 applyVolume();
 Standby::drawScreen(frame,wake,data);
 tft.drawRGBBitmap(0,0,frame.getBuffer(),320,240);
 Hardware::clear();
 return power;
}

// The lock screen. returnAfter=false (boot): unlocking opens the games menu.
// Lock screen data from the clock. The battery has no gauge yet, so it stays a placeholder.
static Standby::DisplayData clockData(unsigned battery){
 const auto t=Clock::local();
 return {t.hour,t.minute,t.day,t.month,unsigned(t.year),Clock::daysTogether(),battery};
}

// returnAfter=true (woken from sleep somewhere): unlocking returns to that place.
static void runStandby(bool returnAfter){
 if(!tft.ready)return;
 gameNoTone(BUZZER);
 Hardware::clear();
 Standby::Wake wake;
 Standby::EyeMotion motion;
 Standby::SongCode song;
 bool songPending=false,powerQueued=false;
 const unsigned battery=Standby::DisplayData::randomExample().battery;
 auto displayData=clockData(battery);
 bool openGames=false;
 showStandby(displayData);
 uint32_t drawnAt=millis(), idleSince=drawnAt, inputAt=drawnAt;
 while(true){
   // Taken every pass so a LEFT pressed while asleep does not fire later.
   const bool left=Hardware::take(Controls::Left);
   RoomExit fromRoom=RoomExit::Back;
   bool visited=false;
   if(left&&wake.awake()&&!motion.active&&!openGames){
     fromRoom=visitRewards();
     visited=true;
     if(fromRoom==RoomExit::Games)return;
     drawnAt=idleSince=inputAt=millis();
   }
   if(left)song={};
   const bool power=(visited&&fromRoom==RoomExit::Power)||powerQueued||Hardware::take(Controls::Power);
   powerQueued=false;
   const bool idle=millis()-inputAt>=standbyIdleMs;
   if(power||idle){
     const PowerPress press=power?powerGesture():PowerPress::Short;
     if(press==PowerPress::Cancel){inputAt=millis();continue;}
     if(press==PowerPress::Long)powerOff();
     else sleepScreen();
     // Back from sleep (or a failed power-off): the lock screen starts over, eyes closed.
     wake={};
     motion={};
     song={};
     songPending=false;
     openGames=false;
     displayData=clockData(battery);
     Standby::drawScreen(tft,wake,displayData);
     drawnAt=idleSince=inputAt=millis();
     Hardware::clear();
     continue;
   }
   Hardware::take(Controls::Menu);  // No system menu on the lock screen.
   uint16_t pressed=0;
   for(const auto key:{Controls::A,Controls::B,Controls::Down}){
     if(Hardware::take(key))pressed|=key;
   }
   if(pressed)inputAt=millis();
   const int steps=wake.awake()?Hardware::menuDelta(false):0;
   if(!wake.awake())Hardware::dialDelta();
   openGames|=wake.update(pressed,steps);
   songPending|=song.update(pressed,steps);
   if(steps)inputAt=millis();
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
   if(songPending&&wake.awake()&&!motion.active&&!openGames){
     songPending=false;
     powerQueued=runSongEgg(displayData,wake);
     drawnAt=idleSince=inputAt=millis();
     continue;
   }
   // A new minute: the whole screen is rebuilt off-screen and sent in one go.
   if(!motion.active&&!songPending){
     const auto fresh=clockData(battery);
     if(fresh.minute!=displayData.minute||fresh.day!=displayData.day||fresh.daysTogether!=displayData.daysTogether){
       displayData=fresh;
       GameCanvas16 scene(320,240);
       if(scene.getBuffer()){Standby::drawScreen(scene,wake,displayData);tft.drawRGBBitmap(0,0,scene.getBuffer(),320,240);}
       else Standby::drawScreen(tft,wake,displayData);
       Clock::tick();
     }
   }
   if(openGames&&!motion.active){
     Hardware::clear();
     if(!returnAfter)gamesMenuRequested=true;
     return;
   }
   delay(motion.active?2:8);
 }
}

// ---------------------------------------------------------------- pause menu
namespace PauseMenu {
// Greys set straight in the panel's 5-6-5 bits: green has one bit more, so a plain
// rgb() grey turns faintly green. Here green is always twice red, blue a step under:
// a neutral, slightly warm grey.
constexpr uint16_t grey(int r5,int b5){return uint16_t((r5<<11)|((r5*2)<<5)|b5);}
// Soft greyscale: nothing brighter than `light`, so the menu is calm on the eyes.
constexpr uint16_t base=grey(2,2),light=grey(23,22),selected=grey(17,16),
  muted=grey(13,12),dark=grey(6,5);
enum Item{Continue,Volume,Sound,Sleep,Settings,Quit,itemCount};
// A full-height strip on the right edge, 45% of the screen wide; it slides in from the right.
constexpr int panelW=144,panelX=320-panelW,titleH=36,rowH=32;
// Opening: the game fades to grey while the strip slides in; the title rule grows and the
// rows follow one after another with a small springy overshoot. Closing runs it back.
constexpr int fadeMs=440,slideMs=390,rowDelayMs=80,rowStepMs=52,rowMs=360,rowShift=48,
  openMs=rowDelayMs+5*rowStepMs+rowMs,closeMs=360,settled=1<<20;
inline int rows(bool inGame){return inGame?itemCount:itemCount-1;}

// 0..256 in, 0..256 out with a little overshoot past 256 before settling ("back" easing).
inline int backOut(int t){
 const float u=t/256.f-1,c=1.6f;
 return int(256*(1+(c+1)*u*u*u+c*u*u));
}
inline int progress(int elapsed,int start,int span){
 return elapsed<=start?0:elapsed>=start+span?UiMotion::full:(elapsed-start)*UiMotion::full/span;
}
// How far right row i still sits, elapsed ms after the menu began to open.
inline int rowOffset(int i,int elapsed){
 return rowShift*(UiMotion::full-backOut(progress(elapsed,rowDelayMs+i*rowStepMs,rowMs)))/UiMotion::full;
}

// a -> b by t (0..256), per 5-6-5 channel.
inline void blend(const uint16_t* a,const uint16_t* b,uint16_t* dst,int t){
 if(t<=0){memcpy(dst,a,320*240*2);return;}
 if(t>=UiMotion::full){memcpy(dst,b,320*240*2);return;}
 for(int i=0;i<320*240;++i){
   const int ca=a[i],cb=b[i];
   const int r=((ca>>11)*(256-t)+(cb>>11)*t)>>8,g=(((ca>>5)&63)*(256-t)+((cb>>5)&63)*t)>>8,
     bl=((ca&31)*(256-t)+(cb&31)*t)>>8;
   dst[i]=uint16_t((r<<11)|(g<<5)|bl);
 }
}

// The game behind the menu turns to dim grey, never brighter than `muted`.
inline void darken(const uint16_t* src,uint16_t* dst){
 for(int i=0;i<320*240;++i){
   const uint16_t c=src[i];
   const int y=(((c>>11)<<3)*77+(((c>>5)&63)<<2)*150+((c&31)<<3)*29)>>8;
   const int g=y*7/128;                // 0..13, up to `muted`.
   dst[i]=grey(g,g);
 }
}

// 12x12 one-bit icons, '#' = pixel.
enum Icon{IconPlay,IconSpeaker,IconNote,IconMoon,IconGear,IconExit,IconCalendar,IconClock,IconBack,IconHeart};
static const char* const icons[][12]={
 {"............","...#........","...###......","...#####....","...#######..","...########.",
  "...########.","...#######..","...#####....","...###......","...#........","............"},
 {"............","....#.......","...##...#...","..###....#..","####..#...#.","####...#..#.",
  "####...#..#.","####..#...#.","..###....#..","...##...#...","....#.......","............"},
 {"............",".....####...",".....#####..",".....##..##.",".....##.....",".....##.....",
  ".....##.....","..#####.....",".######.....",".######.....","..####......","............"},
 {"............","...#####....","..###.......",".###........",".##.........",".##.........",
  ".##.........",".###.....#..","..###...##..","...######...","....####....","............"},
 {"............",".....##.....","..#.####.#..","..########..","...##..##...",".###....###.",
  ".###....###.","...##..##...","..########..","..#.####.#..",".....##.....","............"},
 {"............",".######.....",".#....#.....",".#....#..#..",".#....#..##.",".#..#######.",
  ".#..#######.",".#....#..##.",".#....#..#..",".#....#.....",".######.....","............"},
 {"............","..#....#....",".##########.",".##########.",".#........#.",".#.##.##..#.",
  ".#........#.",".#.##.##..#.",".#........#.",".##########.","............","............"},
 {"............","...######...","..#......#..",".#...#....#.",".#...#....#.",".#...#....#.",
  ".#...####.#.",".#........#.",".#........#.","..#......#..","...######...","............"},
 {"............","............","....#.......","...##.......","..#########.",".##########.",
  "..#########.","...##.......","....#.......","............","............","............"},
 {"............","..##...##...",".####.####..",".#########..",".#########..","..#######...",
  "...#####....","....###.....",".....#......","............","............","............"}};

template<typename D>
void icon(D& d,int x,int y,Icon id,uint16_t color){
 for(int r=0;r<12;++r)for(int c=0;c<12;++c)if(icons[id][r][c]=='#')d.drawPixel(x+c,y+r,color);
}

// Panel fill, a dashed dark border with solid corners, and the title with a short rule.
template<typename D>
void frame(D& d,int x,const char* title,int rule=UiMotion::full){
 d.fillRect(x,0,panelW,240,base);
 const int l=x+2,r=x+panelW-3,t=2,b=237;
 for(int i=l;i<=r;i+=5){d.drawFastHLine(i,t,min(3,r-i+1),dark);d.drawFastHLine(i,b,min(3,r-i+1),dark);}
 for(int i=t;i<=b;i+=5){d.drawFastVLine(l,i,min(3,b-i+1),dark);d.drawFastVLine(r,i,min(3,b-i+1),dark);}
 for(const int cx:{l,r-4})for(const int cy:{t,b}){d.drawFastHLine(cx,cy,5,muted);}
 for(const int cx:{l,r})for(const int cy:{t,b-4}){d.drawFastVLine(cx,cy,5,muted);}
 d.setTextWrap(false);
 d.setTextSize(2);d.setTextColor(light);
 d.setCursor(x+10,10);d.print(title);
 const int w=(int(strlen(title))*12-2)*UiMotion::clamp(rule)/UiMotion::full;
 if(w>0)d.drawFastHLine(x+10,28,w,light);
}

// A selectable row: inverted bar when selected, otherwise muted text.
template<typename D>
void item(D& d,int x,int y,Icon id,const char* label,bool on){
 if(on)d.fillRect(x+6,y,panelW-12,20,selected);
 const uint16_t fg=on?base:muted;
 icon(d,x+10,y+4,id,fg);
 d.setTextSize(2);d.setTextColor(fg);
 d.setCursor(x+26,y+3);d.print(label);
}

// x = the strip's left edge (320 = fully hidden, panelX = fully open).
template<typename D>
void draw(D& d,bool inGame,int selectedRow,int left,int elapsed=settled){
 frame(d,left,inGame?"PAUSED":"MENU",UiMotion::ease(elapsed,slideMs+80));
 static const char* const labels[]={"CONTINUE","VOLUME","SOUND","SLEEP","SETTINGS","QUIT GAME"};
 static const Icon ids[]={IconPlay,IconSpeaker,IconNote,IconMoon,IconGear,IconExit};
 for(int i=0;i<rows(inGame);++i){
   const int ry=titleH+i*rowH;
   const bool back=i==Continue&&!inGame;
   const int x=left+rowOffset(i,elapsed);
   item(d,x,ry,back?IconBack:ids[i],back?"BACK":labels[i],i==selectedRow);
   if(i==Volume){
     const int level=systemMuted?0:systemVolume/10;
     for(int s=0;s<10;++s)d.fillRect(x+26+s*9,ry+23,7,4,s<level?light:dark);
   }else if(i==Sound){
     d.setTextSize(1);
     const int y=ry+22;
     d.setTextColor(systemMuted?muted:light);d.setCursor(x+26,y);d.print("ON");
     d.setTextColor(muted);d.setCursor(x+44,y);d.print("/");
     d.setTextColor(systemMuted?light:muted);d.setCursor(x+56,y);d.print("OFF");
     if(systemMuted)d.drawFastHLine(x+56,y+9,17,light);else d.drawFastHLine(x+26,y+9,11,light);
   }
 }
}

// ---- settings page, drawn in the same strip
enum SetRow{SetDate,SetTime,SetBack,setRows};
struct SettingsView{
 int selected=SetDate;
 int editing=-1;                 // -1, SetDate or SetTime.
 int field=0;                    // Day/month/year or hour/minute while editing.
 WallClock::DateTime shown{};    // The live clock, or the value being edited.
 unsigned days=0;
 int32_t since=-1;
};
// Editable fields as (first character, length) in "DD.MM.YYYY" and "HH:MM".
constexpr int dateFields[3][2]={{0,2},{3,2},{6,4}},timeFields[2][2]={{0,2},{3,2}};
inline int fieldCount(int row){return row==SetDate?3:2;}

// The value; while editing, the active field sits in a grey box with arrows above and below.
template<typename D>
void fieldText(D& d,int x,int y,const char* s,int row,int field,uint16_t color,bool editing){
 const int (*f)[2]=row==SetDate?dateFields:timeFields;
 const int fx=x+f[field][0]*12,fw=f[field][1]*12;
 if(editing){
   d.fillRect(fx-2,y-2,fw+2,19,selected);
   const int cx=fx+fw/2-1;
   for(int k=0;k<3;++k){d.drawFastHLine(cx-k,y-6+k,2*k+1,light);d.drawFastHLine(cx-k,y+22-k,2*k+1,light);}
 }
 d.setTextSize(2);
 for(int i=0;s[i];++i){
   const bool inField=editing&&i>=f[field][0]&&i<f[field][0]+f[field][1];
   d.setTextColor(inField?base:color);
   d.setCursor(x+i*12,y);d.print(s[i]);
 }
}

template<typename D>
void drawSettings(D& d,const SettingsView& v,int x){
 frame(d,x,"SETTINGS");
 char buf[24];
 for(int i=SetDate;i<=SetTime;++i){
   const int ry=titleH+i*44;
   const bool on=i==v.selected&&v.editing<0;
   if(on)d.fillRect(x+6,ry,panelW-12,40,selected);
   const uint16_t label=on?base:muted,value=on?base:light;
   icon(d,x+10,ry+3,i==SetDate?IconCalendar:IconClock,label);
   d.setTextSize(1);d.setTextColor(label);d.setCursor(x+26,ry+5);d.print(i==SetDate?"DATE":"TIME");
   if(i==SetDate)snprintf(buf,sizeof(buf),"%02u.%02u.%04d",v.shown.day,v.shown.month,v.shown.year);
   else snprintf(buf,sizeof(buf),"%02u:%02u",v.shown.hour,v.shown.minute);
   fieldText(d,x+11,ry+20,buf,i,v.field,value,v.editing==i);
 }
 item(d,x,titleH+2*44+4,IconBack,"BACK",v.selected==SetBack&&v.editing<0);
 for(int i=x+10;i<x+panelW-10;i+=5)d.drawFastHLine(i,158,3,dark);
 d.setTextSize(1);
 if(v.editing>=0){
   static const char* const hint[]={"UP/DOWN: CHANGE","< >: NEXT FIELD","A: SAVE","B: CANCEL"};
   for(int i=0;i<4;++i){d.setTextColor(muted);d.setCursor(x+10,168+i*14);d.print(hint[i]);}
   return;
 }
 d.setTextColor(light);d.setCursor(x+10,168);d.print("DAYS TOGETHER");
 snprintf(buf,sizeof(buf),"%u",v.days);
 d.setTextSize(2);d.setTextColor(light);d.setCursor(x+10,182);d.print(buf);
 icon(d,x+10+int(strlen(buf))*12+4,184,IconHeart,light);
 d.setTextSize(1);d.setTextColor(muted);d.setCursor(x+10,206);
 if(v.since<0)d.print("SET THE DATE");
 else{int y;unsigned m,dd;WallClock::civilFromDays(v.since,y,m,dd);snprintf(buf,sizeof(buf),"SINCE %02u.%02u.%04d",dd,m,y);d.print(buf);}
}

// One frame of the opening (elapsed ms since MENU) into dst; true once it has settled.
template<typename D>
bool composeOpen(D& view,const uint16_t* under,const uint16_t* shade,bool inGame,int sel,int elapsed){
 blend(under,shade,view.getBuffer(),UiMotion::ease(elapsed,fadeMs));
 draw(view,inGame,sel,320-panelW*UiMotion::ease(elapsed,slideMs)/UiMotion::full,elapsed);
 return elapsed>=openMs&&elapsed>=fadeMs;
}
// One frame of the closing: the strip speeds up to the right, the game gets its color back.
template<typename D>
bool composeClose(D& view,const uint16_t* under,const uint16_t* shade,bool inGame,int sel,int elapsed){
 const int t=progress(elapsed,0,closeMs);
 blend(under,shade,view.getBuffer(),UiMotion::full-UiMotion::ease(elapsed,closeMs));
 draw(view,inGame,sel,panelX+panelW*t/UiMotion::full*t/UiMotion::full);
 return elapsed>=closeMs;
}

// One step of an edited field; the day is kept inside the month.
inline void stepField(WallClock::DateTime& t,int row,int field,int delta){
 auto wrap=[](int v,int lo,int hi){const int n=hi-lo+1;return lo+((v-lo)%n+n)%n;};
 if(row==SetDate){
   if(field==0)t.day=wrap(int(t.day)+delta,1,WallClock::daysInMonth(t.year,t.month));
   else if(field==1)t.month=wrap(int(t.month)+delta,1,12);
   else t.year=wrap(t.year+delta,2024,2099);
   const unsigned last=WallClock::daysInMonth(t.year,t.month);
   if(t.day>last)t.day=last;
 }else{
   if(field==0)t.hour=wrap(int(t.hour)+delta,0,23);
   else t.minute=wrap(int(t.minute)+delta,0,59);
 }
}
}  // namespace PauseMenu

enum class SysAction{Menu,Close,Sleep,PowerOff,Quit};

// The settings page inside the open strip. Returns Menu to go back to the list, or
// Sleep/PowerOff when POWER (or a long idle) ends the menu.
static SysAction settingsPage(GameCanvas16& view,const uint16_t* shade,uint32_t& inputAt){
 using namespace PauseMenu;
 SettingsView v;
 bool repaint=true;
 Hardware::clear();
 while(true){
   const uint32_t now=millis();
   if(v.editing<0){
     const auto live=Clock::local();
     if(live.minute!=v.shown.minute||live.day!=v.shown.day||repaint){v.shown=live;v.days=Clock::daysTogether();v.since=Clock::since;repaint=true;}
   }
   if(Hardware::take(Controls::Power)){
     const PowerPress press=powerGesture();
     if(press==PowerPress::Short)return SysAction::Sleep;
     if(press==PowerPress::Long)return SysAction::PowerOff;
     repaint=true;inputAt=now;
   }
   if(Hardware::take(Controls::Menu))return SysAction::Close;
   int move=Hardware::menuDelta(false);
   if(Hardware::take(Controls::Up))--move;
   if(Hardware::take(Controls::Down))++move;
   int side=0;
   if(Hardware::take(Controls::Left))--side;
   if(Hardware::take(Controls::Right))++side;
   const bool a=Hardware::take(Controls::A),b=Hardware::take(Controls::B);
   if(move||side||a||b){inputAt=now;repaint=true;}
   if(v.editing>=0){
     // Up raises the value, like a spinner.
     if(move){stepField(v.shown,v.editing,v.field,-move);gameTone(BUZZER,660,12);}
     if(side){v.field=(v.field+side+fieldCount(v.editing))%fieldCount(v.editing);gameTone(BUZZER,660,12);}
     if(b){v.editing=-1;v.field=0;gameTone(BUZZER,440,30);}
     else if(a){
       Clock::setTo(v.shown);
       v.editing=-1;v.field=0;v.days=Clock::daysTogether();v.since=Clock::since;
       gameTone(BUZZER,1320,60);
     }
   }else{
     if(b)return SysAction::Menu;
     if(move){v.selected=((v.selected+move)%setRows+setRows)%setRows;gameTone(BUZZER,660,12);}
     if(a){
       if(v.selected==SetBack)return SysAction::Menu;
       v.editing=v.selected;v.field=0;v.shown=Clock::local();
       gameTone(BUZZER,880,40);
     }
   }
   if(now-inputAt>=menuIdleMs)return SysAction::Sleep;
   if(repaint){
     memcpy(view.getBuffer(),shade,320*240*2);
     drawSettings(view,v,panelX);
     tft.drawRGBBitmap(0,0,view.getBuffer(),320,240);
     repaint=false;
   }
   delay(8);
 }
}

// MENU (or a return from sleep) inside a game: the frozen frame is dimmed and the menu
// strip slides in over it from the right. under = the screen as the game left it.
static SysAction pauseMenu(const uint16_t* under){
 using namespace PauseMenu;
 GameCanvas16 shade(320,240),view(320,240);
 if(!shade.getBuffer()||!view.getBuffer())return SysAction::Close;
 darken(under,shade.getBuffer());
 const bool inGame=gameRunning;
 const int count=rows(inGame);
 int selected=Continue;
 Hardware::clear();
 const uint32_t opened=millis();
 uint32_t inputAt=opened;
 bool repaint=true;
 auto show=[&](int x){
   memcpy(view.getBuffer(),shade.getBuffer(),320*240*2);
   draw(view,inGame,selected,x);
   tft.drawRGBBitmap(0,0,view.getBuffer(),320,240);
 };
 // Open: fade, slide, rows one by one. Keys pressed meanwhile wait in the queue.
 while(true){
   const bool done=composeOpen(view,under,shade.getBuffer(),inGame,selected,int(millis()-opened));
   tft.drawRGBBitmap(0,0,view.getBuffer(),320,240);
   if(done)break;
   delay(UiMotion::frameMs);
 }
 SysAction result=SysAction::Close;
 while(true){
   const uint32_t now=millis();
   if(Hardware::take(Controls::Power)){
     const PowerPress press=powerGesture();
     if(press==PowerPress::Short){result=SysAction::Sleep;break;}
     if(press==PowerPress::Long){result=SysAction::PowerOff;break;}
     repaint=true;inputAt=now;
   }
   if(Hardware::take(Controls::B)||Hardware::take(Controls::Menu))break;
   int move=Hardware::menuDelta(false);
   if(Hardware::take(Controls::Up))--move;
   if(Hardware::take(Controls::Down))++move;
   int side=0;
   if(Hardware::take(Controls::Left))--side;
   if(Hardware::take(Controls::Right))++side;
   if(move){selected=((selected+move)%count+count)%count;repaint=true;inputAt=now;gameTone(BUZZER,660,12);}
   if(side){
     inputAt=now;repaint=true;
     if(selected==Volume){systemMuted=false;systemVolume=constrain(int(systemVolume)+side*10,0,100);applyVolume();gameTone(BUZZER,880,40);}
     else if(selected==Sound){systemMuted=!systemMuted;applyVolume();if(!systemMuted)gameTone(BUZZER,880,40);}
   }
   if(Hardware::take(Controls::A)){
     inputAt=now;
     if(selected==Continue)break;
     if(selected==Volume){systemMuted=false;systemVolume=systemVolume>=100?0:systemVolume+10;applyVolume();gameTone(BUZZER,880,40);repaint=true;}
     if(selected==Sound){systemMuted=!systemMuted;applyVolume();if(!systemMuted)gameTone(BUZZER,880,40);repaint=true;}
     if(selected==Sleep){result=SysAction::Sleep;break;}
     if(selected==Settings){
       const SysAction next=settingsPage(view,shade.getBuffer(),inputAt);
       if(next!=SysAction::Menu){result=next;break;}
       Hardware::clear();repaint=true;
     }
     if(selected==Quit){result=SysAction::Quit;break;}
   }
   // A forgotten pause menu should not drain the battery.
   if(now-inputAt>=menuIdleMs){result=SysAction::Sleep;break;}
   if(repaint){show(panelX);repaint=false;}
   delay(8);
 }
 // Back to the game: the strip leaves and the colors return (systemSession then puts
 // the untouched frame back).
 if(result==SysAction::Close){
   const uint32_t closing=millis();
   while(true){
     const bool done=composeClose(view,under,shade.getBuffer(),inGame,selected,int(millis()-closing));
     tft.drawRGBBitmap(0,0,view.getBuffer(),320,240);
     if(done)break;
     delay(UiMotion::frameMs);
   }
 }
 Preferences p;if(p.begin("system",false)){p.putUChar("volume",systemVolume);p.putBool("mute",systemMuted);p.end();}
 return result;
}

// Everything POWER and MENU do, run while the game is frozen.
static void systemSession(bool fromPower){
 auto style=tft.saveStyle();
 gameNoTone(BUZZER);
 GameCanvas16 under(320,240);
 const bool kept=under.getBuffer()!=nullptr;
 if(kept)tft.copyFrame(under.getBuffer());
 SysAction next=SysAction::Menu;
 if(fromPower){
   const PowerPress press=powerGesture();
   next=press==PowerPress::Short?SysAction::Sleep:press==PowerPress::Long?SysAction::PowerOff:SysAction::Close;
 }
 while(true){
   if(next==SysAction::Menu){next=kept?pauseMenu(under.getBuffer()):SysAction::Close;continue;}
   if(next==SysAction::Sleep){
     sleepScreen();
     runStandby(true);
     // Unlocked again: a game waits behind its pause menu, anything else just comes back.
     next=gameRunning&&kept?SysAction::Menu:SysAction::Close;
     continue;
   }
   if(next==SysAction::PowerOff){powerOff();next=kept?SysAction::Menu:SysAction::Close;continue;}
   if(next==SysAction::Quit){gamesMenuRequested=true;quitToMenu=true;break;}
   if(kept)tft.drawRGBBitmap(0,0,under.getBuffer(),320,240);
   break;
 }
 tft.restoreStyle(style);
 waitReleased();
}

static void systemService(){
 if(!Hardware::running||gamesMenuRequested)return;
 Clock::tick();
 const bool power=Hardware::take(Controls::Power);
 const bool menu=!power&&Hardware::take(Controls::Menu);
 if(!power&&!menu)return;
 clockHold=gameMillis();clockPaused=true;
 const uint32_t start=millis();
 systemSession(power);
 pausedMs+=millis()-start;clockPaused=false;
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
static void gameDelay(unsigned long ms){systemService();petTick();delay(ms);}
