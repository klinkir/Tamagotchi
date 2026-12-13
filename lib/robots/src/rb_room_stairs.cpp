// 04. Наружная лестница (Сцены/04-Лестница.md). World 640x240, camera x 0..320.
#include "rb_city.h"

namespace rb {

namespace {

constexpr int STEPS = 10, LOOSE = 5;
constexpr float LOWER = 199;

class Stairs : public Room {
public:
  const char* name() const override { return "ch1_04_stairs"; }

  Solid top, steps[STEPS], rib, lower, far_;
  Grab edge;
  enum Loose { FIRM, WOBBLE, FALLING, GONE } loose = FIRM;
  float looseT = 0, looseY = 175, looseVy = 0;
  float jointUp = 0, jointT = -1;
  float windIn = 0.5f;
  bool cpLower = false, cpFar = false;

  void enter(bool restore) override {
    g->camMinX = 0; g->camMaxX = 320; g->camMinY = g->camMaxY = 0; g->camY = 0;
    top.set(-32, 139, 96, 260);
    for (int i = 0; i < STEPS; i++) {
      float x = 96 + 13 * i, y = 145 + 6 * i;
      steps[i].set(x, y, x + 13, y + 7);
    }
    rib.set(161, 181, 174, 186);
    lower.set(226, LOWER, 352, 260);
    far_.set(389, LOWER, 672, 260);
    edge.kind = G_LEDGE; edge.x = 389; edge.y = LOWER; edge.side = 1; edge.radius = 9;
    bool fallen = g->flag(F_STEP);
    loose = fallen ? GONE : FIRM;
    startled = fallen ? -10.f : -1.f;
    looseY = 175; looseVy = 0; looseT = 0;
    jointUp = 0; jointT = -1;
    windIn = 0.5f;
    float x = 54, y = 139;
    bool left = false;
    if (restore && g->save.x >= 0) { x = g->save.x; y = g->save.y; left = g->save.left; }
    g->boy.place(x, y, left);
    cpLower = x >= 308;
    cpFar = x >= 428;
    g->audio.ambient(nullptr, 0, 0.3f);   // half a second of silence after the shaft
  }

  void update(const Pad& p) override {
    (void)p;
    Boy& b = g->boy;
    World& wd = g->world;
    wd.reset();
    wd.xmin = 6; wd.xmax = 640; wd.killY = 290;
    if (windIn > 0 && (windIn -= DT) <= 0) g->audio.ambient("wind_loop", 0.7f, 1.2f);
    wd.add(&top);
    for (int i = 0; i < STEPS; i++) {
      steps[i].on = i != LOOSE || loose == FIRM || loose == WOBBLE;
      wd.add(&steps[i]);
    }
    rib.on = loose == FALLING || loose == GONE;
    wd.add(&rib);
    wd.add(&lower);
    wd.add(&far_);
    wd.add(&edge);

    // the loose step gives way once, even if he jumps over it
    if (loose == FIRM && b.x >= 168) {
      loose = WOBBLE;
      startled = g->roomTime;
      looseT = 0;
      g->camHold = 0.8f;
      g->audio.play("broken_step", 1.0f);
    }
    if (loose == WOBBLE) {
      looseT += DT;
      if (looseT >= 0.18f) { loose = FALLING; looseVy = 0; }
    } else if (loose == FALLING) {
      looseVy += 707 * DT;
      looseY += looseVy * DT;
      if (looseY > 260) {
        loose = GONE;
        g->setFlag(F_STEP);
        jointT = 0;
      }
    }
    if (jointT >= 0) {
      jointT += DT;
      jointUp = jointT < 0.25f ? 3 * smooth01(jointT / 0.25f) : 3;   // the far support twitches up and stays
    } else if (g->flag(F_STEP)) jointUp = 3;
  }

  void post(const Pad& p) override {
    (void)p;
    Boy& b = g->boy;
    if (b.fellOut) {
      b.fellOut = false;
      b.st = BS::Scripted;
      g->respawn();
      return;
    }
    if (!cpLower && b.onGround && b.x >= 226 && b.x < 352 && b.y >= LOWER - 0.5f) {   // on the lower landing
      cpLower = true;
      g->checkpoint(308, LOWER);
    }
    if (!cpFar && b.onGround && b.x >= 428) {
      cpFar = true;
      g->checkpoint(428, LOWER);
    }
    if (b.x >= 611) {
      g->setFlag(F_DONE);
      g->writeSave();
      g->goRoom(4);   // end of the chapter build
    }
  }

  float startled = -1;
  void rooftops(Gfx& gx) {
    int ox = -iround(g->camX*0.6f);
    float t = g->roomTime;
    for(int x=100;x<250;++x) {
      float u=(x-100)/150.f;
      gx.pixel(ox+x,iround(107+80*u-60*u*u),g->cDark);
    }
    // Small silhouettes on the wire, taking flight in staggered groups.
    uint8_t ink = gx.col(10,24,36);
    const int perch[] = {125,137,156,184,215};
    for (int i=0; i<5; ++i) {
      float a = startled == -1 ? -1 : t-startled-0.09f*((3*i)%5);
      if (a>5) continue;
      int x = ox+perch[i];
      float u=(perch[i]-100)/150.f;
      int y=iround(107+80*u-60*u*u)-2;
      if (a<=0) {
        gx.rect(x-1,y,3,2,ink);
        gx.pixel(x+1,y-1,ink);
        gx.pixel(x-2,y,ink);
      } else {
        x += iround((i==0 ? -1 : 1)*(32+i*5)*a);
        y -= iround(32*(1-expf(-a*2))+(13+3*i)*a+3*sinf(a*5+i)*a);
        int flap = iround(2*sinf(a*26+i));
        gx.line(x-3,y+flap,x,y,ink);
        gx.line(x,y,x+3,y+flap,ink);
        gx.pixel(x,y+1,ink);
      }
    }
  }

  void draw(Gfx& gx) override {
    gx.ambient(1);
    int cx = iround(g->camX);
    City city(gx,cx,g->roomTime);
    City blocks(gx,cx+172,g->roomTime);
    blocks.district(true);
    city.pavement();
    city.lamp(301-cx,true);
    city.lamp(547-cx,true);
    rooftops(gx);
    // An open storm drain interrupts the paving. Retain a visible ledge
    // even against the brightest reflections.
    gx.rect(352-cx,199,37,41,gx.col(0,8,16));
    for(int y=203;y<229;y+=8) {
      gx.rect(352-cx,y,4,3,g->cDark);
      gx.rect(385-cx,y,4,3,g->cDark);
    }
    g->layer(g->img("c4/play"), 1, 0, 0);
    for(int i=0;i<STEPS;++i) {
      if(i!=LOOSE) gx.rect(96+13*i-cx,145+6*i,13,1,gx.col(107,138,148));
    }
    // When the stair breaks a distant service light snaps on.
    if(loose==GONE) {
      int u=252-cx, v=148-iround(jointUp);
      gx.rect(u,v,8,2,g->cOrange,true);
      gx.rect(u+3,v+2,2,199-v-2,g->cDark);
      gx.addLight(u+4,v,23,0.22f);
    }
    gx.rect(338-cx,199,14,2,g->cCableHi);
    gx.rect(389-cx,199,14,2,g->cCableHi);
    for(int j=0;j<3;j++) {
      gx.line(333+5*j-cx,207,336+5*j-cx,204,g->cOrange);
      gx.line(392+5*j-cx,207,395+5*j-cx,204,g->cOrange);
    }
    if(g->boy.x>293 && g->boy.x<352 && g->boy.onGround) {
      for(int i=0;i<4;i++) {
        float u=fmodf(g->roomTime*0.68f+i*.16f,1.f);
        gx.pixel(343-cx+iround(55*u),190-iround(80*u*(1-u)),g->cHint,true);
      }
    }
    if (loose != GONE) {
      int wob = loose == WOBBLE ? ((int)(looseT * 40) % 2 ? 1 : -1) : 0;
      gx.blit(g->img("c4/step"), 161 - cx + wob, iround(looseY));
    }
    g->boy.draw(gx, g->camX, g->camY);
    city.weather();
  }
};

}  // namespace

Room* makeStairs() { return new Stairs(); }

}  // namespace rb
