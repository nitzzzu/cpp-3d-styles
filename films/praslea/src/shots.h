// The cut: one film clock drives cameras, performance, the zmeu, arrows, light and captions.
// Horror version: the thing is felt long before it is seen.
#pragma once
#include "world.h"
#include <initializer_list>
#include <string>

constexpr float FPS = 24.f;

struct Cam { V3 pos{0, 1.5f, 8}, target{0, 1.5f, 0}; float fov = 40, roll = 0; };
struct Light {
  float t = 0, dawn = 0, mist = 0, glow = 1;
  V3 moonDir = norm(V3(-.55f, .55f, .5f)), sunDir = norm(V3(.95f, .03f, -.2f));
  float moon = 1, sun = 0, lamp = 1;
  float exposure = 1, fade = 1, warmth = 0;
  float dread = 0;   // grade: desaturation, grain and vignette rise with it
  float flash = 0;   // a white-hot frame on the stinger
};
struct CapLine { std::string text; bool italic = false; float size = 34; float y = .88f; float alpha = 0; float track = 0; };
struct Captions { CapLine line[4]; int n = 0; void add(CapLine l) { if (n < 4) line[n++] = l; } };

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
// Shot table (seconds). Keep in step with src/sound.cpp.
static const Shot SHOTS[] = {
  {0, 11, "01 garden"},    {11, 18.5f, "02 apples"}, {18.5f, 26, "03 watch"}, {26, 46, "04 stakes"},
  {46, 52, "05 the lamp"}, {52, 62, "06 eyes"},    {62, 66, "07 draw"},    {66, 74, "08 arrows"},
  {74, 79, "09 silence"},  {79, 88, "10 trail"},   {88, 104, "11 abyss"},
};
constexpr int NSHOTS = 11;
constexpr float FILM_END = 104.f;
inline int shotAt(float t) { for (int i = 0; i < NSHOTS; i++) if (t < SHOTS[i].b) return i; return NSHOTS - 1; }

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
  Pose p; p.pelvis = {0, .93f, 0}; p.lean = .02f; p.twist = -1.2f;
  p.footL = {.28f, 0, .1f}; p.footR = {-.2f, 0, -.12f};
  p.footYawL = .3f; p.footYawR = -1.f;
  p.kneeL = {.2f, 0, 1}; p.kneeR = {-.4f, 0, 1};
  p.hy = 1.15f; p.hp = .05f; p.hr = .1f;
  p.handL = {.05f, 1.42f, .64f};
  p.handR = mix(V3(.0f, 1.40f, .3f), V3(-.07f, 1.5f, .07f), draw);
  p.elbowL = {.6f, -.4f, 0}; p.elbowR = {-.2f, -.25f, -1.f};
  p.bowMode = 2; p.draw = draw; p.arrowNocked = true;
  p.open = 1.1f; p.brow = -.4f;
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
  p.handL = {.28f, .82f, .02f}; p.handR = {-.22f, .8f, .06f};
  p.elbowL = {1, -.5f, -.5f}; p.elbowR = {-1, -.5f, -.3f};
  p.bowMode = 0;
  return p;
}
inline Frame heroFrame(V3 base, float yaw) { return frameLook(base, rotY(V3(1, 0, 0), yaw), V3(0, 1, 0)); }

struct Shot3 { float launch, hit; };
static const Shot3 ARROW[3] = {{65.4f, 66.0f}, {67.5f, 68.05f}, {69.2f, 69.8f}};

// Key beats on the clock (seconds); sound.cpp uses the same numbers.
constexpr float KNOCK1 = 33.42f, KNOCK2 = 41.42f, CRICKETS_STOP = 39.6f, LAMP_OUT = 49.6f, EYES_OPEN = 55.0f, GRAB = 59.5f;

inline void setupFrame(World &W, Light &L, Cam &C, Captions &cap, float t) {
  W.t = t; L.t = t;
  int s = shotAt(t);
  float u = t - SHOTS[s].a;
  // --- a cold night, a colder dawn
  L.dawn = track({{0, 0}, {72, 0}, {79, .35f}, {88, .55f}, {104, .6f}}, t);
  L.mist = track({{0, .25f}, {46, .35f}, {74, .5f}, {88, .7f}, {104, .8f}}, t);
  L.moon = 1 - .8f * smooth(.3f, .9f, L.dawn);
  L.sun = .3f * smooth(.4f, .7f, L.dawn);
  L.sunDir = norm(V3(.95f, mixf(-.02f, .08f, smooth(.5f, 1.f, L.dawn)), -.12f));
  // the lamp burns until the darkest hour, sputters and dies
  L.lamp = t < LAMP_OUT - 1.f ? 1.f : (t < LAMP_OUT ? .5f + .5f * std::sin(t * 47.f) * std::sin(t * 13.f) : 0.f);
  if (t < LAMP_OUT) L.lamp *= .85f + .1f * std::sin(t * 13.1f) + .05f * std::sin(t * 31.7f + 1.3f);
  W.lampLevel = t < LAMP_OUT ? (t < LAMP_OUT - 1.f ? 1.f : .4f + .6f * std::fabs(std::sin(t * 23.f))) : 0.f;
  L.glow = track({{0, 1}, {66, 1}, {74, .6f}, {88, .35f}}, t);
  L.exposure = mixf(1.8f, .8f, ease(L.dawn));
  L.dread = track({{0, .5f}, {36, .55f}, {40, .8f}, {46, .9f}, {70, 1.f}, {74, .8f}, {88, .85f}, {100, 1.f}}, t);
  L.flash = (t > EYES_OPEN && t < EYES_OPEN + .09f) ? 1.f : 0.f;
  W.wind = track({{0, .3f}, {39.6f, .3f}, {40, 0.f}, {49, 0.f}, {52, .6f}, {60, .9f}, {66, .4f}, {70, .1f}, {74, 0}, {80, .25f}}, t);
  // --- the watch post
  V3 base = W.heroBase;
  Frame hf = heroFrame(base, 0);
  W.stakeF = hf.from(V3(0, 0, .25f));
  W.stakeB = hf.from(V3(0, 0, -.2f));
  // --- hero performance
  Pose p = seated();
  W.heroOn = true;
  if (t < 46) {
    float g = t;
    p.hp = track({{0, .1f}, {28, .12f}, {31.5f, .45f}, {33.2f, .72f}, {33.42f, .78f}, {33.55f, .05f}, {34.2f, -.06f}, {35.f, .02f},
                  {37.2f, .02f}, {39.6f, -.3f}, {41.3f, -.5f}, {41.42f, -.53f}, {41.6f, .12f}, {42.1f, .0f}, {46, -.02f}}, g);
    p.lean = track({{0, .08f}, {28, .08f}, {33.2f, .2f}, {33.55f, .02f}, {35, .06f}, {37.2f, .06f}, {41.3f, -.04f}, {41.6f, .12f}, {46, .1f}}, g);
    p.open = track({{0, 1}, {27.f, 1}, {29.f, .55f}, {30.6f, .35f}, {31.6f, .12f}, {32.4f, 0}, {33.42f, 0}, {33.5f, 1.15f}, {34.4f, 1.1f},
                    {34.55f, .1f}, {34.7f, 1}, {37.2f, .9f}, {38.4f, .4f}, {39.5f, 0}, {41.42f, 0}, {41.5f, 1.2f}, {46, 1.15f}}, g);
    p.brow = track({{0, 0}, {33.42f, -.3f}, {33.5f, 1}, {35, .3f}, {41.42f, -.2f}, {41.5f, 1}, {46, .8f}}, g);
    // after the first knock he looks round; after the second he searches the dark
    p.hy = track({{0, 0}, {20, .0f}, {22, -.25f}, {24, -.25f}, {25.5f, 0}, {34.6f, 0}, {35.2f, .45f}, {35.9f, .45f}, {36.4f, -.3f}, {36.9f, 0},
                  {41.6f, 0}, {42.3f, -.6f}, {43.4f, -.6f}, {44.2f, .3f}, {45.2f, .3f}, {46, 0}}, g);
    p.hr = track({{0, 0}, {32, .05f}, {33.4f, .08f}, {33.6f, 0}, {39, -.05f}, {41.4f, -.06f}, {41.6f, 0}}, g);
    p.gazeY = track({{0, 0}, {21, .0f}, {22, -.3f}, {24.5f, -.3f}, {25.5f, 0}, {41.6f, 0}, {42.2f, -.4f}, {43.4f, -.4f}, {44.1f, .3f}, {46, 0}}, g);
    p.gazeP = track({{0, .05f}, {22, -.15f}, {24, -.15f}, {25.5f, .05f}}, g);
  } else {
    // shot 05: the lamp gutters; in the dark his eyes go to the tree
    p.lean = .1f; p.open = track({{46, 1.1f}, {LAMP_OUT, 1.15f}, {LAMP_OUT + .3f, 1.25f}}, t);
    p.brow = track({{46, .5f}, {LAMP_OUT, .6f}, {LAMP_OUT + .4f, 1.f}}, t);
    p.hy = track({{46, -.35f}, {LAMP_OUT + .5f, -.35f}, {51.6f, .05f}}, t);
    p.gazeY = track({{46, -.1f}, {LAMP_OUT + .2f, -.1f}, {LAMP_OUT + .5f, .45f}, {51.6f, .1f}}, t);
    p.gazeP = track({{46, -.05f}, {51, .12f}}, t);
    p.hp = track({{46, .05f}, {51, -.06f}}, t);
  }
  Frame rootF = hf;
  if (t >= 62 && t < 79) {
    rootF = frameLook(base + V3(.35f, 0, .5f), norm(V3(1, 0, .05f)), V3(0, 1, 0));
    float dr = 0; bool nocked = false; float prev = 62.f;
    for (int i = 0; i < 3; i++) {
      float L0 = ARROW[i].launch;
      if (t < L0) {
        float st = i == 0 ? 62.f : max(prev + .3f, L0 - 1.25f);
        nocked = t > st;
        dr = i == 0 ? track({{62, .15f}, {63.6f, .95f}, {64.4f, 1.f}}, t) : track({{st, .15f}, {L0 - .4f, 1.f}}, t);
        break;
      }
      prev = L0;
    }
    p = aiming(dr);
    p.arrowNocked = nocked;
    if (!nocked) { p.draw = 0; p.handR = V3(-.1f, 1.48f, -.03f); }
    p.brow = track({{62, -.2f}, {64, -.7f}, {69.8f, -.7f}, {70.2f, .8f}, {74, .4f}}, t);
  }
  if (t >= 79) {
    if (t < 88) {
      rootF = frameLook(V3(2.25f, 0, 1.6f), norm(V3(1, 0, -.1f)), V3(0, 1, 0));
      p = crouch();
      p.handR = mix(V3(-.08f, .25f, .62f), V3(-.08f, .045f, .66f), track({{79, 0}, {81.5f, 0}, {83.2f, 1}, {84.6f, 1}, {85.8f, .3f}}, t));
      p.hp = track({{79, .55f}, {84.6f, .6f}, {86.4f, -.05f}}, t);
      p.lean = track({{79, .55f}, {84.6f, .55f}, {86.4f, .32f}}, t);
      p.open = track({{79, .8f}, {84.6f, .8f}, {86.2f, 1.1f}}, t);
      p.brow = track({{79, .1f}, {84.8f, .1f}, {86.2f, .6f}}, t);
      p.gazeP = track({{79, -.35f}, {84.6f, -.35f}, {86.2f, .05f}}, t);
    } else {
      // at the lip of the abyss, looking down
      rootF = frameLook(W.pit + V3(-W.pitR - .55f, 0, -.05f), norm(V3(1, 0, .02f)), V3(0, 1, 0));
      p = standing();
      p.hp = track({{88, .2f}, {93, .55f}, {98, .62f}}, t);
      p.lean = track({{88, .05f}, {93, .18f}, {98, .2f}}, t);
      p.gazeP = -.25f; p.open = 1.15f; p.brow = .7f;
      p.handR = {-.22f, .8f, .06f};
    }
  }
  W.hero.solve(rootF, p);
  // --- the zmeu
  int ta = W.targetApple();
  V3 apple = W.apples[ta].c;
  W.zm.on = false; W.zm.eyes = 0; W.zm.grip = 0; W.zm.recoil = 0;
  if (t > 34 && t < 41.42f) {
    // a tall shape in the fog behind him, nearer each time he sleeps; gone when he wakes
    W.zm.on = true;
    float k = track({{34, 0}, {37.2f, 0}, {41.4f, 1}}, t);
    W.zm.base = mix(V3(-8.8f, -.2f, -17.f), V3(-7.4f, -.2f, -10.f), k);
    W.zm.yaw = 1.45f; W.zm.rise = .92f; W.zm.lean = .35f;
    W.zm.eyes = track({{34, 0}, {39.8f, 0}, {40.6f, .35f}}, t);
    W.zm.hand = W.zm.toW(V3(-.5f, 1.3f, .85f));
    W.zm.solve(t);
  }
  if (t > 50 && t < 74.5f) {
    W.zm.on = true;
    W.zm.rise = track({{50, .3f}, {53.f, .6f}, {55.5f, 1}, {69.8f, 1}, {71.5f, .2f}, {74, 0}}, t);
    W.zm.base = V3(5.2f, -1.2f, 3.0f) + V3(1.2f, 0, .9f) * track({{69.8f, 0}, {73, 1}}, t);
    W.zm.yaw = -.58f;
    W.zm.eyes = track({{EYES_OPEN - .05f, 0}, {EYES_OPEN, 1.4f}, {EYES_OPEN + .6f, 1}, {69.8f, 1}, {70.2f, 2.f}, {71.6f, 0}}, t);
    W.zm.recoil = track({{69.8f, 0}, {70.1f, 1}, {72, .6f}}, t);
    V3 hidden = apple + V3(1.3f, .9f, .9f);
    V3 reach = apple + V3(.13f, .04f, .02f);
    float r = track({{56.0f, 0}, {58.4f, .75f}, {59.4f, 1}, {66.0f, 1}, {66.25f, .92f}, {68.05f, .9f}, {68.3f, .86f}, {69.8f, .86f}, {70.4f, 0}}, t);
    V3 h = mix(hidden, reach, r);
    if (t > 69.8f) h += V3(.8f, -.9f, .6f) * track({{69.8f, 0}, {70.5f, 1}, {72, 1.4f}}, t);
    h += V3(.05f, .03f, 0) * (std::exp(-(t - 66.0f) * 6) * (t > 66.0f)) + V3(.06f, .02f, -.03f) * (std::exp(-(t - 68.05f) * 6) * (t > 68.05f));
    W.zm.hand = h;
    W.zm.grip = track({{GRAB - .7f, 0}, {GRAB + .5f, 1}, {69.8f, 1}, {70.0f, .1f}}, t);
    W.zm.lean = .3f + .1f * r;
    W.zm.solve(t);
  }
  W.grabbed = (t > GRAB + .5f && t < 70.0f) ? ta : -1;
  W.shake = 0;
  if (t > 56 && t < 62) { W.shake = .25f * track({{56, 0}, {59, 1}, {61, 1}, {62, .2f}}, t); W.shakeAt = W.zm.wrW(); }
  if (t > 66 && t < 74) {
    float k = std::exp(-(t - 66.0f) * 3) * (t > 66.0f) + std::exp(-(t - 68.05f) * 3) * (t > 68.05f) + 1.6f * std::exp(-(t - 69.8f) * 1.5f) * (t > 69.8f);
    W.shake = min(k, 1.5f); W.shakeAt = apple;
  }
  // the stolen apple: carried in the claws, dropped at the third arrow, falls and rolls
  W.appleFalling = false; W.fallenIdx = -1;
  if (W.grabbed >= 0) { W.appleFalling = true; W.fallingApple = W.zm.wrW() + norm(W.zm.wrW() - W.zm.elW()) * .2f + V3(0, -.07f, 0); }
  if (t >= 70.0f) {
    W.fallenIdx = ta; W.appleFalling = true;
    V3 a0 = apple + V3(.25f, -.1f, 0);
    float ft = t - 70.0f, g = 9.8f;
    float tf = std::sqrt(2 * (a0.y - .065f) / g);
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
      V3 fa = norm(W.zm.wrW() - W.zm.elW());
      V3 side = norm(cross(fa, V3(0, 1, 0)));
      V3 hitp = mix(W.zm.elW(), W.zm.wrW(), .45f) + side * .05f;
      V3 d2 = norm(dir * .7f + side * -.3f);
      A.head = hitp + d2 * .08f; A.tail = A.head - d2 * .78f; A.on = true;
      continue;
    }
    if (i == 2 && !W.zm.on) continue;
    if (k >= 1) {
      A.head = to + dir * .1f; A.tail = A.head - dir * .78f; A.on = true;
      float q = std::exp(-(t - ARROW[i].hit) * 5) * std::sin((t - ARROW[i].hit) * 60) * .03f;
      A.tail += V3(0, q, q * .5f);
      continue;
    }
    V3 hp = mix(from, to, k) + V3(0, .25f * 4 * k * (1 - k) * len(to - from) / 8.f, 0);
    V3 hp2 = mix(from, to, k + .02f) + V3(0, .25f * 4 * (k + .02f) * (1 - k - .02f) * len(to - from) / 8.f, 0);
    V3 d = norm(hp2 - hp);
    A.head = hp + d * .78f; A.tail = hp; A.on = true;
  }
  W.blood = t > 70 ? track({{70, 0}, {74, .25f}, {79, 1}}, t) : 0;
  W.watchPost = true;

  // ------------------------------------------------------------------------ cameras
  V3 T = apple;
  float hand = 0; // handheld unease, scaled per shot
  switch (s) {
    case 0: { // the garden under the moon, very slowly closing in
      float k = ease(u / 11.f);
      C.pos = mix(V3(5.6f, 1.0f, -6.6f), V3(4.3f, 1.15f, -5.1f), k);
      C.target = mix(V3(-1.8f, 2.7f, 1.4f), V3(-2.0f, 2.55f, 1.4f), k);
      C.fov = 56; hand = .3f;
    } break;
    case 1: { // among the apples
      float k = ease(u / 7.5f);
      C.pos = mix(V3(-4.4f, 2.9f, .6f), V3(-4.2f, 3.3f, -1.0f), k);
      C.target = mix(V3(-2.0f, 2.95f, -.7f), V3(-1.7f, 3.25f, -1.5f), k);
      C.fov = 36; hand = .4f;
    } break;
    case 2: { // Prâslea at his post, the lamp and the book beside him
      float k = ease(u / 7.5f);
      C.pos = mix(V3(-3.3f, .95f, -1.5f), V3(-3.6f, 1.0f, -1.2f), k);
      C.target = mix(V3(-5.1f, .8f, .35f), V3(-5.1f, .9f, .4f), k);
      C.fov = 44; hand = .4f;
    } break;
    case 3: { // profile: the nods, and what stands in the fog behind him
      float k = ease(u / 20.f);
      V3 c = base + V3(.06f, 1.0f, 0);
      C.pos = c + V3(.22f, .12f, 1.85f) + V3(-.04f, 0, -.25f) * k;
      C.target = c + V3(-.12f, .1f, 0);
      C.fov = 28;
      if (t > KNOCK2) C.fov = mixf(28, 24, ease((t - KNOCK2) / 3));
      hand = .5f;
    } break;
    case 4: { // close on the face as the lamp dies
      Frame h = W.hero.headF;
      V3 eyeC = h.o + h.u * .015f;
      C.pos = eyeC + norm(V3(.9f, .05f, -.5f)) * .62f + V3(0, .02f, 0);
      C.target = eyeC + V3(0, -.03f, 0);
      C.fov = 32 - 4 * ease(u / 6);
      L.exposure *= 1.35f; hand = .5f;
    } break;
    case 5: { // the tree, from the post; eyes open in the canopy
      float k = ease(u / 10.f);
      C.pos = base + V3(.45f, 1.3f, .3f) + V3(.45f, .05f, 0) * k;
      C.target = mix(V3(1.4f, 3.9f, 1.3f), V3(2.2f, 4.1f, 1.6f), k);
      C.fov = mixf(34, 27, k);
      // the camera drifts onto a patch of darkness before anything is there; the eyes open in it
      if (W.zm.on) {
        V3 eyes = W.zm.toW(W.zm.head + V3(-.27f, .05f, 0));
        float s1 = smooth(52.5f, 54.8f, t);
        C.target = mix(C.target, eyes, s1);
        C.fov = mixf(C.fov, 17, s1);
        if (t > EYES_OPEN) C.fov = mixf(17, 9, ease((t - EYES_OPEN) / 4.f));
      }
      hand = .6f;
    } break;
    case 6: { // the draw
      C.pos = W.hero.headC + V3(1.05f, -.28f, 1.05f);
      C.target = W.hero.headC + V3(.2f, -.12f, .05f);
      C.fov = 38 - 3 * ease(u / 4); hand = .8f;
    } break;
    case 7: { // three arrows into the dark
      C.pos = W.heroBase + V3(1.5f, 1.85f, 2.3f) + V3(.2f, 0, 0) * (u / 8);
      C.target = T + V3(.1f, .1f, 0);
      C.fov = 30; hand = .7f;
      if (t > 69.8f) C.pos += V3(std::sin(t * 41) * .02f, std::sin(t * 37) * .016f, 0) * std::exp(-(t - 69.8f) * 2.f);
    } break;
    case 8: { // silence; the fallen apple in the grass
      float k = ease(u / 5);
      V3 a = W.fallingApple;
      C.pos = a + V3(-.9f, .28f, .85f) + V3(.1f, .06f, -.05f) * k;
      C.target = a + V3(.4f, .25f, -.4f);
      C.fov = 40; hand = .2f;
    } break;
    case 9: { // grey dawn: the trail of blood
      float k = ease(u / 9);
      C.pos = V3(3.25f, .42f, 2.85f) + V3(.1f, .05f, .05f) * k;
      C.target = mix(V3(2.35f, .38f, 1.55f), V3(2.45f, .62f, 1.55f), k);
      C.fov = 42; hand = .4f;
    } break;
    case 10: { // the trail ends at the lip of an abyss
      float k = ease(u / 16);
      V3 hp = W.pit + V3(-W.pitR - .55f, 0, 0);
      if (u < 7) { // wide: a small figure at the edge of a black hole in the field
        float k1 = ease(u / 7);
        C.pos = mix(hp + V3(-5.5f, 1.6f, 3.2f), hp + V3(-4.2f, 1.5f, 2.4f), k1);
        C.target = W.pit + V3(-.6f, .2f, 0);
        C.fov = 44;
      } else {  // over his shoulder, down into the dark
        float k2 = ease((u - 7) / 9);
        C.pos = hp + V3(-.6f, 2.6f, 1.7f) + V3(.3f, -.15f, -.2f) * k2;
        C.target = W.pit + V3(-.2f, -1.4f - .8f * k2, -.2f);
        C.fov = 46 - 8 * k2;
      }
      (void)k; hand = .5f;
    } break;
  }
  // handheld drift: slow, layered, never periodic enough to notice
  if (hand > 0) {
    V3 j{std::sin(t * .71f) + .5f * std::sin(t * 1.93f + 1), std::sin(t * .53f + 2) + .5f * std::sin(t * 1.61f), std::sin(t * .37f + 4)};
    C.target += j * (.012f * hand * len(C.target - C.pos) * .1f + .004f * hand);
    C.roll = .006f * hand * std::sin(t * .41f);
  }
  // --- fades: title on black, picture fades up; at the end, black
  L.fade = 1;
  if (t < 8.f) L.fade = ease(lin(5.2f, 8.f, t));
  if (t > 99.f) L.fade = 1 - ease(lin(99.f, 100.6f, t));
  // --- captions (after Ispirescu, with English beneath)
  auto line = [&](const char *ro, const char *en, float a0, float a1, float y = .912f) {
    float al = ease(lin(a0, a0 + .8f, t)) * (1 - ease(lin(a1 - .8f, a1, t)));
    if (al <= 0) return;
    cap.add({ro, false, 28, y, al, .01f});
    if (en && *en) cap.add({en, true, 19, y + .046f, al * .8f, .0f});
  };
  {
    float al = ease(lin(1.2f, 2.8f, t)) * (1 - ease(lin(5.4f, 6.8f, t)));
    if (al > 0) {
      cap.add({"Prâslea cel voinic", false, 60, .45f, al, .03f});
      cap.add({"şi merele de aur", true, 40, .535f, al, .02f});
      cap.add({"după Petre Ispirescu", true, 20, .6f, al * .75f, .1f});
    }
  }
  line("În fundul grădinii împăratului creştea un măr cu mere de aur.", "At the end of the emperor's garden grew a tree of golden apples.", 11.4f, 14.8f);
  line("Dar venea oarecine noaptea şi le fura.", "But something came in the night, and took them.", 14.9f, 18.4f);
  line("Fraţii cei mari au păzit, şi au căzut ca morţi până la ziuă.", "His elder brothers kept watch, and fell as if dead until morning.", 18.9f, 22.3f);
  line("Prâslea bătu două ţepuşe în pământ şi se puse între ele.", "Prâslea drove two stakes into the ground and sat between them.", 22.4f, 25.9f);
  line("Urma sângelui se pierdea într-o prăpastie.", "The trail of blood ended at the edge of an abyss.", 90.5f, 95.f);
  {
    float al = ease(lin(100.8f, 101.8f, t)) * (1 - ease(lin(102.8f, 103.9f, t)));
    if (al > 0) {
      cap.add({"Prâslea cel voinic şi merele de aur", false, 32, .48f, al, .03f});
      cap.add({"după basmul lui Petre Ispirescu", true, 20, .54f, al * .75f, .06f});
    }
  }
}
