#pragma once
#include <stdint.h>
namespace Controls {
enum Key : uint16_t { Up=1, Down=2, Left=4, Right=8, A=16, B=32, Menu=64, Power=128 };
struct Angle {
  bool ready=false; uint16_t raw=0; int64_t total=0; float speed=0; uint32_t at=0;
  int update(uint16_t next,uint32_t now) {
    next&=4095;
    if(!ready){ready=true;raw=next;at=now;speed=0;return 0;}
    int d=int(next)-int(raw); if(d>2048)d-=4096; if(d< -2048)d+=4096;
    const uint32_t dt=now-at; raw=next;at=now;total+=d;
    if(dt) speed=float(d)*360000.0f/(4096.0f*dt);
    return d;
  }
  void disconnect(){ready=false;speed=0;}
  float angleDegrees() const {return raw*360.0f/4096;}
};
struct Debounce {
  uint16_t held=0,candidate=0; uint32_t changed[8]={};
  uint16_t update(uint16_t raw,uint32_t now){
    uint16_t pressed=0;
    for(int i=0;i<8;i++){const uint16_t bit=1u<<i;
      if((raw^candidate)&bit){candidate^=bit;changed[i]=now;}
      if(((held^candidate)&bit)&&uint32_t(now-changed[i])>=12){held^=bit;if(held&bit)pressed|=bit;}
    }return pressed;
  }
  int x() const{return !!(held&Right)-!!(held&Left);}
  int y() const{return !!(held&Down)-!!(held&Up);}
};
}
