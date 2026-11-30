#pragma once
#include "Adafruit_GFX.h"
class Adafruit_ILI9341:public GFXcanvas16 {public:
Adafruit_ILI9341(void*,int,int,int):GFXcanvas16(320,240){}
void begin(int){} void setRotation(int){}
static uint16_t color565(uint8_t r,uint8_t g,uint8_t b){return ((r&0xf8)<<8)|((g&0xfc)<<3)|(b>>3);}
};
#define ILI9341_BLACK 0x0000
#define ILI9341_WHITE 0xffff
#define ILI9341_YELLOW 0xffe0
#define ILI9341_CYAN 0x07ff
#define ILI9341_GREEN 0x07e0
#define ILI9341_RED 0xf800
#define ILI9341_BLUE 0x001f
#define ILI9341_PINK 0xfc18
#define ILI9341_ORANGE 0xfd20
#define ILI9341_DARKGREY 0x7bef
#define ILI9341_LIGHTGREY 0xc618
