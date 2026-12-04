#pragma once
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
#ifdef WOKWI_SIM
// Wokwi has no AS5600 part: a KY-040 encoder stands in for the dial in the simulator build only.
// One detent equals 128 raw AS5600 units, i.e. one menu step.
static volatile int32_t simTicks=0;static volatile uint32_t simEdge=0;
static void IRAM_ATTR simTurn(){const uint32_t now=micros();if(now-simEdge<2000)return;simEdge=now;simTicks+=digitalRead(SIM_ENC_DT)==HIGH?1:-1;}
static void beginSimDial(){pinMode(SIM_ENC_CLK,INPUT_PULLUP);pinMode(SIM_ENC_DT,INPUT_PULLUP);attachInterrupt(digitalPinToInterrupt(SIM_ENC_CLK),simTurn,FALLING);}
static bool readAngle(uint16_t &angle){angle=uint16_t(simTicks*128)&4095;return true;}
#else
static void beginSimDial(){}
static bool readAngle(uint16_t &angle){
 Wire.beginTransmission(0x36);Wire.write(0x0b);if(Wire.endTransmission(false))return false;
 if(Wire.requestFrom(uint8_t(0x36),uint8_t(3))!=3)return false;
 uint8_t status=Wire.read(),high=Wire.read(),low=Wire.read();
 if(!(status&0x20)||(status&0x18))return false;angle=((high&15)<<8)|low;return true;
}
#endif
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
   if(mpuOk&&now-sensorAt>=20){sensorAt=now;sensors_event_t a,g,t;mpu.getEvent(&a,&g,&t);portENTER_CRITICAL(&lock);state.accel=a;state.gyro=g;state.temp=t;portEXIT_CRITICAL(&lock);}
   // Up to two bands (~4 ms at 40 MHz) between input polls; sleep a tick only when the screen is idle.
   int sent=0;for(int i=0;i<P4Display::BANDS&&sent<2&&tft.pending();i++)if(tft.flushBand())sent++;
   if(!sent)vTaskDelay(1); }
}
static void begin(){
 for(int p:pins)pinMode(p,INPUT_PULLUP);
 pinMode(54,OUTPUT);digitalWrite(54,LOW); // C6 radio held in reset; no networking in this firmware.
 Wire.setClock(400000);Wire.setTimeOut(10);beginSimDial();
 Resources::begin();Speaker::begin();
 running=xTaskCreatePinnedToCore(task,"hardware",4096,nullptr,2,nullptr,0)==pdPASS;
 if(!running)Serial.println("Hardware worker could not start");
}
static void suspend(){if(running){pause=true;while(!parked.load())delay(1);}Speaker::suspend();}
static void resume(){Speaker::resume();clear();pause=false;}
}
