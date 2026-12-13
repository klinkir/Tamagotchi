#pragma once
// No accelerometer in the emulator: begin() fails, so the games run without tilt.
#include <cstdint>
#include "Adafruit_Sensor.h"
class TwoWire;
class Adafruit_MPU6050 {
public:
 bool begin(uint8_t=0x68,TwoWire* =nullptr,int32_t=0){return false;}
 bool getEvent(sensors_event_t*,sensors_event_t*,sensors_event_t*){return true;}
 void enableSleep(bool){}
};
