// The emperor's garden: ground, the golden-apple tree, the watch post, the thief and the distant palace.
#pragma once
#include "hero.h"
#include <vector>
#include <cstdio>
#include <tuple>
#include <cstdlib>

struct Branch { V3 a, b; float ra, rb; };
struct Cluster { V3 c; float r; };
struct Apple { V3 c; V3 stem; float r; };
struct Arrow { V3 tail, head; bool on = false; };
struct Drop { V3 c; float r; };

struct Zmeu {
  // Authored in a local frame: feet at the origin, facing -x, 3.5 units tall; placed with yaw and scale.
  bool on = false;
  V3 base{3.4f, 0, -.4f};   // feet (world)
  float yaw = 0;           // rotation about y applied to the local model
  float rise = 1;          // 0 = crouched out of view, 1 = standing
  float lean = .25f;
  V3 hand{1.f, 3.2f, -.4f}; // world target for the reaching hand
  float grip = 0, eyes = 1, recoil = 0;
  float S = 1;
  V3 hip, chest, head, sh, el, wr; V3 fingers[4][3]; V3 hornA[2][3];
  V3 bc; float br = 0;     // local bounds
  V3 toL(V3 p) const { return rotY(p - base, -yaw) / S; }
  V3 toW(V3 q) const { return rotY(q * S, yaw) + base; }
  V3 elW() const { return toW(el); }
  V3 wrW() const { return toW(wr); }
  void solve(float t) {
    S = mixf(1.f, 1.38f, 1.f);
    float h = 3.5f * mixf(.55f, 1.f, rise);
    hip = V3(0, h * .52f, 0);
    V3 lv{-1, 0, .1f}; lv = norm(lv);
    chest = hip + norm(V3(0, 1, 0) + lv * (lean - .15f * recoil)) * (3.5f * .36f);
    chest += V3(.05f * std::sin(t * .7f), .04f * std::sin(t * 1.3f), 0);
    head = chest + norm(V3(0, 1, 0) + lv * (lean * 1.4f - .6f * recoil)) * (3.5f * .17f) + V3(0, 0, .1f * recoil);
    sh = chest + V3(-.2f, -.1f, .62f);
    V3 tgt = toL(hand);
    el = ik(sh, tgt, 1.45f, 1.35f, V3(.3f, -1, .6f));
    wr = tgt;
    V3 d = norm(wr - el);
    V3 side = norm(cross(d, V3(0, 1, 0)));
    V3 down = norm(cross(side, d));
    for (int i = 0; i < 4; i++) {
      float s = (i - 1.5f) / 1.5f;
      V3 b0 = wr + d * .12f + side * (s * .09f);
      if (i == 0) b0 = wr + d * .02f - side * .1f + down * .05f; // thumb
      float curl = .3f + 1.1f * grip;
      V3 dir = norm(d * std::cos(curl * .6f) + down * std::sin(curl * .6f) + side * (s * .25f));
      fingers[i][0] = b0;
      fingers[i][1] = b0 + dir * .26f;
      V3 dir2 = norm(dir * std::cos(curl) + down * std::sin(curl));
      fingers[i][2] = fingers[i][1] + dir2 * .3f;
    }
    V3 hu = norm(head - chest);
    for (int s = 0; s < 2; s++) {
      float sg = s ? 1.f : -1.f;
      V3 b0 = head + V3(0, .18f, sg * .2f) + hu * .05f;
      hornA[s][0] = b0;
      hornA[s][1] = b0 + V3(.15f, .28f, sg * .14f);
      hornA[s][2] = b0 + V3(.42f, .42f, sg * .1f);
    }
    bc = (V3(0, 0, 0) + head + wr) / 3.f; br = max(len(head - bc), max(len(wr - bc), len(hip - bc))) + 1.4f;
  }
  float sdf(V3 pw, int &m) const {
    m = M_ZMEU;
    V3 p = toL(pw);
    float db = len(p - bc) - br;
    if (db > .8f) return db * S;
    float d = sdEllipsoid(p - hip, V3(.6f, .7f, .55f));
    d = smin(d, sdCone(p, hip, chest, .62f, .78f), .3f);
    d = smin(d, sdCone(p, chest, head - norm(head - chest) * .25f, .55f, .24f), .2f);
    V3 hq = p - head;
    float hd = sdEllipsoid(hq, V3(.36f, .42f, .36f));
    hd = smin(hd, sdEllipsoid(hq - V3(-.2f, -.18f, 0), V3(.3f, .24f, .3f)), .12f);
    hd = smin(hd, sdCapsule(hq, V3(-.3f, .1f, -.22f), V3(-.3f, .1f, .22f), .08f), .08f);
    d = smin(d, hd, .1f);
    for (int s = 0; s < 2; s++) {
      V3 k = hip + V3(-.2f, -.9f, s ? .35f : -.35f);
      d = smin(d, sdCone(p, hip + V3(0, -.2f, s ? .3f : -.3f), k, .35f, .25f), .1f);
      d = min(d, sdCone(p, k, V3(0, .1f, s ? .4f : -.4f), .24f, .2f));
    }
    d = smin(d, sdCone(p, sh, el, .26f, .19f), .12f);
    d = smin(d, sdCone(p, el, wr, .18f, .12f), .06f);
    d = smin(d, sdEllipsoid(p - (wr + norm(wr - el) * .07f), V3(.13f, .13f, .13f)), .05f);
    V3 sh2 = chest + V3(.1f, -.15f, -.65f);
    d = smin(d, sdCone(p, sh2, sh2 + V3(-.3f, -1.3f, -.2f), .24f, .16f), .1f);
    d = min(d, sdCone(p, sh2 + V3(-.3f, -1.3f, -.2f), sh2 + V3(-.55f, -2.4f, -.1f), .16f, .1f));
    // knotted hide and a shaggy mane over the shoulders and back
    float mane = smooth(hip.y + .9f, chest.y + .3f, p.y) * smooth(-.2f, .3f, p.x);
    d -= .035f * vnoise(p * 7.f) + .02f * vnoise(p * 19.f) + mane * .16f * fbm(V3(p.x * 3, p.y * 9, p.z * 3), 3);
    for (int i = 0; i < 4; i++) {
      float f = min(sdCone(p, fingers[i][0], fingers[i][1], .065f, .05f), sdCone(p, fingers[i][1], fingers[i][2], .05f, .006f));
      if (f < d) d = smin(d, f, .02f);
    }
    for (int s = 0; s < 2; s++) {
      float hn = min(sdCone(p, hornA[s][0], hornA[s][1], .08f, .05f), sdCone(p, hornA[s][1], hornA[s][2], .05f, .006f));
      d = min(d, hn);
    }
    for (int s = 0; s < 2; s++) {
      float e = sdSphere(p - (head + V3(-.32f, .07f, s ? .13f : -.13f)), .045f);
      if (e < d) { d = e; m = M_ZEYE; }
    }
    return d * S;
  }
};

struct World {
  std::vector<Branch> branches; std::vector<Cluster> clusters; std::vector<Apple> apples;
  std::vector<Drop> drops;
  // uniform grid over the crown: each cell lists the branches, clusters and apples within MARGIN of it
  static constexpr float CELL = .45f, MARGIN = .45f;
  V3 g0; int gx = 0, gy = 0, gz = 0;
  std::vector<std::vector<int>> cellB, cellC, cellA;
  void buildGrid() {
    g0 = treeC - V3(treeR, treeR, treeR);
    gx = gy = gz = int(2 * treeR / CELL) + 1;
    cellB.assign(gx * gy * gz, {}); cellC = cellB; cellA = cellB;
    float half = CELL * .8661f;
    for (int k = 0; k < gz; k++) for (int j = 0; j < gy; j++) for (int i = 0; i < gx; i++) {
      V3 c = g0 + V3((i + .5f) * CELL, (j + .5f) * CELL, (k + .5f) * CELL);
      int id = (k * gy + j) * gx + i;
      for (size_t b = 0; b < branches.size(); b++) {
        auto &B = branches[b];
        if (sdCone(c, B.a, B.b, B.ra, B.rb) < half + MARGIN + .25f) cellB[id].push_back(int(b));
      }
      for (size_t b = 0; b < clusters.size(); b++)
        if (len(c - clusters[b].c) - clusters[b].r - .2f < half + MARGIN + .25f) cellC[id].push_back(int(b));
      for (size_t b = 0; b < apples.size(); b++)
        if (len(c - apples[b].c) - .12f < half + MARGIN + .25f) cellA[id].push_back(int(b));
    }
  }
  int cellOf(V3 q) const {
    int i = int((q.x - g0.x) / CELL), j = int((q.y - g0.y) / CELL), k = int((q.z - g0.z) / CELL);
    if (i < 0 || j < 0 || k < 0 || i >= gx || j >= gy || k >= gz) return -1;
    return (k * gy + j) * gx + i;
  }
  V3 treeC{0, 3.2f, 0}; float treeR = 4.2f;
  // dynamic state
  float t = 0;            // seconds on the film clock
  float wind = .3f;
  V3 shakeAt{0, 0, 0}; float shake = 0;
  Hero hero; bool heroOn = true;
  Zmeu zm;
  Arrow arrows[3];
  float blood = 0;        // how many trail drops are visible (0..1)
  int grabbed = -1;       // apple index carried by the thief's hand
  V3 fallingApple; bool appleFalling = false; int fallenIdx = -1;
  bool watchPost = true;  // stump, stakes, lamp, book
  float lampLevel = 1;    // flame brightness
  V3 heroBase{-5.2f, 0, .6f};
  V3 lampPos, stakeF, stakeB, stump, book;
  float topF = 1.1f, topB = 1.24f;

  void build() {
    uint32_t seed = 11;
    auto R = [&]() { return rnd(seed++); };
    std::vector<std::tuple<V3, V3, float, int>> stack;
    // a short, stout apple trunk that opens into four scaffold limbs
    V3 top{.12f, 1.45f, -.05f};
    branches.push_back({V3(0, -.1f, 0), V3(.06f, .75f, .02f), .26f, .2f});
    branches.push_back({V3(.06f, .75f, .02f), top, .2f, .16f});
    int nScaff = 5;
    for (int i = 0; i < nScaff; i++) {
      float a = i * 6.2832f / nScaff + .4f + .4f * R();
      float spread = .75f + .35f * R();
      V3 dir = norm(V3(std::cos(a) * spread, 1.f, std::sin(a) * spread));
      stack.push_back({top, dir, 1.25f + .35f * R(), 0});
    }
    while (!stack.empty()) {
      auto [a, dir, L, depth] = stack.back(); stack.pop_back();
      float ra = .13f * std::pow(.58f, float(depth)), rb = ra * .68f;
      V3 mid = a + dir * (L * .5f) + V3(R() - .5f, R() * .2f - .05f, R() - .5f) * (L * .18f);
      V3 d2 = norm(dir + V3(0, -.1f * depth, 0) + V3(R() - .5f, 0, R() - .5f) * .35f);
      V3 b = mid + d2 * (L * .5f);
      branches.push_back({a, mid, ra, (ra + rb) * .5f});
      branches.push_back({mid, b, (ra + rb) * .5f, rb});
      if (depth >= 2) {
        float r = .42f + .2f * R();
        clusters.push_back({b + d2 * (r * .3f) + V3(0, .05f, 0), r});
      }
      if (depth < 3) {
        int n = depth == 0 ? 3 : 2;
        for (int k = 0; k < n; k++) {
          float a2 = R() * 6.2832f;
          V3 sp{std::cos(a2), .25f + R() * .5f, std::sin(a2)};
          V3 nd = norm(d2 * .85f + sp * .8f + V3(d2.x, 0, d2.z) * .45f);
          stack.push_back({k == 0 ? b : mix(mid, b, .55f), nd, L * (.66f + .12f * R()), depth + 1});
        }
      }
    }
    // inner clusters thicken the crown without closing it
    for (int i = 0; i < 7; i++) {
      float a = i * 6.2832f / 7 + R();
      clusters.push_back({V3(std::cos(a) * 1.1f, 2.9f + R() * .8f, std::sin(a) * 1.1f), .55f + .15f * R()});
    }
    // apples on the outside of the clusters, mostly on the lower half
    for (size_t i = 0; i < clusters.size(); i++) {
      auto &c = clusters[i];
      int n = 1 + (R() < .35f);
      for (int k = 0; k < n; k++) {
        V3 out = norm(V3(c.c.x, 0, c.c.z) + V3(R() - .5f, 0, R() - .5f) * 1.4f);
        float el = -.1f - .55f * R();
        V3 d = norm(out + V3(0, el, 0));
        V3 pc = c.c + d * (c.r * .98f);
        if (pc.y < 1.9f) continue;
        bool close = false;
        for (auto &o : apples) if (len(o.c - (pc - V3(0, .08f, 0))) < .35f) close = true;
        if (close) continue;
        apples.push_back({pc - V3(0, .08f, 0), pc + V3(0, .02f, 0), .068f + .012f * R()});
      }
    }
    // tree bounds
    V3 lo{1e9, 1e9, 1e9}, hi{-1e9, -1e9, -1e9};
    for (auto &c : clusters) { lo = {min(lo.x, c.c.x - c.r), min(lo.y, c.c.y - c.r), min(lo.z, c.c.z - c.r)}; hi = {max(hi.x, c.c.x + c.r), max(hi.y, c.c.y + c.r), max(hi.z, c.c.z + c.r)}; }
    lo.y = 0;
    treeC = (lo + hi) * .5f; treeR = len(hi - lo) * .5f + .3f;
    buildGrid();
    fprintf(stderr, "tree: %zu branches, %zu clusters, %zu apples, crown %.1f..%.1f m\n", branches.size(), clusters.size(), apples.size(), lo.y, hi.y);
    // the watch post, laid out around the seated hero (who faces +x toward the tree)
    stump = heroBase + V3(0, 0, 0);
    lampPos = heroBase + V3(.42f, 0, -.5f);
    book = heroBase + V3(.12f, 0, -.62f);
    // trail of blood leading east from below the thief's hand
    seed = 777;
    V3 p{2.7f, 0, 1.55f};
    for (int i = 0; i < 70; i++) {
      float r = (.035f + .03f * R()) * (i < 4 ? 1.8f : 1.f);
      drops.push_back({p + V3(R() * .3f - .15f, 0, R() * .3f - .15f), r});
      p += V3(.5f + .25f * R(), 0, (R() - .5f) * .3f - .04f);
    }
  }

  // Index of the apple the thief reaches for: the highest one on the far (+x) side.
  int targetApple() const {
    int best = 0; float bs = -1e9;
    for (size_t i = 0; i < apples.size(); i++) {
      V3 c = apples[i].c;
      float s = c.z * 1.f + c.x * .5f + c.y * .4f - std::fabs(c.y - 3.2f) * 1.5f;
      if (s > bs) { bs = s; best = int(i); }
    }
    return best;
  }

  static float groundH(float x, float z) {
    return .06f * std::sin(x * .35f + 1) * std::cos(z * .3f) + .03f * std::sin(x * 1.1f + z * .7f) - .002f * (x * x + z * z) * .0f;
  }

  V3 sway(V3 p) const {
    float k = clamp01((p.y - 1.4f) / 3.5f);
    V3 off{std::sin(t * 1.3f + p.x * .7f) * .03f + std::sin(t * 2.9f + p.z) * .012f, 0, std::cos(t * 1.1f + p.z * .6f) * .03f};
    off = off * (wind * k);
    if (shake > 0) {
      float w = std::exp(-dot(p - shakeAt, p - shakeAt) / 1.4f);
      off += V3(std::sin(t * 31.f), std::sin(t * 23.f + 1) * .5f, std::cos(t * 27.f)) * (shake * .12f * w);
    }
    return off;
  }

  float treeSdf(V3 p, int &m) const {
    float db = len(p - treeC) - treeR;
    if (db > 1.2f) { m = M_LEAF; return db; }
    V3 q = p - sway(p);
    m = M_BARK;
    // root flare is always present
    float d = max(len(V3(q.x, 0, q.z)) - .45f + q.y * 1.2f, -q.y - .05f);
    int cell = cellOf(q);
    if (cell < 0) { m = M_LEAF; return min(d, max(db, .3f)); }
    for (int bi : cellB[cell]) { auto &b = branches[bi]; d = smin(d, sdCone(q, b.a, b.b, b.ra, b.rb), .04f); }
    if (d < .05f) d += .008f * (vnoise(V3(q.x * 30, q.y * 6, q.z * 30)) - .5f);
    float dl = 1e9;
    for (int ci : cellC[cell]) { auto &c = clusters[ci]; dl = smin(dl, len(q - c.c) - c.r, .12f); }
    if (dl < .3f) dl += .14f * (fbm(q * 5.f, 3) - .45f) + .045f * (vnoise(q * 18.f) - .5f);
    if (dl < d) { d = dl; m = M_LEAF; }
    for (int i : cellA[cell]) {
      if (i == grabbed || i == fallenIdx) continue;
      auto &a = apples[i];
      V3 qa = q - a.c;
      float s = sdSphere(V3(qa.x, qa.y * 1.08f, qa.z), a.r);
      if (s - .05f > d) continue;
      s = smax(s, -sdSphere(qa - V3(0, a.r * 1.08f, 0), a.r * .32f), .02f);
      if (s < d) { d = s; m = M_GOLD; }
      float st = sdCapsule(q, a.c + V3(0, a.r * .7f, 0), a.stem, .006f);
      if (st < d) { d = st; m = M_BARK; }
    }
    if (d > MARGIN) d = MARGIN;   // anything not listed in this cell is at least MARGIN away
    return d;
  }

  float sdf(V3 p, int &m) const {
    // ground
    float d = p.y - groundH(p.x, p.z); m = M_GROUND;
    int mm;
    float dt = treeSdf(p, mm); if (dt < d) { d = dt; m = mm; }
    if (watchPost) {
      // stump
      V3 sp = p - stump;
      float s = sdCylY(sp - V3(0, .2f, 0), .2f, .22f) - .01f;
      s += .006f * vnoise(V3(sp.x * 40, sp.y * 4, sp.z * 40));
      if (s < d) { d = s; m = M_STUMP; }
      // two stakes driven into the ground in front of and behind the head
      float st = min(sdCylY(p - (stakeF + V3(0, topF * .5f, 0)), .028f, topF * .5f), sdCylY(p - (stakeB + V3(0, topB * .5f, 0)), .028f, topB * .5f)) - .004f;
      if (st < d) { d = st; m = M_STAKE; }
      // clay oil lamp (opaiţ) and flame
      V3 lp = p - lampPos;
      float l = sdEllipsoid(lp - V3(0, .04f, 0), V3(.07f, .045f, .07f));
      l = smax(l, -sdEllipsoid(lp - V3(0, .08f, 0), V3(.055f, .035f, .055f)), .01f);
      l = smin(l, sdCapsule(lp, V3(.05f, .06f, 0), V3(.1f, .075f, 0), .018f), .02f);
      if (l < d) { d = l; m = M_BRASS; }
      if (lampLevel > .02f) {
        float fl = sdEllipsoid(lp - V3(.1f, .1f + .01f * std::sin(t * 9), 0), V3(.012f, .028f * lampLevel, .012f));
        if (fl < d) { d = fl; m = M_FLAME; }
      }
      // open book face down on the grass
      V3 bp = rotY(p - book, .5f);
      float bk = min(sdBox(rotZ(bp - V3(.07f, .02f, 0), -.25f), V3(.075f, .006f, .1f), .003f),
                     sdBox(rotZ(bp + V3(.07f, -.02f, 0), .25f), V3(.075f, .006f, .1f), .003f));
      if (bk < d) { d = bk; m = M_PAPER; }
    }
    if (heroOn) { float h = hero.sdf(p, mm); if (h < d) { d = h; m = mm; } }
    if (zm.on) { float z = zm.sdf(p, mm); if (z < d) { d = z; m = mm; } }
    for (auto &a : arrows) if (a.on) {
      float ad = len(p - (a.tail + a.head) * .5f) - .5f;
      if (ad > d) continue;
      float s = sdCapsule(p, a.tail, a.head, .0045f);
      if (s < d) { d = s; m = M_ARROW; }
      V3 dd = norm(a.head - a.tail);
      V3 n1 = norm(cross(dd, V3(0, 1, 0)));
      V3 aa = a.tail + dd * .03f, bb = a.tail + dd * .14f;
      float fl = min(sdCapsule(p, aa + n1 * .013f, bb + n1 * .006f, .004f), sdCapsule(p, aa - n1 * .013f, bb - n1 * .006f, .004f));
      fl = min(fl, sdCapsule(p, aa + V3(0, .013f, 0), bb + V3(0, .006f, 0), .004f));
      if (fl < d) { d = fl; m = M_FLETCH; }
    }
    if (appleFalling) {
      float s = sdSphere(p - fallingApple, .065f);
      if (s < d) { d = s; m = M_GOLD; }
    }
    if (blood > 0 && p.y < .3f) {
      int n = int(blood * drops.size());
      for (int i = 0; i < n; i++) {
        auto &b = drops[i];
        V3 q = p - b.c - V3(0, groundH(b.c.x, b.c.z), 0);
        if (std::fabs(q.x) > .2f || std::fabs(q.z) > .2f) continue;
        float s = sdEllipsoid(q, V3(b.r, b.r * .25f, b.r * .8f));
        if (s < d) { d = s; m = M_BLOOD; }
      }
    }
    // distant palace on a rise to the north-west
    {
      V3 q = (p - V3(-52, 0, 44)) ;
      float pd = len(q) - 14;
      if (pd < d) {
        float pal = sdBox(q - V3(0, 3, 0), V3(7, 3, 2.5f));
        pal = min(pal, sdBox(q - V3(0, 7, 0), V3(3, 1.5f, 1.8f)));
        for (int i = -1; i <= 1; i += 2) {
          pal = min(pal, sdCylY(q - V3(i * 8.f, 5, 0), 1.6f, 5));
          float cone = max(len(V3(q.x - i * 8.f, 0, q.z)) - (1.9f - (q.y - 10) * .55f), max(10 - q.y, q.y - 13.5f));
          pal = min(pal, cone);
        }
        float dome = max(sdSphere(q - V3(0, 8.4f, 0), 2.2f), 8.4f - q.y);
        pal = min(pal, dome);
        pal = min(pal, sdBox(q - V3(0, 11.2f, 0), V3(.05f, .8f, .05f)));
        if (pal < d) { d = pal; m = M_PALACE; }
      }
    }
    // poplars and a hedge line far around the garden
    {
      static const float P[][2] = {{-14, -10}, {-11, -13}, {9, -14}, {13, -9}, {-16, 6}, {-12, 14}, {15, 12}, {18, 4}, {-4, -17}, {4, 18}};
      for (auto &pp : P) {
        V3 q = p - V3(pp[0], 0, pp[1]);
        if (std::fabs(q.x) > 3 || std::fabs(q.z) > 3) { float c = len(V3(q.x, 0, q.z)) - 2.5f; if (c > d) continue; }
        float tr = sdEllipsoid(q - V3(0, 5.5f, 0), V3(1.3f, 5.5f, 1.3f)) + .12f * vnoise(q * 2.5f);
        if (tr < d) { d = tr; m = M_LEAF; }
      }
    }
    return d;
  }
};
