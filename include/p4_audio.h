#pragma once
#include <driver/i2s_std.h>
#include <atomic>
// ES8311 clock/format setup follows Espressif esp-bsp es8311 (Apache-2.0).
// 16 kHz, 16-bit stereo slots, MCLK=256*Fs. Only DAC output is used.
namespace Speaker {
static i2s_chan_handle_t tx=nullptr;
static std::atomic<int> hz{0},volume{60};
static std::atomic<uint32_t> until{0};
static std::atomic<bool> muted{false},paused{false},parked{false};
static bool ready=false;
static portMUX_TYPE pcmLock=portMUX_INITIALIZER_UNLOCKED;
static const int16_t* clip=nullptr;
static uint32_t clipCount=0,clipOffset=0;
static int clipGain=100;   // Percent: a clip can play louder than recorded (clipped at full scale).
static void playPCM(const int16_t* samples,uint32_t count,int gain=100){
 portENTER_CRITICAL(&pcmLock);clip=samples;clipCount=count;clipOffset=0;clipGain=gain;portEXIT_CRITICAL(&pcmLock);
}
static bool reg(uint8_t r,uint8_t v){Wire.beginTransmission(0x18);Wire.write(r);Wire.write(v);return Wire.endTransmission()==0;}
static void task(void*){
 bool enabled=false;uint32_t phase=0;int16_t pcm[128];
 for(;;){
   int f=hz.load();uint32_t end=until.load();
   if(end&&int32_t(millis()-end)>=0){hz=0;f=0;}
   uint32_t length=0;const int16_t* samples=nullptr;
   portENTER_CRITICAL(&pcmLock);
   if(!paused&&clipOffset<clipCount){length=min(64u,unsigned(clipCount-clipOffset));samples=clip+clipOffset;clipOffset+=length;}
   portEXIT_CRITICAL(&pcmLock);
   if(paused||muted||volume==0||(!length&&f<=0)){
     digitalWrite(AUDIO_PA,LOW);if(enabled){i2s_channel_disable(tx);enabled=false;}parked=paused.load();vTaskDelay(pdMS_TO_TICKS(2));continue;
   }
   parked=false;
   if(!enabled){if(i2s_channel_enable(tx)!=ESP_OK){vTaskDelay(2);continue;}enabled=true;digitalWrite(AUDIO_PA,HIGH);}
   const uint32_t step=uint32_t((uint64_t(f)<<32)/16000);
   for(int n=0;n<64;n++){phase+=step;float angle=phase*(6.28318530718f/4294967296.0f);int16_t sample=samples?(n<int(length)?int16_t(constrain(int(samples[n])*volume.load()/100*clipGain/100,-32767,32767)):0):int16_t(sinf(angle)*volume.load()*100);pcm[n*2]=pcm[n*2+1]=sample;}
   size_t written=0;i2s_channel_write(tx,pcm,sizeof(pcm),&written,20);
 }
}
static void begin(){
 pinMode(AUDIO_PA,OUTPUT);digitalWrite(AUDIO_PA,LOW);
 i2s_chan_config_t cfg=I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0,I2S_ROLE_MASTER);cfg.dma_desc_num=4;cfg.dma_frame_num=64;
 if(i2s_new_channel(&cfg,&tx,nullptr)!=ESP_OK)return;
 i2s_std_config_t s={};s.clk_cfg=I2S_STD_CLK_DEFAULT_CONFIG(16000);s.slot_cfg=I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT,I2S_SLOT_MODE_STEREO);
 s.gpio_cfg.mclk=(gpio_num_t)13;s.gpio_cfg.bclk=(gpio_num_t)12;s.gpio_cfg.ws=(gpio_num_t)10;s.gpio_cfg.dout=(gpio_num_t)9;s.gpio_cfg.din=I2S_GPIO_UNUSED;
 if(i2s_channel_init_std_mode(tx,&s)!=ESP_OK)return;
 if(!reg(0,0x1f))return;delay(20);
 const uint8_t settings[][2]={{0,0},{0,0x80},{1,0x3f},{2,0},{3,0x10},{4,0x10},{5,0},{6,3},{7,0},{8,0xff},{9,0x0c},{10,0x0c},{0x0d,1},{0x12,0},{0x13,0x10},{0x37,8},{0x32,0xbf}};
 for(auto &r:settings)if(!reg(r[0],r[1]))return;
 ready=xTaskCreatePinnedToCore(task,"speaker",3072,nullptr,2,nullptr,0)==pdPASS;
}
static void tone(unsigned frequency,unsigned duration){if(!ready)return;until=duration?millis()+duration:0;hz=int(frequency);}
static void stop(){hz=0;playPCM(nullptr,0);}
static void suspend(){if(!ready)return;paused=true;while(!parked.load())delay(1);reg(0x12,2);}
static void resume(){if(!ready)return;reg(0x12,0);paused=false;}
}
