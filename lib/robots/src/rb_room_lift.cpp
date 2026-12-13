// 03. Подъёмник (Сцены/03-Подъёмник.md). Shaft 320x528, camera y 0..288.
#include "rb_game.h"

namespace rb {

namespace {

constexpr float FLOOR = 487, LANDING = 199, CAB_X = 104, CAB_BOTTOM = 395, CAB_TOP = 107, CAB_FLOOR = 92;
constexpr float SLIP_FEET = 343;          // feet height where the clutch slips
constexpr float TOOTH = 2.0943951f;       // 120 degrees

class Lift : public Room {
public:
  const char* name() const override { return "ch1_03_lift"; }

  enum Phase { IDLE, HOP, RIDE1, SLIP, RIDE2, TOP } ph = IDLE;
  float t = 0;
  float cabY = CAB_BOTTOM, prevCab = CAB_BOTTOM;
  int teeth = 0;
  float prog = 0, back = 0, crankA = 0;
  bool armed = false;
  float countdown = -1;
  float ringY = -100;
  bool ringOn = false;
  bool cpTop = false, touched = false;
  Solid floor, landing, cab;
  Grab crank, ring;

  float cabFloor() const { return cabY + CAB_FLOOR; }

  void enter(bool restore) override {
    g->camMinX = g->camMaxX = 0;
    g->camMinY = 0; g->camMaxY = 288;
    g->camFollowY = true;
    floor.set(-32, FLOOR, 352, FLOOR + 60);
    landing.set(204, LANDING, 352, LANDING + 41);
    crank.kind = G_CRANK; crank.x = 50; crank.y = 453; crank.radius = 26;
    ring.kind = G_RING; ring.x = 157; ring.radius = 10;
    t = 0; prog = back = 0; armed = false; countdown = -1; ringOn = false; touched = false;
    cpTop = false;
    if (g->flag(F_LIFT_TOP)) {
      ph = TOP; cabY = CAB_TOP; teeth = 0;
      float x = restore && g->save.x >= 0 ? g->save.x : 232;
      g->boy.place(x, LANDING, restore && g->save.left);
      cpTop = true;
    } else {
      ph = IDLE; cabY = CAB_BOTTOM;
      teeth = restore ? (int)g->save.liftTeeth : 0;
      g->boy.place(28, FLOOR, false);
    }
    prevCab = cabY;
    crankA = teeth * TOOTH;
    g->camY = ph == TOP ? 0 : 288;
    g->audio.ambient("lift_loop", 0.2f, 0.3f);
  }

  bool boyOnCab() const {
    const Boy& b = g->boy;
    return b.onGround && b.x > CAB_X - 4 && b.x < CAB_X + 100 && fabsf(b.y - cabFloor()) < 1.5f;
  }

  void setCab(float y) { cabY = y; }

  void update(const Pad& p) override {
    Boy& b = g->boy;
    World& wd = g->world;
    wd.reset();
    wd.xmin = 6; wd.xmax = 316;
    wd.add(&floor);
    wd.add(&landing);
    t += DT;
    prevCab = cabY;

    switch (ph) {
      case IDLE: idle(p); break;
      case HOP: {
        // empty cage: up 32 px and back, never onto the boy
        float k = t / 1.2f;
        float y = CAB_BOTTOM - 32 * sinf(3.14159f * clampf(k, 0, 1));
        bool under = b.x > CAB_X - 10 && b.x < CAB_X + 106 && b.y > cabFloor() + 2;
        if (y > cabY && under) t -= DT;
        else setCab(y);
        if (k >= 1) { setCab(CAB_BOTTOM); ph = IDLE; teeth = 2; prog = 0; armed = false; g->save.liftTeeth = 2; }
        break;
      }
      case RIDE1: {
        setCab(lerpf(CAB_BOTTOM, SLIP_FEET - CAB_FLOOR, smooth01(t / 3.0f)));
        if (t >= 3.0f) { ph = SLIP; t = 0; g->audio.play("ratchet", 1.0f); g->audio.ambientVolume(0.1f, 0.2f); }
        failCheck();
        break;
      }
      case SLIP: {
        setCab(SLIP_FEET - CAB_FLOOR + 4 * clampf(t / 0.1f, 0, 1));
        if (t > 0.5f && !touched) { touched = true; b.forceTouch(); }
        if (t > 0.8f) {
          ringOn = true;
          float target = cabFloor() - 61;
          ringY = lerpf(target - 70, target, smooth01((t - 0.8f) / 0.6f));
          if (t - DT <= 0.8f) g->audio.play("chain", 0.5f);
        }
        if (b.held == &ring) {
          ph = RIDE2; t = 0;
          g->audio.play("ratchet", 0.9f);
          g->audio.ambientVolume(0.8f, 0.3f);
        }
        failCheck();
        break;
      }
      case RIDE2: {
        float from = SLIP_FEET - CAB_FLOOR + 4;
        setCab(lerpf(from, CAB_TOP, smooth01(t / 3.5f)));
        ringY = cabFloor() - 61;
        if (t >= 3.5f) {
          setCab(CAB_TOP);
          ph = TOP;
          g->setFlag(F_LIFT_TOP);
          g->audio.play("latch_pair", 0.7f);
          g->audio.ambientVolume(0.2f, 0.6f);
          g->writeSave();
        }
        if (b.onGround && b.y > cabFloor() + 30) { b.place(CAB_X + 48, cabFloor(), b.left); g->audio.play("land", 0.6f); }
        break;
      }
      case TOP:
        ringOn = true;
        ringY = cabFloor() - 61;
        break;
    }

    cab.set(CAB_X, cabFloor(), CAB_X + 96, cabFloor() + 6);
    cab.dx = 0;
    cab.dy = cabY - prevCab;
    g->draft = (CAB_BOTTOM-cabY)*0.27f;
    cab.on = b.y <= cabFloor() + 2 || b.st == BS::Ring;   // the cage floor is only solid from above
    wd.add(&cab);
    crank.on = ph == IDLE;
    wd.add(&crank);
    ring.on = ringOn;
    ring.y = ringY + 6;
    if (ringOn) wd.add(&ring);

    bool riding = ph == RIDE1 || ph == SLIP || ph == RIDE2;
    g->camFollowY = !riding;
    if (riding) g->camY += (cabFloor() - 199 - g->camY) * fminf(1.f, DT * 8);
  }

  void idle(const Pad& p) {
    Boy& b = g->boy;
    bool holding = b.st == BS::Crank && b.held == &crank;
    if (holding) {
      if (teeth < 3) {
        prog += p.knob / TOOTH;                         // the AS5600 knob turns it directly
        if (b.crankDir > 0) prog += DT / 0.45f;        // or B + right, 0.45 s per tooth
        if (prog >= 1) {
          prog -= 1;
          teeth++;
          g->audio.play("ratchet", 0.9f);
          if (teeth == 3) { armed = true; prog = 0; g->audio.play("chain", 0.5f); }
        }
      }
      if (b.crankDir < 0) back += DT; else back = 0;
      if (back >= 0.45f || prog < -0.5f) {
        back = 0;
        prog = 0;
        if (teeth > 0) { teeth--; armed = false; g->audio.play("ratchet", 0.5f); }
      }
      if (prog < 0) prog = fmaxf(prog, -0.5f);
      g->save.liftTeeth = teeth;
      countdown = -1;
    } else if (armed) {
      if (countdown < 0) countdown = 2.4f;
      countdown -= DT;
      if (countdown <= 0) {
        countdown = -1;
        t = 0;
        if (boyOnCab()) { ph = RIDE1; g->audio.ambientVolume(0.8f, 0.3f); g->audio.play("chain", 0.8f); }
        else { ph = HOP; g->audio.play("chain", 0.6f); }
      }
    }
    crankA = approach(crankA, (teeth + fmaxf(prog, 0)) * TOOTH, 9 * DT);
    b.crankAngle=crankA;
  }

  void failCheck() {
    Boy& b = g->boy;
    if (b.onGround && b.y > cabFloor() + 30) {
      g->save.liftTeeth = 2;
      g->respawn();
    }
  }

  void post(const Pad& p) override {
    (void)p;
    Boy& b = g->boy;
    if (ph == TOP && !cpTop && b.onGround && b.y <= LANDING + 0.5f && b.x >= 232) {
      cpTop = true;
      g->checkpoint(232, LANDING);
    }
    if (b.x >= 294 && b.y <= LANDING + 0.5f) g->goRoom(3);
  }

  void draw(Gfx& gx) override {
    int cy = iround(g->camY);
    gx.ambient(1);
    if (ph == SLIP && t < 0.9f) {
      // door lights on the left go out one after another, top to bottom
      int band = (int)(t / 0.15f);
      float top = cabFloor() - 200 + band * 60;
      gx.lightRect(0, iround(top) - cy, 100, iround(top + 70) - cy, -0.7f);
    }
    g->layer(g->img("c3/back"), 0, 0, 0);
    // Shaft markers wake in pairs as the cage passes each floor.
    for (int y=70; y<=438; y+=92) {
      float power = clampf(1-fabsf(y-cabY-46)/85,0,1);
      if (power<=0 || y-cy < -40 || y-cy > 280) continue;
      for (int side=0; side<2; ++side) {
        bool outer = y==162 || y==438;
        int x = side ? (outer ? 261 : 220) : (outer ? 20 : 56);
        gx.addLight(x+6,y-cy,40,power*0.23f);
        gx.rect(x,y-cy,iround(power*12),1,g->cOrange,true);
      }
    }
    gx.addLight(152,cabY+21-cy,64,0.07f+0.035f*sinf(g->roomTime*3)+0.04f*teeth);
    float weightY = 99 + (CAB_BOTTOM - cabY) + (armed && ph == IDLE ? 3 : 0);
    const Image* cable = g->img("c3/cable");
    for (float y = 0; y < weightY; y += 8) gx.blitRegion(cable, 0, 0, 4, (int)fminf(8, weightY - y), 244, iround(y) - cy);
    gx.blit(g->img("c3/weight"), 222, iround(weightY) - cy);
    for (float y = 0; y < cabY; y += 8) gx.blitRegion(cable, 0, 0, 4, (int)fminf(8, cabY - y), 150, iround(y) - cy);
    gx.blit(g->img("c3/cab"), (int)CAB_X, iround(cabY) - cy);
    if (armed && ph == IDLE) {
      float remaining = countdown<0 ? 1 : countdown/2.4f;
      int y = iround(cabY)+14-cy;
      gx.rect(139,y,26,2,g->cCableDark);
      gx.rect(140,y,iround(24*remaining),1,g->cOrange,true);
      if (fmodf(g->time,0.5f)<0.25f) gx.rect(149,y-11,6,2,g->cOrange,true);
    }
    if (ringOn) gx.addLight(157,ringY-cy,33,0.21f+0.09f*sinf(g->roomTime*5));
    g->layer(g->img("c3/play"), 0, 0, 0);
    gx.blit(g->img("c3/post"), 39, 437 - cy);
    gx.blitRotated(g->img("c3/crank"), 50.5f, 453.5f - cy, 18.5f, 18.5f, crankA);
    gx.blit(g->img("c3/lights"), 39, 422 - cy);
    for (int i = teeth; i < 3; i++) gx.rect(40 + 9 * i, 423 - cy, 5, 5, g->cDark);
    if (ringOn) {
      const Image* ch = g->img("c2/chain");
      for (float y = fmaxf(cabY + 6, ringY - 80); y < ringY - 12; y += 8)
        gx.blitRegion(ch, 0, 0, 5, (int)fminf(8, ringY - 12 - y), 155, iround(y) - cy);
      gx.blit(g->img("c2/loop"), 149, iround(ringY) - 12 - cy);
    }
    if(ph==IDLE && !armed) {
      bool near=fabsf(g->boy.x-50)<27;
      g->focus(gx,29,432-cy,43,43,near);
      if(near && !g->boy.held) g->hintB=g->hintMove=true;
      if(g->boy.held==&crank) {
        int x=76+iround(3*sinf(g->roomTime*8));
        gx.line(x,446-cy,x+6,452-cy,g->cHint,true);
        gx.line(x,458-cy,x+6,452-cy,g->cHint,true);
      }
    }
    if(ringOn && ph==SLIP) {
      g->focus(gx,146,iround(ringY)-cy-11,23,23,true);
      if(!g->boy.held) g->hintB=g->hintJump=true;
    }
    g->boy.draw(gx, g->camX, g->camY);
    g->layer(g->img("c3/front"), 0, 0, 0);
  }
};

}  // namespace

Room* makeLift() { return new Lift(); }

}  // namespace rb
