#pragma once
// Emulator version of include/p4_hardware.h. The input worker is the same code as on the
// console (debounce, key presses, D-pad repeat, AS5600 dial in 128-unit steps); only the
// sources differ: keys come from the keyboard, the dial angle from Q/E and the mouse wheel.
#include "input_core.h"
#include <atomic>
#include <esp_sleep.h>
#include "p4_audio.h"
#include "p4_resources.h"
namespace Hardware {
struct Snapshot {uint16_t held=0; uint16_t angle=0; float degrees=0,speed=0; int8_t x=0,y=0; bool magnet=false; sensors_event_t accel={},gyro={},temp={};};
static Snapshot state;
static portMUX_TYPE lock=portMUX_INITIALIZER_UNLOCKED;
static uint8_t presses[8]={};static int32_t dial=0,nav=0;static bool gate=true;
static std::atomic<bool> pause{false},parked{false};
static bool running=false;
static const int pins[]={DPAD_UP,DPAD_DOWN,DPAD_LEFT,DPAD_RIGHT,BUTTON_A,BUTTON_B,BUTTON_MENU,BUTTON_POWER};
static uint16_t rawKeys(){uint16_t r=0;for(int i=0;i<8;i++)if(digitalRead(pins[i])==LOW)r|=1u<<i;return r;}
static Snapshot snapshot(){portENTER_CRITICAL(&lock);Snapshot s=state;portEXIT_CRITICAL(&lock);return s;}
static bool take(uint16_t key){int i=0;while((1u<<i)!=key&&i<7)i++;portENTER_CRITICAL(&lock);bool v=presses[i]>0;if(v)--presses[i];portEXIT_CRITICAL(&lock);return v;}
static void clear(){portENTER_CRITICAL(&lock);memset(presses,0,sizeof(presses));dial=nav=0;gate=true;portEXIT_CRITICAL(&lock);}
static int menuDelta(bool useDpad=true){portENTER_CRITICAL(&lock);int d=dial/128;dial-=d*128;if(useDpad)d+=nav;nav=0;portEXIT_CRITICAL(&lock);return d;}
static float dialDelta(){portENTER_CRITICAL(&lock);float d=dial/128.0f;dial=nav=0;portEXIT_CRITICAL(&lock);return d;}
static bool readAngle(uint16_t &angle){angle=Emu::dialAngle()&4095;return true;}
static void task(void*){
 Controls::Debounce keys;Controls::Angle angle;uint32_t sensorAt=0,angleAt=0,repeatAt=0;int previousDir=0;
 for(;;){
   if(pause){parked=true;vTaskDelay(1);continue;}parked=false;
   uint32_t now=millis();uint16_t raw=rawKeys(),edge=keys.update(raw,now);
   int dir=keys.y()?keys.y():keys.x();int step=0;
   if(dir!=previousDir){previousDir=dir;repeatAt=now+400;step=dir;}
   else if(dir&&int32_t(now-repeatAt)>=0){step=dir;repeatAt=now+120;}
   portENTER_CRITICAL(&lock);
   state.held=keys.held;state.x=keys.x();state.y=keys.y();
   if(gate){if(!raw&&!keys.held)gate=false;}else{for(int i=0;i<8;i++)if((edge&(1u<<i))&&presses[i]<8)presses[i]++;nav+=step;}
   portEXIT_CRITICAL(&lock);
   if(now-angleAt>=4){angleAt=now;uint16_t value;bool ok=readAngle(value);int d=0;if(ok)d=angle.update(value,now);else angle.disconnect();
     portENTER_CRITICAL(&lock);state.magnet=ok;state.angle=angle.raw;state.degrees=angle.angleDegrees();state.speed=angle.speed;if(!gate)dial+=d;portEXIT_CRITICAL(&lock);}
   (void)sensorAt;   vTaskDelay(1);
 }
}
static void begin(){
 Resources::begin();Speaker::begin();
 running=xTaskCreatePinnedToCore(task,"hardware",4096,nullptr,2,nullptr,0)==pdPASS;
}
static void suspend(){if(running){pause=true;while(!parked.load())delay(1);}Speaker::suspend();}
static void resume(){Speaker::resume();clear();pause=false;}
}
