#pragma once
#if defined(CONFIG_IDF_TARGET_ESP32P4) && defined(ARDUINO_ARCH_ESP32)
#include <esp_heap_caps.h>
class GameCanvas16 : public GFXcanvas16 {
public:
 GameCanvas16(uint16_t w,uint16_t h):GFXcanvas16(w,h,false){
   buffer=(uint16_t*)heap_caps_calloc(size_t(w)*h,2,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
   if(!buffer)buffer=(uint16_t*)calloc(size_t(w)*h,2);
   buffer_owned=true;
 }
};
class GameCanvas1 : public GFXcanvas1 {
public:
 GameCanvas1(uint16_t w,uint16_t h):GFXcanvas1(w,h,false){
   buffer=(uint8_t*)heap_caps_calloc(size_t((w+7)/8)*h,1,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
   if(!buffer)buffer=(uint8_t*)calloc(size_t((w+7)/8)*h,1);
   buffer_owned=true;
 }
};
#else
using GameCanvas16=GFXcanvas16;
using GameCanvas1=GFXcanvas1;
#endif
