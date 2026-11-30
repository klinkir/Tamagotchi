#pragma once
#include "Adafruit_Sensor.h"
class Adafruit_MPU6050 {public: bool begin(int,void*){return false;} void getEvent(sensors_event_t*,sensors_event_t*,sensors_event_t*){}};
