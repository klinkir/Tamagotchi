#pragma once
#include <fstream>
#include <vector>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <cstdio>
#include <string>
#include <sstream>
#include <algorithm>
#include <functional>
#include <map>
using String=std::string;
class __FlashStringHelper {};
#define ARDUINO 100
#define PROGMEM
#define IRAM_ATTR
#define pgm_read_byte(p) (*(const uint8_t*)(p))
#define pgm_read_word(p) (*(const uint16_t*)(p))
#define min(a,b) ((a)<(b)?(a):(b))
#define max(a,b) ((a)>(b)?(a):(b))
#define constrain(x,a,b) ((x)<(a)?(a):((x)>(b)?(b):(x)))
#define HIGH 1
#define LOW 0
#define INPUT_PULLUP 2
#define OUTPUT 3
#define FALLING 4
#define PI 3.14159265358979323846
#define DEG_TO_RAD 0.017453292519943295
inline unsigned long fakeNow=1000;
inline std::function<void()> tick;
inline int pins[64]={};
inline unsigned long millis(){return fakeNow;}
inline unsigned long micros(){return fakeNow*1000;}
inline void delay(unsigned long n){fakeNow+=n;if(tick)tick();}
inline int digitalRead(int p){return pins[p];}
inline void pinMode(int,int){}
inline int digitalPinToInterrupt(int p){return p;}
inline void attachInterrupt(int,void(*)(),int){}
inline void tone(int,int,int=0){}
inline void noTone(int){}
inline long random(long n){return n>0?std::rand()%n:0;}
inline long random(long a,long b){return a+random(b-a);}
inline float radians(float a){return a*DEG_TO_RAD;}
