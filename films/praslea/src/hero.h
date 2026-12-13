// Prâslea: the skeleton and props of a sculpted signed-distance figure (drawn in gpu/scene.frag).
// Arms and legs are solved with two-bone IK so bone lengths never change.
#pragma once
#include "core.h"

enum Mat : int {
  M_NONE = 0, M_GROUND, M_BARK, M_LEAF, M_GOLD, M_SKIN, M_LINEN, M_SASH, M_WOOL, M_HAIR,
  M_TROUSER, M_LEATHER, M_EYE, M_LID, M_STAKE, M_STUMP, M_BRASS, M_FLAME, M_PAPER, M_WALL,
  M_ZMEU, M_ZEYE, M_ARROW, M_FLETCH, M_BLOOD, M_BOW, M_STRING, M_PALACE, M_LIP, M_STEEL
};

struct Pose {
  V3 pelvis{0, .95f, 0};      // character-local
  float lean = 0, side = 0, twist = 0;       // spine
  float hp = 0, hy = 0, hr = 0;              // head pitch (+ forward), yaw (+ toward local +x), roll
  float open = 1, gazeY = 0, gazeP = 0, brow = 0;
  V3 handL{.2f, .9f, .25f}, handR{-.2f, .9f, .25f};
  V3 elbowL{1, -1, -.3f}, elbowR{-1, -1, -.3f};
  V3 footL{.12f, 0, .05f}, footR{-.12f, 0, .05f};
  V3 kneeL{0, 0, 1}, kneeR{0, 0, 1};
  float footYawL = 0, footYawR = 0;
  // props
  int bowMode = 1;      // 0 none, 1 resting across the lap (held by both hands), 2 aiming
  float draw = 0;       // 0..1 string draw when aiming
  bool arrowNocked = false;
  bool apple = false;   // golden apple in right hand
};

inline Pose lerpPose(const Pose &a, const Pose &b, float t) {
  Pose p = t < .5f ? a : b;
  p.pelvis = mix(a.pelvis, b.pelvis, t);
#define LF(f) p.f = mixf(a.f, b.f, t);
  LF(lean) LF(side) LF(twist) LF(hp) LF(hy) LF(hr) LF(open) LF(gazeY) LF(gazeP) LF(brow) LF(draw) LF(footYawL) LF(footYawR)
#undef LF
  p.handL = mix(a.handL, b.handL, t); p.handR = mix(a.handR, b.handR, t);
  p.elbowL = mix(a.elbowL, b.elbowL, t); p.elbowR = mix(a.elbowR, b.elbowR, t);
  p.footL = mix(a.footL, b.footL, t); p.footR = mix(a.footR, b.footR, t);
  p.kneeL = mix(a.kneeL, b.kneeL, t); p.kneeR = mix(a.kneeR, b.kneeR, t);
  return p;
}

// Two-bone IK. Returns the middle joint; writes the reachable end.
inline V3 ik(V3 a, V3 &t, float l1, float l2, V3 pole) {
  V3 d = t - a; float dl = len(d);
  dl = clampf(dl, std::fabs(l1 - l2) + 1e-3f, l1 + l2 - 1e-4f);
  V3 dir = norm(d); t = a + dir * dl;
  float x = (l1 * l1 + dl * dl - l2 * l2) / (2 * dl);
  float h = std::sqrt(max(l1 * l1 - x * x, 0.f));
  V3 pp = pole - dir * dot(pole, dir); pp = norm(pp);
  return a + dir * x + pp * h;
}

struct Hero {
  // Skeleton constants (metres).
  static constexpr float THIGH = .44f, SHIN = .43f, UPPER = .30f, FORE = .27f, SPINE = .50f;
  Frame root;           // world placement; character faces root.f
  Pose ps;
  // Solved joints in world space.
  V3 hip[2], knee[2], ankle[2], toe[2], sh[2], el[2], wr[2], handTip[2];
  Frame pelvisF, chestF, headF;
  V3 neckBase, headC;
  // Bow geometry, world space.
  V3 bowPts[9]; V3 bowTipA, bowTipB, nock; V3 arrowTail, arrowHead; bool hasArrow = false;
  V3 applePos;
  V3 bmin, bmax; V3 bc; float br = 2;

  void solve(const Frame &R, const Pose &p) {
    root = R; ps = p;
    auto W = [&](V3 l) { return R.from(l); };
    auto WD = [&](V3 l) { return R.r * l.x + R.u * l.y + R.f * l.z; };
    // Spine frames in local space.
    V3 pel = p.pelvis;
    V3 up{0, 1, 0};
    V3 fwd{std::sin(p.twist * .3f), 0, std::cos(p.twist * .3f)};
    pelvisF = {W(pel), WD(V3(std::cos(p.twist * .3f), 0, -std::sin(p.twist * .3f))), WD(up), WD(fwd)};
    V3 su{0, 1, 0}, cf{0, 0, 1}, cr{1, 0, 0};
    su = rotZ(su, -p.side); cr = rotZ(cr, -p.side);
    su = rotX(su, p.lean); cf = rotX(cf, p.lean); cr = rotX(cr, p.lean);
    su = rotY(su, p.twist); cf = rotY(cf, p.twist); cr = rotY(cr, p.twist);
    V3 chestTop = pel + su * SPINE;
    chestF = {W(chestTop), norm(WD(cr)), norm(WD(su)), norm(WD(cf))};
    neckBase = chestF.o + chestF.u * .02f;
    // Head: rotate around the neck base.
    V3 hu = chestF.u, hf = chestF.f, hr = chestF.r;
    auto rotAxis = [](V3 v, V3 ax, float a) { float c = std::cos(a), s = std::sin(a); return v * c + cross(ax, v) * s + ax * dot(ax, v) * (1 - c); };
    // yaw around chest up
    hf = rotAxis(hf, hu, p.hy); hr = rotAxis(hr, hu, p.hy);
    // pitch around head right (positive = chin down/forward)
    hu = rotAxis(hu, hr, p.hp); hf = rotAxis(hf, hr, p.hp);
    // roll around forward
    hu = rotAxis(hu, hf, p.hr); hr = rotAxis(hr, hf, p.hr);
    headC = neckBase + hu * .17f + hf * .01f;
    headF = {headC, norm(hr), norm(hu), norm(hf)};
    // Legs
    for (int s = 0; s < 2; s++) {
      float sg = s ? -1.f : 1.f;   // 0 = left (+x local), 1 = right
      hip[s] = pelvisF.o + pelvisF.r * (.10f * sg) - pelvisF.u * .06f;
      V3 ft = W(s ? p.footR : p.footL) + V3(0, .075f, 0);
      V3 pole = WD(s ? p.kneeR : p.kneeL);
      knee[s] = ik(hip[s], ft, THIGH, SHIN, pole);
      ankle[s] = ft;
      float fy = s ? p.footYawR : p.footYawL;
      V3 fd = norm(WD(rotY(V3(0, 0, 1), fy)));
      toe[s] = ankle[s] + fd * .17f - V3(0, .05f, 0);
      sh[s] = chestF.o + chestF.r * (.19f * sg) - chestF.u * .05f;
      V3 ht = W(s ? p.handR : p.handL);
      V3 ep = WD(s ? p.elbowR : p.elbowL);
      el[s] = ik(sh[s], ht, UPPER, FORE, ep);
      wr[s] = ht;
      handTip[s] = wr[s] + norm(wr[s] - el[s]) * .09f;
    }
    // Bow.
    hasArrow = false;
    if (p.bowMode == 1) {
      // lying across the lap, held at both wrists: limb axis from left hand to right hand
      V3 g = (handTip[0] + handTip[1]) * .5f + V3(0, .01f, 0);
      V3 ax = norm(handTip[1] - handTip[0]);
      V3 back = norm(cross(ax, V3(0, 1, 0)));
      if (dot(back, R.f) < 0) back = -back;
      buildBow(g, ax, back, 0, false);
    } else if (p.bowMode == 2) {
      V3 g = handTip[0] - norm(wr[0] - el[0]) * .03f;
      V3 aim = norm(g - (sh[1] + sh[0]) * .5f);
      V3 ax = norm(chestF.u - aim * dot(chestF.u, aim));
      buildBow(g, ax, aim, p.draw, p.arrowNocked);
    }
    applePos = handTip[1] + V3(0, .05f, 0);
    // bounds
    bmin = {1e9, 1e9, 1e9}; bmax = {-1e9, -1e9, -1e9};
    auto grow = [&](V3 q) { bmin = {min(bmin.x, q.x), min(bmin.y, q.y), min(bmin.z, q.z)}; bmax = {max(bmax.x, q.x), max(bmax.y, q.y), max(bmax.z, q.z)}; };
    for (int s = 0; s < 2; s++) { grow(hip[s]); grow(knee[s]); grow(ankle[s]); grow(toe[s]); grow(sh[s]); grow(el[s]); grow(wr[s]); }
    grow(headC + V3(0, .35f, 0)); grow(headC - V3(0, .15f, 0)); grow(pelvisF.o);
    if (p.bowMode) { grow(bowTipA); grow(bowTipB); }
    if (hasArrow) { grow(arrowHead); grow(arrowTail); }
    bc = (bmin + bmax) * .5f; br = len(bmax - bmin) * .5f + .2f;
  }

  void buildBow(V3 g, V3 ax, V3 aim, float draw, bool arrow) {
    // Recurve-free short horn bow: 1.2 m, limbs bend back toward the string as it is drawn.
    const float L = .62f;
    for (int i = 0; i < 9; i++) {
      float s = (i - 4) / 4.f;          // -1..1
      float bend = (.06f + .07f * draw) * s * s;
      bowPts[i] = g + ax * (s * L * (1 - .05f * draw)) - aim * bend + aim * .02f;
    }
    bowTipA = bowPts[0]; bowTipB = bowPts[8];
    V3 restN = (bowTipA + bowTipB) * .5f;
    if (draw > 0) nock = mix(restN, handTip[1] - aim * .0f, 1.f);
    else nock = restN;
    if (ps.bowMode == 2) nock = draw > 0.02f ? handTip[1] : restN;
    if (arrow) {
      hasArrow = true;
      V3 d = norm(g + aim * .0f - nock);
      if (len(g - nock) < .05f) d = aim;
      arrowTail = nock; arrowHead = nock + d * .78f;
    }
  }

};
