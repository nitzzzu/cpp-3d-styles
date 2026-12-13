// Prâslea cel voinic şi merele de aur — picture renderer.
// Sphere-traced signed-distance scene, soft shadows, mist, bloom, grade, grain and captions.
// Usage: render W H first last [still.ppm]   (raw RGB24 frames to stdout unless a still path is given)
#include "world.h"
#include "shots.h"
#include "type.h"
#include "post.h"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <vector>
#include <string>

static World W;
static Light L;

static float sdfAll(V3 p, int &m) { return W.sdf(p, m); }

static float march(V3 ro, V3 rd, float tmax, int &m, int maxSteps = 220) {
  float t = .02f;
  for (int i = 0; i < maxSteps; i++) {
    V3 p = ro + rd * t;
    float d = sdfAll(p, m);
    if (d < .0006f * t + .0004f) return t;
    t += max(d * .85f, .0004f * t);
    if (t > tmax) break;
  }
  if (t < tmax) { V3 p = ro + rd * t; float d = sdfAll(p, m); if (d < .02f * t) return t; }
  m = M_NONE; return 1e9;
}
static V3 normalAt(V3 p, float t) {
  float e = .0008f + .0004f * t; int m;
  V3 k1{1, -1, -1}, k2{-1, -1, 1}, k3{-1, 1, -1}, k4{1, 1, 1};
  return norm(k1 * sdfAll(p + k1 * e, m) + k2 * sdfAll(p + k2 * e, m) + k3 * sdfAll(p + k3 * e, m) + k4 * sdfAll(p + k4 * e, m));
}
static float softShadow(V3 ro, V3 rd, float tmax, float k) {
  // improved penumbra estimate (uses the previous step to triangulate the nearest occluder)
  float res = 1, t = .05f + .03f * rnd(uint32_t(int(ro.x * 997) * 7919 + int(ro.y * 991) * 104729 + int(ro.z * 983))), ph = 1e10f; int m;
  for (int i = 0; i < 64 && t < tmax; i++) {
    float h = sdfAll(ro + rd * t, m);
    if (h < .0002f) return 0;
    float y = h * h / (2 * ph), d = std::sqrt(max(h * h - y * y, 0.f));
    if (h < .32f) res = min(res, k * d / max(.0001f, t - y));  // larger distances may be clamped by bounds
    ph = h;
    t += clampf(h, .015f, .6f);
  }
  res = clamp01(res);
  return res * res * (3 - 2 * res);
}
static float ao(V3 p, V3 n) {
  float o = 0, s = 1; int m;
  for (int i = 1; i <= 4; i++) { float h = .03f + .09f * i; o += (h - sdfAll(p + n * h, m)) * s; s *= .6f; }
  return clamp01(1 - 1.6f * o);
}

static V3 skyCol(V3 d, bool objects = true) {
  float dawn = L.dawn;
  float y = max(d.y, -.05f);
  V3 zenN{.004f, .008f, .024f}, horN{.03f, .045f, .085f};
  V3 zenD{.10f, .17f, .34f}, horD{.55f, .42f, .40f};
  float east = clamp01(dot(norm(V3(d.x, 0, d.z)), norm(V3(L.sunDir.x, 0, L.sunDir.z))) * .5f + .5f);
  east = east * east * east;
  V3 zen = mix(zenN, zenD, ease(dawn));
  V3 hor = mix(horN, horD, ease(dawn)) + V3(1.4f, .55f, .2f) * (east * smooth(.25f, 1.f, dawn) * 1.1f);
  float k = std::pow(1 - clamp01(y), 4.f);
  V3 c = mix(zen, hor, k);
  // stars
  if (objects && dawn < .7f && d.y > 0) {
    V3 q = d * 380.f; int ix = int(std::floor(q.x)), iy = int(std::floor(q.y)), iz = int(std::floor(q.z));
    float h = h3(ix, iy, iz);
    if (h > .9965f) {
      V3 cc{ix + .5f, iy + .5f, iz + .5f}; float dd = len(q - cc);
      float tw = .7f + .3f * std::sin(L.t * 3 + h * 900);
      c += V3(.9f, .9f, 1.f) * (smooth(.45f, .0f, dd) * (h - .9965f) * 500.f * tw * (1 - dawn / .7f) * clamp01(d.y * 6));
    }
  }
  // moon
  float md = dot(d, L.moonDir);
  float moonFade = 1 - smooth(.5f, 1.f, dawn) * .8f;
  if (objects && md > .9995f) {
    float crater = .85f + .15f * vnoise(d * 3000.f);
    c = c + V3(1.6f, 1.6f, 1.5f) * (crater * moonFade * smooth(.9995f, .99965f, md));
  }
  c += V3(.25f, .3f, .45f) * (std::pow(max(md, 0.f), 600.f) * .5f * moonFade) + V3(.05f, .07f, .12f) * (std::pow(max(md, 0.f), 30.f) * moonFade);
  // sun
  if (dawn > .6f) {
    float sd = dot(d, L.sunDir);
    float up = smooth(.6f, 1.f, dawn);
    if (objects) c += V3(3.f, 1.6f, .7f) * (std::pow(max(sd, 0.f), 2000.f) * 6.f * up);
    c += V3(1.2f, .55f, .2f) * (std::pow(max(sd, 0.f), 18.f) * .6f * up);
  }
  // far hills
  float az = std::atan2(d.z, d.x);
  float hh = .018f + .028f * fbm(V3(az * 3.f, 0, 0), 3) + .01f * std::sin(az * 2);
  if (d.y < hh && d.y > -.2f) {
    V3 hc = mix(hor, zen, .2f) * .55f;
    c = mix(c, hc, smooth(hh, hh - .004f, d.y));
  }
  return c;
}

static V3 fogCol(V3 rd) {
  V3 h = skyCol(norm(V3(rd.x, .04f, rd.z)), false);
  return h * .9f;
}

struct Hit { V3 col; float t; int m; };

static V3 lampPos() { return W.lampPos + V3(.1f, .11f, 0); }

static V3 shade(V3 ro, V3 rd, float t, int m, int depth);

static V3 trace(V3 ro, V3 rd, int depth, float *tout = nullptr, int *mout = nullptr) {
  int m; float t = march(ro, rd, 140.f, m);
  if (tout) *tout = t; if (mout) *mout = m;
  V3 c;
  if (m == M_NONE) {
    c = skyCol(rd);
    t = 140;
  } else c = shade(ro, rd, t, m, depth);
  // fog and morning mist
  float dens = mixf(.012f, .02f, L.mist);
  float hAvg = max(.0f, (ro.y + (ro + rd * min(t, 60.f)).y) * .5f);
  float mist = L.mist * .09f * std::exp(-hAvg / 1.3f);
  float f = 1 - std::exp(-min(t, 140.f) * (dens + mist));
  if (m == M_NONE) f *= .0f;
  c = mix(c, fogCol(rd), f);
  // in-scatter around the lamp flame
  if (L.lamp > .01f) {
    V3 lp = lampPos();
    float s = clampf(dot(lp - ro, rd), 0, t);
    float dd = len(ro + rd * s - lp);
    c += L.lampCol * (L.lamp * .0011f / (dd * dd + .003f)) * (1 - f * .5f);
  }
  return c;
}

static V3 albedo(int m, V3 p, V3 n) {
  switch (m) {
    case M_GROUND: {
      float g = fbm(V3(p.x * 1.3f, 0, p.z * 1.3f), 3), g2 = vnoise(V3(p.x * 9, 0, p.z * 9));
      V3 a = mix(V3(.035f, .06f, .02f), V3(.07f, .1f, .03f), g);
      return mix(a, V3(.09f, .1f, .04f), g2 * .35f);
    }
    case M_BARK: return V3(.06f, .045f, .035f) * (.7f + .6f * vnoise(V3(p.x * 20, p.y * 3, p.z * 20)));
    case M_LEAF: { float v = vnoise(p * 9.f), w = vnoise(p * 2.3f); return mix(V3(.035f, .075f, .025f), V3(.1f, .16f, .045f), v) * (.75f + .5f * w); }
    case M_SKIN: return V3(.62f, .40f, .30f);
    case M_LIP: return V3(.5f, .25f, .22f);
    case M_LID: return V3(.58f, .37f, .28f);
    case M_LINEN: {
      V3 base = V3(.8f, .78f, .72f) * (.95f + .05f * vnoise(p * 120.f));
      const Hero &h = W.hero;
      for (int s = 0; s < 2; s++) {
        // altiţă: an embroidered band on the shoulder, and a band at the cuff
        V3 ab = h.el[s] - h.sh[s]; float tt = dot(p - h.sh[s], ab) / dot(ab, ab);
        V3 cd = h.wr[s] - h.el[s]; float t2 = dot(p - h.el[s], cd) / dot(cd, cd);
        bool band = (tt > .12f && tt < .42f && len(p - (h.sh[s] + ab * tt)) < .09f) || (t2 > .78f && t2 < .9f && len(p - (h.el[s] + cd * t2)) < .09f);
        if (band) {
          float k = std::sin(tt * 90.f) * std::sin(std::atan2(p.y - h.sh[s].y, p.x - h.sh[s].x) * 12.f);
          return k > .2f ? V3(.45f, .03f, .03f) : (k < -.4f ? V3(.03f, .025f, .02f) : V3(.55f, .4f, .12f));
        }
      }
      return base;
    }
    case M_SASH: { float s = std::sin(p.y * 260.f); return s > .6f ? V3(.6f, .45f, .1f) : V3(.48f, .04f, .04f); }
    case M_WOOL: return V3(.025f, .022f, .02f);
    case M_HAIR: return V3(.035f, .022f, .014f);
    case M_TROUSER: {
      const Hero &h = W.hero;
      for (int s = 0; s < 2; s++) {
        V3 kd = h.ankle[s] - h.knee[s]; float tt = dot(p - h.knee[s], kd) / dot(kd, kd);
        if (tt > .25f && tt < 1.05f && len(p - (h.knee[s] + kd * tt)) < .08f) {
          // opinci straps wound around the shin
          float ang = std::atan2(p.z - h.knee[s].z, p.x - h.knee[s].x);
          if (std::sin(tt * 38.f + ang * 1.f) > .55f) return V3(.05f, .035f, .025f);
          return V3(.52f, .49f, .44f); // wool foot-cloth
        }
      }
      return V3(.66f, .63f, .57f);
    }
    case M_LEATHER: return V3(.2f, .12f, .07f);
    case M_EYE: return V3(.7f, .68f, .65f);
    case M_STAKE: return V3(.28f, .2f, .13f) * (.8f + .4f * vnoise(V3(p.x * 60, p.y * 4, p.z * 60)));
    case M_STUMP: return V3(.22f, .15f, .1f) * (.8f + .4f * vnoise(V3(p.x * 50, p.y * 3, p.z * 50)));
    case M_BRASS: return V3(.42f, .22f, .13f);
    case M_PAPER: return V3(.7f, .64f, .5f);
    case M_WALL: return V3(.3f, .28f, .25f);
    case M_ZMEU: return V3(.018f, .02f, .016f) * (.6f + .8f * vnoise(p * 9.f));
    case M_ARROW: return V3(.55f, .4f, .24f);
    case M_FLETCH: return V3(.55f, .12f, .08f);
    case M_BLOOD: return V3(.09f, .004f, .004f);
    case M_BOW: return V3(.3f, .16f, .07f);
    case M_STRING: return V3(.65f, .6f, .5f);
    case M_PALACE: return V3(.05f, .05f, .06f);
    case M_STEEL: return V3(.4f, .4f, .42f);
  }
  return V3(.5f, .5f, .5f);
}

static V3 shade(V3 ro, V3 rd, float t, int m, int depth) {
  V3 p = ro + rd * t;
  V3 n = normalAt(p, t);
  if (m == M_FLAME) return L.lampCol * (2.5f * L.lamp);
  if (m == M_ZEYE) return V3(5.f, 1.4f, .25f) * W.zm.eyes + V3(.02f, .01f, 0);
  V3 a = albedo(m, p, n);
  // iris
  bool eye = false;
  if (m == M_EYE) {
    const Hero &h = W.hero; V3 q = h.headF.to(p);
    V3 c{q.x > 0 ? .034f : -.034f, .013f, .082f};
    V3 e = norm(q - c);
    V3 g = norm(V3(std::sin(h.ps.gazeY), std::sin(h.ps.gazeP), 1));
    float k = dot(e, g);
    if (k > .86f) a = V3(.12f, .06f, .025f);
    if (k > .955f) a = V3(.01f, .008f, .006f);
    eye = true;
  }
  V3 col{0, 0, 0};
  V3 v = -rd;
  float occ = ao(p, n);
  if (m == M_GROUND) occ = min(occ, 1.f);
  // sky ambient (hemisphere)
  V3 skyAmb = mix(V3(.012f, .018f, .04f), V3(.16f, .2f, .3f), ease(L.dawn));
  V3 gndAmb = mix(V3(.004f, .006f, .006f), V3(.05f, .045f, .03f), ease(L.dawn));
  col += a * mix(gndAmb, skyAmb, n.y * .5f + .5f) * (m == M_LEAF ? .35f + .65f * occ : occ);
  if (m == M_LEAF) col += a * (L.moonCol * (L.moon * .12f) + L.sunCol * (L.sun * .1f));
  float rough = .6f, spec = .04f;
  bool metal = false;
  switch (m) {
    case M_GOLD: metal = true; rough = .25f; break;
    case M_SKIN: case M_LID: case M_LIP: rough = .45f; spec = .03f; break;
    case M_EYE: rough = .05f; spec = .08f; break;
    case M_BLOOD: rough = .08f; spec = .1f; break;
    case M_BOW: rough = .3f; spec = .05f; break;
    case M_ZMEU: rough = .75f; spec = .03f; break;
    case M_STEEL: metal = true; rough = .2f; break;
    case M_LEAF: rough = .5f; spec = .03f; break;
  }
  auto light = [&](V3 ldir, V3 lcol, float sh) {
    float ndl = dot(n, ldir);
    float diff;
    if (m == M_SKIN || m == M_LID || m == M_LIP) diff = clamp01((ndl + .35f) / 1.35f); // wrap for skin
    else if (m == M_LEAF) diff = clamp01(ndl) + .35f * clamp01(-ndl);                     // translucency
    else diff = clamp01(ndl);
    V3 hv = norm(ldir + v);
    float sp = std::pow(clamp01(dot(n, hv)), 2.f / (rough * rough * rough + .001f) );
    float norm_ = (2 / (rough * rough * rough + .001f) + 2) / 8.f;
    V3 F = metal ? V3(1.f, .72f, .28f) : V3(spec, spec, spec);
    V3 c = (metal ? V3(0, 0, 0) : a * diff) + F * (sp * norm_ * clamp01(ndl));
    col += c * lcol * sh;
  };
  // moon / sun
  if (L.moon > .001f) {
    float sh = softShadow(p + n * .025f, L.moonDir, 30.f, 14.f);
    light(L.moonDir, L.moonCol * L.moon, sh);
  }
  if (L.sun > .001f) {
    float sh = softShadow(p + n * .025f, L.sunDir, 30.f, 18.f);
    light(L.sunDir, L.sunCol * L.sun, sh);
  }
  if (L.lamp > .01f) {
    V3 lp = lampPos() - p; float dl = len(lp); V3 ld = lp / dl;
    if (dl < 9) {
      float sh = softShadow(p + n * .025f, ld, dl - .05f, 10.f);
      float fall = smooth(9.f, 5.f, dl) / (dl * dl + .03f);
      light(ld, L.lampCol * (L.lamp * fall * .3f), sh);
    }
  }
  // rim / back light for silhouettes against the dawn sky
  if (m == M_ZMEU) {
    float rim = std::pow(1 - clamp01(dot(n, v)), 3.f);
    col += mix(V3(.05f, .07f, .12f), V3(.9f, .45f, .2f), ease(L.dawn)) * (rim * .5f);
  }
  // reflections for gold, eyes, blood
  float rk = m == M_BLOOD ? .35f : 1.f;
  if (metal || eye || m == M_BLOOD) {
    V3 r = reflect(rd, n);
    V3 env;
    if (depth < 1 && m == M_GOLD) env = trace(p + n * .01f, r, depth + 1);
    else env = skyCol(r) + V3(.01f, .01f, .01f);
    float fres = metal ? 1.f : (.04f + .96f * std::pow(1 - clamp01(dot(n, v)), 5.f));
    V3 F = metal ? (m == M_GOLD ? V3(1.f, .7f, .25f) : V3(.6f, .6f, .62f)) : V3(fres, fres, fres);
    col += env * F * ((metal ? .9f : 1.f) * rk);
    if (m == M_GOLD) {
      // the apples' own faint enchantment, strongest at grazing angles
      float g = .55f + .45f * std::sin(L.t * 1.7f + p.x * 3 + p.z * 5);
      float edge = std::pow(1 - clamp01(dot(n, v)), 2.f);
      col += V3(1.f, .62f, .16f) * (L.glow * (.10f + .25f * edge) * g);
      col += V3(1.f, .7f, .3f) * (.04f * occ); // keeps gold readable in the dark
    }
  }
  if (m == M_PALACE) {
    // lit windows
    V3 q = p - V3(-52, 0, 44);
    float wx = std::fabs(std::sin(q.x * 2.2f + q.z * 2.2f)), wy = std::fabs(std::sin(q.y * 2.f));
    float win = (wx > .82f && wy > .75f && q.y > .8f && q.y < 12.f) ? 1.f : 0.f;
    float lit = h3(int(q.x * 2.2f / 3.14f), int(q.y * 2.f / 3.14f), int(q.z * 2.2f)) > .45f ? 1.f : 0.f;
    col += V3(1.f, .55f, .2f) * (win * lit * 1.2f * (1 - ease(L.dawn) * .8f));
  }
  if (m == M_GROUND && L.sun > .01f) {
    // dew glints
    float g = vnoise(p * 70.f);
    V3 hv = norm(L.sunDir + v);
    if (g > .82f) col += V3(1.f, .8f, .5f) * (std::pow(clamp01(dot(V3(0, 1, 0), hv)), 40.f) * 3.f * L.sun * (g - .82f) * 5.f);
  }
  return col;
}

// ----------------------------------------------------------------------------------------------
static int Wd, Ht;

static V3 renderPixel(const Cam &C, float px, float py) {
  float aspect = float(Wd) / Ht;
  float sx = (2 * px / Wd - 1) * aspect, sy = 1 - 2 * py / Ht;
  float k = std::tan(C.fov * .5f * 3.14159f / 180.f);
  Frame f = frameLook(C.pos, C.target - C.pos, rotZ(V3(0, 1, 0), C.roll));
  // frameLook builds r = up x f which points to screen-left; flip so +sx goes right
  V3 rd = norm(f.f + f.r * (-sx * k) + f.u * (sy * k));
  return trace(C.pos, rd, 0);
}

int main(int argc, char **argv) {
  if (argc < 5) { fprintf(stderr, "usage: render W H first last [still.ppm]\n"); return 1; }
  Wd = atoi(argv[1]); Ht = atoi(argv[2]);
  int f0 = atoi(argv[3]), f1 = atoi(argv[4]);
  const char *still = argc > 5 ? argv[5] : nullptr;
  W.build();
  if (getenv("APPLES")) { int ta = W.targetApple(); fprintf(stderr, "target %d at %.2f %.2f %.2f\n", ta, W.apples[ta].c.x, W.apples[ta].c.y, W.apples[ta].c.z);
    for (auto &a : W.apples) if (a.c.x < -1.2f) fprintf(stderr, "west apple %.2f %.2f %.2f\n", a.c.x, a.c.y, a.c.z); }
  Type serif("/usr/share/fonts/truetype/freefont/FreeSerif.ttf"), italic("/usr/share/fonts/truetype/freefont/FreeSerifItalic.ttf");
  int nth = std::max(1u, std::thread::hardware_concurrency());
  std::vector<V3> buf(Wd * Ht);
  std::vector<int> mid(Wd * Ht);
  std::vector<float> dep(Wd * Ht);
  std::vector<unsigned char> out(Wd * Ht * 3);
  for (int fr = f0; fr <= f1; fr++) {
    Cam C; Captions cap;
    float t = fr / FPS;
    setupFrame(W, L, C, cap, t);
    if (const char *e = getenv("CAM")) { sscanf(e, "%f,%f,%f,%f,%f,%f,%f", &C.pos.x, &C.pos.y, &C.pos.z, &C.target.x, &C.target.y, &C.target.z, &C.fov); cap.n = 0; }
    if (const char *e = getenv("PIX")) {
      int px, py; sscanf(e, "%d,%d", &px, &py);
      float aspect = float(Wd) / Ht;
      float sx = (2 * (px + .5f) / Wd - 1) * aspect, sy = 1 - 2 * (py + .5f) / Ht;
      float k = std::tan(C.fov * .5f * 3.14159f / 180.f);
      Frame f = frameLook(C.pos, C.target - C.pos, rotZ(V3(0, 1, 0), C.roll));
      V3 rd = norm(f.f + f.r * (-sx * k) + f.u * (sy * k));
      int m; float tt = march(C.pos, rd, 140.f, m); V3 hp = C.pos + rd * tt;
      fprintf(stderr, "pix %d,%d: mat %d t %.3f at %.3f %.3f %.3f\n", px, py, m, tt, hp.x, hp.y, hp.z);
      return 0;
    }
    std::atomic<int> row{0};
    auto work = [&]() {
      for (int y; (y = row++) < Ht;) {
        for (int x = 0; x < Wd; x++) {
          float aspect = float(Wd) / Ht;
          float sx = (2 * (x + .5f) / Wd - 1) * aspect, sy = 1 - 2 * (y + .5f) / Ht;
          float k = std::tan(C.fov * .5f * 3.14159f / 180.f);
          Frame f = frameLook(C.pos, C.target - C.pos, rotZ(V3(0, 1, 0), C.roll));
          V3 rd = norm(f.f + f.r * (-sx * k) + f.u * (sy * k));
          float tt; int mm;
          buf[y * Wd + x] = trace(C.pos, rd, 0, &tt, &mm);
          mid[y * Wd + x] = mm; dep[y * Wd + x] = tt;
        }
      }
    };
    { std::vector<std::thread> th; for (int i = 0; i < nth; i++) th.emplace_back(work); for (auto &x : th) x.join(); }
    // adaptive anti-aliasing on silhouettes and high-contrast edges
    std::vector<V3> aa = buf;
    row = 0;
    auto work2 = [&]() {
      for (int y; (y = row++) < Ht;) {
        for (int x = 0; x < Wd; x++) {
          int i = y * Wd + x; bool edge = false;
          float l0 = buf[i].x + buf[i].y + buf[i].z;
          for (int dy = -1; dy <= 1 && !edge; dy++) for (int dx = -1; dx <= 1; dx++) {
            int xx = x + dx, yy = y + dy; if (xx < 0 || yy < 0 || xx >= Wd || yy >= Ht) continue;
            int j = yy * Wd + xx;
            float l1 = buf[j].x + buf[j].y + buf[j].z;
            if (mid[j] != mid[i] || std::fabs(l1 - l0) > .12f * (l0 + l1 + .05f) || std::fabs(dep[j] - dep[i]) > .1f * dep[i]) { edge = true; break; }
          }
          if (!edge) continue;
          V3 s = buf[i];
          static const float off[4][2] = {{.125f, .375f}, {.375f, -.125f}, {-.125f, -.375f}, {-.375f, .125f}};
          for (auto &o : off) s += renderPixel(C, x + .5f + o[0], y + .5f + o[1]);
          aa[i] = s / 5.f;
        }
      }
    };
    { std::vector<std::thread> th; for (int i = 0; i < nth; i++) th.emplace_back(work2); for (auto &x : th) x.join(); }
    finish(aa, Wd, Ht, L, cap, serif, italic, fr, out);
    if (still) {
      FILE *f = fopen(still, "wb"); fprintf(f, "P6\n%d %d\n255\n", Wd, Ht); fwrite(out.data(), 1, out.size(), f); fclose(f);
      fprintf(stderr, "frame %d -> %s\n", fr, still);
    } else {
      fwrite(out.data(), 1, out.size(), stdout); fflush(stdout);
      if (fr % 24 == 0) fprintf(stderr, "frame %d\n", fr);
    }
  }
}
