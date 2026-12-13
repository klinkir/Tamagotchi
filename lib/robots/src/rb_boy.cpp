#include "rb_boy.h"
#include <stdio.h>

namespace rb {

// Tuning from "Первая глава.md" (pixels, seconds).
static constexpr float WALK = 62, RUN = 112, RUN_AFTER = 0.38f, RUN_RAMP = 0.25f, CRAWL = 36;
static constexpr float GRAV = 707, JUMP_V = 219, SHORT_V = 155;   // 34 px / 0.62 s, short ~18 px
static constexpr float COYOTE = 0.10f, BUFFER = 0.12f, STEP_UP = 7.5f, STEP_DOWN = 8;

void Boy::init(const Pack* p, Audio* a) {
  pack = p;
  audio = a;
  auto F = [&](const char* n) {
    const Frame* f = p->frame(n);
    if (!f) f = p->frames;   // missing name: never crash, show the first frame
    return f;
  };
  fIdle = F("idle"); fBlink = F("blink"); fWake = F("wake"); fOff = F("off"); fHang = F("hang");
  fWindup = F("windup"); fGrab = F("grab"); fTug = F("tug"); fFall = F("fall"); fLand = F("land");
  fTouchIn = F("touch_in"); fTouch = F("touch"); fLook = F("look"); fLeap = F("leap"); fPull = F("pull");
  fPush = F("push"); fReach = F("reach"); fHangChain = F("hang_chain"); fDuck = F("duck"); fPalm = F("palm");
  char n[16];
  for (int i = 0; i < 8; i++) {
    snprintf(n, sizeof n, "walk_%d", i); fWalk[i] = F(n);
    snprintf(n, sizeof n, "run_%d", i); fRun[i] = F(n);
  }
  for (int i = 0; i < 4; i++) { snprintf(n, sizeof n, "crawl_%d", i); fCrawl[i] = F(n); }
  fr = fIdle;
}

void Boy::place(float px, float py, bool faceLeft) {
  stride=motionTime=hangTime=decel=lastV=0;
  coyote=blinkT=0; crankDir=0; lastStepFrame=-1;
  x = px; y = py; vx = vy = 0; left = faceLeft;
  st = BS::Ground; held = nullptr; onGround = true; ground = nullptr; fellOut = false;
  fr = fIdle; landT = turnT = 0; gestureT = -1; idleT = 0; hold = 0; jumpBuf = 0;
}

const char* Boy::stateName() const {
  static const char* n[] = {"scripted", "ground", "air", "crawl", "ring", "ledge", "climb", "cart", "crank"};
  return n[(int)st];
}

void Boy::forceTouch() {
  if (st == BS::Ground) { gestureT = 0; idleT = 0; }
}

void Boy::release() {
  if (held) {
    held = nullptr;
    if (st == BS::Ring || st == BS::Ledge) { st = BS::Air; vy = 0; }
    else if (st == BS::Cart || st == BS::Crank) st = BS::Ground;
  }
}

bool Boy::overlaps(const Solid* s, float px, float py, float w, float h) const {
  return s->on && px - w / 2 < s->x1 - 0.01f && px + w / 2 > s->x0 + 0.01f && py - h < s->y1 - 0.01f &&
         py > s->y0 + 0.01f;
}

bool Boy::blocked(World& w, float px, float py, float wd, float ht) const {
  for (int i = 0; i < w.n; i++) if (overlaps(w.s[i], px, py, wd, ht)) return true;
  return false;
}

void Boy::moveX(World& w, float dx, bool allowStep) {
  float nx = x + dx;
  float W = bw(), H = bh();
  for (int i = 0; i < w.n; i++) {
    Solid* s = w.s[i];
    if (!overlaps(s, nx, y, W, H)) continue;
    if (allowStep && onGround && y - s->y0 <= STEP_UP && !blocked(w, nx, s->y0, W, H)) {
      y = s->y0;
      ground = s;
      continue;
    }
    if (dx > 0) nx = fminf(nx, s->x0 - W / 2);
    else if (dx < 0) nx = fmaxf(nx, s->x1 + W / 2);
    vx = 0;
  }
  nx = clampf(nx, w.xmin + W / 2, w.xmax - W / 2);
  x = nx;
}

void Boy::moveY(World& w, float dy) {
  float ny = y + dy;
  float W = bw(), H = bh();
  onGround = false;
  ground = nullptr;
  if (dy >= 0) {
    for (int i = 0; i < w.n; i++) {
      Solid* s = w.s[i];
      if (!s->on || x - W / 2 >= s->x1 || x + W / 2 <= s->x0) continue;
      float tol = 0.5f + (s->dy < 0 ? -s->dy : 0);   // platforms rising into the feet
      if (s->y0 >= y - tol && s->y0 <= ny) {
        ny = s->y0;
        onGround = true;
        ground = s;
      }
    }
  } else {
    for (int i = 0; i < w.n; i++) {
      Solid* s = w.s[i];
      if (!s->on || x - W / 2 >= s->x1 || x + W / 2 <= s->x0) continue;
      if (s->y1 <= y - H + 0.5f && s->y1 > ny - H) {
        ny = s->y1 + H;
        vy = 0;
      }
    }
  }
  y = ny;
}

bool Boy::snapDown(World& w, float maxDrop) {
  float W = bw();
  Solid* best = nullptr;
  for (int i = 0; i < w.n; i++) {
    Solid* s = w.s[i];
    if (!s->on || x - W / 2 >= s->x1 || x + W / 2 <= s->x0) continue;
    if (s->y0 >= y - 0.5f && s->y0 <= y + maxDrop && (!best || s->y0 < best->y0)) best = s;
  }
  if (!best) { onGround = false; ground = nullptr; return false; }
  y = best->y0;
  onGround = true;
  ground = best;
  return true;
}

Vec2 Boy::hangOffset() const {
  Vec2 g = anchorAt(fHangChain, GRIP_L, 0, 0, left);
  return Vec2{-g.x, -g.y};
}

void Boy::attach(Grab* g) {
  held = g;
  hangTime=0;
  vx = vy = 0;
  switch (g->kind) {
    case G_RING: st = BS::Ring; break;
    case G_LEDGE: st = BS::Ledge; left = g->side < 0; break;
    case G_CART: st = BS::Cart; break;
    case G_CRANK: st = BS::Crank; left = g->x < x; break;
  }
  if (g->kind == G_RING || g->kind == G_LEDGE) {
    Vec2 o = hangOffset();
    x = g->x + o.x;
    y = g->y + o.y;
    fr = fHangChain;
  }
}

void Boy::tryGrab(const Pad& p, World& w, bool air) {
  Grab* best = nullptr;
  float bd = 1e9f;
  Vec2 hand = anchorAt(fReach, GRIP_L, x, y, left);
  for (int i = 0; i < w.ng; i++) {
    Grab* g = w.g[i];
    if (!g->on) continue;
    float d = 1e9f;
    switch (g->kind) {
      case G_RING: {
        // either hand counts, the boy turns to the ring
        Vec2 h2 = anchorAt(fReach, GRIP_L, x, y, !left);
        float d1 = hypotf(hand.x - g->x, hand.y - g->y), d2 = hypotf(h2.x - g->x, h2.y - g->y);
        d = fminf(d1, d2);
        if (d2 < d1 && d <= g->radius) left = !left;
        break;
      }
      case G_LEDGE:
        if (!air || vy < -40) break;                       // only while falling or near the top
        if ((g->side > 0) == left) break;                  // must face the edge
        if (fabsf(hand.x - g->x) <= g->radius && fabsf(hand.y - g->y) <= g->radius)
          d = hypotf(hand.x - g->x, hand.y - g->y);
        break;
      case G_CART: {
        if (air || !g->objX || p.dir() == 0) break;
        float l = *g->objX, r = l + g->w;
        if (fabsf(x + 10 - l) <= 4 && !left) d = 0;        // standing on its left, facing it
        else if (fabsf(x - 10 - r) <= 4 && left) d = 0;    // on its right
        break;
      }
      case G_CRANK: {
        if (air) break;
        Vec2 h = anchorAt(fIdle, GRIP_L, x, y, g->x < x);
        d = hypotf(h.x - g->x, h.y - g->y);
        if (d > g->radius) d = 1e9f;
        break;
      }
    }
    if (d <= g->radius && d < bd) { bd = d; best = g; }
  }
  if (best) attach(best);
}

void Boy::step(float vol) {
  static const char* s[3] = {"step_1", "step_2", "step_3"};
  if (audio) audio->play(s[stepSnd++ % 3], vol);
}

void Boy::groundStep(const Pad& p, World& w) {
  int dir = p.dir();
  if (p.d && !p.a) {
    st = BS::Crawl;
    crawlMoved = false;
    // make room for the long crawling box
    for (int i = 0; i < w.n; i++) {
      Solid* s = w.s[i];
      if (!overlaps(s, x, y, 40, 32)) continue;
      if (s->x0 > x) x = s->x0 - 20; else x = s->x1 + 20;
    }
    return;
  }
  if (jumpBuf > 0) {
    jumpBuf = 0;
    st = BS::Air;
    vy = -JUMP_V;
    onGround = false;
    return;
  }
  quiet = p.b;
  if (dir) {
    if ((dir < 0) != left) {
      if (fabsf(vx) > 20) turnT = 0.08f;   // short heel plant when turning
      left = dir < 0;
      hold = 0;
    }
    hold += DT;
    float sp = WALK;
    if (hold > RUN_AFTER && !quiet) sp = WALK + (RUN - WALK) * clampf((hold - RUN_AFTER) / RUN_RAMP, 0, 1);
    if (turnT > 0) { turnT -= DT; vx = 0; }
    else vx = dir * sp;
  } else {
    hold = 0;
    turnT = 0;
    vx = approach(vx, 0, 900 * DT);
  }
  moveX(w, vx * DT, true);
  if (!snapDown(w, STEP_DOWN)) {
    st = BS::Air;
    coyote = COYOTE;
    vy = 0;
    return;
  }
  if (p.b) tryGrab(p, w, false);
}

void Boy::crawlStep(const Pad& p, World& w) {
  int dir = p.dir();
  bool canStand = !blocked(w, x, y, 20, 48);
  if (!p.d && canStand) { st = BS::Ground; return; }
  if (p.d && dir) { left = dir < 0; vx = dir * CRAWL; crawlMoved = true; }
  else vx = 0;   // releasing the direction freezes him in place
  moveX(w, vx * DT, false);
  if (!snapDown(w, STEP_DOWN)) { st = BS::Air; vy = 0; coyote = COYOTE; }
  if (jumpBuf > 0 && canStand) { jumpBuf = 0; st = BS::Air; vy = -JUMP_V; }
}

void Boy::airStep(const Pad& p, World& w) {
  int dir = p.dir();
  if (coyote > 0) {
    coyote -= DT;
    if (jumpBuf > 0) { jumpBuf = 0; coyote = 0; vy = -JUMP_V; }
  }
  if (!p.a && vy < -SHORT_V) vy = -SHORT_V;    // short press: lower jump
  vy += GRAV * DT;
  if (vy > 420) vy = 420;
  if (dir) {
    left = dir < 0;
    float cap = fmaxf(fabsf(vx), WALK);
    vx = approach(vx, dir * cap, 260 * DT);
  }
  moveX(w, vx * DT, false);
  float before = vy;
  moveY(w, vy * DT);
  if (onGround) {
    st = BS::Ground;
    vy = 0;
    justLanded = true;
    if(before>155) landT=before>270?0.17f:0.105f;
    if (before > 300) { if (audio) audio->play("land", 0.9f); }
    else step(0.6f);
    return;
  }
  if (y > w.killY) { fellOut = true; return; }
  if (p.b) tryGrab(p, w, true);
}

void Boy::update(const Pad& p, World& w) {
  justLanded = false;
  if (p.aDown) jumpBuf = BUFFER;
  else if (jumpBuf > 0) jumpBuf -= DT;
  if (st == BS::Scripted) return;

  if (onGround && ground && (ground->dx != 0 || ground->dy != 0) &&
      (st == BS::Ground || st == BS::Crawl || st == BS::Crank)) {
    x += ground->dx;
    y += ground->dy;
  }

  float startX=x;
  switch (st) {
    case BS::Ground: groundStep(p, w); break;
    case BS::Crawl: crawlStep(p, w); break;
    case BS::Air: airStep(p, w); break;
    case BS::Ring:
    case BS::Ledge: {
      if (!p.b || !held || !held->on) { held = nullptr; st = BS::Air; vy = 0; break; }
      Vec2 o = hangOffset();
      x = held->x + o.x;
      y = held->y + o.y;
      if (st == BS::Ledge && (p.aDown || p.u)) { st = BS::Climb; climbT = 0.3f; }
      break;
    }
    case BS::Climb:
      climbT -= DT;
      if (climbT <= 0 && held) {
        x = held->x + held->side * 12;
        y = held->y;
        held = nullptr;
        st = BS::Ground;
        snapDown(w, 2);
      }
      break;
    case BS::Cart: {
      if (!p.b || !held || !held->on) { held = nullptr; st = BS::Ground; break; }
      int side = left ? -1 : 1;    // +1: cart on the right of the boy
      int dir = p.dir();
      if (dir) {
        float c0 = *held->objX;
        float c1 = clampf(c0 + dir * 33 * DT, held->minX, held->maxX);
        // do not drag the cart through the boy's own wall
        float nbx = side > 0 ? c1 - 10 : c1 + held->w + 10;
        if (blocked(w, nbx, y - STEP_UP, 20, 48 - STEP_UP)) c1 = c0;
        *held->objX = c1;
        if (c1 != c0) {
          hold += DT;
          if ((int)(hold * 2.5f) != (int)((hold - DT) * 2.5f)) step(0.35f);
        }
      }
      x = side > 0 ? *held->objX - 10 : *held->objX + held->w + 10;
      vx = dir * 33.f;
      // low steps (the plate) are walked onto while pushing
      for (int i = 0; i < w.n; i++)
        if (overlaps(w.s[i], x, y, 20, 48) && y - w.s[i]->y0 <= STEP_UP) y = w.s[i]->y0;
      snapDown(w, STEP_DOWN);
      break;
    }
    case BS::Crank:
      if (!p.b || !held || !held->on) { held = nullptr; st = BS::Ground; crankDir = 0; break; }
      crankDir = p.dir();
      break;
    default: break;
  }
  if(st==BS::Ground || st==BS::Cart) {
    // Use real travel after collisions. The stance part of each cycle
    // counteracts horizontal motion exactly, even while pulling backwards.
    float distance=(x-startX)*(left?-1:1);
    float pitch=st==BS::Cart?3.3f:(fabsf(vx)>70?5.25f:3.85f);
    stride=fmodf(stride+distance/pitch+16.f,8.f);
    if(fabsf(distance)<0.001f && st==BS::Ground && !turnT && p.dir()) vx=0;
  }
  animate(p, w);
}

void Boy::animate(const Pad& p, World& w) {
  motionTime+=DT;
  decel=approach(decel,0,DT);
  if(st==BS::Ground && fabsf(lastV)>65 && !p.dir()) decel=0.16f;
  lastV=vx;
  if (landT > 0) landT -= DT;
  if (blinkT > 0) blinkT -= DT;
  bool anyInput = p.dir() != 0 || p.u || p.d || p.a;
  switch (st) {
    case BS::Ground: {
      if (landT > 0) { fr = fLand; break; }
      if (fabsf(vx) > 1) {
        bool run = fabsf(vx) > 70;
        // Advance the cycle by distance, keeping phase across walk/run.

        int i=(int)stride;
        fr = run ? fRun[i] : fWalk[i];
        if ((i == 0 || i == 4) && i != lastStepFrame) step(quiet ? 0.25f : (run ? 0.8f : 0.55f));
        lastStepFrame = i;
        idleT = 0;
        gestureT = -1;
        break;
      }
      lastStepFrame = -1;
      if (turnT > 0) { fr = fLand; break; }
      // reaching for a ring above
      if (p.b) {
        fr = fIdle;
        for (int i = 0; i < w.ng; i++) {
          Grab* g = w.g[i];
          if (g->on && g->kind == G_RING && fabsf(g->x - x) < 26 && g->y < y - 30) { fr = fReach; left = g->x < x; }
        }
        if (fr == fReach) break;
      }
      if(p.u) { fr=fLook; idleT=0; break; }
      if (anyInput) { idleT = 0; gestureT = -1; }
      idleT += DT;
      if (gestureT < 0 && gestureAllowed && idleT > gestureAt) gestureT = 0;
      if (gestureT >= 0) {
        if (anyInput) { gestureT = -1; idleT = 0; }
        else {
          gestureT += DT;
          if(gestureT<0.16f) fr=fBlink;
          else if(gestureT<0.96f) fr=fLook;
          else if(gestureT<1.10f) fr=fIdle;
          else if(gestureT<1.95f) fr=fPalm;
          else { gestureT = -1; idleT = 0; gestureAt = rng.range(4, 7); }
          if (gestureT >= 0) break;
        }
      }
      blinkIn -= DT;
      if (blinkIn <= 0) { blinkT = 0.09f; blinkIn = rng.range(2.0f, 5.0f); }
      fr = blinkT > 0 ? fBlink : fIdle;
      break;
    }
    case BS::Crawl:
      if (fabsf(vx) > 1) {
        animT += DT * 7;
        fr = fCrawl[(int)animT % 4];
      } else if (!crawlMoved) fr = fDuck;
      // stopped after crawling: keep the current crawl frame
      break;
    case BS::Air:
      fr=vy<-42?fLeap:(vy<52?fWindup:fFall);
      break;
    case BS::Ring:
    case BS::Ledge: hangTime+=DT; fr=fHangChain; break;
    case BS::Climb: fr = fReach; break;
    case BS::Cart: {
      int side = left ? -1 : 1;
      int dir = p.dir();

      fr = dir == side ? fPush : (dir == -side ? fPull : fPush);
      break;
    }
    case BS::Crank: fr=sinf(crankAngle)<-0.4f?fReach:(sinf(crankAngle)>0.36f?fPush:fPull); break;
    default: break;
  }
}

// Two short links and a hinged boot per leg. Solve the knee from the ankle
// and pelvis positions, keeping the near leg in front of the far leg.
static void gait(Gfx& g,int x,int floor,int facing,float phase,float pitch,int bob) {
  uint8_t border=g.col(0,8,16), steel=g.col(66,89,107), glow=g.col(181,206,181);
  bool running=pitch>5;
  float stance=running?3.25f:4.15f;
  for(int k=0;k<2;k++) {
    float q=fmodf(phase+4*k,8.f);
    float u=clampf((q-stance)/(8-stance),0,1);
    float swing=sinf(u*3.141593f);
    float dx=pitch*(stance*0.5f-(q<stance?q:stance*(1-smooth01(u))));
    int ax=x+facing*iround(dx + (k?-2:2));
    int ay=floor-4-iround((running?7:4)*swing);
    int hx=x+facing*(k?-4:3),hy=floor-17+bob;
    float vx=ax-hx,vy=ay-hy,len=sqrtf(vx*vx+vy*vy);
    float bend=sqrtf(fmaxf(0,66-len*len*.25f))/fmaxf(len,1);
    int kx=iround((hx+ax)*.5f+facing*vy*bend);
    int ky=iround((hy+ay)*.5f-facing*vx*bend);
    uint8_t shell=k?steel:g.col(33,45,66),edge=k?glow:steel;
    for(int pass=0;pass<2;pass++) {
      int r=pass?2:3;
      for(int i=-r;i<=r;i++) {
        g.line(hx+i,hy,kx+i,ky,pass?shell:border);
        g.line(kx+i,ky,ax+i,ay,pass?shell:border);
      }
    }
    g.rect(kx-3,ky-2,7,5,border);
    g.rect(kx-2,ky-1,5,3,shell);
    g.rect(kx-1,ky-1,3,1,edge);
    g.rect(ax-3,ay-3,7,2,shell);
    g.rect(ax-2,ay-3,4,1,edge);
    g.pixel(kx,ky,g.col(189,150,107));
    g.line(kx-facing*2,ky+2,ax-facing*2,ay,edge);
    int boot=ax-4+facing;
    g.rect(boot,ay-1,10,5,border);
    g.rect(boot+1,ay,8,2,shell);
    g.rect(boot+1,ay+2,8,1,steel);
    g.rect(ax+facing*3-1,ay,3,1,edge);
  }
}

void Boy::draw(Gfx& g, float camX, float camY) const {
  const Image* atlas = pack->image("boy");
  int px=iround(x-camX),py=iround(y-camY);
  int bob=0,nod=0,lean=0;
  const Frame* legs=nullptr;
  bool walking=false;
  if(st==BS::Ground && (fr==fIdle || fr==fBlink || fr==fLook || fr==fPalm)) {
    // The servo settles after braking.
    bob=iround(0.65f*sinf(motionTime*3.1f));
    lean=iround(decel*12);
    nod=fr==fLook?-1:iround(0.56f*sinf(motionTime*3.1f-0.9f));
  } else if(st==BS::Ground && fr==fLand) {
    bob=iround(landT*13);
  } else if(st==BS::Ground && fabsf(vx)>1) {
    walking=true;
    bob=iround(sinf(stride*1.5708f));
    lean=iround(decel*12);
    nod=iround(0.6f*cosf(stride*1.5708f-0.7f));
  } else if(st==BS::Cart && fabsf(vx)>1) {

    walking=true;
    bob=iround(sinf(stride*1.5708f));
    nod=iround(0.65f*sinf(stride*1.5708f));
  } else if(st==BS::Crank) {
    lean=iround(2*cosf(crankAngle));
    bob=iround(1.5f*sinf(crankAngle));
  } else if(st==BS::Ring || st==BS::Ledge) {
    // A little residual swing below the fixed hand grip.
    legs=fWalk[2+iround(1.8f*sinf(hangTime*8)*expf(-hangTime*2))];
  } else if(st==BS::Climb && held) {
    float u=smooth01(1-climbT/0.3f);
    px+=iround((held->x+12*held->side-x)*u);
    py+=iround((held->y-y)*u);
  }
  if(onGround && st!=BS::Air && st!=BS::Ring && st!=BS::Ledge)
    g.rect(px-11,py,22,1,g.col(8,12,16));
  if(walking) gait(g,px,py,left?-1:1,stride,st==BS::Cart?3.3f:(fabsf(vx)>70?5.25f:3.85f),bob);
  g.blitFrame(atlas,fr,px,py,left,glow,bob,lean,nod,legs,walking);
}

}  // namespace rb
