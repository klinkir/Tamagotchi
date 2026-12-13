#pragma once
// ESP32 NVS (Preferences) for the emulator. Every value is kept as bytes under
// "namespace/key" and the whole store is written to tamagotchi_save.dat next to the .exe
// on each change, so the pet, records and checkpoints survive closing the window.
#include <map>
#include <iterator>
#include <string>
#include <vector>
#include <mutex>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include "emu.h"

class Preferences {
 using Store=std::map<std::string,std::vector<uint8_t>>;
 std::string ns;
 static std::recursive_mutex& lock(){static std::recursive_mutex m;return m;}
 static std::string path(){return std::string(Emu::homeDir())+"tamagotchi_save.dat";}
 static Store& store(){
  static Store s;static bool loaded=false;
  if(!loaded){loaded=true;load(s);}
  return s;
 }
 static void load(Store& s){
  FILE* f=fopen(path().c_str(),"rb");if(!f)return;
  uint32_t n=0;
  if(fread(&n,4,1,f)==1)for(uint32_t i=0;i<n;i++){
   uint32_t kl=0,vl=0;if(fread(&kl,4,1,f)!=1||kl>4096)break;
   std::string k(kl,'\0');if(fread(&k[0],1,kl,f)!=kl)break;
   if(fread(&vl,4,1,f)!=1||vl>(1u<<24))break;
   std::vector<uint8_t> v(vl);if(vl&&fread(v.data(),1,vl,f)!=vl)break;
   s[k]=std::move(v);
  }
  fclose(f);
 }
 static void save(){
  const std::string p=path(),tmp=p+".tmp";
  FILE* f=fopen(tmp.c_str(),"wb");if(!f)return;
  const Store& s=store();uint32_t n=uint32_t(s.size());fwrite(&n,4,1,f);
  for(const auto& e:s){uint32_t kl=uint32_t(e.first.size()),vl=uint32_t(e.second.size());
   fwrite(&kl,4,1,f);fwrite(e.first.data(),1,kl,f);fwrite(&vl,4,1,f);if(vl)fwrite(e.second.data(),1,vl,f);}
  fclose(f);
  ::remove(p.c_str());::rename(tmp.c_str(),p.c_str());
 }
 std::string full(const char* k) const {return ns+"/"+k;}
 template<class T> T get(const char* k,T d) const {
  std::lock_guard<std::recursive_mutex> g(lock());
  auto it=store().find(full(k));if(it==store().end()||it->second.size()!=sizeof(T))return d;
  T v;memcpy(&v,it->second.data(),sizeof(T));return v;
 }
 template<class T> size_t put(const char* k,T v){
  std::lock_guard<std::recursive_mutex> g(lock());
  auto& slot=store()[full(k)];slot.assign((const uint8_t*)&v,(const uint8_t*)&v+sizeof(T));save();return sizeof(T);
 }
public:
 // Writes directly to the store; used by the emulator to set the clock on first start.
 static void seed(const char* space,const char* key,const void* data,size_t n){
  std::lock_guard<std::recursive_mutex> g(lock());
  auto& slot=store()[std::string(space)+"/"+key];slot.assign((const uint8_t*)data,(const uint8_t*)data+n);save();
 }
 static bool has(const char* space,const char* key){
  std::lock_guard<std::recursive_mutex> g(lock());
  return store().count(std::string(space)+"/"+key)!=0;
 }
 bool begin(const char* space,bool=false,const char* =nullptr){ns=space?space:"";return true;}
 void end(){ns.clear();}
 bool isKey(const char* k){std::lock_guard<std::recursive_mutex> g(lock());return store().count(full(k))!=0;}
 bool remove(const char* k){std::lock_guard<std::recursive_mutex> g(lock());bool had=store().erase(full(k))!=0;if(had)save();return had;}
 bool clear(){
  std::lock_guard<std::recursive_mutex> g(lock());const std::string pre=ns+"/";
  for(auto it=store().begin();it!=store().end();)it=it->first.compare(0,pre.size(),pre)==0?store().erase(it):std::next(it);
  save();return true;
 }
 uint8_t getUChar(const char* k,uint8_t d=0){return get(k,d);}
 size_t putUChar(const char* k,uint8_t v){return put(k,v);}
 int8_t getChar(const char* k,int8_t d=0){return get(k,d);}
 size_t putChar(const char* k,int8_t v){return put(k,v);}
 uint16_t getUShort(const char* k,uint16_t d=0){return get(k,d);}
 size_t putUShort(const char* k,uint16_t v){return put(k,v);}
 int16_t getShort(const char* k,int16_t d=0){return get(k,d);}
 size_t putShort(const char* k,int16_t v){return put(k,v);}
 uint32_t getUInt(const char* k,uint32_t d=0){return get(k,d);}
 size_t putUInt(const char* k,uint32_t v){return put(k,v);}
 int32_t getInt(const char* k,int32_t d=0){return get(k,d);}
 size_t putInt(const char* k,int32_t v){return put(k,v);}
 uint32_t getULong(const char* k,uint32_t d=0){return get(k,d);}
 size_t putULong(const char* k,uint32_t v){return put(k,v);}
 int32_t getLong(const char* k,int32_t d=0){return get(k,d);}
 size_t putLong(const char* k,int32_t v){return put(k,v);}
 int64_t getLong64(const char* k,int64_t d=0){return get(k,d);}
 size_t putLong64(const char* k,int64_t v){return put(k,v);}
 uint64_t getULong64(const char* k,uint64_t d=0){return get(k,d);}
 size_t putULong64(const char* k,uint64_t v){return put(k,v);}
 float getFloat(const char* k,float d=0){return get(k,d);}
 size_t putFloat(const char* k,float v){return put(k,v);}
 bool getBool(const char* k,bool d=false){return get<uint8_t>(k,d)!=0;}
 size_t putBool(const char* k,bool v){return put<uint8_t>(k,v?1:0);}
 size_t getBytesLength(const char* k){std::lock_guard<std::recursive_mutex> g(lock());auto it=store().find(full(k));return it==store().end()?0:it->second.size();}
 size_t getBytes(const char* k,void* out,size_t n){
  std::lock_guard<std::recursive_mutex> g(lock());
  auto it=store().find(full(k));if(it==store().end()||it->second.size()>n)return 0;
  memcpy(out,it->second.data(),it->second.size());return it->second.size();
 }
 size_t putBytes(const char* k,const void* data,size_t n){
  std::lock_guard<std::recursive_mutex> g(lock());
  auto& slot=store()[full(k)];slot.assign((const uint8_t*)data,(const uint8_t*)data+n);save();return n;
 }
};
