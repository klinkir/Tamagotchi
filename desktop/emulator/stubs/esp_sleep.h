#pragma once
// ESP-IDF sleep and reset API, emulated. Light sleep waits for POWER, deep sleep restarts the program.
#include "Arduino.h"
#include "driver/gpio.h"
typedef enum {ESP_SLEEP_WAKEUP_UNDEFINED=0,ESP_SLEEP_WAKEUP_ALL,ESP_SLEEP_WAKEUP_EXT0,ESP_SLEEP_WAKEUP_EXT1,ESP_SLEEP_WAKEUP_TIMER,ESP_SLEEP_WAKEUP_GPIO} esp_sleep_source_t;
typedef esp_sleep_source_t esp_sleep_wakeup_cause_t;
typedef enum {ESP_RST_UNKNOWN=0,ESP_RST_POWERON,ESP_RST_SW,ESP_RST_DEEPSLEEP} esp_reset_reason_t;
typedef enum {ESP_EXT1_WAKEUP_ANY_LOW=0,ESP_EXT1_WAKEUP_ANY_HIGH=1} esp_sleep_ext1_wakeup_mode_t;
typedef int esp_err_t;
#define ESP_OK 0
#define ESP_FAIL -1
#ifndef SOC_GPIO_SUPPORT_HOLD_SINGLE_IO_IN_DSLP
#define SOC_GPIO_SUPPORT_HOLD_SINGLE_IO_IN_DSLP 1
#endif
inline esp_sleep_wakeup_cause_t esp_sleep_get_wakeup_cause(){return Emu::wokeFromDeepSleep()?ESP_SLEEP_WAKEUP_EXT1:ESP_SLEEP_WAKEUP_UNDEFINED;}
inline esp_reset_reason_t esp_reset_reason(){return Emu::wokeFromDeepSleep()?ESP_RST_DEEPSLEEP:ESP_RST_POWERON;}
inline esp_err_t esp_sleep_disable_wakeup_source(esp_sleep_source_t){return ESP_OK;}
inline esp_err_t esp_sleep_enable_ext1_wakeup_io(uint64_t,esp_sleep_ext1_wakeup_mode_t){return ESP_OK;}
inline esp_err_t esp_sleep_enable_ext1_wakeup(uint64_t,esp_sleep_ext1_wakeup_mode_t){return ESP_OK;}
inline esp_err_t esp_sleep_enable_gpio_wakeup(){return ESP_OK;}
[[noreturn]] inline void esp_deep_sleep_start(){Emu::deepSleep();}
// The firmware wakes on POWER held low: return as soon as it is pressed.
inline esp_err_t esp_light_sleep_start(){while(!Emu::pinLow(2))Emu::sleepMs(5);return ESP_OK;}
