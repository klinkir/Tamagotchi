#pragma once
// Arduino-ESP32 API for the Windows emulator: just what the firmware uses.
// Time is real (millis since start), delay() sleeps, pins read the keyboard (emu.h).
#include <cstdint>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <cstdarg>
#include <cmath>
#include <ctime>
#include <string>
#include <atomic>
#include <mutex>
#include <type_traits>
#include "emu.h"

#define ARDUINO_EMULATOR 1
#define PROGMEM
#define IRAM_ATTR
#define DRAM_ATTR
#define PSTR(s) (s)
#define F(s) (s)
#define pgm_read_byte(p) (*(const uint8_t*)(p))
#define pgm_read_word(p) (*(const uint16_t*)(p))
#define pgm_read_dword(p) (*(const uint32_t*)(p))
#define HIGH 1
#define LOW 0
#define INPUT 1
#define INPUT_PULLUP 2
#define OUTPUT 3
#define FALLING 4
#define RISING 5
#define CHANGE 6
#ifndef PI
#define PI 3.14159265358979323846
#endif
#define DEG_TO_RAD 0.017453292519943295
#define RAD_TO_DEG 57.29577951308232
#define constrain(x,a,b) ((x)<(a)?(a):((x)>(b)?(b):(x)))

typedef bool boolean;
typedef uint8_t byte;
using String=std::string;
class __FlashStringHelper;

// Arduino's min/max: mixed argument types are allowed and the usual promotion applies.
template<class A,class B> constexpr auto min(A a,B b)->typename std::common_type<A,B>::type{return b<a?b:a;}
template<class A,class B> constexpr auto max(A a,B b)->typename std::common_type<A,B>::type{return a<b?b:a;}
template<class T> constexpr T sq(T x){return x*x;}

inline unsigned long millis(){return Emu::millis();}
inline unsigned long micros(){return Emu::micros();}
inline void delay(unsigned long ms){Emu::sleepMs(ms);}
inline void delayMicroseconds(unsigned int us){if(us>=1000)Emu::sleepMs(us/1000);}
inline void yield(){Emu::sleepMs(0);}

inline void pinMode(int,int){}
inline int digitalRead(int pin){return Emu::pinLow(pin)?LOW:HIGH;}
inline void digitalWrite(int,int){}
inline int analogRead(int){return 0;}
inline int digitalPinToInterrupt(int p){return p;}
inline void attachInterrupt(int,void(*)(),int){}
inline void detachInterrupt(int){}
inline void tone(int,unsigned,unsigned long=0){}
inline void noTone(int){}

inline long random(long n){return n>0?long(Emu::random32()%uint32_t(n)):0;}
inline long random(long a,long b){return b>a?a+random(b-a):a;}
inline void randomSeed(unsigned long s){Emu::seed(uint32_t(s));}
inline float radians(float a){return a*float(DEG_TO_RAD);}
inline float degrees(float a){return a*float(RAD_TO_DEG);}
inline long map(long x,long a,long b,long c,long d){return (x-a)*(d-c)/(b-a)+c;}

// ---- FreeRTOS, as far as the firmware uses it. One tick is one millisecond.
typedef int BaseType_t;
typedef unsigned TickType_t;
typedef void* TaskHandle_t;
#define pdPASS 1
#define pdFAIL 0
#define portMAX_DELAY 0xffffffffu
#define portTICK_PERIOD_MS 1
#define pdMS_TO_TICKS(ms) (TickType_t(ms))
struct portMUX_TYPE {std::recursive_mutex m;};
#define portMUX_INITIALIZER_UNLOCKED {}
inline void portENTER_CRITICAL(portMUX_TYPE* m){m->m.lock();}
inline void portEXIT_CRITICAL(portMUX_TYPE* m){m->m.unlock();}
inline void portENTER_CRITICAL_ISR(portMUX_TYPE* m){m->m.lock();}
inline void portEXIT_CRITICAL_ISR(portMUX_TYPE* m){m->m.unlock();}
inline void vTaskDelay(TickType_t t){Emu::sleepMs(t);}
inline BaseType_t xTaskCreatePinnedToCore(void(*fn)(void*),const char*,unsigned,void* arg,unsigned,TaskHandle_t*,int){
 Emu::startThread(fn,arg);return pdPASS;
}

#include "Print.h"
#include "esp_heap_caps.h"
