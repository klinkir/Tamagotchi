// The MPU6050 on the console's I2C bus. The emulator tilts it from the keyboard (emu.h).
#pragma once
#include "Adafruit_Sensor.h"
#include "Wire.h"
#include "emu.h"
class Adafruit_MPU6050 {
  float gx = 0, gy = 0, gz = 0, px = 0, py = 0;
  unsigned long at = 0;
 public:
  bool begin(uint8_t = 0x68, TwoWire* = nullptr, int32_t = 0) { return true; }
  void enableSleep(bool) {}
  bool getEvent(sensors_event_t* a, sensors_event_t* g, sensors_event_t* t) {
    float x, y, z;
    emuTilt(&x, &y, &z);
    // Gyro from how fast the tilt changes, in rad/s; temperature as a room would have it.
    const unsigned long now = emuMillis();
    const float dt = at && now > at ? (now - at) / 1000.0f : 0;
    if (dt > 0) { gy = (x - px) / 9.8f / dt; gx = -(y - py) / 9.8f / dt; }
    px = x; py = y; at = now;
    if (a) { *a = {}; a->acceleration = {x, y, z}; }
    if (g) { *g = {}; g->gyro = {gx, gy, gz}; }
    if (t) { *t = {}; t->temperature = 24.5f; }
    return true;
  }
};
