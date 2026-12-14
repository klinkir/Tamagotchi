// Preferences kept in a small text file next to the program ("space/key value" per line).
#pragma once
#include "Arduino.h"
class Preferences {
  std::string space;
  static std::map<std::string, uint32_t>& data() {
    static std::map<std::string, uint32_t> m;
    static bool loaded = false;
    if (!loaded) {
      loaded = true;
      std::ifstream f(pcSavePath());
      std::string k; uint32_t v;
      while (f >> k >> v) m[k] = v;
    }
    return m;
  }
  static void flush() {
    std::ofstream f(pcSavePath(), std::ios::trunc);
    for (auto& e : data()) f << e.first << ' ' << e.second << '\n';
  }
 public:
  bool begin(const char* s, bool = false) { space = s; data(); return true; }
  void end() { space.clear(); }
  uint32_t getUInt(const char* k, uint32_t d = 0) {
    auto& m = data(); auto i = m.find(space + "/" + k); return i == m.end() ? d : i->second;
  }
  size_t putUInt(const char* k, uint32_t v) { data()[space + "/" + k] = v; flush(); return 4; }
};
