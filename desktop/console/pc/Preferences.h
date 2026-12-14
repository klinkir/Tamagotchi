// ESP32 Preferences (NVS) kept in build/console_nvs.bin. Like NVS, every key remembers its
// type: reading it as another type gives the default, as on the console.
#pragma once
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <string>
#include <map>
#include <vector>
#include <mutex>
#include "emu.h"

class Preferences {
  enum Type : uint8_t { U8 = 1, I8, U16, I16, U32, I32, U64, I64, F32, F64, Str, Blob, Bool };
  struct Value { uint8_t type; std::vector<uint8_t> bytes; };
  using Store = std::map<std::string, Value>;
  std::string space;
  bool open = false, readOnly = false;

  static std::mutex& lock() { static std::mutex m; return m; }
  static Store& store() {
    static Store s;
    static bool loaded = false;
    if (!loaded) {
      loaded = true;
      if (FILE* f = emuOpenData("console_nvs.bin", "rb")) {
        uint32_t magic = 0;
        if (fread(&magic, 4, 1, f) == 1 && magic == 0x3153564E) {
          for (;;) {
            uint16_t kl; uint8_t t; uint32_t vl;
            if (fread(&kl, 2, 1, f) != 1 || fread(&t, 1, 1, f) != 1 || fread(&vl, 4, 1, f) != 1) break;
            std::string k(kl, '\0'); Value v{t, std::vector<uint8_t>(vl)};
            if ((kl && fread(&k[0], 1, kl, f) != kl) || (vl && fread(v.bytes.data(), 1, vl, f) != vl)) break;
            s[k] = std::move(v);
          }
        }
        fclose(f);
      }
    }
    return s;
  }
  static bool flush() {
    FILE* f = emuOpenData("console_nvs.tmp", "wb");
    if (!f) return false;
    const uint32_t magic = 0x3153564E;
    bool ok = fwrite(&magic, 4, 1, f) == 1;
    for (auto& e : store()) {
      const uint16_t kl = uint16_t(e.first.size()); const uint32_t vl = uint32_t(e.second.bytes.size());
      ok = ok && fwrite(&kl, 2, 1, f) == 1 && fwrite(&e.second.type, 1, 1, f) == 1 && fwrite(&vl, 4, 1, f) == 1 &&
           fwrite(e.first.data(), 1, kl, f) == kl && (!vl || fwrite(e.second.bytes.data(), 1, vl, f) == vl);
    }
    ok = fclose(f) == 0 && ok;
    return ok && emuReplaceData("console_nvs.tmp", "console_nvs.bin");
  }
  std::string full(const char* k) const { return space + '\x1f' + k; }
  template <class T> size_t put(const char* k, Type t, const T& v) {
    if (!open || readOnly || !k) return 0;
    std::lock_guard<std::mutex> g(lock());
    Value& slot = store()[full(k)];
    slot.type = t; slot.bytes.assign((const uint8_t*)&v, (const uint8_t*)&v + sizeof(T));
    return flush() ? sizeof(T) : 0;
  }
  template <class T> T get(const char* k, Type t, T d) const {
    if (!open || !k) return d;
    std::lock_guard<std::mutex> g(lock());
    auto i = store().find(full(k));
    if (i == store().end() || i->second.type != t || i->second.bytes.size() != sizeof(T)) return d;
    T v; memcpy(&v, i->second.bytes.data(), sizeof(T)); return v;
  }

 public:
  ~Preferences() { end(); }
  bool begin(const char* name, bool ro = false, const char* = nullptr) {
    if (!name || strlen(name) > 15) return false;   // NVS namespace names are at most 15 chars.
    std::lock_guard<std::mutex> g(lock());
    // Opening a namespace read-only fails while it has never been written, as in NVS.
    if (ro) {
      const std::string prefix = std::string(name) + '\x1f';
      auto i = store().lower_bound(prefix);
      if (i == store().end() || i->first.compare(0, prefix.size(), prefix)) return false;
    }
    space = name; readOnly = ro; open = true;
    return true;
  }
  void end() { open = false; }
  bool clear() {
    if (!open || readOnly) return false;
    std::lock_guard<std::mutex> g(lock());
    const std::string prefix = space + '\x1f';
    for (auto i = store().begin(); i != store().end();) i = i->first.compare(0, prefix.size(), prefix) ? std::next(i) : store().erase(i);
    return flush();
  }
  bool remove(const char* k) {
    if (!open || readOnly) return false;
    std::lock_guard<std::mutex> g(lock());
    if (!store().erase(full(k))) return false;
    return flush();
  }
  bool isKey(const char* k) const {
    if (!open) return false;
    std::lock_guard<std::mutex> g(lock());
    return store().count(full(k)) != 0;
  }

  size_t putChar(const char* k, int8_t v) { return put(k, I8, v); }
  size_t putUChar(const char* k, uint8_t v) { return put(k, U8, v); }
  size_t putShort(const char* k, int16_t v) { return put(k, I16, v); }
  size_t putUShort(const char* k, uint16_t v) { return put(k, U16, v); }
  size_t putInt(const char* k, int32_t v) { return put(k, I32, v); }
  size_t putUInt(const char* k, uint32_t v) { return put(k, U32, v); }
  size_t putLong(const char* k, int32_t v) { return put(k, I32, v); }
  size_t putULong(const char* k, uint32_t v) { return put(k, U32, v); }
  size_t putLong64(const char* k, int64_t v) { return put(k, I64, v); }
  size_t putULong64(const char* k, uint64_t v) { return put(k, U64, v); }
  size_t putFloat(const char* k, float v) { return put(k, Blob, v); }
  size_t putDouble(const char* k, double v) { return put(k, Blob, v); }
  size_t putBool(const char* k, bool v) { return put(k, U8, uint8_t(v)); }

  int8_t getChar(const char* k, int8_t d = 0) const { return get(k, I8, d); }
  uint8_t getUChar(const char* k, uint8_t d = 0) const { return get(k, U8, d); }
  int16_t getShort(const char* k, int16_t d = 0) const { return get(k, I16, d); }
  uint16_t getUShort(const char* k, uint16_t d = 0) const { return get(k, U16, d); }
  int32_t getInt(const char* k, int32_t d = 0) const { return get(k, I32, d); }
  uint32_t getUInt(const char* k, uint32_t d = 0) const { return get(k, U32, d); }
  int32_t getLong(const char* k, int32_t d = 0) const { return get(k, I32, d); }
  uint32_t getULong(const char* k, uint32_t d = 0) const { return get(k, U32, d); }
  int64_t getLong64(const char* k, int64_t d = 0) const { return get(k, I64, d); }
  uint64_t getULong64(const char* k, uint64_t d = 0) const { return get(k, U64, d); }
  float getFloat(const char* k, float d = 0) const { return get(k, Blob, d); }
  double getDouble(const char* k, double d = 0) const { return get(k, Blob, d); }
  bool getBool(const char* k, bool d = false) const { return get(k, U8, uint8_t(d)) != 0; }

  size_t putBytes(const char* k, const void* data, size_t n) {
    if (!open || readOnly || !k) return 0;
    std::lock_guard<std::mutex> g(lock());
    Value& slot = store()[full(k)];
    slot.type = Blob; slot.bytes.assign((const uint8_t*)data, (const uint8_t*)data + n);
    return flush() ? n : 0;
  }
  size_t getBytesLength(const char* k) const {
    if (!open) return 0;
    std::lock_guard<std::mutex> g(lock());
    auto i = store().find(full(k));
    return i == store().end() || i->second.type != Blob ? 0 : i->second.bytes.size();
  }
  size_t getBytes(const char* k, void* out, size_t n) const {
    if (!open) return 0;
    std::lock_guard<std::mutex> g(lock());
    auto i = store().find(full(k));
    if (i == store().end() || i->second.type != Blob || i->second.bytes.size() > n) return 0;
    memcpy(out, i->second.bytes.data(), i->second.bytes.size());
    return i->second.bytes.size();
  }
  size_t putString(const char* k, const char* v) {
    if (!open || readOnly || !k) return 0;
    std::lock_guard<std::mutex> g(lock());
    Value& slot = store()[full(k)];
    slot.type = Str; slot.bytes.assign(v, v + strlen(v));
    return flush() ? strlen(v) : 0;
  }
  std::string getString(const char* k, const std::string& d = "") const {
    if (!open) return d;
    std::lock_guard<std::mutex> g(lock());
    auto i = store().find(full(k));
    return i == store().end() || i->second.type != Str ? d : std::string(i->second.bytes.begin(), i->second.bytes.end());
  }
};
