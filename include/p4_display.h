#pragma once
#include <driver/spi_master.h>
#include <driver/gpio.h>
#include <esp_heap_caps.h>
#include <esp_memory_utils.h>
#include <atomic>
#include <new>
#include "game_open.h"
// GFX drawing stays on the game core; only the I/O worker touches SPI.
// Every draw marks the 16-row bands it touched; the worker sends only those bands,
// and within a band only the columns that differ from what the panel already shows.
// No lock is needed: a pixel the worker reads mid-draw is sent again, because
// the draw marks its band after writing and the worker clears the mark before reading.
class P4Display : public GFXcanvas16 {
public:
  static constexpr int W=320,H=240,BAND=16,BANDS=H/BAND;
private:
  spi_device_handle_t dev=nullptr;
  uint16_t *previous=nullptr,*dma=nullptr;
  std::atomic<uint32_t> dirty{(1u<<BANDS)-1};
  int band=0; bool valid[BANDS]={};
  // The game opening's doors (game_open.h), laid over the frame band by band as it is sent.
  GameOpen::Pose* doors=nullptr;uint16_t* composed=nullptr;bool composing=false;
  void mark(int y0,int y1){
    if(y1<y0){int t=y0;y0=y1;y1=t;}
    if(y1<0||y0>=H)return;if(y0<0)y0=0;if(y1>=H)y1=H-1;
    const int a=y0/BAND,b=y1/BAND;dirty.fetch_or(((2u<<b)-1)&~((1u<<a)-1));
  }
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
    dma=(uint16_t*)heap_caps_malloc(W*BAND*2,MALLOC_CAP_DMA|MALLOC_CAP_INTERNAL);
    // The frame every screen draws into lives in fast internal RAM when that still leaves
    // 128 KB for stacks, audio and SD; otherwise in PSRAM, which is much slower to write.
    if(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)>=W*H*2+128*1024)
      buffer=(uint16_t*)heap_caps_calloc(W*H,2,MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
    if(!buffer)buffer=(uint16_t*)heap_caps_calloc(W*H,2,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    buffer_owned=true;
    previous=(uint16_t*)heap_caps_calloc(W*H,2,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    Serial.printf("Display frame in %s RAM, internal free %u\n",esp_ptr_external_ram(buffer)?"PSRAM":"internal",unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)));
    if(!buffer||!previous||!dma){Serial.println("Display allocation failed");return;}
    if(void* m=heap_caps_malloc(sizeof(GameOpen::Pose),MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT))doors=new(m)GameOpen::Pose();
    composed=(uint16_t*)heap_caps_malloc(W*BAND*2,MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
    GameOpen::available=doors&&composed;
    pinMode(TFT_DC,OUTPUT);pinMode(TFT_RST,OUTPUT);pinMode(TFT_BL,OUTPUT);digitalWrite(TFT_BL,LOW);
    digitalWrite(TFT_RST,LOW);delay(20);digitalWrite(TFT_RST,HIGH);delay(150);
    spi_bus_config_t bus={};bus.mosi_io_num=TFT_MOSI;bus.miso_io_num=-1;bus.sclk_io_num=TFT_SCK;bus.quadwp_io_num=-1;bus.quadhd_io_num=-1;bus.max_transfer_sz=W*BAND*2;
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
  void drawPixel(int16_t x,int16_t y,uint16_t c) override {
    if(x<0||y<0||x>=W||y>=H)return;buffer[y*W+x]=c;mark(y,y);
  }
  void drawFastHLine(int16_t x,int16_t y,int16_t w,uint16_t c) override {
    if(y<0||y>=H||w<=0)return;if(x<0){w+=x;x=0;}if(x+w>W)w=W-x;if(w<=0)return;
    uint16_t* p=buffer+y*W+x;for(int i=0;i<w;i++)p[i]=c;mark(y,y);
  }
  void drawFastVLine(int16_t x,int16_t y,int16_t h,uint16_t c) override {
    if(x<0||x>=W||h<=0)return;if(y<0){h+=y;y=0;}if(y+h>H)h=H-y;if(h<=0)return;
    uint16_t* p=buffer+y*W+x;for(int i=0;i<h;i++)p[i*W]=c;mark(y,y+h-1);
  }
  void fillRect(int16_t x,int16_t y,int16_t w,int16_t h,uint16_t c) override {
    if(w<=0||h<=0)return;if(x<0){w+=x;x=0;}if(y<0){h+=y;y=0;}if(x+w>W)w=W-x;if(y+h>H)h=H-y;if(w<=0||h<=0)return;
    for(int j=0;j<h;j++){uint16_t* p=buffer+(y+j)*W+x;for(int i=0;i<w;i++)p[i]=c;}mark(y,y+h-1);
  }
  void fillScreen(uint16_t c) override {fillRect(0,0,W,H,c);}
  void drawRGBBitmap(int16_t x,int16_t y,const uint16_t* p,int16_t w,int16_t h){
    const int left=x<0?-x:0,right=x+w>W?W-x:w;if(left>=right)return;
    int top=H,bottom=-1;
    for(int j=0;j<h;j++){if(y+j<0||y+j>=H)continue;memcpy(buffer+(y+j)*W+x+left,p+j*w+left,(right-left)*2);if(top>y+j)top=y+j;bottom=y+j;}
    if(bottom>=top)mark(top,bottom);
  }
  void drawRGBBitmap(int16_t x,int16_t y,uint16_t* p,int16_t w,int16_t h){drawRGBBitmap(x,y,(const uint16_t*)p,w,h);}
  bool pending() const {return dirty.load()!=0||GameOpen::busy();}
  // Called by core 0. Takes the next band marked dirty; true when it sent pixels.
  // While the game-opening doors are on screen every band is composed and sent in turn.
  bool flushBand(){
    if(!ready)return false;
    bool doorsOn=false;
    if(GameOpen::busy()&&doors&&composed){
      GameOpen::noteDrawn(dirty.exchange(0));
      doorsOn=GameOpen::pose(*doors);
    }
    if(composing&&!doorsOn)dirty.fetch_or((1u<<BANDS)-1); // Doors gone: send the game's frame.
    composing=doorsOn;
    int index;
    if(doorsOn){index=band;band=(band+1)%BANDS;}
    else{
      const uint32_t pending=dirty.load();
      if(!pending)return false;
      while(!(pending&(1u<<band)))band=(band+1)%BANDS;
      index=band;band=(band+1)%BANDS;
      dirty.fetch_and(~(1u<<index)); // Clear before reading, so a draw from now on marks it again.
    }
    const int y=index*BAND;
    const uint16_t* rows=buffer+y*W;
    if(doorsOn){for(int j=0;j<BAND;j++)GameOpen::row(*doors,y+j,buffer+(y+j)*W,composed+j*W);rows=composed;}
    // Narrow to the changed columns, comparing two pixels at a time.
    int left=W,right=-1;
    if(!valid[index]){left=0;right=W-1;}
    else for(int j=0;j<BAND;j++){
      const uint32_t* a=(const uint32_t*)(rows+j*W);const uint32_t* b=(const uint32_t*)(previous+(y+j)*W);
      int l=0;while(l<W/2&&a[l]==b[l])l++;if(l==W/2)continue;
      int r=W/2-1;while(a[r]==b[r])r--;
      if(2*l<left)left=2*l;if(2*r+1>right)right=2*r+1;
    }
    if(right<left)return false; // Redrawn with identical pixels: nothing to send.
    const int w=right-left+1;
    for(int j=0;j<BAND;j++){
      const uint16_t* src=rows+j*W+left;uint16_t* old=previous+(y+j)*W+left;uint16_t* out=dma+j*w;
      for(int i=0;i<w;i++){const uint16_t c=src[i];old[i]=c;out[i]=__builtin_bswap16(c);}
    }
    uint8_t xs[]={uint8_t(left>>8),uint8_t(left),uint8_t(right>>8),uint8_t(right)};
    uint8_t ys[]={0,uint8_t(y),0,uint8_t(y+BAND-1)};
    bool ok=command(0x2A,xs,4)&&command(0x2B,ys,4)&&command(0x2C);
    if(ok){
      spi_transaction_t tx={};tx.length=w*BAND*16;tx.tx_buffer=dma;tx.user=(void*)1;spi_transaction_t* done=nullptr;
      ok=spi_device_queue_trans(dev,&tx,portMAX_DELAY)==ESP_OK&&spi_device_get_trans_result(dev,&done,portMAX_DELAY)==ESP_OK;
    }
    if(ok)valid[index]=true;else{valid[index]=false;dirty.fetch_or(1u<<index);}
    return true;
  }
  void sleepPanel(bool sleep){if(!ready)return;digitalWrite(TFT_BL,LOW);command(sleep?0x28:0x11);if(sleep)command(0x10);else{delay(150);command(0x29);memset(valid,0,sizeof(valid));dirty=(1u<<BANDS)-1;digitalWrite(TFT_BL,HIGH);}}
  void copyFrame(uint16_t* dest){memcpy(dest,buffer,W*H*2);}
};
