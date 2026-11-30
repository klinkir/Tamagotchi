#pragma once
#include <driver/spi_master.h>
#include <driver/gpio.h>
#include <esp_heap_caps.h>
// GFX drawing stays on the game core; only the I/O worker touches SPI.
class P4Display : public GFXcanvas16 {
  spi_device_handle_t dev=nullptr;
  uint16_t *previous=nullptr,*dma=nullptr;
  portMUX_TYPE mux=portMUX_INITIALIZER_UNLOCKED;
  int band=0; bool valid[30]={};
  static void IRAM_ATTR dc(spi_transaction_t* t){gpio_set_level((gpio_num_t)TFT_DC,(intptr_t)t->user);}
  bool send(bool data,const uint8_t* bytes,size_t size){
    if(!size)return true;
    spi_transaction_t t={};t.length=size*8;t.user=(void*)(intptr_t)data;
    if(size<=4){t.flags=SPI_TRANS_USE_TXDATA;memcpy(t.tx_data,bytes,size);}else t.tx_buffer=bytes;
    return spi_device_polling_transmit(dev,&t)==ESP_OK;
  }
  bool command(uint8_t c,const uint8_t* p=nullptr,size_t n=0){return send(false,&c,1)&&send(true,p,n);}
public:
  struct Style {int16_t x,y;uint16_t fg,bg;uint8_t sx,sy;};
  Style saveStyle(){return {cursor_x,cursor_y,textcolor,textbgcolor,textsize_x,textsize_y};}
  void restoreStyle(Style s){cursor_x=s.x;cursor_y=s.y;textcolor=s.fg;textbgcolor=s.bg;textsize_x=s.sx;textsize_y=s.sy;}
  bool ready=false;
  P4Display():GFXcanvas16(320,240,false){}
  static uint16_t color565(uint8_t r,uint8_t g,uint8_t b){return ((r&248)<<8)|((g&252)<<3)|(b>>3);}
  void begin(uint32_t hz){
    buffer=(uint16_t*)heap_caps_calloc(320*240,2,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);buffer_owned=true;
    previous=(uint16_t*)heap_caps_calloc(320*240,2,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    dma=(uint16_t*)heap_caps_malloc(320*8*2,MALLOC_CAP_DMA|MALLOC_CAP_INTERNAL);
    if(!buffer||!previous||!dma){Serial.println("Display allocation failed");return;}
    pinMode(TFT_DC,OUTPUT);pinMode(TFT_RST,OUTPUT);pinMode(TFT_BL,OUTPUT);digitalWrite(TFT_BL,LOW);
    digitalWrite(TFT_RST,LOW);delay(20);digitalWrite(TFT_RST,HIGH);delay(150);
    spi_bus_config_t bus={};bus.mosi_io_num=TFT_MOSI;bus.miso_io_num=-1;bus.sclk_io_num=TFT_SCK;bus.quadwp_io_num=-1;bus.quadhd_io_num=-1;bus.max_transfer_sz=320*8*2;
    if(spi_bus_initialize(SPI2_HOST,&bus,SPI_DMA_CH_AUTO)!=ESP_OK)return;
    spi_device_interface_config_t cfg={};cfg.clock_speed_hz=hz;cfg.spics_io_num=TFT_CS;cfg.queue_size=2;cfg.pre_cb=dc;
    if(spi_bus_add_device(SPI2_HOST,&cfg,&dev)!=ESP_OK)return;
    // Standard ILI9341 initialization, matching Adafruit ILI9341 (BSD license).
    static const uint8_t init[]={
      0xEF,3,3,0x80,2, 0xCF,3,0,0xC1,0x30, 0xED,4,0x64,3,0x12,0x81,
      0xE8,3,0x85,0,0x78, 0xCB,5,0x39,0x2C,0,0x34,2, 0xF7,1,0x20,0xEA,2,0,0,
      0xC0,1,0x23,0xC1,1,0x10,0xC5,2,0x3e,0x28,0xC7,1,0x86,
      0x36,1,0x28,0x37,1,0,0x3A,1,0x55,0xB1,2,0,0x18,0xB6,3,8,0x82,0x27,
      0xF2,1,0,0x26,1,1,
      0xE0,15,0x0F,0x31,0x2B,0x0C,0x0E,8,0x4E,0xF1,0x37,7,0x10,3,0x0E,9,0,
      0xE1,15,0,0x0E,0x14,3,0x11,7,0x31,0xC1,0x48,8,0x0F,0x0C,0x31,0x36,0x0F,0};
    for(const uint8_t* p=init;*p;){const uint8_t c=*p++,n=*p++;if(!command(c,p,n))return;p+=n;}
    command(0x11);delay(150);command(0x29);delay(150);ready=true;digitalWrite(TFT_BL,HIGH);
  }
  void setRotation(uint8_t){ /* Physical panel is fixed landscape, like existing UI. */ }
  void drawPixel(int16_t x,int16_t y,uint16_t c) override {portENTER_CRITICAL(&mux);GFXcanvas16::drawPixel(x,y,c);portEXIT_CRITICAL(&mux);}
  void drawFastHLine(int16_t x,int16_t y,int16_t w,uint16_t c) override {portENTER_CRITICAL(&mux);GFXcanvas16::drawFastHLine(x,y,w,c);portEXIT_CRITICAL(&mux);}
  void drawFastVLine(int16_t x,int16_t y,int16_t h,uint16_t c) override {portENTER_CRITICAL(&mux);GFXcanvas16::drawFastVLine(x,y,h,c);portEXIT_CRITICAL(&mux);}
  void fillRect(int16_t x,int16_t y,int16_t w,int16_t h,uint16_t c) override {for(int j=0;j<h;j++)drawFastHLine(x,y+j,w,c);}
  void fillScreen(uint16_t c) override {fillRect(0,0,320,240,c);}
  void drawRGBBitmap(int16_t x,int16_t y,const uint16_t* p,int16_t w,int16_t h){
    for(int j=0;j<h;j++){if(y+j<0||y+j>=240)continue;int left=x<0?-x:0,right=w;if(x+right>320)right=320-x;if(left>=right)continue;
      portENTER_CRITICAL(&mux);memcpy(buffer+(y+j)*320+x+left,p+j*w+left,(right-left)*2);portEXIT_CRITICAL(&mux);}
  }
  void drawRGBBitmap(int16_t x,int16_t y,uint16_t* p,int16_t w,int16_t h){drawRGBBitmap(x,y,(const uint16_t*)p,w,h);}
  // Called by core 0. DMA buffer is never changed until result is returned.
  void flushBand(){
    if(!ready)return;
    int y=band*8,left=320,right=-1;
    portENTER_CRITICAL(&mux);
    for(int j=0;j<8;j++)for(int x=0;x<320;x++)if(!valid[band]||buffer[(y+j)*320+x]!=previous[(y+j)*320+x]){if(x<left)left=x;if(x>right)right=x;}
    if(right>=left)for(int j=0;j<8;j++)for(int x=left;x<=right;x++){uint16_t c=buffer[(y+j)*320+x];dma[j*(right-left+1)+x-left]=(c>>8)|(c<<8);}
    portEXIT_CRITICAL(&mux);
    if(right>=left){
      uint8_t xs[]={uint8_t(left>>8),uint8_t(left),uint8_t(right>>8),uint8_t(right)};
      uint8_t ys[]={0,uint8_t(y),0,uint8_t(y+7)};
      if(command(0x2A,xs,4)&&command(0x2B,ys,4)&&command(0x2C)){
        spi_transaction_t tx={};tx.length=(right-left+1)*8*16;tx.tx_buffer=dma;tx.user=(void*)1;
        if(spi_device_queue_trans(dev,&tx,portMAX_DELAY)==ESP_OK){spi_transaction_t* done=nullptr;
          if(spi_device_get_trans_result(dev,&done,portMAX_DELAY)==ESP_OK){
            for(int j=0;j<8;j++)for(int x=left;x<=right;x++){uint16_t c=dma[j*(right-left+1)+x-left];previous[(y+j)*320+x]=(c>>8)|(c<<8);}valid[band]=true;
          }
        }
      }
    }
    band=(band+1)%30;
  }
  void sleepPanel(bool sleep){if(!ready)return;digitalWrite(TFT_BL,LOW);command(sleep?0x28:0x11);if(sleep)command(0x10);else{delay(150);command(0x29);memset(valid,0,sizeof(valid));digitalWrite(TFT_BL,HIGH);}}
  void copyFrame(uint16_t* dest){for(int y=0;y<240;y++){portENTER_CRITICAL(&mux);memcpy(dest+y*320,buffer+y*320,640);portEXIT_CRITICAL(&mux);}}
};
