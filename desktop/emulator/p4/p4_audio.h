#pragma once
// Emulator version of include/p4_audio.h: the same Speaker API and the same synthesis
// (16 kHz mono, sine tones, PCM clips scaled by volume), played through the PC sound card.
#include <atomic>
#include <cmath>
#include "emu.h"
namespace Speaker {
static std::atomic<int> hz{0},volume{60};
static std::atomic<uint32_t> until{0};
static std::atomic<bool> muted{false},paused{false},parked{false};
static bool ready=false;
static portMUX_TYPE pcmLock=portMUX_INITIALIZER_UNLOCKED;
static const int16_t* clip=nullptr;
static uint32_t clipCount=0,clipOffset=0;
static uint32_t phase=0;
static void playPCM(const int16_t* samples,uint32_t count){
 portENTER_CRITICAL(&pcmLock);clip=samples;clipCount=count;clipOffset=0;portEXIT_CRITICAL(&pcmLock);
}
// Runs on the audio thread: one block of 16 kHz samples.
static void fill(int16_t* out,int count){
 for(int done=0;done<count;){
   int f=hz.load();const uint32_t end=until.load();
   if(end&&int32_t(Emu::millis()-end)>=0){hz=0;f=0;}
   uint32_t length=0;const int16_t* samples=nullptr;
   const int n=min(64,count-done);
   portENTER_CRITICAL(&pcmLock);
   if(!paused&&clipOffset<clipCount){length=min(uint32_t(n),clipCount-clipOffset);samples=clip+clipOffset;clipOffset+=length;}
   portEXIT_CRITICAL(&pcmLock);
   int16_t* o=out+done;done+=n;
   if(paused||muted||volume==0||(!length&&f<=0)){for(int i=0;i<n;i++)o[i]=0;parked=paused.load();continue;}
   parked=false;
   const uint32_t step=uint32_t((uint64_t(f>0?f:0)<<32)/16000);
   const int v=volume.load();
   for(int i=0;i<n;i++){
     phase+=step;const float angle=phase*(6.28318530718f/4294967296.0f);
     o[i]=samples?(i<int(length)?int16_t(int(samples[i])*v/100):0):int16_t(sinf(angle)*v*100);
   }
 }
}
static void begin(){ready=true;Emu::startAudio(fill);}
static void tone(unsigned frequency,unsigned duration){if(!ready)return;until=duration?Emu::millis()+duration:0;hz=int(frequency);}
static void stop(){hz=0;playPCM(nullptr,0);}
static void suspend(){if(!ready)return;paused=true;}
static void resume(){if(!ready)return;paused=false;}
}
