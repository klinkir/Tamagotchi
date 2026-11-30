#pragma once
#include <SD_MMC.h>
namespace Resources {
static bool mounted=false;
static uint32_t crc(const uint8_t* p,size_t n){uint32_t c=0xffffffff;while(n--){c^=*p++;for(int i=0;i<8;i++)c=(c>>1)^(0xedb88320u&-(c&1));}return ~c;}
static void begin(){
 pinMode(SD_POWER,OUTPUT);digitalWrite(SD_POWER,HIGH);delay(10);
 SD_MMC.setPins(43,44,39,40,41,42);
 mounted=SD_MMC.begin("/sdcard",false,false,SDMMC_FREQ_DEFAULT,4);
 if(!mounted){SD_MMC.end();digitalWrite(SD_POWER,LOW);}
}
static void suspend(){if(mounted)SD_MMC.end();mounted=false;digitalWrite(SD_POWER,LOW);}
// A complete resource is validated before publishing its pointer; never SD I/O in a frame.
static void* load(const char* name,const void* fallback,size_t size){
 void* out=heap_caps_malloc(size,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);if(!out)return nullptr;
 bool valid=false;
 if(mounted){File f=SD_MMC.open(name,FILE_READ);uint32_t header[3];
   if(f&&f.size()==size+12&&f.read((uint8_t*)header,12)==12&&header[0]==0x31524754&&header[1]==size&&f.read((uint8_t*)out,size)==size)valid=crc((uint8_t*)out,size)==header[2];
   f.close();}
 if(!valid)memcpy(out,fallback,size);
 return out;
}
}
