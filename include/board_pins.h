#pragma once
// Waveshare ESP32-P4-WIFI6 with external SPI ILI9341, not a DSI panel.
#if defined(CONFIG_IDF_TARGET_ESP32P4)
#define TFT_SCK 20
#define TFT_MOSI 21
#define TFT_CS 22
#define TFT_DC 23
#define TFT_RST 29
#define TFT_BL 30 // MOSFET/driver enable, never power the LED directly from GPIO.
#define I2C_SDA 7
#define I2C_SCL 8
#define DPAD_UP 4
#define DPAD_DOWN 5
#define DPAD_LEFT 26
#define DPAD_RIGHT 27
#define BUTTON_A 33
#define BUTTON_B 32
#define BUTTON_MENU 28
#define BUTTON_POWER 2
#define AUDIO_PA 53
#define SD_POWER 45
#define BTN1 BUTTON_B
#define BTN2 BUTTON_B
#define BTN3 BUTTON_A
#define BUZZER -1 // Compatibility token; P4 sound is sent to ES8311/I2S.
#ifdef WOKWI_SIM
#define SIM_ENC_CLK 46 // Simulator only: KY-040 in place of the AS5600 dial.
#define SIM_ENC_DT 47
#endif
#if !defined(ARDUINO_ARCH_ESP32)
#define ENC_CLK 4
#define ENC_DT 5
#define ENC_SW 6
#endif
#else
#define TFT_SCK  12
#define TFT_MOSI 11
#define TFT_CS   10
#define TFT_DC   14
#define I2C_SDA  8
#define I2C_SCL  9
#define ENC_CLK  4
#define ENC_DT   5
#define ENC_SW   6
#define BTN1 16
#define BTN2 17
#define BTN3 18
#define BUZZER 7

#define TFT_RST -1
#define DPAD_UP 35
#define DPAD_DOWN 36
#define DPAD_LEFT 37
#define DPAD_RIGHT 38
#define BUTTON_A BTN3
#define BUTTON_B BTN1
#define BUTTON_MENU 15
#define BUTTON_POWER 21
#endif
