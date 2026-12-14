// Arduino's Print, as Adafruit GFX and Serial use it.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <string>

class Print {
 public:
  virtual ~Print() = default;
  virtual size_t write(uint8_t) = 0;
  virtual size_t write(const uint8_t* b, size_t n) { size_t k = 0; while (n--) k += write(*b++); return k; }
  size_t write(const char* s) { return s ? write((const uint8_t*)s, strlen(s)) : 0; }
  size_t print(const char* s) { return write(s); }
  size_t print(const std::string& s) { return write((const uint8_t*)s.data(), s.size()); }
  size_t print(char c) { return write(uint8_t(c)); }
  size_t print(long v, int base = 10) {
    char t[34];
    if (base == 10) snprintf(t, sizeof t, "%ld", v);
    else if (base == 16) snprintf(t, sizeof t, "%lX", (unsigned long)v);
    else { unsigned long u = (unsigned long)v; int i = 33; t[i] = 0; do { t[--i] = "0123456789ABCDEF"[u % base]; u /= base; } while (u && i); return print(t + i); }
    return print(t);
  }
  size_t print(unsigned long v, int base = 10) {
    if (base == 10) { char t[24]; snprintf(t, sizeof t, "%lu", v); return print(t); }
    return print(long(v), base);
  }
  size_t print(int v, int base = 10) { return print(long(v), base); }
  size_t print(unsigned v, int base = 10) { return print((unsigned long)v, base); }
  size_t print(unsigned char v, int base = 10) { return print((unsigned long)v, base); }
  size_t print(long long v, int = 10) { char t[24]; snprintf(t, sizeof t, "%lld", v); return print(t); }
  size_t print(unsigned long long v, int = 10) { char t[24]; snprintf(t, sizeof t, "%llu", v); return print(t); }
  size_t print(double v, int digits = 2) { char t[48]; snprintf(t, sizeof t, "%.*f", digits, v); return print(t); }
  size_t println() { return print("\r\n"); }
  template <class T> size_t println(T v) { return print(v) + println(); }
  template <class T> size_t println(T v, int f) { return print(v, f) + println(); }
  size_t printf(const char* fmt, ...) __attribute__((format(printf, 2, 3))) {
    char buf[512];
    va_list a; va_start(a, fmt); int n = vsnprintf(buf, sizeof buf, fmt, a); va_end(a);
    if (n < 0) return 0;
    return write((const uint8_t*)buf, size_t(n) < sizeof buf ? size_t(n) : sizeof buf - 1);
  }
};
