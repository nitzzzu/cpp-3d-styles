// Prâslea: a sculpted signed-distance figure on a fixed-length skeleton.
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

  // Head in head-local coordinates (+z face, +y up, +x the character's left from the camera's view of the face).
  float headSdf(V3 q, int &m) const {
    float d = sdEllipsoid(q - V3(0, .025f, -.01f), V3(.088f, .104f, .102f));
    d = smin(d, sdEllipsoid(q - V3(0, -.035f, .025f), V3(.072f, .068f, .078f)), .03f);
    d = smin(d, sdSphere(q - V3(0, -.083f, .062f), .03f), .025f);
    // cheekbones
    d = smin(d, sdSphere(V3(std::fabs(q.x), q.y, q.z) - V3(.045f, -.005f, .07f), .022f), .02f);
    // brow ridge
    d = smin(d, sdCapsule(q, V3(-.042f, .033f, .083f), V3(.042f, .033f, .083f), .012f), .02f);
    // eye sockets
    V3 qa{std::fabs(q.x), q.y, q.z};
    d = smax(d, -sdSphere(qa - V3(.034f, .013f, .096f), .02f), .012f);
    // nose
    d = smin(d, sdCone(q, V3(0, .025f, .092f), V3(0, -.022f, .118f), .009f, .016f), .012f);
    d = smin(d, sdSphere(qa - V3(.011f, -.027f, .108f), .009f), .006f);
    // ears
    d = smin(d, sdEllipsoid(qa - V3(.087f, .0f, -.005f), V3(.012f, .028f, .018f)), .008f);
    m = M_SKIN;
    // lips
    float lip = sdEllipsoid(q - V3(0, -.052f, .093f), V3(.022f, .009f, .012f));
    if (lip < d + .0015f) { d = smin(d, lip, .004f); m = M_LIP; }
    // eyes
    for (int s = 0; s < 2; s++) {
      V3 c{s ? .034f : -.034f, .013f, .082f};
      V3 e = q - c;
      float de = sdSphere(e, .0145f);
      if (de < d) { d = de; m = M_EYE; }
      float th = mixf(3.0f, 1.05f, clamp01(ps.open)) ; // radians of upper-lid coverage from the top
      float lid = max(sdSphere(e, .0168f), -(e.y * std::sin(th) - e.z * std::cos(th)));
      float lowth = 2.35f; // fixed lower lid
      float lidL = max(sdSphere(e, .0162f), (e.y * std::sin(lowth) - e.z * std::cos(lowth)));
      lid = min(lid, lidL);
      if (lid < d) { d = smin(d, lid, .002f); m = M_LID; }
      // brows
      float bh = .036f + .006f * ps.brow;
      float bw = sdCapsule(q, V3(c.x * .55f, bh + .002f, .098f), V3(c.x * 1.45f, bh - .004f - .004f * ps.brow * (s ? 1 : 1), .09f), .0055f);
      if (bw < d + .002f) { d = min(d, bw); m = M_HAIR; }
    }
    // hair at the back and sides under the hat
    float hair = sdEllipsoid(q - V3(0, .03f, -.018f), V3(.094f, .1f, .1f));
    hair = max(hair, -(q.z - .02f) * 1.f - 0.f);
    hair = max(hair, -(q.y + .03f));
    if (hair < d) { d = hair; m = M_HAIR; }
    // căciulă: tall black lambswool hat, slightly tilted back
    V3 hq = rotX(q - V3(0, .055f, -.015f), -.16f);
    float hh = clamp01(hq.y / .15f);
    float hat = sdCylY(hq - V3(0, .07f, 0), mixf(.103f, .093f, hh) - .02f, .07f) - .02f;
    hat = smax(hat, -(hq.y + .0f), .01f);
    hat -= .006f * fbm(hq * 80.f, 2);
    if (hat < d) { d = hat; m = M_WOOL; }
    return d;
  }

  float sdf(V3 p, int &m) const {
    float best = 1e9; m = M_NONE;
    float db = len(p - bc) - br;
    if (db > .7f) return db;
    auto take = [&](float d, int mm) { if (d < best) { best = d; m = mm; } };
    // head
    {
      V3 q = headF.to(p);
      if (len(q) < .4f) { int hm; float d = headSdf(q, hm); take(d, hm); }
      else take(len(q) - .3f, M_SKIN);
    }
    // neck
    take(sdCone(p, neckBase - chestF.u * .03f, headC - headF.u * .06f + headF.f * .0f, .05f, .044f), M_SKIN);
    // torso (shirt) in chest/pelvis frames
    V3 qc = chestF.to(p), qp = pelvisF.to(p);
    float chest = sdEllipsoid(qc - V3(0, -.11f, .0f), V3(.18f, .19f, .115f));
    float belly = sdEllipsoid(p - (chestF.o * .45f + pelvisF.o * .55f) , V3(.155f, .16f, .105f));
    float pelv = sdEllipsoid(qp - V3(0, -.03f, 0), V3(.17f, .12f, .115f));
    float shirt = smin(smin(chest, belly, .08f), pelv, .06f);
    // sleeves join
    for (int s = 0; s < 2; s++) shirt = smin(shirt, sdSphere(p - sh[s], .062f), .05f);
    // the long peasant shirt falls below the sash over the upper thighs
    for (int s = 0; s < 2; s++) {
      V3 kneeMid = mix(hip[s], knee[s], .55f);
      shirt = smin(shirt, sdCone(p, hip[s] + pelvisF.u * .04f, kneeMid, .105f, .095f), .06f);
    }
    take(shirt, M_LINEN);
    // vest (black wool, open at the front)
    float vest = sdEllipsoid(qc - V3(0, -.12f, -.0f), V3(.19f, .2f, .125f));
    vest = smin(vest, sdEllipsoid(p - (chestF.o * .5f + pelvisF.o * .5f), V3(.163f, .14f, .113f)), .05f);
    vest = max(vest, -(qc.y + .36f));
    vest = smax(vest, -(.05f - std::fabs(qc.x) + .0f), .01f); // front opening (both sides of the centre line)
    vest = max(vest, -(-qc.z + .02f) - 0.f) ;                  // keep the opening only in front: restore at back
    {
      float vestBack = max(sdEllipsoid(qc - V3(0, -.12f, 0), V3(.19f, .2f, .125f)), qc.z + .02f);
      vestBack = max(vestBack, -(qc.y + .36f));
      vest = min(vest, vestBack);
    }
    vest = max(vest, (qc.y - .02f));           // below the shoulders
    for (int s = 0; s < 2; s++) vest = smax(vest, -sdSphere(p - sh[s] + chestF.u * .02f, .075f), .01f);
    take(vest, M_WOOL);
    // sash
    {
      V3 qs = pelvisF.to(p) - V3(0, .07f, 0);
      float r = len(V3(qs.x / .172f, 0, qs.z / .122f));
      float sash = max((r - 1) * .12f, std::fabs(qs.y) - .045f);
      take(sash, M_SASH);
    }
    // arms
    for (int s = 0; s < 2; s++) {
      {
        V3 ab = el[s] - sh[s]; float tt = clamp01(dot(p - sh[s], ab) / dot(ab, ab));
        float fold = .0015f * std::sin(tt * 17.f + s * 2.f + std::sin(tt * 7.f) * 2.f);
        take(sdCone(p, sh[s], el[s], .062f, .054f) + fold, M_LINEN);
        V3 cd = wr[s] - norm(wr[s] - el[s]) * .03f - el[s]; float t2 = clamp01(dot(p - el[s], cd) / dot(cd, cd));
        take(sdCone(p, el[s], el[s] + cd, .054f, .062f) + .0015f * std::sin(t2 * 13.f + 1.f + s * 3.f), M_LINEN); // wide linen sleeve
      }
      // hand: fist around a grip
      V3 ax = norm(handTip[s] - wr[s]);
      V3 side = norm(cross(ax, chestF.u)); if (len(cross(ax, chestF.u)) < .2f) side = chestF.r;
      V3 c = wr[s] + ax * .045f;
      Frame hf = frameLook(c, ax, cross(side, ax));
      V3 hq = hf.to(p);
      float hand = sdBox(hq, V3(.036f, .022f, .045f), .018f);
      hand = smin(hand, sdCapsule(p, wr[s] - ax * .01f, wr[s] + ax * .02f, .028f), .02f);
      // thumb
      V3 tb = hf.from(V3(s ? -.03f : .03f, .02f, -.01f)), te = hf.from(V3(s ? -.02f : .02f, .028f, .04f));
      hand = smin(hand, sdCapsule(p, tb, te, .012f), .01f);
      take(hand, M_SKIN);
    }
    // legs
    for (int s = 0; s < 2; s++) {
      take(sdCone(p, hip[s], knee[s], .085f, .06f), M_TROUSER);
      take(sdCone(p, knee[s], ankle[s], .058f, .042f), M_TROUSER);
      take(sdCone(p, ankle[s] - V3(0, .03f, 0), toe[s], .045f, .038f), M_LEATHER);
    }
    // bow & arrow
    if (ps.bowMode) {
      float bow = 1e9;
      for (int i = 0; i < 8; i++) {
        float r0 = mixf(.018f, .009f, std::fabs(i - 3.5f) / 3.5f);
        bow = min(bow, sdCapsule(p, bowPts[i], bowPts[i + 1], r0));
      }
      take(bow, M_BOW);
      float str = min(sdCapsule(p, bowTipA, nock, .0022f), sdCapsule(p, nock, bowTipB, .0022f));
      take(str, M_STRING);
      if (hasArrow) {
        take(sdCapsule(p, arrowTail, arrowHead, .0045f), M_ARROW);
        V3 d = norm(arrowHead - arrowTail);
        take(sdCone(p, arrowHead - d * .01f, arrowHead + d * .045f, .009f, .001f), M_STEEL);
        // fletching: two thin vanes
        V3 n1 = norm(cross(d, V3(0, 1, 0)));
        V3 a = arrowTail + d * .03f, b = arrowTail + d * .14f;
        float fl = min(sdCapsule(p, a + n1 * .012f, b + n1 * .006f, .004f), sdCapsule(p, a - n1 * .012f, b - n1 * .006f, .004f));
        fl = min(fl, sdCapsule(p, a + V3(0, .012f, 0), b + V3(0, .006f, 0), .004f));
        take(fl, M_FLETCH);
      }
    }
    if (ps.apple) take(sdSphere(p - applePos, .045f) , M_GOLD);
    return best;
  }
};
