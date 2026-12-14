#include "rb_game.h"
#include <stdio.h>
#include <new>

namespace rb {

bool Game::init(Platform& p, const char* packPath) {
  plat = &p;
  if (!pack.load(p, packPath)) return false;
  if (!gfx) gfx = new (std::nothrow) Gfx();
  if (!gfx) return false;
  gfx->init(&pack);
  audio.init(&pack);
  boy.init(&pack, &audio);
  cCable = pack.nearest(214, 104, 56);
  cCableDark = pack.nearest(64, 30, 32);
  cCableHi = pack.nearest(250, 172, 104);
  cSpark = pack.nearest(255, 168, 80);
  cSparkHot = pack.nearest(255, 246, 205);
  cOrange = pack.nearest(239, 142, 66);
  cDark = pack.nearest(8, 16, 25);
  cWhite = pack.nearest(236, 236, 226);
  cHint = pack.nearest(165, 255, 239);
  rooms[0] = makeStreet();
  rooms[1] = makeCounterweights();
  rooms[2] = makeLift();
  rooms[3] = makeStairs();
  rooms[4] = makePatrol();
  rooms[5] = makeTram();
  for (Room* r : rooms) r->g = this;
  SaveData s;
  if (p.saveRead(&s, sizeof s) && s.magic == SaveData().magic && s.room < ROOM_COUNT && !(s.flags & F_DONE)) {
    save = s;
    enterRoom(save.room, true);
  } else {
    newGame();
  }
  return true;
}

void Game::newGame() {
  paused=false; audio.pause(false);
  pending=P_NONE; fadeDir=0; fadeT=endT=0;
  save = SaveData();
  writeSave();
  audio.stopAll();
  enterRoom(0, false);
}

void Game::debugRoom(int i) {
  if (i < 0 || i >= ROOM_COUNT) return;
  fadeDir=0; fadeT=endT=0; pending=P_NONE;
  paused=false; audio.pause(false);
  if(i==4) save.flags &= ~(F_ISLAND|F_TICKET|F_MOTH|F_RESCUE|F_DONE);
  if (i >= 1) save.flags |= F_STREET;
  save.room = (uint8_t)i;
  save.x = save.y = -1;
  audio.stopAll();
  enterRoom(i, false);
}

void Game::writeSave() {
  if (plat) plat->saveWrite(&save, sizeof save);
}

void Game::checkpoint(float x, float y) {
  save.room = (uint8_t)cur;
  save.x = (int16_t)iround(x);
  save.y = (int16_t)iround(y);
  save.left = boy.left;
  writeSave();
}

void Game::enterRoom(int r, bool restore) {
  cur = r;
  roomTime = 0;
  draft = 0;
  impactTime = -1;
  hintB = hintJump = hintMove = false;
  camHold = 0;
  camFollowY = false;
  camLock = false;
  world.reset();
  boy.place(40, 199, false);
  boy.glow = true;
  rooms[r]->enter(restore);
  snapCamera();
  char line[96];
  snprintf(line, sizeof line, "enter,%s,%.1f", rooms[r]->name(), save.playSeconds);
  plat->log(line);
}

void Game::goRoom(int r) {
  if (pending != P_NONE) return;
  char line[96];
  snprintf(line, sizeof line, "leave,%s,%.1f", rooms[cur]->name(), roomTime);
  plat->log(line);
  pending = r >= ROOM_COUNT ? P_END : P_ROOM;
  pendingRoom = r;
  fadeDir = 1;
}

void Game::respawn() {
  if (pending != P_NONE) return;
  plat->log("retry");
  pending = P_RESPAWN;
  fadeDir = 1;
}

void Game::respawnNow() {
  if(pending!=P_NONE) return;
  audio.stopAll();
  enterRoom(cur, true);
}

void Game::snapCamera() {
  if (camLock) return;
  camX = clampf(boy.x - 131, camMinX, camMaxX);
  if (camFollowY) camY = clampf(boy.y - 199, camMinY, camMaxY);
  else camY = clampf(camY, camMinY, camMaxY);
}

void Game::followCamera() {
  if (camLock) return;
  if (camHold > 0) camHold -= DT;
  else {
    float sx = boy.x - camX;
    float k = fminf(1.f, DT * 9);
    if (sx > 154) camX += (sx - 154) * k;
    else if (sx < 108) camX += (sx - 108) * k;
  }
  camX = clampf(camX, camMinX, camMaxX);
  if (camFollowY && boy.onGround) camY += (boy.y - 199 - camY) * fminf(1.f, DT * 6);
  camY = clampf(camY, camMinY, camMaxY);
}

void Game::step(const Buttons& b) {
  Pad p;
  p.l = b.left; p.r = b.right; p.u = b.up; p.d = b.down; p.a = b.a; p.b = b.b;
  p.aDown = b.a && !prev.a; p.aUp = !b.a && prev.a; p.bDown = b.b && !prev.b;
  p.menuDown = b.menu && !prev.menu;
  p.knob = b.knob;
  prev = b;
  if (p.menuDown && pending == P_NONE) {
    paused = !paused;
    audio.pause(paused);
  }
  if (paused) return;
  time += DT;
  roomTime += DT;
  save.playSeconds += DT;

  if (fadeDir > 0) {
    fadeT += DT / (pending == P_END ? 1.5f : 0.3f);
    if (fadeT >= 1) {
      fadeT = 1;
      if (pending == P_ROOM) {
        save.room = (uint8_t)pendingRoom;
        save.x = save.y = -1;
        writeSave();
        enterRoom(pendingRoom, false);
        fadeDir = -1;
        pending = P_NONE;
      } else if (pending == P_RESPAWN) {
        enterRoom(cur, true);
        fadeDir = -1;
        pending = P_NONE;
      } else if (pending == P_END) {
        endT += DT;
        audio.ambientVolume(0, 2.0f);
        if (endT > 3.5f) {
          endT = 0;
          pending = P_NONE;
          newGame();
          fadeT=1; fadeDir=-1;
        }
        return;
      }
    }
  } else if (fadeDir < 0) {
    fadeT -= DT / 0.3f;
    if (fadeT <= 0) { fadeT = 0; fadeDir = 0; }
  }

  Pad use = fadeDir > 0 ? Pad() : p;
  hintB = hintJump = hintMove = false;
  Room* r = rooms[cur];
  r->update(use);
  bool airborne = !boy.onGround && boy.vy > 140;
  boy.update(use, world);
  if (airborne && boy.onGround) kickDust(boy.x, boy.y);
  r->post(use);
  followCamera();
}

void Game::layer(const Image* im, float k, int ox, int oy, float ky) {
  gfx->blit(im, ox - iround(k * camX), oy - iround(ky * camY));
}

// A cool edge marks usable metal. Keep the warm lighting for scenery.
void Game::focus(Gfx& gx,int x,int y,int w,int h,bool close) {
  if(x+w<0 || x>=320 || y+h<0 || y>=240) return;
  uint8_t c=close?cHint:gx.col(82,202,206);
  int d=close?5:3;
  for(int i=0;i<2;++i) for(int j=0;j<2;++j) {
    gx.rect(x+i*(w-d),y+j*(h-1),d,1,c,true);
    gx.rect(x+i*(w-1),y+j*(h-d),1,d,c,true);
  }
  int p=iround(fmodf(roomTime*22,w+32.f));
  if(p<w-2) gx.rect(x+p,y,3,1,cWhite,true);
  if(close) gx.addLight(x+w/2,y+h/2,w/2+19,0.22f+0.07f*sinf(time*5));
}

void Game::drawHintB(Gfx& gx) {
  if (!hintB) return;
  int cx = iround(boy.x - camX) - 22, cy = iround(boy.y - camY) - 62;
  if(cx<8) cx+=44;
  if(hintJump || hintMove) {
    // The second key is the jump button on the same input device.
    int u=cx, v=cy-15;
    gx.rect(u-6,v-6,13,13,cDark,true);
    if(hintJump) {
#if defined(_WIN32)
      gx.rect(u-3,v-3,7,1,cWhite,true);
      gx.rect(u-3,v+3,7,1,cWhite,true);
      gx.line(u-3,v+3,u+3,v-3,cWhite,true);
#else
      gx.line(u-3,v+3,u,v-3,cWhite,true);
      gx.line(u+3,v+3,u,v-3,cWhite,true);
      gx.rect(u-2,v+1,5,1,cWhite,true);
#endif
    } else {
      gx.rect(u-4,v,8,1,cWhite,true);
      gx.line(u,v-4,u+4,v,cWhite,true);
      gx.line(u,v+4,u+4,v,cWhite,true);
    }
    gx.rect(u-1,cy-8,3,1,cHint,true);
    gx.rect(u,cy-9,1,3,cHint,true);
  }
  gx.rect(cx-6,cy-6,13,13,cDark,true);
  static const char* ring[11] = {"   #####   ", "  #     #  ", " #       # ", "#         #", "#         #",
                                 "#         #", "#         #", "#         #", " #       # ", "  #     #  ",
                                 "   #####   "};
#if defined(_WIN32)
  static const char* letter[7] = {"#...#", "#...#", ".#.#.", "..#..", ".#.#.", "#...#", "#...#"};
#else
  static const char* letter[7] = {"####.", "#...#", "#...#", "####.", "#...#", "#...#", "####."};
#endif
  for (int j = 0; j < 11; j++)
    for (int i = 0; i < 11; i++)
      if (ring[j][i] == '#') gx.pixel(cx - 5 + i, cy - 5 + j, cHint, true);
  for (int j = 0; j < 7; j++)
    for (int i = 0; i < 5; i++)
      if (letter[j][i] == '#') gx.pixel(cx - 2 + i, cy - 3 + j, cWhite, true);
}

void Game::kickDust(float x, float y) {
  impact = {x, y};
  impactTime = roomTime;
}

// Small subpixel highlights in the final RGB565 buffer. Leave bright details
// (eyes and prompts) intact. No second framebuffer or game RNG.
static void mote(uint16_t* fb, float x, float y, float amount) {
  int ix = (int)floorf(x), iy = (int)floorf(y);
  if ((unsigned)ix >= SCREEN_W-1 || (unsigned)iy >= SCREEN_H-1) return;
  x -= ix;
  y -= iy;
  for (int j = 0; j < 2; ++j) for (int i = 0; i < 2; ++i) {
    auto& c = fb[(iy+j)*SCREEN_W + ix+i];
    int v = iround(amount * (i ? x : 1-x) * (j ? y : 1-y));
    if (v && (c>>11) < 20 && ((c>>5)&63) < 40 && (c&31) < 20)
      c += v * 0x841; // one red, two green, one blue per level (v <= 10)
  }
}

void Game::drawAir(uint16_t* fb) const {
  if (cur == 0 || cur >= 3 || gfx->fade <= 0) return;
  Rng seed;
  seed.s += cur;
  float t = roomTime, light = gfx->fade;
  // Two depth planes drift through the frame, including over the foreground.
  for (int i = 0; i < 82; ++i) {
    float z = i < 56 ? 0.62f : 1.16f;
    float phase = seed.range(0, 6.28f);
    float x = seed.range(0, 336) + z*(t*seed.range(-4, 6) - camX + 6*sinf(t*0.68f+phase));
    float y = seed.range(0, 256) + z*(t*seed.range(1, 5) - camY + 4*cosf(t*0.49f+phase));
    x -= floorf(x/336)*336 + 8;
    y -= draft*z*clampf(1-fabsf(x-152)/100, 0, 1);
    y -= floorf(y/256)*256 + 8;
    float beam = cur == 2 ? clampf(1-fabsf(x-152)/58,0,1) : 0;
    float v = (1.8f + 1.7f*z + 4*beam)*(0.65f + 0.35f*sinf(t*1.35f+phase));
    mote(fb,x,y,v*light);
  }
  float age = t-impactTime;
  if (impactTime >= 0 && age < 0.68f) {
    float u = age/0.68f;
    for (int i=0; i<14; ++i) {
      float dx = (i%2 ? 1 : -1)*(3 + seed.range(9,28)*u*(2-u));
      float dy = seed.range(4,17)*u*(2-u);
      mote(fb,impact.x+dx-camX,impact.y-2-dy-camY,9*(1-u)*light);
    }
  }
}

void Game::render(uint16_t* fb) {
  gfx->clear();
  gfx->ambient(1);
  rooms[cur]->draw(*gfx);
  drawHintB(*gfx);
  gfx->fade = (1 - fadeT) * (paused ? 0.45f : 1.f);
  gfx->resolve(fb);
  drawAir(fb);
}

void Game::debugText(char* out, int n) const {
  snprintf(out, n, "%s  x=%.1f y=%.1f  %s%s  cam=%.0f,%.0f  flags=%02X  cp=%d,%d  t=%.0fs",
           rooms[cur]->name(), boy.x, boy.y, boy.stateName(), boy.onGround ? " gnd" : "", camX, camY,
           (unsigned)save.flags, save.x, save.y, roomTime);
}

}  // namespace rb
