#pragma once
#include <cstdint>
struct sensors_vec_t { float x = 0, y = 0, z = 0; };
struct sensors_event_t {
  int32_t version = 0, sensor_id = 0, type = 0;
  int32_t timestamp = 0;
  sensors_vec_t acceleration, gyro;
  float temperature = 0;
};
