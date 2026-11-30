#pragma once
#include "Arduino.h"
class Preferences {std::string space;public:
inline static std::map<std::string,unsigned> m;
inline static std::map<std::string,std::vector<uint8_t>> blobs;
bool begin(const char* s,bool){space=s;return true;} void end(){space.clear();}
unsigned getUInt(const char*k,unsigned d){auto i=m.find(space+"/"+k);return i==m.end()?d:i->second;}
size_t putUInt(const char*k,unsigned n){m[space+"/"+k]=n;return 4;}
uint8_t getUChar(const char*k,uint8_t d){return getUInt(k,d);}
void putUChar(const char*k,uint8_t n){putUInt(k,n);}
size_t getBytesLength(const char*k){return blobs[space+"/"+k].size();}
size_t getBytes(const char*k,void*out,size_t n){auto&v=blobs[space+"/"+k];if(v.size()!=n)return 0;memcpy(out,v.data(),n);return n;}
size_t putBytes(const char*k,const void*data,size_t n){auto*p=(const uint8_t*)data;blobs[space+"/"+k]=std::vector<uint8_t>(p,p+n);return n;}
};
