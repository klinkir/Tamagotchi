// Chapter I "Пробуждение": rooms, camera, transitions, save.
#pragma once
#include "rb_boy.h"

namespace rb {

constexpr int ROOM_COUNT=6;

enum SaveFlag : uint32_t {
  F_STREET = 1,       // first street visited (legacy save bit)
  F_POWER = 256, F_PHONE = 512,
  F_ISLAND=1024, F_TICKET=2048, F_MOTH=4096, F_RESCUE=8192,
  F_GATE1 = 2,        // first shutter passed and locked
  F_PLATE = 4,        // cart pushed into the niche, plate down, stopper up
  F_LATCH = 8,        // second shutter held 36 px above the floor
  F_LIFT_TOP = 16,    // cage locked at the top landing
  F_STEP = 32,        // loose step fell (and the far support twitched)
  F_DONE = 64,        // chapter finished
  F_PLATE_HINT = 128, // plate already rang after the first miss
};

struct SaveData {
  uint32_t magic = 0x52425331;   // "RBS1"
  uint8_t room = 0, left = 0, pad[2] = {};
  int16_t x = -1, y = -1;        // checkpoint, -1 = room entry
  uint32_t flags = 0;
  float cart1 = 96, cart2 = 301; // carts of rooms 01 and 02
  int32_t liftTeeth = 0;
  float playSeconds = 0;
};

class Game;

class Room {
public:
  Game* g = nullptr;
  virtual ~Room() {}
  virtual const char* name() const = 0;
  virtual void enter(bool restore) = 0;    // restore: put the hero on the saved checkpoint
  virtual void update(const Pad& p) = 0;   // objects + world, before the hero moves
  virtual void post(const Pad& p) { (void)p; }
  virtual void draw(Gfx& gx) = 0;
};

class Game {
public:
  bool init(Platform& p, const char* packPath);
  void step(const Buttons& b);     // one logic step (1/60 s)
  void render(uint16_t* fb);       // RGB565 320x240
  void debugText(char* out, int n) const;
  void newGame();
  void debugRoom(int i);           // jump to a room (PC test keys)
  void respawnNow();               // F5 on PC

  // shared state for rooms
  Platform* plat = nullptr;
  Pack pack;
  Gfx* gfx = nullptr;
  Audio audio;
  Boy boy;
  World world;
  SaveData save;
  Rng rng;
  float camX = 0, camY = 0, camMinX = 0, camMaxX = 0, camMinY = 0, camMaxY = 0;
  float camHold = 0;               // seconds the camera stops leading
  bool camFollowY = false;
  bool camLock = false;            // room drives the camera itself
  float roomTime = 0, time = 0;
  bool paused = false, debug = false;
  bool hintJump=false, hintMove=false;
  bool hintB = false;              // show the B prompt near the hero

  const Image* img(const char* n) const { return pack.image(n); }
  void layer(const Image* im, float k, int ox, int oy, float ky = 1);
  void focus(Gfx& gx,int x,int y,int w,int h,bool close);
  void drawHintB(Gfx& gx);
  void kickDust(float x, float y);
  float draft = 0; // displacement from the lift
  void goRoom(int r);
  void respawn();                  // fade, then the room puts the hero back on its checkpoint
  void checkpoint(float x, float y);
  void setFlag(uint32_t f) { save.flags |= f; }
  bool flag(uint32_t f) const { return (save.flags & f) != 0; }
  void snapCamera();
  void writeSave();
  int roomIndex() const { return cur; }

  // palette colours used by procedural drawing
  uint8_t cCable = 0, cCableDark = 0, cCableHi = 0, cSpark = 0, cSparkHot = 0,
          cOrange = 0, cDark = 0, cWhite = 0, cHint = 0;

private:
  Vec2 impact;
  float impactTime = -1;
  void drawAir(uint16_t* fb) const;
  Room* rooms[ROOM_COUNT] = {};
  int cur = 0;
  enum Pending { P_NONE, P_ROOM, P_RESPAWN, P_END } pending = P_NONE;
  int pendingRoom = 0;
  float fadeT = 0;                 // 0 = clear; transitions fade out then in
  int fadeDir = 0;
  Buttons prev;
  float endT = 0;
  void enterRoom(int r, bool restore);
  void followCamera();
};

Room* makeStreet();
Room* makeCounterweights();
Room* makeLift();
Room* makeStairs();
Room* makePatrol();
Room* makeTram();

}  // namespace rb
