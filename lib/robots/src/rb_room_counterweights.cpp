// 02. Противовесы (Сцены/02-Противовесы.md). World 640x240, camera x 0..320, front k=1.25.
#include "rb_game.h"

namespace rb {

namespace {

constexpr float FLOOR = 199, RAISED = 125, HELD = 163, CHAIN_TOP = 44;

struct Shutter {
  float x = 0;          // left edge, 16 wide
  float bottom = FLOOR;
  float ringX = 0, ringY = 138;
  float pull = 0;       // 0..1 ring travel under the boy's weight
  float grace = 1.75f, lowerTime = 0.75f;
  enum Mode { IDLE, HOLD, LOWER, BACKOFF, LOCKED, LATCHED } mode = IDLE;
  float timer = 0;
  bool wasFull = false;
  Solid solid;
  Grab ring;
};

class Counterweights : public Room {
public:
  const char* name() const override { return "ch1_02_counterweights"; }

  Shutter sh[2];
  Solid floor, cartBox, plate;
  Grab cartGrab;
  float cartX = 301, niche = 0, plateDown = 0, stopper = 0;   // niche/plate/stopper: 0..1
  bool motorOn = false, crossedExit = false, aboveStopper = false;
  bool cp1 = false, cp2 = false;
  float plateRing = 0;     // plate flash after the first miss
  bool gate2Opened = false;
  float toothPeek = 0;
  float dripT = 1, dripY = -1, dripX = 0;

  void enter(bool restore) override {
    g->camMinX = 0; g->camMaxX = 320; g->camMinY = g->camMaxY = 0; g->camY = 0;
    floor.set(-64, FLOOR, 704, FLOOR + 60);
    float xs[2] = {196, 545}, rx[2] = {112, 385}, grace[2] = {1.75f, 0.46f}, low[2] = {0.75f, 0.50f};
    for (int i = 0; i < 2; i++) {
      Shutter& s = sh[i];
      s = Shutter();
      s.x = xs[i]; s.ringX = rx[i]; s.grace = grace[i]; s.lowerTime = low[i];
      s.ring.kind = G_RING; s.ring.radius = 10;
    }
    cartX = g->save.cart2;
    cartGrab.kind = G_CART; cartGrab.objX = &cartX; cartGrab.w = 56; cartGrab.minX = 247; cartGrab.maxX = 469;
    bool down = g->flag(F_PLATE);
    niche = plateDown = stopper = down ? 1.f : 0.f;
    if (down) cartX = 469;
    if (g->flag(F_GATE1)) { sh[0].mode = Shutter::LOCKED; }
    if (g->flag(F_LATCH)) { sh[1].mode = Shutter::LATCHED; sh[1].bottom = HELD; }
    cp1 = g->flag(F_GATE1);
    cp2 = false;
    motorOn = false;
    crossedExit = false;
    aboveStopper = false;
    gate2Opened = false;
    plateRing = 0;
    dripY = -1; dripT = 1; splash = 0;
    float x = 56, y = FLOOR;
    bool left = false;
    if (restore && g->save.x >= 0) { x = g->save.x; y = g->save.y; left = g->save.left; }
    g->boy.place(x, y, left);
    if (x > 586) cp2 = true;
    g->audio.ambient("foundry_loop", 0.25f, 0.3f);
  }

  void update(const Pad& p) override {
    (void)p;
    Boy& b = g->boy;
    World& wd = g->world;
    wd.reset();
    wd.xmin = 6; wd.xmax = 640;
    wd.add(&floor);

    // cart and plate
    if (niche < 1 && !g->flag(F_PLATE)) {
      if (cartX >= 469 - 0.01f) {
        g->setFlag(F_PLATE);
        g->audio.play("ratchet", 0.9f);
        g->audio.play("latch_pair", 0.5f);
        if (b.held == &cartGrab) b.release();
        g->save.cart2 = cartX;
        g->writeSave();
      }
    }
    if (g->flag(F_PLATE)) {
      plateDown = approach(plateDown, 1, DT / 0.3f);
      niche = approach(niche, 1, DT / 0.5f);
      stopper = approach(stopper, 1, DT / 0.4f);
    }
    cartGrab.on = niche == 0;
    cartBox.on = niche == 0;
    cartBox.set(cartX + 1, 170, cartX + 55, FLOOR + 1);
    if (b.st == BS::Cart) g->save.cart2 = cartX;
    plate.set(465, 193 + 6 * plateDown, 529, FLOOR + 1);
    plate.on = plateDown < 1;
    wd.add(&cartBox);
    wd.add(&plate);
    wd.add(&cartGrab);

    for (int i = 0; i < 2; i++) shutter(sh[i], i);

    if (!cp1 && b.x >= 244) {
      cp1 = true;
      g->setFlag(F_GATE1);
      sh[0].mode = Shutter::LOCKED;
      g->checkpoint(257, FLOOR);
    }
    if (!cp2 && b.x > 586 && b.onGround) {
      cp2 = true;
      g->checkpoint(589, FLOOR);
      g->audio.ambient("lift_loop", 0.35f, 0.8f);
    }
    if (b.x >= 615) g->goRoom(2);

    if (plateRing > 0) plateRing -= DT;
    // standing on the plate alone only nudges the tooth
    bool onPlate = !g->flag(F_PLATE) && b.onGround && b.x > 465 && b.x < 529 && b.y < FLOOR - 3;
    toothPeek = approach(toothPeek, onPlate ? 1.f : 0.f, DT / 0.25f);
    // a drop falls from the red binding now and then
    dripT -= DT;
    if (dripT <= 0) {
      auto& ring = sh[b.x > 300 ? 1 : 0];
      dripT = g->rng.range(2.5f,4.5f);
      dripY = ring.ringY + 9; dripX = ring.ringX + 1;
    }
    splash = approach(splash,0,DT);
    if (dripY >= 0) {
      dripY += 90 * DT;
      if (dripY > FLOOR) { dripY = -1; splash = 0.24f; }
    }
  }

  void shutter(Shutter& s, int i) {
    Boy& b = g->boy;
    bool held = b.held == &s.ring && b.st == BS::Ring;
    bool locked = s.mode == Shutter::LOCKED;
    s.ring.on = true;
    if (held) {
      if (!motorOn) { motorOn = true; g->audio.ambientVolume(0.8f, 0.5f); }
      if (s.pull == 0) g->audio.play("chain", 0.8f);
      s.pull = approach(s.pull, 1, DT / 0.55f);
    } else {
      s.pull = approach(s.pull, 0, DT / 0.35f);
    }
    s.ringY = 138 + 12 * s.pull;
    s.ring.x = s.ringX;
    s.ring.y = s.ringY + 6;

    float top = FLOOR - 74 * s.pull;    // where the ring's weight puts the shutter
    float speed = 74 / s.lowerTime;
    switch (s.mode) {
      case Shutter::LOCKED:
        s.bottom = approach(s.bottom, FLOOR, speed * DT);
        break;
      case Shutter::LATCHED:
        s.bottom = held ? fminf(HELD, top) : approach(s.bottom, HELD, speed * DT);
        break;
      case Shutter::BACKOFF:
        s.bottom = approach(s.bottom, RAISED, 260 * DT);
        s.timer -= DT;
        if (s.timer <= 0) s.mode = Shutter::LOWER;
        break;
      default:
        if (held && top < s.bottom) { s.bottom = top; s.mode = Shutter::IDLE; }
        if (held) { s.wasFull = s.pull >= 1; s.mode = Shutter::IDLE; break; }
        if (s.mode == Shutter::IDLE && s.bottom < FLOOR) {
          if (s.wasFull) { s.mode = Shutter::HOLD; s.timer = s.grace; }
          else s.mode = Shutter::LOWER;
        }
        if (s.mode == Shutter::HOLD) {
          s.timer -= DT;
          if (s.timer <= 0) { s.mode = Shutter::LOWER; g->audio.play("ratchet", 0.4f); }
        }
        if (s.mode == Shutter::LOWER) {
          float nb = s.bottom + speed * DT;
          // the second shutter catches on the raised stopper
          if (i == 1 && g->flag(F_PLATE) && aboveStopper && nb >= HELD) {
            nb = HELD;
            s.mode = Shutter::LATCHED;
            g->setFlag(F_LATCH);
            g->audio.play("ratchet", 0.9f);
            g->writeSave();
          }
          if (nb >= FLOOR) {
            nb = FLOOR;
            s.mode = Shutter::IDLE;
            s.wasFull = false;
            if (i == 1 && gate2Opened && b.x < s.x && !g->flag(F_PLATE_HINT) && !g->flag(F_PLATE)) {
              g->setFlag(F_PLATE_HINT);
              plateRing = 0.6f;
              g->audio.play("latch_pair", 0.45f);
            }
          }
          s.bottom = nb;
        }
        break;
    }
    if (locked) s.mode = Shutter::LOCKED;
    if (i == 1) {
      if (s.bottom < FLOOR - 10) gate2Opened = true;
      if (g->flag(F_PLATE) && s.mode != Shutter::LATCHED && s.bottom < HELD - 2 && !aboveStopper) {
        aboveStopper = true;
        g->audio.play("ratchet", 0.6f);
      }
      if (s.bottom >= FLOOR) aboveStopper = false;
    }
    // closing on the boy: the motor backs off and lets him out on the nearer side
    s.solid.set(s.x, s.bottom - 100, s.x + 16, s.bottom);
    float bh = b.st == BS::Crawl ? 32.f : 48.f, bw = b.st == BS::Crawl ? 40.f : 20.f;
    bool hit = b.x + bw / 2 > s.x && b.x - bw / 2 < s.x + 16 && b.y - bh < s.bottom && b.y > s.bottom - 100;
    if (hit && (s.mode == Shutter::LOWER || s.mode == Shutter::LOCKED || s.mode == Shutter::LATCHED)) {
      if (s.mode == Shutter::LOWER) { s.mode = Shutter::BACKOFF; s.timer = 0.6f; g->audio.play("ratchet", 0.5f); }
      b.x = b.x < s.x + 8 ? s.x - bw / 2 - 0.5f : s.x + 16 + bw / 2 + 0.5f;
    }
    g->world.add(&s.solid);
    g->world.add(&s.ring);
  }

  float splash = 0;

  // Keep the painted toothed rim and hub. Rebuild only the spoke opening
  // so the window behind the wheel remains fixed as the drive turns.
  void wheel(Gfx& gx,int x,int y,int radius,float angle) {
    if (x < -radius || x >= SCREEN_W+radius) return;
    uint8_t iron = gx.col(41,40,49), edge = gx.col(16,20,33);
    uint8_t shade = gx.col(8,16,25), glow = gx.col(132,89,82);
    float c = cosf(angle), s = sinf(angle);
    int hub = radius/3;
    for (int j=-radius; j<=radius; ++j) for (int i=-radius; i<=radius; ++i) {
      int d = i*i+j*j;
      if (d < hub*hub || d > radius*radius) continue;
      float u = fabsf(c*i+s*j), v = fabsf(c*j-s*i);
      float dist = fminf(fminf(u,v),fabsf(u-v)*0.7071f);
      bool window = j < -radius/3 && abs(i)>5 && abs(i)<radius-6;
      uint8_t col = window ? glow : shade;
      float width = radius*0.039f;
      if (dist < width+1.6f || d>(radius-2)*(radius-2)) col = edge;
      if (dist < width) col = iron;
      gx.pixel(x+i,y+j,col);
    }
  }

  void draw(Gfx& gx) override {
    int cx = iround(g->camX);
    gx.blit(g->img("c2/back"),-cx,0,false,1);
    float turn = g->roomTime*0.19f + (FLOOR-sh[0].bottom)*0.021f + (FLOOR-sh[1].bottom)*0.016f;
    wheel(gx,281-cx,132,25,turn);
    wheel(gx,464-cx,93,44,-turn*0.57f);
    for (auto& s : sh) {
      float open = (FLOOR-s.bottom)/100;
      if (open>0) gx.addLight(s.x+8-cx,182,65,0.23f*open);
      if (s.pull>0) gx.addLight(s.ringX-cx,s.ringY,24,0.26f*s.pull);
    }
    for (auto& s : sh) gx.blit(g->img("c2/gate"), iround(s.x) - cx, iround(s.bottom) - 100, false, 0, 100);
    // the cart slides back into the niche before the front of the hall is drawn
    if (niche > 0) drawCart(gx, cx, 2);
    g->layer(g->img("c2/play"), 1, 0, 0);
    gx.blit(g->img("c2/plate"), 465 - cx, iround(193 + 6 * plateDown), false, plateRing > 0 ? 0 : 0);
    if (plateRing > 0 && fmodf(plateRing, 0.2f) > 0.1f) gx.lightRect(465 - cx, 188, 529 - cx, 200, 0.9f);
    if (niche == 0) drawCart(gx, cx, 0);
    // stopper tooth on the post left of the second shutter
    int ty = iround(171 - 8 * fmaxf(stopper, toothPeek * 0.3f));
    gx.rect(539 - cx, ty, 5, 3, g->cOrange);
    gx.rect(539 - cx, ty + 3, 5, 1, g->cCableDark);
    for (auto& s : sh) {
      const Image* ch = g->img("c2/chain");
      for (float y = CHAIN_TOP; y < s.ringY - 12; y += 8)
        gx.blitRegion(ch, 0, 0, 5, (int)fminf(8, s.ringY - 12 - y), iround(s.ringX) - 2 - cx, iround(y));
      gx.blit(g->img("c2/loop"), iround(s.ringX) - 8 - cx, iround(s.ringY) - 12);
    }
    if(niche==0) {
      bool near=fabsf(g->boy.x-cartX-28)<60;
      g->focus(gx,iround(cartX)-cx-2,165,60,32,near);
      gx.rect(iround(cartX)-cx+4,170,48,1,g->cHint,true);
      if(near && !g->boy.held && g->boy.y>190) g->hintB=g->hintMove=true;
      for(int i=0;i<4;i++) gx.rect(468-cx+16*i,193,10,2,g->cHint,true);
    }
    for(auto& s:sh) {
      if(s.mode==Shutter::LOCKED || s.mode==Shutter::LATCHED) continue;
      bool near=fabsf(g->boy.x-s.ringX)<32;
      int x=iround(s.ringX)-cx,y=iround(s.ringY);
      g->focus(gx,x-11,y-11,23,23,near);
      gx.rect(x-4,y+6,9,2,g->cHint,true);
      if(near && !g->boy.held) { g->hintB=g->hintJump=true; g->hintMove=false; }
    }
    if(sh[1].mode==Shutter::LATCHED && g->boy.x>480 && g->boy.x<545) {
      int y=176+iround(2*sinf(g->roomTime*6));
      gx.line(547-cx,y,552-cx,y+5,g->cHint,true);
      gx.line(552-cx,y+5,557-cx,y,g->cHint,true);
    }
    if (dripY >= 0) gx.pixel(iround(dripX) - cx, iround(dripY), g->cCable);
    if (splash > 0) {
      float u = 1-splash/0.24f;
      for (int sign=-1; sign<=1; sign+=2)
        gx.pixel(iround(dripX+sign*7*u)-cx,198-iround(15*u*(1-u)),g->cCable);
    }
    g->boy.draw(gx, g->camX, g->camY);
    g->layer(g->img("c2/front"), 1.25f, 0, 0);
  }

  void drawCart(Gfx& gx, int cx, int shade) {
    int x = iround(cartX) - cx, y = 167 - iround(5 * niche);
    gx.blit(g->img("c2/cart"), x, y, false, shade);
    const Image* wh = g->img("c2/wheel");
    float a = cartX / 4.5f;
    if (shade) { gx.blit(wh, x + 10, y + 23, false, shade); gx.blit(wh, x + 42, y + 23, false, shade); return; }
    gx.blitRotated(wh, x + 14.5f, y + 27.5f, 4.5f, 4.5f, a);
    gx.blitRotated(wh, x + 46.5f, y + 27.5f, 4.5f, 4.5f, a);
  }
};

}  // namespace

Room* makeCounterweights() { return new Counterweights(); }

}  // namespace rb
