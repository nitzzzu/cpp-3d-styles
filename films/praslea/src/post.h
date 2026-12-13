// Optical finish: bloom, filmic tone curve, grade, vignette, grain, captions and fades.
#pragma once
#include "core.h"
#include "type.h"
#include <vector>
#include <string>

struct Light {
  float t = 0, dawn = 0, mist = 0, glow = 1;
  V3 moonDir = norm(V3(-.55f, .55f, .5f)), sunDir = norm(V3(.95f, .03f, -.2f));
  V3 moonCol{.32f, .42f, .72f}, sunCol{2.2f, 1.25f, .65f}, lampCol{1.9f, .95f, .38f};
  float moon = 1, sun = 0, lamp = 1;
  float exposure = 1, fade = 1;  // fade multiplies the final picture (0 = black)
  float warmth = 0;
};
struct CapLine { std::string text; bool italic = false; float size = 34; float y = .88f; float alpha = 0; float track = 0; };
struct Captions { CapLine line[4]; int n = 0; void add(CapLine l) { if (n < 4) line[n++] = l; } };

static void blur(std::vector<V3> &img, int w, int h, int r) {
  std::vector<V3> tmp(img.size());
  for (int y = 0; y < h; y++) {
    V3 acc{0, 0, 0}; int cnt = 0;
    for (int x = -r; x < w + r; x++) {
      int xa = x + r, xr = x - r - 1;
      if (xa < w && xa >= 0) { acc += img[y * w + xa]; cnt++; }
      if (xr >= 0 && xr < w) { acc += img[y * w + xr] * -1.f; cnt--; }
      if (x >= 0 && x < w) tmp[y * w + x] = acc / float(max(cnt, 1));
    }
  }
  for (int x = 0; x < w; x++) {
    V3 acc{0, 0, 0}; int cnt = 0;
    for (int y = -r; y < h + r; y++) {
      int ya = y + r, yr = y - r - 1;
      if (ya < h && ya >= 0) { acc += tmp[ya * w + x]; cnt++; }
      if (yr >= 0 && yr < h) { acc += tmp[yr * w + x] * -1.f; cnt--; }
      if (y >= 0 && y < h) img[y * w + x] = acc / float(max(cnt, 1));
    }
  }
}

static inline float tone(float x) { // ACES-like filmic curve
  x = max(x, 0.f);
  return clamp01((x * (2.51f * x + .03f)) / (x * (2.43f * x + .59f) + .14f));
}

inline void finish(std::vector<V3> &img, int W, int H, const Light &L, const Captions &cap, Type &serif, Type &italic, int frame, std::vector<unsigned char> &out) {
  // bloom from the bright parts (flame, eyes, apples, sun)
  int bw = W / 4, bh = H / 4;
  std::vector<V3> small(bw * bh);
  for (int y = 0; y < bh; y++) for (int x = 0; x < bw; x++) {
    V3 s{0, 0, 0};
    for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) { V3 c = img[(y * 4 + j) * W + x * 4 + i] * L.exposure; float l = (c.x + c.y + c.z) / 3; s += c * clamp01((l - .55f) * 1.5f); }
    small[y * bw + x] = s / 16.f;
  }
  std::vector<V3> b1 = small, b2 = small;
  blur(b1, bw, bh, 2); blur(b1, bw, bh, 2);
  blur(b2, bw, bh, 10); blur(b2, bw, bh, 10);
  std::vector<float> mask(W * H, 0.f);
  std::vector<float> maskSh(W * H, 0.f);
  for (int i = 0; i < cap.n; i++) {
    auto &l = cap.line[i];
    if (l.alpha <= 0) continue;
    std::vector<float> m(W * H, 0.f);
    (l.italic ? italic : serif).draw(m, W, H, l.text, l.size * H / 720.f, W * .5f, l.y * H, l.track);
    for (int k = 0; k < W * H; k++) mask[k] = max(mask[k], m[k] * l.alpha);
  }
  if (cap.n) {
    maskSh = mask;
    // soft shadow under the type for legibility
    std::vector<V3> sh(W * H);
    for (int k = 0; k < W * H; k++) sh[k] = V3(maskSh[k], 0, 0);
    blur(sh, W, H, 3);
    for (int k = 0; k < W * H; k++) maskSh[k] = sh[k].x;
  }
  uint32_t seed = hash32(frame * 7919u + 13u);
  for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
    int i = y * W + x;
    float u = (x + .5f) / W, v = (y + .5f) / H;
    // bilinear sample of the bloom buffers
    float bx = clampf(u * bw - .5f, 0, bw - 1.001f), by = clampf(v * bh - .5f, 0, bh - 1.001f);
    int ix = int(bx), iy = int(by); float fx = bx - ix, fy = by - iy;
    auto S = [&](std::vector<V3> &b) { return mix(mix(b[iy * bw + ix], b[iy * bw + ix + 1], fx), mix(b[(iy + 1) * bw + ix], b[(iy + 1) * bw + ix + 1], fx), fy); };
    V3 c = img[i] * L.exposure + S(b1) * .35f + S(b2) * .45f;
    // grade: cool shadows, warm highlights
    float lum = .2126f * c.x + .7152f * c.y + .0722f * c.z;
    c = mix(c, V3(lum, lum, lum), -.08f);
    c = c * mix(V3(.94f, 1.f, 1.08f), V3(1.06f, 1.f, .92f), clamp01(lum * 2.f + L.warmth));
    // vignette
    float dx = u - .5f, dy = (v - .5f) * .75f;
    c = c * (1 - .55f * (dx * dx + dy * dy) * 1.6f);
    V3 o{tone(c.x), tone(c.y), tone(c.z)};
    // gamma
    o = V3(std::pow(o.x, 1 / 2.2f), std::pow(o.y, 1 / 2.2f), std::pow(o.z, 1 / 2.2f));
    // grain (luma-weighted, per frame)
    float g = (rnd(seed ^ hash32(i * 2654435761u)) - .5f) * .035f * (1.f - o.y * .5f);
    o = o + V3(g, g, g);
    o = o * L.fade;
    // captions: shadow then warm ivory type
    if (cap.n) {
      o = o * (1 - .55f * clamp01(maskSh[i] * 1.6f));
      o = mix(o, V3(.96f, .9f, .78f), mask[i]);
    }
    out[i * 3 + 0] = (unsigned char)(clamp01(o.x) * 255.f + .5f);
    out[i * 3 + 1] = (unsigned char)(clamp01(o.y) * 255.f + .5f);
    out[i * 3 + 2] = (unsigned char)(clamp01(o.z) * 255.f + .5f);
  }
}
