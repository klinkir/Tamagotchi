// The boy: movement, collisions, grabbing and choice of animation frame.
// Units: pixels, pixels per second. The point (x,y) is between the soles.
#pragma once
#include "rb_gfx.h"
#include "rb_audio.h"

namespace rb {

// Axis-aligned solid. Its top is a floor. dx/dy = how far it moved this step (carries the boy).
struct Solid {
  float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
  bool on = true;
  float dx = 0, dy = 0;
  void set(float a, float b, float c, float d) { x0 = a; y0 = b; x1 = c; y1 = d; }
};

enum GrabKind { G_RING, G_LEDGE, G_CART, G_CRANK };

struct Grab {
  GrabKind kind = G_RING;
  bool on = true;
  float x = 0, y = 0;      // ring/ledge/crank: the point the hand takes
  float radius = 10;       // how close the hand has to be
  int side = 1;            // ledge: +1 = edge is to the right of the boy
  float* objX = nullptr;   // cart: its left edge (moved by the boy)
  float w = 0, minX = 0, maxX = 0;
};

struct World {
  Solid* s[48];
  int n = 0;
  Grab* g[16];
  int ng = 0;
  float xmin = 0, xmax = 100000, killY = 100000;
  void reset() { n = ng = 0; }
  void add(Solid* x) { if (n < 48) s[n++] = x; }
  void add(Grab* x) { if (ng < 16) g[ng++] = x; }
};

enum class BS { Scripted, Ground, Air, Crawl, Ring, Ledge, Climb, Cart, Crank };

class Boy {
public:
  void init(const Pack* p, Audio* a);
  void place(float px, float py, bool faceLeft);       // standing, control on
  void update(const Pad& p, World& w);
  void draw(Gfx& g, float camX, float camY) const;
  Vec2 anchor(int which) const { return anchorAt(fr, which, x, y, left); }
  const char* stateName() const;
  void forceTouch();                                   // reach for the nape now
  void release();                                      // let go of whatever is held

  float x = 0, y = 0, vx = 0, vy = 0;
  bool left = false;
  BS st = BS::Scripted;
  const Frame* fr = nullptr;
  bool glow = true;
  Grab* held = nullptr;
  float crankAngle=0;
  int crankDir = 0;           // while on a crank: -1, 0, +1 from the d-pad
  bool onGround = false;
  bool fellOut = false;       // dropped below the world (room decides what happens)
  bool gestureAllowed = true;
  bool quiet = false;         // B held far from objects: soft steps
  bool justLanded = false;
  float speedAbs() const { return fabsf(vx); }

  // frames
  const Frame *fIdle, *fBlink, *fWake, *fOff, *fHang, *fWindup, *fGrab, *fTug, *fFall, *fLand, *fTouchIn,
      *fTouch, *fLook, *fLeap, *fPull, *fPush, *fReach, *fHangChain, *fDuck, *fPalm;
  const Frame *fWalk[8], *fRun[8], *fCrawl[4];

private:
  const Pack* pack = nullptr;
  Audio* audio = nullptr;
  Rng rng;
  Solid* ground = nullptr;
  float hold = 0, turnT = 0, coyote = 0, jumpBuf = 0, landT = 0, climbT = 0;
  float idleT = 0, gestureAt = 5, gestureT = -1, blinkIn = 3, blinkT = 0;
  float animT = 0;
  float stride=0, motionTime=0, hangTime=0, decel=0;
  float lastV=0;
  int animI = 0, lastStepFrame = -1, stepSnd = 0;
  bool crawlMoved = false;
  bool crawling() const { return st == BS::Crawl; }
  float bw() const { return crawling() ? 40.f : 20.f; }
  float bh() const { return crawling() ? 32.f : 48.f; }
  bool overlaps(const Solid* s, float px, float py, float w, float h) const;
  bool blocked(World& w, float px, float py, float wd, float ht) const;
  void moveX(World& w, float dx, bool allowStep);
  void moveY(World& w, float dy);
  bool snapDown(World& w, float maxDrop);
  void tryGrab(const Pad& p, World& w, bool air);
  void attach(Grab* g);
  Vec2 hangOffset() const;    // feet - grip while hanging
  void groundStep(const Pad& p, World& w);
  void airStep(const Pad& p, World& w);
  void crawlStep(const Pad& p, World& w);
  void animate(const Pad& p, World& w);
  void step(float vol);
};

}  // namespace rb
