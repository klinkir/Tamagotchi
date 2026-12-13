#pragma once
#include "rb_game.h"

namespace rb {
// Pixel scenery shared by the station street and the lower courtyard.
class City {
  Gfx& a;
  int camera;
  float t;
  uint8_t black, ink, iron, wall, brick, rim, mist, haze, rain, gold, lit, rust, amber;
  void box(int x,int y,int w,int h,uint8_t c) { a.rect(x,y,w,h,c); }
  void line(int x,int y,int X,int Y,uint8_t c) { a.line(x,y,X,Y,c); }
  static unsigned hash(unsigned v) {
    v = (v ^ (v>>16))*0x7feb352du;
    v = (v ^ (v>>15))*0x846ca68bu;
    return v ^ (v>>16);
  }
  void wire(int x,int y,int w,int slope,int sag,uint8_t c) {
    int py=y;
    for(int i=1;i<=w;++i) {
      int ny=y+slope*i/w+(4*sag*i*(w-i))/(w*w);
      if(x+i>=0 && x+i<=320) line(x+i-1,py,x+i,ny,c);
      py=ny;
    }
  }
  void window(int x,int y,int w,int h,bool on,unsigned seed) {
    box(x-2,y-2,w+4,h+5,brick);
    box(x-1,y-1,w+2,h+3,black);
    box(x,y,w,h,on?rust:wall);
    if(on) {
      box(x+1,y+1,w-2,h-5,gold);
      box(x+2,y+2,w-4,h/3,lit);
      if(seed%3==0) {
        box(x+3,y+h-10,4,10,iron);
        box(x+4,y+h-12,2,2,iron);
      }
    } else {
      box(x+1,y+1,w-2,h/2,rim);
      for(int i=2;i<w-3;i+=5) line(x+i,y+1,x+i-2,y+5,brick);
    }
    box(x+w/2,y,2,h,ink);
    box(x,y+h/3,w,2,ink);
    box(x-4,y+h+1,w+8,2,rim);
    box(x-3,y+h+3,w+6,3,ink);
    if(seed%4==0) for(int j=0;j<h-4;j+=3) box(x,y+j,w,2,iron);
  }
  void house(int x,int y,int w,int id,bool live) {
    if(x>=325 || x+w< -5) return;
    uint8_t face=id%2?iron:wall;
    box(x,y,w,200-y,face);
    box(x,y,6,200-y,ink);
    box(x+w-7,y,7,200-y,ink);
    for(int i=0;i<130;++i) {
      unsigned h=hash(i+201*id);
      int bx=x+6+h%(w-20), by=y+8+(h>>10)%(186-y);
      box(bx,by,3+(h>>18)%7,1+i%3,i%4?brick:ink);
    }
    for(int row=y+6;row<151;row+=47) {
      box(x-3,row-5,w+6,5,ink);
      box(x-3,row-6,w+6,1,rim);
      for(int k=0;k<(w<60?1:3);++k) {
        int wx=x+12+(w-20)*k/3;
        unsigned seed=hash(81*id+row+17*k);
        bool on=(seed%5==1 || (live && seed%4==2));
        window(wx,row+3,16,27,on,seed);
        if(on && seed%4) a.addLight(wx+8,row+16,27,0.10f);
      }
      if((id+row)%3==0) {
        box(x-2,row+26,w+4,2,black);
        for(int j=x;j<x+w;j+=5) box(j,row+28,2,9,ink);
        box(x-2,row+37,w+4,4,black);
        box(x-2,row+36,w+4,1,rim);
      }
    }
    box(x+2,y,4,199-y,black);
    box(x+4,y,1,199-y,brick);
    for(int j=y+10;j<196;j+=28) box(x+1,j,7,3,ink);
    box(x,190,w,9,ink);
    if(w>75 && id%3==2) {
      // Recessed shopfront with a striped scalloped awning.
      box(x+8,137,w-17,62,black);
      for(int k=0;k<8;k++) {
        int u=x+11+k*11;
        box(u,148,9,29,live?gold:rim);
        box(u,162,9,15,live?rust:wall);
        box(u,157,9,2,ink);
        box(u,177,9,1,brick);
        if(k%3==1) box(u+1,167,4,10,iron);
        if(k==3 || k==4) box(u,178,9,16,wall);
      }
      for(int k=0;k<12;k++) {
        int bx=x+6+8*k;
        box(bx,129,8,17,k%2?brick:iron);
        box(bx+1,146,6,3,k%2?brick:iron);
        box(bx,130,8,1,rim);
      }
      box(x+7,180,w-15,2,rim);
      box(x+37,186,34,2,brick);
    }
  }
public:
  City(Gfx& gx,int cx,float time):a(gx),camera(cx),t(time) {
    black=a.col(0,8,16); ink=a.col(8,16,25); iron=a.col(16,24,33);
    wall=a.col(16,28,41); brick=a.col(33,45,66); rim=a.col(49,69,90);
    mist=a.col(49,85,99); haze=a.col(82,121,140); rain=a.col(107,138,148);
    gold=a.col(189,150,107); lit=a.col(255,219,148); rust=a.col(132,89,82); amber=a.col(239,142,66);
  }
  void district(bool live) {
    // Tall tenements fill the skyline behind an elevated tramway.
    box(0,0,320,200,haze);
    for(int i=0;i<18;i++) {
      int x=i*38-iround(camera*.21f)-8, y=hash(i)%54-21;
      if(x>320 || x< -40) continue;
      box(x,y,36,200,mist);
      box(x+3,y-17,6,18,mist);
      box(x+2,y-18,8,3,mist);
      box(x+24,y-9,3,9,mist);
      for(int j=0;j<4;++j) for(int k=0;k<9;++k) {
        unsigned q=hash(i*195+j*9+k);
        box(x+4+j*8,y+5+k*18,4,9,q%12==1?gold:rim);
        box(x+4+j*8,y+8+k*18,4,1,mist);
      }
    }
    int far=iround(camera*.43f);
    box(0,79,320,7,brick);
    box(0,78,320,1,rain);
    for(int x=-(far%112);x<360;x+=112) {
      box(x-8,86,16,113,rim);
      for(int j=0;j<20;++j) {
        int span=10+(20-j)*(20-j)/13;
        box(x-span,86+j,span*2,1,brick);
      }
      box(x-12,105,24,3,wall);
    }
    int train = iround(fmodf(56*t+142,830.f))-far;
    for(int i=0;i<4;i++) {
      int x=train-i*40;
      box(x,64,38,13,iron); box(x+2,62,34,2,brick);
      for(int j=0;j<6;++j) box(x+2+6*j,66,4,5,j==3?rust:lit);
      box(x,73,38,1,rust);
      if(!i) box(x+36,72,2,2,lit);
    }
    for(int x=-(far%8);x<320;x+=8) box(x,72,1,6,wall);
    box(0,71,320,1,wall);
    for(int x=-(far%25);x<320;x+=25) {
      box(x,160,24,39,brick);
      box(x,162,20,2,rim);
      box(x+2,167,2,30,wall);
    }
    int nearX=iround(camera*.76f);
    for(int j=0;j<4;j++) {
      int x=j*337-nearX-43;
      house(x,-34,105,j*3+1,live);
      house(x+106,-7,109,j*3+2,live || j==1);
      house(x+292,-20,45+2,j*3+3,live);
      wire(x+196,8,118,16,39,wall);
      wire(x+205,17,110,12,39,iron);
      wire(x+192,101,128,-23,25,ink);
    }
    for(int x=-(camera%256);x<320;x+=256) {
      wire(x,-12,256,2,42,black);
      wire(x,-4,256,9,48,ink);
      wire(x,-3,256,12,50,ink);
    }
  }
  void pavement() {
    box(0,199,320,41,iron);
    for(int y=199;y<240;y+=8) {
      for(int j=(camera/32)-1;j<=camera/32+10;++j) {
        int x=j*32-camera+(y%16);
        unsigned h=hash(j+31*y);
        box(x,y,31,7,h%3?wall:brick);
        box(x,y,30,1,y==199?rain:rim);
        box(x+3+h%9,y+3,3+h%14,1,iron);
        box(x+1,y+6,31,1,ink);
      }
    }
    for(int i=0;i<60;++i) {
      int h=hash(i)%9999;
      box(h%1024-camera,203+h%32,6+h%32,1,h%3?rim:mist);
    }
    box(0,230,320,10,black);
    box(0,230,320,1,brick);
  }
  void lamp(int x,bool on,int base=199) {
    if(x< -64 || x>384) return;
    int y=base-99;
    box(x-3,y,6,99,black);
    box(x-2,y,1,99,rim);
    for(int j=0;j<3;++j) {
      box(x-5-j*2,base-22+8*j,11+4*j,22-8*j,ink);
      box(x-5-j*2,base-22+8*j,11+4*j,1,rim);
    }
    box(x-5,y-3,11,7,ink);
    box(x-9,y-22,19,21,black);
    for(int j=0;j<8;++j) box(x-j-3,y-30+j,7+2*j,1,iron);
    box(x-12,y-23,25,2,rim);
    box(x-7,y-20,15,16,on?gold:brick);
    box(x-5,y-19,11,13,on?lit:wall);
    box(x-1,y-20,2,16,iron);
    if(on) {
      a.addLight(x,y-13,58,0.34f+0.03f*sinf(t*4+x));
      a.addLight(x,base,46,0.10f);
      for(int k=0;k<7;k++) {
        int w=7+k*4, by=y+k*14;
        a.lightRect(x-w,by,x+w,by+13,0.052f);
      }
      for(int i=0;i<14 && base==199;i++) {
        int h=hash(i+x+camera)%25;
        box(x-12+h/2+iround(3*sinf(t*3+i)),201+i*2,4+h/3,1,i%3?rust:gold);
      }
    }
  }
  void weather() {
    for(int i=0;i<128;++i) {
      unsigned h=hash(i+91);
      int depth=i%3, speed=92+depth*61;
      int x=(int(h%344)+iround(0.18f*t*speed-camera*(0.6f+depth*.3f)))%344;
      int y=(int(h%244)+iround(speed*t))%244;
      x=(x+344)%344-12;
      if(y<199) line(x,y,x+depth/2,y+2+depth,depth==2?mist:brick);
      else if(y<207) box(x-1,200+h%27,3,1,rain);
    }
    for(int j=0;j<9;++j) {
      float u=fmodf(t*1.6f+j*.61f,1.f);
      int x=(hash(j+int(t*1.6f+j*.61f)*33)%320);
      int y=204+hash(j)%21;
      if(u<0.7f) {
        box(x-iround(u*9),y,3,1,mist);
        box(x+iround(u*9),y,3,1,mist);
      }
    }
  }
};
} // namespace rb
