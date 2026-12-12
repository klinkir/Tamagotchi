#include "Print.h"
#include "../../src/main.cpp"
#include <cassert>

void snapshot(const std::string& name) {
 std::ofstream f("tmp/"+name+".ppm",std::ios::binary);
 f<<"P6\n320 240\n255\n";
 for(int i=0;i<320*240;i++) {
  auto c=tft.getBuffer()[i];char rgb[3]={(char)(((c>>11)&31)*255/31),(char)(((c>>5)&63)*255/63),(char)((c&31)*255/31)};
  f.write(rgb,3);
 }
}
void inputs(){for(auto &p:pins)p=HIGH;confirmWas=backWas=false;confirmT=backT=0;position=lastPos=0;}
int main(){
 inputs();tft.fillScreen(ILI9341_GREEN);setup();
 for(int i=0;i<320*240;i++)assert(tft.getBuffer()[i]==ILI9341_BLACK);
 // A turn highlights the second item. Only the separate OK button opens it.
 const unsigned long menuStart=fakeNow;
 const char* menuItems[]={"First test item","Second test item"};
 bool turned=false;
 tick=[&](){
   unsigned long elapsed=fakeNow-menuStart;
   if(elapsed>=200 && !turned){position++;turned=true;}
   pins[ENC_SW]=(elapsed>=400 && elapsed<500)?LOW:HIGH;
   pins[BTN3]=elapsed>=700?LOW:HIGH;
   assert(elapsed<1000);
 };
 assert(hmPick("GAMES",menuItems,2)==1 && fakeNow-menuStart>=700);
 assert(!confirmClick()); // Holding OK across a screen transition is one press.
 tick={};inputs();
 srand(42);gmInitColors();gmGlass=new GFXcanvas16(GM_CW,GM_CH);gmGoose=new GFXcanvas16(GM_EW,GM_EH);prefs.begin("pour",false);
 gmTitle();snapshot("title");
 gmStart();gTarget=70;
 for(int y=0;y<240;++y) {
  if(y>=30 && y<210)continue;
  for(int x=0;x<320;++x)assert(tft.getPixel(x,y)==barScene[y*BAR_W+x]);
 }
 float previousHead=0;
 for(float flow : {0.45f,1.0f,1.5f}){
  gmNewCustomer();
  for(int i=0;i<50;++i)gmStep(flow,50);
  const float head=gFoamHeight, liquid=wLevel, top=gmFillHeight();
  assert(head>previousHead && fabs(liquid+head*0.25f-50*GM_POUR_PER_FRAME*flow)<0.001f);
  previousHead=head;
  gmDrawGlass(false,50);
  int visibleFoam=0;
  for(int x=GM_MUG_X+9;x<GM_MUG_X+32;++x)
   for(int y=GM_TOP;y<gmWaterY(wSurf(wCol((x-GM_MUG_X-6)*(W_CW-1)/29)));++y)
    visibleFoam+=tft.getPixel(x,y)==gBub;
  assert(visibleFoam>0);
  for(int i=0;i<120;++i)gmStep(0,50);
  assert(gFoamHeight<head && wLevel>liquid && gmFillHeight()<top);
  printf("flow %.2f: foam %.2f -> %.2f, visible pixels %d\n",flow,head,gFoamHeight,visibleFoam);
 }
 gmNewCustomer();gTarget=70;
 for(int i=0;i<80;i++)gmStep(1,50);
 gmDrawGlass(true,50);snapshot("pouring");
 assert(gWater==tft.color565(135,135,135));
 // Inspect the actual RGB565 framebuffer produced by the game renderer.
 for(int pct : {10,50,90}){
  gTarget=GM_MAX_LEVEL*pct/100;
  for(int tick=0;tick<60;++tick){fakeNow+=20;gmAnimateGoose(fakeNow);}
  int row=gmLevelRow(gTarget);
  assert(gWingRow==row);
  wReset();wLevel=0;gFoamHeight=0;gmDrawGlass(false,50);
  std::vector<uint16_t> dry(tft.getBuffer(),tft.getBuffer()+320*240);
  for(int frame=0;frame<100;++frame){
    gmStep(pct==10 ? 0.45f : pct==50 ? 1.0f : 1.5f,50);
    if(gmSpilled()){wReset();wLevel=gFoamHeight=0;gSpillOccurred=false;gSpillAt=0;}  // No overflow art here.
    gmDrawGlass(true,50);
    for(int y=GM_GY;y<GM_GY+GM_CH;++y)for(int x=GM_GX;x<GM_GX+GM_CW;++x){
      if(gmInside(x,y)||(x>=226&&x<=227&&y<GM_TOP))continue;
      assert(dry[y*320+x]==tft.getPixel(x,y));
    }
    if(frame==48)snapshot("target"+std::to_string(pct));
  }
  printf("target %d%%: 100 wet frames clipped\n",pct);
 }
 // Every pose starts inside the wingless torso and to the left of its eye.
 for(int row=0;row<=40;++row){
  int leftmost=BAR_W, tipX=0; bool overlapsBody=false;
  for(unsigned i=PourArt::wingOffset[row]; i<PourArt::wingOffset[row+1]; ++i){
    const auto &r=PourArt::wing[i];
    if(i==PourArt::wingOffset[row]){gWingRow=row;gmDrawGoose(0);}
    auto color=tft.getPixel(PourArt::wingX+r.x,PourArt::wingY+r.y);
    assert(std::find(PourArt::body,PourArt::body+108*108,color)!=PourArt::body+108*108);
    if(r.shade==14)assert(color==0xef1a);
    leftmost=min(leftmost,PourArt::wingX+r.x);
    tipX=max(tipX,PourArt::wingX+r.x+r.width-1);
  }
  const int markerX=GM_MUG_X+PourArt::left[row]+1;
  assert(markerX-tipX==25 && tipX<GM_GX);
  int tipSum=0,tipCount=0;
  assert(leftmost<GM_EX+48);
  for(unsigned i=PourArt::wingOffset[row]; i<PourArt::wingOffset[row+1]; ++i){
    const auto &run=PourArt::wing[i];
    if(PourArt::wingX+run.x+run.width-1==tipX){
      tipSum+=PourArt::wingY+run.y;
      ++tipCount;
    }
    if(PourArt::wingX+run.x!=leftmost)continue;
    int bodyY=PourArt::wingY+run.y-GM_EY;
    if(bodyY>=0 && bodyY<108 && PourArt::body[bodyY*108+leftmost-GM_EX]!=GOOSE_KEY)
      overlapsBody=true;
  }
  assert(overlapsBody);
  assert(tipCount>0);
  float tipY=static_cast<float>(tipSum)/tipCount;
  float projectedY=PourArt::shoulderY+(tipY-PourArt::shoulderY)*
      (markerX-PourArt::shoulderX)/(tipX-PourArt::shoulderX);
  // The center of the existing feather tip projects within three LCD pixels.
  assert(fabs(projectedY-(GM_TOP+row))<=3);
 }
 auto checkClock=[](int seconds){
  assert(gSecs==seconds);
  for(int pos=0;pos<2;pos++)for(int y=0;y<11;y++)for(int x=0;x<7;x++){
    int digit=pos ? seconds%10 : seconds/10;
    bool ink=PourTimeClock::DigitRows[digit][y] & (1<<(6-x));
    assert(tft.getPixel(PourTimeClock::FaceX+2+pos*9+x,PourTimeClock::FaceY+1+y)==(ink?PourTimeClock::DigitColor:PourTimeClock::FaceBackground));
  }
 };
 gmStart();checkClock(60);
 for(int sec=59;sec>=0;--sec){fakeNow+=1000;gmUpdateClock(fakeNow);checkClock(sec);}
 assert(gmState==GM_OVER);gmStart();checkClock(60);
 gTarget=70; wLevel=50; gFoamHeight=20;
 gmServe();assert(gMoney==5 && gGooseMood==GOOSE_THUMBS_UP);
 gmNewCustomer();assert(gFoamHeight==0);
 wLevel=50;gFoamHeight=20;gTarget=70;
 for(int i=0;i<300;++i)gmStep(0,50);
 gmServe();assert(gMoney<10 && gGooseMood!=GOOSE_THUMBS_UP);
 gmNewCustomer();
 struct Case{int level,points;GooseMood mood;const char* name;};
 for(auto c:{Case{70,5,GOOSE_THUMBS_UP,"perfect"},Case{76,3,GOOSE_THUMBS_UP,"good"},Case{80,1,GOOSE_HAPPY,"okay"},Case{30,0,GOOSE_CHEEK_TEAR,"sad"},Case{105,0,GOOSE_ANGRY,"angry"},Case{129,0,GOOSE_OVERFLOW,"spill"}}){
  wReset();gFoamHeight=0;gSpillOccurred=false;wLevel=c.level;gTarget=70;gMoney=0;gmServe();assert(gMoney==c.points&&gGooseMood==c.mood&&gmState==GM_RESULT);
  const int tearMs[]={0,100,165,230,295,360,425,490,555,620,685,750,815,880,950,1030};
  const int spillMs[]={0,65,120,175,230,275,925,1035};
  const int count=c.mood==GOOSE_CHEEK_TEAR ? 16 : c.mood==GOOSE_OVERFLOW ? 8 : 1;
  std::vector<uint16_t> first(tft.getBuffer(),tft.getBuffer()+320*240);
  bool moved=false;
  for(int f=0;f<count;++f){
   const int ms=count==16 ? tearMs[f] : count==8 ? spillMs[f] : 0;
   fakeNow=gGooseSince+ms;gmAnimateGoose(fakeNow);
   if (!std::equal(first.begin(),first.end(),tft.getBuffer())) moved=true;
   // The old pointing tip extends beyond every folded or raised wing.
   for(int y=GM_EY;y<GM_EY+GM_EH;++y)
    for(int x=GM_EX+108;x<GM_GX;++x)assert(tft.getPixel(x,y)==barScene[y*BAR_W+x]);
   snapshot(std::string(c.name)+"_"+std::to_string(f));
  }
  assert(moved==(count>1));
  if(c.mood==GOOSE_CHEEK_TEAR)assert(std::equal(first.begin(),first.end(),tft.getBuffer()));
  std::vector<uint16_t> held(tft.getBuffer(),tft.getBuffer()+320*240);
  fakeNow=gGooseSince+2200;gmAnimateGoose(fakeNow);
  assert(std::equal(held.begin(),held.end(),tft.getBuffer()));
  snapshot(c.name);
  gmNewCustomer();assert(gGooseMood==GOOSE_IDLE);
  std::vector<uint16_t> idle(tft.getBuffer(),tft.getBuffer()+320*240);
  gmDrawGoose(0);assert(std::equal(idle.begin(),idle.end(),tft.getBuffer()));
 }
 // An entire emote cycle may only change the goose patch.
 gmStart();fakeNow+=1800;gmAnimateGoose(fakeNow);gmDrawGlass(false,0);std::vector<uint16_t> clean(tft.getBuffer(),tft.getBuffer()+320*240);
 for(auto mood:{GOOSE_HAPPY,GOOSE_DELIGHTED,GOOSE_SAD,GOOSE_ANGRY}){gmSetGooseMood(mood);for(int i=0;i<15;i++){fakeNow+=80;gmAnimateGoose(fakeNow);}}
 for(int y=0;y<240;y++)for(int x=0;x<320;x++){if(x>=GM_EX&&x<GM_EX+GM_EW&&y>=GM_EY&&y<GM_EY+GM_EH)continue;assert(tft.getPixel(x,y)==clean[y*320+x]);}
 gmSetGooseMood(GOOSE_IDLE);assert(std::equal(clean.begin(),clean.end(),tft.getBuffer()));
 wReset();gFoamHeight=0;gSpillOccurred=false;gTarget=70;wLevel=70;gMoney=0;gmServe();gRoundStart=fakeNow-59990;assert(gmUpdateClock(fakeNow));fakeNow+=10;assert(!gmUpdateClock(fakeNow));assert(gmState==GM_OVER&&gBest==5);
 gmStart();assert(gmState==GM_PLAY&&gGooseMood==GOOSE_IDLE&&gMoney==0&&wLevel==0);
 delete gmGlass;delete gmGoose;gmGlass=gmGoose=nullptr;prefs.end();
 inputs();fakeNow=100000;bool served=false,newCustomer=false;unsigned long start=fakeNow;
 tick=[&](){auto t=fakeNow-start;pins[BTN3]=((t>=300&&t<360)||(t>=1900&&t<1960))?LOW:HIGH;pins[BTN2]=(t>=1250&&t<1800)?LOW:HIGH;pins[BTN1]=((t>=4300&&t<4360)||t>=4600)?LOW:HIGH;if(t>=4400&&t<4600)assert(gmState==GM_PLAY||gmState==GM_RESULT);if(gmState==GM_RESULT){served=true;assert(gGooseMood!=GOOSE_IDLE);}if(served&&gmState==GM_PLAY){newCustomer=true;assert(gGooseMood==GOOSE_IDLE);}assert(t<5000);};
 runGame();tick={};assert(served&&newCustomer&&gmGlass==nullptr&&gmGoose==nullptr);
 inputs();fakeNow=200000;start=fakeNow;bool spill=false,over=false,restart=false;
 tick=[&](){auto t=fakeNow-start;pins[BTN3]=((t>=300&&t<360)||(t>=4400&&t<4460)||(t>=66000&&t<66060))?LOW:HIGH;pins[BTN2]=t>=1300&&t<4400?LOW:HIGH;pins[BTN1]=((t>=67500&&t<67560)||(t>=67900&&t<67960))?LOW:HIGH;if(t>=4300&&t<4400){assert(gmState==GM_PLAY&&gSpillOccurred);assert(gmFillHeight()<=GM_MAX_LEVEL+0.001f);}if(gmState==GM_RESULT&&gGooseMood==GOOSE_OVERFLOW){spill=true;assert(gGooseMood==GOOSE_OVERFLOW);}if(gmState==GM_OVER){over=true;assert(t>=61000&&t<67300);}if(over&&gmState==GM_PLAY){restart=true;assert(gGooseMood==GOOSE_IDLE);}assert(t<69000);};
 runGame();tick={};assert(spill&&over&&restart&&gmGlass==nullptr&&gmGoose==nullptr);
 // One encoder event must not leave queued liquid; the encoder button cannot serve.
 inputs();fakeNow=300000;start=fakeNow;
 bool dialMoved=false,measured=false,manualResult=false;
 float stoppedVolume=0;
 tick=[&](){
   auto t=fakeNow-start;
   // Shift start (jar slides in, first mug drops) takes about 0.9 s.
   pins[BTN3]=((t>=300&&t<360)||(t>=1900&&t<1960))?LOW:HIGH;
   pins[ENC_SW]=(t>=1500&&t<1700)?LOW:HIGH;
   pins[BTN1]=((t>=2300&&t<2360)||t>=2600)?LOW:HIGH;
   if(t>=1350&&!dialMoved){position+=2;dialMoved=true;}
   if(t>=1420&&!measured){stoppedVolume=wLevel+gFoamHeight*0.25f;measured=true;assert(stoppedVolume>0);}
   if(t>=1440&&t<1900){assert(gmState==GM_PLAY);assert(fabs(wLevel+gFoamHeight*0.25f-stoppedVolume)<0.001f);}
   if(gmState==GM_RESULT){assert(t>=1900);manualResult=true;}
   assert(t<2900);
 };
 runGame();tick={};assert(dialMoved&&measured&&manualResult);
 hmCv=new GFXcanvas16(HM_CW,HM_CH);hmColors();hmLoad();hmMask=hmLowMask();hmRedrawAll();snapshot("home");delete hmCv;hmCv=nullptr;
 printf("PASS: foam, palette, scores, emotes, input loop, overflow, timer, restart, canvas release, home render\n");
}
