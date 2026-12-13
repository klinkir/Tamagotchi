// The console firmware, compiled for the emulator as an ESP32-P4 build
// (CONFIG_IDF_TARGET_ESP32P4 + ARDUINO_ARCH_ESP32 come from build.ps1, so REAL_P4 is on).
// Board-specific parts are replaced by desktop/emulator/p4/*.h and stubs/*.h.
#include "../../src/main.cpp"

HardwareSerial Serial;
size_t HardwareSerial::write(uint8_t c){
 static char line[256];static size_t n=0;
 if(c=='\n'||n==sizeof(line)-1){line[n]=0;Emu::debugText(line);n=0;}
 else if(c!='\r')line[n++]=char(c);
 return 1;
}

// First start: set the console clock to the PC's local time and count "days together"
// from today. Later starts keep whatever the player set in SETTINGS.
static void seedClock(){
 if(Preferences::has("clock","off"))return;
 const time_t now=time(nullptr);
 struct tm local{};localtime_s(&local,&now);
 const WallClock::DateTime t{local.tm_year+1900,unsigned(local.tm_mon+1),unsigned(local.tm_mday),unsigned(local.tm_hour),unsigned(local.tm_min)};
 const int64_t wall=WallClock::toEpoch(t)+local.tm_sec;
 const int64_t offset=wall-int64_t(uint32_t(now));
 const uint32_t base=uint32_t(now);
 const int32_t since=WallClock::dayOf(wall);
 Preferences::seed("clock","off",&offset,sizeof(offset));
 Preferences::seed("clock","base",&base,sizeof(base));
 Preferences::seed("clock","wall",&wall,sizeof(wall));
 Preferences::seed("clock","since",&since,sizeof(since));
}

void emuFirmwareMain(){
 seedClock();
 setup();
 for(;;)loop();
}
