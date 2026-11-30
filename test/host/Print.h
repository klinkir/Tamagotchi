#pragma once
#include "Arduino.h"
class Print { public:
virtual ~Print()=default;
virtual size_t write(uint8_t)=0;
size_t print(const char* s){size_t n=0;while(*s)n+=write(*s++);return n;}
size_t print(const String& s){return print(s.c_str());}
template<class T> size_t print(T v){std::ostringstream s;s<<v;return print(s.str());}
size_t print(float v,int n){char b[64];snprintf(b,sizeof(b),"%.*f",n,v);return print(b);}
template<class T> size_t println(T v){return print(v)+write('\n');}
};
class SerialStub:public Print {public:void begin(int){} size_t write(uint8_t){return 1;}};
inline SerialStub Serial;
