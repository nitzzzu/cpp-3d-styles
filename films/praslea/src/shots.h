// The cut: one film clock drives cameras, performance, the thief, arrows, light and captions.
#pragma once
#include "world.h"
#include "post.h"
#include <initializer_list>
#include <string>

constexpr float FPS = 24.f;

struct Cam { V3 pos{0, 1.5f, 8}, target{0, 1.5f, 0}; float fov = 40, roll = 0; };

struct Key { float t, v; };
inline float track(std::initializer_list<Key> k, float t) {
  const Key *a = k.begin();
  if (t <= a->t) return a->v;
  for (const Key *b = a + 1; b != k.end(); a = b, b++)
    if (t <= b->t) return mixf(a->v, b->v, ease((t - a->t) / (b->t - a->t)));
  return (k.end() - 1)->v;
}
inline float lin(float a, float b, float t) { return clamp01((t - a) / (b - a)); }

struct Shot { float a, b; const char *name; };
// Shot table (seconds). Keep in step with tools/make.py and src/sound.cpp.
static const Shot SHOTS[] = {
  {0, 9, "01 garden"},     {9, 16.5f, "02 apples"},  {16.5f, 24, "03 watch"}, {24, 41, "04 stakes"},
  {41, 47, "05 dawn eyes"}, {47, 56, "06 thief"},   {56, 60, "07 draw"},    {60, 68, "08 arrows"},
  {68, 73, "09 silence"},  {73, 82, "10 trail"},   {82, 97, "11 road"},
};
constexpr float FILM_END = 97.f;
inline int shotAt(float t) { for (int i = 0; i < 11; i++) if (t < SHOTS[i].b) return i; return 10; }

// ---------------------------------------------------------------------------- performance poses
inline Pose seated() {
  Pose p; p.pelvis = {0, .56f, 0}; p.lean = .08f;
  p.footL = {.16f, 0, .46f}; p.footR = {-.16f, 0, .46f};
  p.kneeL = {.15f, 1, 1}; p.kneeR = {-.15f, 1, 1};
  p.handL = {.2f, .62f, .30f}; p.handR = {-.2f, .62f, .30f};
  p.elbowL = {1, -1, -.6f}; p.elbowR = {-1, -1, -.6f};
  p.bowMode = 1; p.hp = .08f;
  return p;
}
inline Pose aiming(float draw) {
  Pose p; p.pelvis = {0, .93f, 0}; p.lean = .02f; p.twist = -1.2f; p.side = .0f;
  p.footL = {.28f, 0, .1f}; p.footR = {-.2f, 0, -.12f};
  p.footYawL = .3f; p.footYawR = -1.f;
  p.kneeL = {.2f, 0, 1}; p.kneeR = {-.4f, 0, 1};
  p.hy = 1.15f; p.hp = .05f; p.hr = .1f;
  // bow arm straight toward the target (+z local), draw hand toward the cheek
  p.handL = {.05f, 1.42f, .64f};
  p.handR = mix(V3(.0f, 1.40f, .3f), V3(-.07f, 1.5f, .07f), draw);
  p.elbowL = {.6f, -.4f, 0}; p.elbowR = {-.2f, -.25f, -1.f};
  p.bowMode = 2; p.draw = draw; p.arrowNocked = true;
  p.gazeY = 0; p.open = 1; p.brow = -.4f;
  return p;
}
inline Pose crouch() {
  Pose p; p.pelvis = {0, .58f, -.08f}; p.lean = .5f;
  p.footL = {.16f, 0, .3f}; p.footR = {-.14f, .02f, -.42f};
  p.kneeL = {.15f, 1, 1}; p.kneeR = {-.05f, -1, 1.2f};
  p.handL = {.25f, .55f, .42f}; p.handR = {-.08f, .06f, .62f};
  p.elbowL = {1, -1, 0}; p.elbowR = {-1, -.5f, -.3f};
  p.bowMode = 0; p.hp = .45f; p.open = .85f;
  return p;
}
inline Pose standing() {
  Pose p; p.pelvis = {0, .985f, 0}; p.lean = .02f;
  p.footL = {.13f, 0, .02f}; p.footR = {-.13f, 0, -.04f};
  p.kneeL = {.1f, 0, 1}; p.kneeR = {-.1f, 0, 1};
  p.handL = {.28f, .82f, .02f}; p.handR = {-.12f, 1.12f, .34f};
  p.elbowL = {1, -.5f, -.5f}; p.elbowR = {-1, -1, -.2f};
  p.bowMode = 0; p.apple = true;
  return p;
}

inline Frame heroFrame(V3 base, float yaw) { return frameLook(base, rotY(V3(1, 0, 0), yaw), V3(0, 1, 0)); }

// ---------------------------------------------------------------------------- arrows
struct Shot3 { float launch, hit; };
static const Shot3 ARROW[3] = {{59.4f, 60.0f}, {61.5f, 62.05f}, {63.2f, 63.8f}};

inline void setupFrame(World &W, Light &L, Cam &C, Captions &cap, float t) {
  W.t = t; L.t = t;
  int s = shotAt(t);
  float u = t - SHOTS[s].a;
  // --- light over the night
  L.dawn = track({{0, 0}, {40, 0}, {47, .18f}, {56, .32f}, {68, .48f}, {73, .72f}, {82, .9f}, {97, 1.f}}, t);
  L.mist = track({{0, .1f}, {60, .2f}, {73, .45f}, {97, .35f}}, t);
  L.moon = 1 - .85f * smooth(.4f, 1.f, L.dawn);
  L.sun = smooth(.62f, 1.f, L.dawn);
  L.sunDir = norm(V3(.95f, mixf(-.02f, .12f, smooth(.6f, 1.f, L.dawn)), -.12f));
  L.lamp = track({{0, 1}, {40, .85f}, {60, .6f}, {68, .25f}, {73, 0}}, t);
  L.lamp *= .88f + .07f * std::sin(t * 13.1f) + .05f * std::sin(t * 31.7f + 1.3f);
  W.lampLevel = track({{0, 1}, {60, .7f}, {68, .3f}, {73, 0}}, t);
  L.glow = track({{0, 1}, {60, 1}, {68, .7f}, {82, .4f}}, t);
  L.exposure = mixf(2.2f, 1.2f, ease(L.dawn));
  L.warmth = .2f * L.dawn;
  W.wind = track({{0, .35f}, {40, .5f}, {47, .9f}, {56, .5f}, {68, .15f}, {97, .3f}}, t);
  // --- the watch post
  V3 base = W.heroBase;
  Frame hf = heroFrame(base, 0);
  W.stakeF = hf.from(V3(0, 0, .25f));
  W.stakeB = hf.from(V3(0, 0, -.2f));
  W.stakeB.y = 0;
  // --- hero performance
  Pose p = seated();
  W.heroOn = true;
  if (t < 41) {
    // night vigil: drowsy nods into the stakes (shot 04)
    float g = t;
    p.hp = track({{0, .1f}, {26, .12f}, {29.5f, .45f}, {31.2f, .72f}, {31.42f, .78f}, {31.55f, .05f}, {32.2f, -.06f}, {33.f, .02f},
                  {35.f, .02f}, {37.4f, -.3f}, {38.3f, -.5f}, {38.42f, -.53f}, {38.6f, .12f}, {39.1f, .0f}, {41, -.02f}}, g);
    p.lean = track({{0, .08f}, {26, .08f}, {31.2f, .2f}, {31.55f, .02f}, {33, .06f}, {35, .06f}, {38.3f, -.04f}, {38.6f, .1f}, {41, .04f}}, g);
    p.open = track({{0, 1}, {25.f, 1}, {27.f, .55f}, {28.6f, .35f}, {29.6f, .12f}, {30.4f, 0}, {31.42f, 0}, {31.5f, 1.15f}, {32.4f, 1.1f},
                    {32.55f, .1f}, {32.7f, 1}, {35, .9f}, {36.2f, .4f}, {37.3f, 0}, {38.42f, 0}, {38.5f, 1.15f}, {39.3f, 1.05f}, {39.45f, .1f}, {39.6f, 1}}, g);
    p.brow = track({{0, 0}, {31.42f, -.3f}, {31.5f, 1}, {33, .3f}, {38.42f, -.2f}, {38.5f, 1}, {40, .2f}}, g);
    p.hy = track({{0, 0}, {18, .0f}, {20, -.25f}, {22, -.25f}, {23.5f, 0}, {38.6f, 0}, {39.0f, .12f}, {39.25f, -.12f}, {39.5f, .06f}, {39.8f, 0}}, g);
    p.hr = track({{0, 0}, {30, .05f}, {31.4f, .08f}, {31.6f, 0}, {37, -.05f}, {38.4f, -.06f}, {38.6f, 0}}, g);
    p.gazeY = track({{0, 0}, {19, .0f}, {20, -.3f}, {22.5f, -.3f}, {23.5f, 0}}, g);
    p.gazeP = track({{0, .05f}, {20, -.15f}, {22, -.15f}, {23.5f, .05f}}, g);
  } else {
    // shot 05: before dawn, awake; a rustle draws his eyes to the tree
    p.hp = .02f; p.lean = .1f; p.open = track({{41, .95f}, {43.2f, .95f}, {43.5f, 1.15f}, {47, 1.1f}}, t);
    p.brow = track({{41, 0}, {43.3f, 0}, {43.6f, .8f}, {47, .5f}}, t);
    p.hy = track({{41, -.35f}, {43.6f, -.35f}, {45.2f, .05f}}, t);
    p.gazeY = track({{41, -.1f}, {43.4f, -.1f}, {43.7f, .45f}, {45.2f, .1f}}, t);
    p.gazeP = track({{41, -.05f}, {44, .12f}}, t);
    p.hp = track({{41, .05f}, {44, -.06f}}, t);
  }
  Frame rootF = hf;
  if (t >= 56 && t < 82) {
    // standing, shooting toward the tree
    // side-on stance beside the stakes; local +z (the bow arm) points at the thief
    rootF = frameLook(base + V3(.35f, 0, .5f), norm(V3(1, 0, .05f)), V3(0, 1, 0));
    // draw, hold, release; then reach for the next arrow
    float dr = 0; bool nocked = false;
    float prev = 56.f;
    for (int i = 0; i < 3; i++) {
      float L0 = ARROW[i].launch;
      if (t < L0) {
        float st = i == 0 ? 56.f : max(prev + .3f, L0 - 1.25f);
        nocked = t > st;
        dr = i == 0 ? track({{56, .15f}, {57.6f, .95f}, {58.4f, 1.f}}, t) : track({{st, .15f}, {L0 - .4f, 1.f}}, t);
        break;
      }
      prev = L0;
    }
    p = aiming(dr);
    p.arrowNocked = nocked;
    if (!nocked) { p.draw = 0; p.handR = V3(-.1f, 1.48f, -.03f); }
    p.open = 1; p.brow = track({{56, -.2f}, {58, -.6f}, {64, -.6f}, {64.4f, .6f}, {68, .3f}}, t);
  }
  if (t >= 73) {
    rootF = frameLook(V3(2.25f, 0, 1.6f), norm(V3(1, 0, -.1f)), V3(0, 1, 0));
    if (t < 82) {
      p = crouch();
      // touches the drop, then lifts his head to follow the trail
      p.handR = mix(V3(-.08f, .25f, .62f), V3(-.08f, .045f, .66f), track({{73, 0}, {75.5f, 0}, {77.2f, 1}, {78.6f, 1}, {79.8f, .3f}}, t));
      p.hp = track({{73, .55f}, {78.6f, .6f}, {80.4f, -.05f}}, t);
      p.lean = track({{73, .55f}, {78.6f, .55f}, {80.4f, .32f}}, t);
      p.open = track({{73, .8f}, {78.6f, .8f}, {80.2f, 1.f}}, t);
      p.brow = track({{73, .1f}, {78.8f, .1f}, {80.2f, -.5f}}, t);
      p.gazeP = track({{73, -.35f}, {78.6f, -.35f}, {80.2f, .05f}}, t);
      p.handL = {.25f, .55f, .42f};
    } else {
      rootF = frameLook(V3(3.0f, 0, 1.55f), norm(V3(1, 0, -.1f)), V3(0, 1, 0));
      p = standing();
      p.hy = track({{82, -.6f}, {86, -.6f}, {88.5f, 0.f}}, t);
      p.gazeY = track({{82, -.2f}, {86, -.2f}, {88.5f, 0}}, t);
      p.handR = mix(V3(-.12f, 1.12f, .34f), V3(-.2f, .86f, .1f), track({{82, 0}, {87, 0}, {89, 1}}, t));
      p.brow = -.3f;
    }
  }
  W.hero.solve(rootF, p);
  // --- the thief (shots 06 and 08)
  W.zm.on = t > 45 && t < 68.5f;
  int ta = W.targetApple();
  V3 apple = W.apples[ta].c;
  if (W.zm.on) {
    W.zm.rise = track({{45, 0}, {47.5f, .1f}, {50.5f, 1}, {63.8f, 1}, {65.5f, .2f}, {68, 0}}, t);
    W.zm.base = V3(4.7f, -.3f, 3.0f) + V3(1.2f, 0, .9f) * track({{63.8f, 0}, {67, 1}}, t);
    W.zm.yaw = -.58f;
    W.zm.eyes = track({{48.5f, 0}, {49.3f, 1}, {63.8f, 1}, {64.2f, 1.6f}, {65.6f, 0}}, t);
    W.zm.recoil = track({{63.8f, 0}, {64.1f, 1}, {66, .6f}}, t);
    V3 hidden = apple + V3(1.3f, .9f, .9f);
    V3 reach = apple + V3(.13f, .04f, .02f);
    float r = track({{50, 0}, {52.6f, .75f}, {54.4f, 1}, {60.55f, 1}, {60.8f, .92f}, {62.2f, .9f}, {62.4f, .86f}, {63.8f, .86f}, {64.4f, 0}}, t);
    V3 h = mix(hidden, reach, r);
    if (t > 63.8f) h += V3(.8f, -.9f, .6f) * track({{63.8f, 0}, {64.5f, 1}, {66, 1.4f}}, t);
    // flinches at the first two arrows
    h += V3(.05f, .03f, 0) * (std::exp(-(t - 60.55f) * 6) * (t > 60.55f)) + V3(.06f, .02f, -.03f) * (std::exp(-(t - 62.2f) * 6) * (t > 62.2f));
    W.zm.hand = h;
    W.zm.grip = track({{53.8f, 0}, {55, 1}, {63.8f, 1}, {64.0f, .1f}}, t);
    W.zm.lean = .3f + .1f * r;
    W.zm.solve(t);
  }
  W.grabbed = (t > 55 && t < 64.0f) ? ta : -1;
  W.shake = 0;
  if (W.zm.on && t > 50 && t < 56) { W.shake = .25f * track({{50, 0}, {53, 1}, {55, 1}, {56, .2f}}, t); W.shakeAt = W.zm.wrW(); }
  if (t > 60.4f && t < 68) { float k = std::exp(-(t - 60.55f) * 3) * (t > 60.55f) + std::exp(-(t - 62.2f) * 3) * (t > 62.2f) + 1.6f * std::exp(-(t - 63.8f) * 1.5f) * (t > 63.8f); W.shake = min(k, 1.5f); W.shakeAt = apple; }
  // the stolen apple: carried in the claws, dropped at the third arrow, falls and rolls
  W.appleFalling = false; W.fallenIdx = -1;
  if (W.grabbed >= 0) { W.appleFalling = true; W.fallingApple = W.zm.wrW() + norm(W.zm.wrW() - W.zm.elW()) * .2f + V3(0, -.07f, 0); }
  if (t >= 64.0f) {
    W.fallenIdx = ta; W.appleFalling = true;
    V3 a0 = apple + V3(.25f, -.1f, 0);
    float ft = t - 64.0f; float g = 9.8f;
    float hgt = a0.y - .065f; float tf = std::sqrt(2 * hgt / g);
    V3 p0;
    if (ft < tf) p0 = a0 + V3(-.35f * ft, -.5f * g * ft * ft, .1f * ft);
    else {
      float r2 = ft - tf; float b = .9f * std::exp(-r2 * 3.f) * std::fabs(std::sin(r2 * 9.f)) * .2f;
      float roll = (1 - std::exp(-r2 * 1.2f)) * 1.1f;
      p0 = V3(a0.x - .35f * tf - roll, .065f + b, a0.z + .1f * tf + roll * .3f);
      p0.y += World::groundH(p0.x, p0.z);
    }
    W.fallingApple = p0;
  }
  // --- arrows
  for (int i = 0; i < 3; i++) {
    Arrow &A = W.arrows[i]; A.on = false;
    if (t < ARROW[i].launch) continue;
    V3 from = W.hero.ps.bowMode == 2 ? W.hero.bowPts[4] : base + V3(.9f, 1.45f, .5f);
    V3 to;
    if (i == 0) to = apple + V3(.2f, .25f, -.25f);
    else if (i == 1) to = apple + V3(.05f, -.2f, .28f);
    else to = mix(W.zm.elW(), W.zm.wrW(), .45f);
    V3 dir = norm(to - from);
    float k = (t - ARROW[i].launch) / (ARROW[i].hit - ARROW[i].launch);
    if (i == 2 && t >= ARROW[i].hit && W.zm.on) {
      // stuck in the forearm, travels with it
      V3 fa = norm(W.zm.wrW() - W.zm.elW());
      V3 side = norm(cross(fa, V3(0, 1, 0)));
      V3 hitp = mix(W.zm.elW(), W.zm.wrW(), .45f) + side * .05f;
      V3 d2 = norm(dir * .7f + side * -.3f);
      A.head = hitp + d2 * .08f; A.tail = A.head - d2 * .78f; A.on = true;
      continue;
    }
    if (i == 2 && !W.zm.on) continue;
    if (k >= 1) { A.head = to + dir * .1f; A.tail = A.head - dir * .78f; A.on = true; 
      // quiver after the hit
      float q = std::exp(-(t - ARROW[i].hit) * 5) * std::sin((t - ARROW[i].hit) * 60) * .03f;
      A.tail += V3(0, q, q * .5f);
      continue; }
    V3 hp = mix(from, to, k) + V3(0, .25f * 4 * k * (1 - k) * len(to - from) / 8.f, 0);
    V3 hp2 = mix(from, to, k + .02f) + V3(0, .25f * 4 * (k + .02f) * (1 - k - .02f) * len(to - from) / 8.f, 0);
    V3 d = norm(hp2 - hp);
    A.head = hp + d * .78f; A.tail = hp; A.on = true;
  }
  // --- blood trail appears with the light
  W.blood = t > 64 ? track({{64, 0}, {68, .25f}, {73, 1}}, t) : 0;
  W.watchPost = true;

  // ------------------------------------------------------------------------ cameras
  V3 T = apple;
  switch (s) {
    case 0: { // the garden under the moon; the tree, the sleeping palace, a small figure at his post
      float k = ease(u / 9.f);
      C.pos = mix(V3(5.2f, 1.0f, -6.2f), V3(4.4f, 1.2f, -5.2f), k);
      C.target = mix(V3(-1.8f, 2.7f, 1.4f), V3(-2.0f, 2.6f, 1.4f), k);
      C.fov = 56;
    } break;
    case 1: { // among the apples
      float k = ease(u / 7.5f);
      C.pos = mix(V3(-4.4f, 2.9f, .6f), V3(-4.2f, 3.3f, -1.0f), k);
      C.target = mix(V3(-2.0f, 2.95f, -.7f), V3(-1.7f, 3.25f, -1.5f), k);
      C.fov = 36;
    } break;
    case 2: { // Prâslea between his stakes, the lamp and his book at his side
      float k = ease(u / 7.5f);
      C.pos = mix(V3(-3.3f, .95f, -1.5f), V3(-3.6f, 1.0f, -1.2f), k);
      C.target = mix(V3(-5.1f, .8f, .35f), V3(-5.1f, .9f, .4f), k);
      C.fov = 44;
    } break;
    case 3: { // profile: the nods
      float k = ease(u / 17.f);
      V3 c = base + V3(.06f, 1.0f, 0);
      C.pos = c + V3(.22f, .12f, 1.85f) + V3(-.04f, 0, -.25f) * k;
      C.target = c + V3(0, .1f, 0);
      C.fov = 26;
      if (t > 38.42f) C.fov = mixf(26, 23, ease((t - 38.42f) / 2));
    } break;
    case 4: { // close on the face as the sky greys
      Frame h = W.hero.headF;
      V3 eyeC = h.o + h.u * .015f;
      C.pos = eyeC + norm(V3(.9f, .05f, -.5f)) * .62f + V3(0, .02f, 0);
      C.target = eyeC + V3(0, -.03f, 0);
      C.fov = 32 - 3 * ease(u / 6);
      L.exposure *= 1.35f;
    } break;
    case 5: { // the thief at the tree, seen from the watch post
      float k = ease(u / 9.f);
      C.pos = base + V3(.45f, 1.3f, .3f) + V3(.5f, .05f, 0) * k;
      C.target = mix(V3(1.4f, 3.9f, 1.3f), V3(2.2f, 4.1f, 1.6f), k);
      C.fov = mixf(34, 29, k);
    } break;
    case 6: { // the draw, close and a little low
      C.pos = W.hero.headC + V3(1.05f, -.28f, 1.05f);
      C.target = W.hero.headC + V3(.2f, -.12f, .05f);
      C.fov = 38 - 3 * ease(u / 4);
    } break;
    case 7: { // three arrows into the tree
      C.pos = V3(.1f, 2.5f, 5.6f) + V3(.15f, 0, 0) * (u / 8);
      C.target = T + V3(.1f, -.15f, 0);
      C.fov = 36;
      if (t > 63.8f) C.pos += V3(std::sin(t * 41) * .012f, std::sin(t * 37) * .01f, 0) * std::exp(-(t - 63.8f) * 2.5f);
    } break;
    case 8: { // silence; the fallen apple in the grass
      float k = ease(u / 5);
      V3 a = W.fallingApple;
      C.pos = a + V3(-.9f, .28f, .85f) + V3(.1f, .06f, -.05f) * k;
      C.target = a + V3(.4f, .25f, -.4f);
      C.fov = 40;
    } break;
    case 9: { // dawn: the trail of blood; he touches it and looks east
      float k = ease(u / 9);
      C.pos = V3(3.25f, .42f, 2.85f) + V3(.1f, .05f, .05f) * k;
      C.target = mix(V3(2.35f, .38f, 1.55f), V3(2.45f, .62f, 1.55f), k);
      C.fov = 42;
    } break;
    case 10: { // the road east; the golden apple in his hand
      float k = ease(u / 15);
      C.pos = mix(V3(1.0f, 1.15f, 3.5f), V3(.2f, 1.5f, 4.3f), k);
      C.target = mix(V3(6.f, 1.15f, 1.0f), V3(7.f, 1.1f, .9f), k);
      C.fov = 46;
    } break;
  }
  // --- fades
  L.fade = 1;
  if (t < 2.5f) L.fade = ease(t / 2.5f);
  if (t > 90.5f) L.fade = 1 - ease((t - 90.5f) / 2.f);
  // --- captions (Romanian from Ispirescu, English beneath)
  auto line = [&](const char *ro, const char *en, float a0, float a1, float y = .86f) {
    float al = ease(lin(a0, a0 + .8f, t)) * (1 - ease(lin(a1 - .8f, a1, t)));
    if (al <= 0) return;
    cap.add({ro, false, 30, y, al, .01f});
    if (en && *en) cap.add({en, true, 22, y + .055f, al * .85f, .0f});
  };
  // title
  {
    float al = ease(lin(1.0f, 2.6f, t)) * (1 - ease(lin(6.8f, 8.2f, t)));
    if (al > 0) {
      cap.add({"Prâslea cel voinic", false, 64, .43f, al, .02f});
      cap.add({"şi merele de aur", true, 44, .52f, al, .01f});
      cap.add({"după Petre Ispirescu", true, 22, .6f, al * .8f, .08f});
    }
  }
  line("Un împărat avea în grădină un măr care făcea mere de aur.", "An emperor had an apple tree in his garden that bore golden apples.", 9.6f, 13.f);
  line("Dar cineva le fura noaptea, tocmai când erau să se coacă.", "But someone stole them every night, just as they ripened.", 13.1f, 16.4f);
  line("Fraţii cei mari au păzit — şi au adormit.", "His elder brothers kept watch, and fell asleep.", 17.f, 20.4f);
  line("Prâslea, cel mai mic, bătu două ţepuşe în pământ şi se puse între ele.", "Prâslea, the youngest, drove two stakes into the ground and sat between them.", 20.5f, 24.2f);
  line("Şi Prâslea porni pe urma sângelui.", "And Prâslea set off along the trail of blood.", 84.f, 89.5f, .86f);
  {
    float al = ease(lin(92.6f, 93.6f, t)) * (1 - ease(lin(95.8f, 96.9f, t)));
    if (al > 0) {
      cap.add({"Prâslea cel voinic şi merele de aur", false, 34, .47f, al, .02f});
      cap.add({"după basmul lui Petre Ispirescu", true, 22, .53f, al * .8f, .05f});
    }
  }
}
