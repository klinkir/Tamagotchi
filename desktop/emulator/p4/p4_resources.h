#pragma once
// Emulator version of include/p4_resources.h: the microSD card is the "sdcard" folder
// next to the .exe. Same .tgr format and checks; without the folder the built-in art is used.
#include <cstdio>
#include <string>
#include "emu.h"
namespace Resources {
static bool mounted=false;
static uint32_t crc(const uint8_t* p,size_t n){uint32_t c=0xffffffff;while(n--){c^=*p++;for(int i=0;i<8;i++)c=(c>>1)^(0xedb88320u&-(c&1));}return ~c;}
static std::string path(const char* name){return std::string(Emu::homeDir())+"sdcard"+name;}
static void begin(){
 FILE* f=fopen(path("/tamagotchi/pour_cover.tgr").c_str(),"rb");
 mounted=f!=nullptr;if(f)fclose(f);
}
static void suspend(){}
static void* load(const char* name,const void* fallback,size_t size){
 void* out=malloc(size);if(!out)return nullptr;
 bool valid=false;
 if(mounted){
   if(FILE* f=fopen(path(name).c_str(),"rb")){
     uint32_t header[3];
     fseek(f,0,SEEK_END);const long total=ftell(f);fseek(f,0,SEEK_SET);
     if(total==long(size+12)&&fread(header,4,3,f)==3&&header[0]==0x31524754&&header[1]==size&&fread(out,1,size,f)==size)
       valid=crc((uint8_t*)out,size)==header[2];
     fclose(f);
   }
 }
 if(!valid)memcpy(out,fallback,size);
 return out;
}
}
