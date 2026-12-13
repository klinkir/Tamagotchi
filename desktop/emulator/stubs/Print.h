#pragma once
// Arduino Print, enough for Adafruit GFX text and Serial.
#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <string>

#define DEC 10
#define HEX 16
#define OCT 8
#define BIN 2

class Print {
public:
 virtual ~Print()=default;
 virtual size_t write(uint8_t)=0;
 virtual size_t write(const uint8_t* b,size_t n){size_t k=0;while(n--)k+=write(*b++);return k;}
 size_t write(const char* s){return s?write((const uint8_t*)s,strlen(s)):0;}
 size_t write(const char* s,size_t n){return write((const uint8_t*)s,n);}
 size_t print(const char* s){return write(s);}
 size_t print(const std::string& s){return write(s.c_str());}
 size_t print(char c){return write(uint8_t(c));}
 size_t print(long n,int base=DEC){return number(n<0,(unsigned long)(n<0?-n:n),base);}
 size_t print(unsigned long n,int base=DEC){return number(false,n,base);}
 size_t print(int n,int base=DEC){return print(long(n),base);}
 size_t print(unsigned n,int base=DEC){return print((unsigned long)n,base);}
 size_t print(long long n,int base=DEC){return print(long(n),base);}
 size_t print(unsigned long long n,int base=DEC){return print((unsigned long)n,base);}
 size_t print(unsigned char n,int base=DEC){return print((unsigned long)n,base);}
 size_t print(double v,int digits=2){char b[64];snprintf(b,sizeof(b),"%.*f",digits,v);return write(b);}
 template<class T> size_t println(T v){return print(v)+println();}
 template<class T> size_t println(T v,int f){return print(v,f)+println();}
 size_t println(){return write("\r\n");}
 size_t printf(const char* f,...){
  char b[256];va_list a;va_start(a,f);int n=vsnprintf(b,sizeof(b),f,a);va_end(a);
  return n>0?write(b):0;
 }
private:
 size_t number(bool neg,unsigned long n,int base){
  char b[72];char* p=b+sizeof(b)-1;*p=0;if(base<2)base=10;
  do{int d=int(n%base);*--p=char(d<10?'0'+d:'A'+d-10);n/=base;}while(n);
  if(neg)*--p='-';
  return write(p);
 }
};

// Serial goes to the debugger output (OutputDebugString), nowhere visible to the player.
class HardwareSerial : public Print {
public:
 void begin(unsigned long){}
 size_t write(uint8_t c) override;
 using Print::write;
 operator bool() const {return true;}
};
extern HardwareSerial Serial;
