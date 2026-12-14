// ESP-IDF calls the firmware makes directly: heap capabilities, GPIO holds, sleep and reset.
// Memory is plain malloc; sleep and power-off go to the emulator window (emu.h).
#pragma once
#include <cstdlib>
#include <cstdint>
#include "emu.h"

// ---- esp_heap_caps.h / esp_memory_utils.h -------------------------------------------------
#define MALLOC_CAP_EXEC (1 << 0)
#define MALLOC_CAP_32BIT (1 << 1)
#define MALLOC_CAP_8BIT (1 << 2)
#define MALLOC_CAP_DMA (1 << 3)
#define MALLOC_CAP_SPIRAM (1 << 10)
#define MALLOC_CAP_INTERNAL (1 << 11)
#define MALLOC_CAP_DEFAULT (1 << 12)
inline void* heap_caps_malloc(size_t n, uint32_t) { return malloc(n); }
inline void* heap_caps_calloc(size_t n, size_t s, uint32_t) { return calloc(n, s); }
inline void* heap_caps_realloc(void* p, size_t n, uint32_t) { return realloc(p, n); }
inline void heap_caps_free(void* p) { free(p); }
// The P4 board: ~500 KB internal SRAM, 32 MB PSRAM.
inline size_t heap_caps_get_free_size(uint32_t caps) { return (caps & MALLOC_CAP_SPIRAM) ? 30u << 20 : 400u << 10; }
inline bool esp_ptr_external_ram(const void*) { return false; }

// ---- driver/gpio.h --------------------------------------------------------------------------
enum gpio_num_t : int { GPIO_NUM_NC = -1 };
enum gpio_mode_t { GPIO_MODE_INPUT = 1, GPIO_MODE_OUTPUT = 2 };
enum gpio_int_type_t { GPIO_INTR_LOW_LEVEL = 4, GPIO_INTR_HIGH_LEVEL = 5 };
#define SOC_GPIO_SUPPORT_HOLD_SINGLE_IO_IN_DSLP 1
inline int gpio_set_level(gpio_num_t, uint32_t) { return 0; }
inline int gpio_set_direction(gpio_num_t, gpio_mode_t) { return 0; }
inline int gpio_hold_en(gpio_num_t) { return 0; }
inline int gpio_hold_dis(gpio_num_t) { return 0; }
inline void gpio_deep_sleep_hold_en() {}
inline void gpio_deep_sleep_hold_dis() {}
inline int gpio_wakeup_enable(gpio_num_t, gpio_int_type_t) { return 0; }
inline int gpio_wakeup_disable(gpio_num_t) { return 0; }

// ---- esp_sleep.h / esp_system.h -----------------------------------------------------------
enum esp_sleep_source_t { ESP_SLEEP_WAKEUP_UNDEFINED = 0, ESP_SLEEP_WAKEUP_ALL, ESP_SLEEP_WAKEUP_EXT0,
                          ESP_SLEEP_WAKEUP_EXT1, ESP_SLEEP_WAKEUP_TIMER, ESP_SLEEP_WAKEUP_GPIO = 7 };
typedef esp_sleep_source_t esp_sleep_wakeup_cause_t;
enum esp_sleep_ext1_wakeup_mode_t { ESP_EXT1_WAKEUP_ANY_LOW = 0, ESP_EXT1_WAKEUP_ANY_HIGH = 1 };
enum esp_reset_reason_t { ESP_RST_UNKNOWN = 0, ESP_RST_POWERON = 1, ESP_RST_SW = 3, ESP_RST_DEEPSLEEP = 8 };
inline int esp_sleep_disable_wakeup_source(esp_sleep_source_t) { return 0; }
inline int esp_sleep_enable_ext1_wakeup_io(uint64_t, esp_sleep_ext1_wakeup_mode_t) { return 0; }
inline int esp_sleep_enable_gpio_wakeup() { return 0; }
inline esp_sleep_wakeup_cause_t esp_sleep_get_wakeup_cause() { return emuWokeFromDeepSleep() ? ESP_SLEEP_WAKEUP_EXT1 : ESP_SLEEP_WAKEUP_UNDEFINED; }
inline esp_reset_reason_t esp_reset_reason() { return emuWokeFromDeepSleep() ? ESP_RST_DEEPSLEEP : ESP_RST_POWERON; }
inline int esp_light_sleep_start() { emuLightSleep(); return 0; }
[[noreturn]] inline void esp_deep_sleep_start() { emuDeepSleep(); }
