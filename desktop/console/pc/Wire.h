// The I2C bus: on the console it reaches the AS5600 dial, the ES8311 codec and the MPU6050,
// all of which the emulator models directly, so the bus itself does nothing.
#pragma once
#include <cstdint>
#include <cstddef>
class TwoWire {
 public:
  bool begin(int = -1, int = -1, uint32_t = 0) { return true; }
  void setClock(uint32_t) {}
  void setTimeOut(uint16_t) {}
  void beginTransmission(uint8_t) {}
  size_t write(uint8_t) { return 1; }
  uint8_t endTransmission(bool = true) { return 2; }   // NACK: nobody on the bus.
  uint8_t requestFrom(uint8_t, uint8_t) { return 0; }
  int read() { return -1; }
};
inline TwoWire Wire;
