#pragma once
#ifdef REAL_P4
#include "standby_screen.h"
#include "reward_room.h"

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

// The lock screen. returnAfter=false (boot): unlocking opens the games menu.
// returnAfter=true (woken from sleep somewhere): unlocking returns to that place.
static void runStandby(bool returnAfter){
 if(!tft.ready)return;
 gameNoTone(BUZZER);
 Hardware::clear();
 Standby::Wake wake;
 Standby::EyeMotion motion;
 const auto displayData=Standby::DisplayData::randomExample();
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
   const bool power=(visited&&fromRoom==RoomExit::Power)||Hardware::take(Controls::Power);
   const bool idle=millis()-inputAt>=standbyIdleMs;
   if(power||idle){
     const PowerPress press=power?powerGesture():PowerPress::Short;
     if(press==PowerPress::Cancel){inputAt=millis();continue;}
     if(press==PowerPress::Long)powerOff();
     else sleepScreen();
     // Back from sleep (or a failed power-off): the lock screen starts over, eyes closed.
     wake={};
     motion={};
     openGames=false;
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
constexpr uint16_t rgb(uint8_t r,uint8_t g,uint8_t b){return uint16_t(((r&0xF8)<<8)|((g&0xFC)<<3)|(b>>3));}
constexpr uint16_t panel=rgb(32,35,41),line=rgb(84,88,98),text=rgb(214,210,200),
  dim=rgb(112,116,124),select=rgb(58,63,74),accent=rgb(214,182,106);
enum Item{Continue,Volume,Sound,Sleep,PowerOff,Quit,itemCount};
constexpr int panelX=60,panelW=200,rowH=24,titleH=38,slideMs=200;
inline int rows(bool inGame){return inGame?itemCount:itemCount-1;}
inline int panelH(bool inGame){return titleH+rows(inGame)*rowH+10;}

// About 37% brightness: the game stays visible but clearly frozen behind the menu.
inline void darken(const uint16_t* src,uint16_t* dst){
 for(int i=0;i<320*240;++i){const uint16_t c=src[i];dst[i]=((c>>2)&0x39E7)+((c>>3)&0x18E3);}
}

template<typename D>
void draw(D& d,bool inGame,int selected,int y){
 const int h=panelH(inGame);
 d.fillRoundRect(panelX,y,panelW,h,8,panel);
 d.drawRoundRect(panelX,y,panelW,h,8,line);
 d.setTextWrap(false);
 d.setTextSize(2);d.setTextColor(text);
 const char* title=inGame?"PAUSED":"MENU";
 d.setCursor(panelX+(panelW-int(strlen(title))*12)/2,y+12);d.print(title);
 d.drawFastHLine(panelX+70,y+32,60,accent);
 static const char* const labels[]={"CONTINUE","VOLUME","SOUND","SLEEP","POWER OFF","QUIT GAME"};
 for(int i=0;i<rows(inGame);++i){
   const int ry=y+titleH+i*rowH;
   const bool on=i==selected;
   if(on){d.fillRoundRect(panelX+8,ry,panelW-16,rowH-2,4,select);d.fillRect(panelX+8,ry+4,3,rowH-10,accent);}
   d.setTextColor(on?text:dim);
   d.setCursor(panelX+18,ry+4);
   d.print(i==Continue&&!inGame?"BACK":labels[i]);
   if(i==Volume){
     const int level=systemMuted?0:systemVolume/10;
     for(int s=0;s<10;++s)
       d.fillRect(panelX+108+s*8,ry+6+(9-s)/2,6,12-(9-s)/2,s<level?(on?accent:text):line);
   }else if(i==Sound){
     const char* state=systemMuted?"OFF":"ON";
     d.setCursor(panelX+panelW-18-int(strlen(state))*12,ry+4);d.print(state);
   }
 }
 d.setTextSize(1);d.setTextColor(dim);
 const char* hint="A: OK   B: BACK   < >: VOLUME";
 d.setCursor((320-int(strlen(hint))*6)/2,y+h+8);d.print(hint);
}
}  // namespace PauseMenu

enum class SysAction{Menu,Close,Sleep,PowerOff,Quit};

// MENU (or a return from sleep) inside a game: the frozen frame is dimmed and the menu
// slides up over it. under = the screen as the game left it.
static SysAction pauseMenu(const uint16_t* under){
 using namespace PauseMenu;
 GameCanvas16 shade(320,240),view(320,240);
 if(!shade.getBuffer()||!view.getBuffer())return SysAction::Close;
 darken(under,shade.getBuffer());
 const bool inGame=gameRunning;
 const int count=rows(inGame),restY=(240-panelH(inGame)-14)/2;
 int selected=Continue;
 Hardware::clear();
 const uint32_t opened=millis();
 uint32_t inputAt=opened;
 bool repaint=true;
 auto show=[&](int y){
   memcpy(view.getBuffer(),shade.getBuffer(),320*240*2);
   draw(view,inGame,selected,y);
   tft.drawRGBBitmap(0,0,view.getBuffer(),320,240);
 };
 // Slide in.
 while(true){
   const int p=UiMotion::ease(millis()-opened,slideMs);
   show(240-(240-restY)*p/UiMotion::full);
   if(p==UiMotion::full)break;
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
     if(selected==PowerOff){result=SysAction::PowerOff;break;}
     if(selected==Quit){result=SysAction::Quit;break;}
   }
   // A forgotten pause menu should not drain the battery.
   if(now-inputAt>=menuIdleMs){result=SysAction::Sleep;break;}
   if(repaint){show(restY);repaint=false;}
   delay(8);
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
static void gameDelay(unsigned long ms){systemService();delay(ms);}
