// Prâslea cel voinic şi merele de aur — the picture, sphere-traced on the GPU.
// out/gpu/layout.glsl (written by src/state.cpp) is prepended: it names the per-frame slots in F[]
// and the offsets of the tree, apples, trail and acceleration grid in the scene texture D.
precision highp float;
precision highp int;
precision highp sampler2D;
uniform vec4 F[NSLOT];
uniform sampler2D D;
uniform vec2 RES;        // render-target size in pixels (already multiplied by supersampling)
out vec4 outColor;

// ---------------------------------------------------------------------------- materials
const int M_NONE = 0, M_GROUND = 1, M_BARK = 2, M_LEAF = 3, M_GOLD = 4, M_SKIN = 5, M_LINEN = 6, M_SASH = 7, M_WOOL = 8,
          M_HAIR = 9, M_TROUSER = 10, M_LEATHER = 11, M_EYE = 12, M_LID = 13, M_STAKE = 14, M_STUMP = 15, M_CLAY = 16,
          M_FLAME = 17, M_PAPER = 18, M_ROCK = 19, M_ZMEU = 20, M_ZEYE = 21, M_ARROW = 22, M_FLETCH = 23, M_BLOOD = 24,
          M_BOW = 25, M_STRING = 26, M_PALACE = 27, M_LIP = 28, M_STEEL = 29, M_CLAW = 30;

// ---------------------------------------------------------------------------- state access
vec3 S3(int i) { return F[i].xyz; }
float SW(int i) { return F[i].w; }
vec4 T(int i) { return texelFetch(D, ivec2(i % TEXW, i / TEXW), 0); }
float IDX(int k) { vec4 v = T(O_IDX + k / 4); int r = k % 4; return r == 0 ? v.x : (r == 1 ? v.y : (r == 2 ? v.z : v.w)); }
float TIME_T() { return F[TIME].x; }

// ---------------------------------------------------------------------------- hashing and noise (matches src/core.h)
uint hash32(uint n) { n ^= n >> 16; n *= 0x7feb352du; n ^= n >> 15; n *= 0x846ca68bu; return n ^ (n >> 16); }
float rnd(uint n) { return float(hash32(n) >> 8) * (1.0 / 16777216.0); }
float h3(ivec3 c) { return rnd(uint(c.x) * 73856093u ^ uint(c.y) * 19349663u ^ uint(c.z) * 83492791u); }
float vnoise(vec3 p) {
  vec3 fl = floor(p); ivec3 i = ivec3(fl); vec3 u = p - fl; u = u * u * (3.0 - 2.0 * u);
  float a = h3(i), b = h3(i + ivec3(1, 0, 0)), c = h3(i + ivec3(0, 1, 0)), d = h3(i + ivec3(1, 1, 0));
  float e = h3(i + ivec3(0, 0, 1)), f = h3(i + ivec3(1, 0, 1)), g = h3(i + ivec3(0, 1, 1)), h = h3(i + ivec3(1, 1, 1));
  return mix(mix(mix(a, b, u.x), mix(c, d, u.x), u.y), mix(mix(e, f, u.x), mix(g, h, u.x), u.y), u.z);
}
float fbm(vec3 p, int oct) {
  float s = 0.0, a = 0.5;
  for (int i = 0; i < 4; i++) { if (i >= oct) break; s += a * vnoise(p); p = p * 2.03 + vec3(1.7, 9.2, 3.1); a *= 0.5; }
  return s;
}

// ---------------------------------------------------------------------------- primitives
float sdSphere(vec3 p, float r) { return length(p) - r; }
float sdCapsule(vec3 p, vec3 a, vec3 b, float r) { vec3 pa = p - a, ba = b - a; float h = clamp(dot(pa, ba) / max(dot(ba, ba), 1e-8), 0.0, 1.0); return length(pa - ba * h) - r; }
float sdCone(vec3 p, vec3 a, vec3 b, float ra, float rb) { vec3 pa = p - a, ba = b - a; float h = clamp(dot(pa, ba) / max(dot(ba, ba), 1e-8), 0.0, 1.0); return length(pa - ba * h) - mix(ra, rb, h); }
float sdEllipsoid(vec3 p, vec3 r) { float k0 = length(p / r), k1 = length(p / (r * r)); return k1 > 1e-9 ? k0 * (k0 - 1.0) / k1 : -min(r.x, min(r.y, r.z)); }
float sdBox(vec3 p, vec3 b, float r) { vec3 q = abs(p) - b + vec3(r); return length(max(q, 0.0)) + min(max(q.x, max(q.y, q.z)), 0.0) - r; }
float sdCylY(vec3 p, float r, float h) { vec2 d = vec2(length(p.xz) - r, abs(p.y) - h); return min(max(d.x, d.y), 0.0) + length(max(d, 0.0)); }
float smin(float a, float b, float k) { float h = clamp(0.5 + 0.5 * (b - a) / k, 0.0, 1.0); return mix(b, a, h) - k * h * (1.0 - h); }
float smax(float a, float b, float k) { return -smin(-a, -b, k); }
vec3 rotX(vec3 p, float a) { float c = cos(a), s = sin(a); return vec3(p.x, c * p.y - s * p.z, s * p.y + c * p.z); }
vec3 rotY(vec3 p, float a) { float c = cos(a), s = sin(a); return vec3(c * p.x + s * p.z, p.y, -s * p.x + c * p.z); }
vec3 rotZ(vec3 p, float a) { float c = cos(a), s = sin(a); return vec3(c * p.x - s * p.y, s * p.x + c * p.y, p.z); }
// world -> frame local (o, r, u, f in consecutive slots)
vec3 toFrame(int o, vec3 p) { vec3 d = p - S3(o); return vec3(dot(d, S3(o + 1)), dot(d, S3(o + 2)), dot(d, S3(o + 3))); }
vec3 fromFrame(int o, vec3 l) { return S3(o) + S3(o + 1) * l.x + S3(o + 2) * l.y + S3(o + 3) * l.z; }

float groundH(vec2 xz) { return 0.06 * sin(xz.x * 0.35 + 1.0) * cos(xz.y * 0.3) + 0.03 * sin(xz.x * 1.1 + xz.y * 0.7); }

// ---------------------------------------------------------------------------- Prâslea
float headSdf(vec3 q, out int m) {
  float open = SW(H_NECK), brow = F[H_FACE].y;
  float d = sdEllipsoid(q - vec3(0.0, 0.025, -0.01), vec3(0.088, 0.104, 0.102));
  d = smin(d, sdEllipsoid(q - vec3(0.0, -0.035, 0.025), vec3(0.072, 0.068, 0.078)), 0.03);
  d = smin(d, sdSphere(q - vec3(0.0, -0.083, 0.062), 0.03), 0.025);
  vec3 qa = vec3(abs(q.x), q.y, q.z);
  d = smin(d, sdSphere(qa - vec3(0.045, -0.005, 0.07), 0.022), 0.02);
  d = smin(d, sdCapsule(q, vec3(-0.042, 0.033, 0.083), vec3(0.042, 0.033, 0.083), 0.012), 0.02);
  d = smax(d, -sdSphere(qa - vec3(0.034, 0.013, 0.096), 0.02), 0.012);
  d = smin(d, sdCone(q, vec3(0.0, 0.025, 0.092), vec3(0.0, -0.022, 0.118), 0.009, 0.016), 0.012);
  d = smin(d, sdSphere(qa - vec3(0.011, -0.027, 0.108), 0.009), 0.006);
  d = smin(d, sdEllipsoid(qa - vec3(0.087, 0.0, -0.005), vec3(0.012, 0.028, 0.018)), 0.008);
  m = M_SKIN;
  float lip = sdEllipsoid(q - vec3(0.0, -0.052, 0.093), vec3(0.022, 0.009, 0.012));
  if (lip < d + 0.0015) { d = smin(d, lip, 0.004); m = M_LIP; }
  for (int s = 0; s < 2; s++) {
    vec3 c = vec3(s == 1 ? 0.034 : -0.034, 0.013, 0.082);
    vec3 e = q - c;
    float de = sdSphere(e, 0.0145);
    if (de < d) { d = de; m = M_EYE; }
    float th = mix(3.0, 1.05, clamp(open, 0.0, 1.25));
    float lid = max(sdSphere(e, 0.0168), -(e.y * sin(th) - e.z * cos(th)));
    float lowth = 2.35;
    float lidL = max(sdSphere(e, 0.0162), (e.y * sin(lowth) - e.z * cos(lowth)));
    lid = min(lid, lidL);
    if (lid < d) { d = smin(d, lid, 0.002); m = M_LID; }
    float bh = 0.036 + 0.006 * brow;
    float bw = sdCapsule(q, vec3(c.x * 0.55, bh + 0.002 + 0.003 * brow, 0.098), vec3(c.x * 1.45, bh - 0.004 - 0.004 * brow, 0.09), 0.0055);
    if (bw < d + 0.002) { d = min(d, bw); m = M_HAIR; }
  }
  float hair = sdEllipsoid(q - vec3(0.0, 0.03, -0.018), vec3(0.094, 0.1, 0.1));
  hair = max(hair, -(q.z - 0.02));
  hair = max(hair, -(q.y + 0.03));
  if (hair < d) { d = hair; m = M_HAIR; }
  vec3 hq = rotX(q - vec3(0.0, 0.055, -0.015), -0.16);
  float hh = clamp(hq.y / 0.15, 0.0, 1.0);
  float hat = sdCylY(hq - vec3(0.0, 0.07, 0.0), mix(0.103, 0.093, hh) - 0.02, 0.07) - 0.02;
  hat = smax(hat, -hq.y, 0.01);
  hat -= 0.006 * fbm(hq * 80.0, 2);
  if (hat < d) { d = hat; m = M_WOOL; }
  return d;
}

float heroSdf(vec3 p, out int m) {
  m = M_NONE;
  float db = length(p - S3(H_BOUND)) - SW(H_BOUND);
  if (db > 0.7) return db;
  float best = 1e9;
  vec3 hc = S3(H_HEADC);
  { vec3 q = toFrame(H_HD_O, p); if (length(q) < 0.4) { int hm; float d = headSdf(q, hm); if (d < best) { best = d; m = hm; } } else if (length(q) - 0.3 < best) { best = length(q) - 0.3; m = M_SKIN; } }
  { float d = sdCone(p, S3(H_NECK) - S3(H_CH_U) * 0.03, hc - S3(H_HD_U) * 0.06, 0.05, 0.044); if (d < best) { best = d; m = M_SKIN; } }
  vec3 qc = toFrame(H_CH_O, p), qp = toFrame(H_PEL_O, p);
  float chest = sdEllipsoid(qc - vec3(0.0, -0.11, 0.0), vec3(0.18, 0.19, 0.115));
  float belly = sdEllipsoid(p - (S3(H_CH_O) * 0.45 + S3(H_PEL_O) * 0.55), vec3(0.155, 0.16, 0.105));
  float pelv = sdEllipsoid(qp - vec3(0.0, -0.03, 0.0), vec3(0.17, 0.12, 0.115));
  float shirt = smin(smin(chest, belly, 0.08), pelv, 0.06);
  for (int s = 0; s < 2; s++) shirt = smin(shirt, sdSphere(p - S3(H_SH + s), 0.062), 0.05);
  for (int s = 0; s < 2; s++) {
    vec3 km = mix(S3(H_HIP + s), S3(H_KNEE + s), 0.55);
    shirt = smin(shirt, sdCone(p, S3(H_HIP + s) + S3(H_PEL_U) * 0.04, km, 0.105, 0.095), 0.06);
  }
  if (shirt < best) { best = shirt; m = M_LINEN; }
  // sheepskin vest, open in front
  float vest = sdEllipsoid(qc - vec3(0.0, -0.12, 0.0), vec3(0.19, 0.2, 0.125));
  vest = smin(vest, sdEllipsoid(p - (S3(H_CH_O) * 0.5 + S3(H_PEL_O) * 0.5), vec3(0.163, 0.14, 0.113)), 0.05);
  vest = max(vest, -(qc.y + 0.36));
  vest = smax(vest, -(0.05 - abs(qc.x)), 0.01);
  vest = max(vest, -(-qc.z + 0.02));
  float vestBack = max(sdEllipsoid(qc - vec3(0.0, -0.12, 0.0), vec3(0.19, 0.2, 0.125)), qc.z + 0.02);
  vestBack = max(vestBack, -(qc.y + 0.36));
  vest = min(vest, vestBack);
  vest = max(vest, qc.y - 0.02);
  for (int s = 0; s < 2; s++) vest = smax(vest, -sdSphere(p - S3(H_SH + s) + S3(H_CH_U) * 0.02, 0.075), 0.01);
  if (vest < best) { best = vest; m = M_WOOL; }
  { vec3 qs = qp - vec3(0.0, 0.07, 0.0); float r = length(vec2(qs.x / 0.172, qs.z / 0.122)); float sash = max((r - 1.0) * 0.12, abs(qs.y) - 0.045); if (sash < best) { best = sash; m = M_SASH; } }
  for (int s = 0; s < 2; s++) {
    vec3 sh = S3(H_SH + s), el = S3(H_EL + s), wr = S3(H_WR + s), tip = S3(H_TIP + s);
    vec3 ab = el - sh; float tt = clamp(dot(p - sh, ab) / dot(ab, ab), 0.0, 1.0);
    float a1 = sdCone(p, sh, el, 0.062, 0.054) + 0.0015 * sin(tt * 17.0 + float(s) * 2.0 + sin(tt * 7.0) * 2.0);
    vec3 cd = wr - normalize(wr - el) * 0.03 - el; float t2 = clamp(dot(p - el, cd) / dot(cd, cd), 0.0, 1.0);
    float a2 = sdCone(p, el, el + cd, 0.054, 0.062) + 0.0015 * sin(t2 * 13.0 + 1.0 + float(s) * 3.0);
    float arm = min(a1, a2);
    if (arm < best) { best = arm; m = M_LINEN; }
    vec3 ax = normalize(tip - wr);
    vec3 cu = cross(ax, S3(H_CH_U));
    vec3 side = length(cu) < 0.2 ? S3(H_CH_R) : normalize(cu);
    vec3 c = wr + ax * 0.045;
    vec3 hu = normalize(cross(ax, side)); vec3 hr = normalize(cross(hu, ax));
    vec3 dq = p - c; vec3 hq = vec3(dot(dq, hr), dot(dq, hu), dot(dq, ax));
    float hand = sdBox(hq, vec3(0.036, 0.022, 0.045), 0.018);
    hand = smin(hand, sdCapsule(p, wr - ax * 0.01, wr + ax * 0.02, 0.028), 0.02);
    float sg = s == 1 ? -1.0 : 1.0;
    vec3 tb = c + hr * (0.03 * sg) + hu * 0.02 - ax * 0.01, te = c + hr * (0.02 * sg) + hu * 0.028 + ax * 0.04;
    hand = smin(hand, sdCapsule(p, tb, te, 0.012), 0.01);
    if (hand < best) { best = hand; m = M_SKIN; }
    float l1 = sdCone(p, S3(H_HIP + s), S3(H_KNEE + s), 0.085, 0.06);
    float l2 = sdCone(p, S3(H_KNEE + s), S3(H_ANKLE + s), 0.058, 0.042);
    if (min(l1, l2) < best) { best = min(l1, l2); m = M_TROUSER; }
    float ft = sdCone(p, S3(H_ANKLE + s) - vec3(0.0, 0.03, 0.0), S3(H_TOE + s), 0.045, 0.038);
    if (ft < best) { best = ft; m = M_LEATHER; }
  }
  float bowMode = F[H_FACE].z;
  if (bowMode > 0.5) {
    float bow = 1e9;
    for (int i = 0; i < 8; i++) { float r0 = mix(0.018, 0.009, abs(float(i) - 3.5) / 3.5); bow = min(bow, sdCapsule(p, S3(H_BOW + i), S3(H_BOW + i + 1), r0)); }
    if (bow < best) { best = bow; m = M_BOW; }
    float str = min(sdCapsule(p, S3(H_BOW), S3(H_NOCK), 0.0022), sdCapsule(p, S3(H_NOCK), S3(H_BOW + 8), 0.0022));
    if (str < best) { best = str; m = M_STRING; }
    if (F[H_FACE].w > 0.5) {
      vec3 at = S3(H_ATAIL), ah = S3(H_AHEAD); vec3 dd = normalize(ah - at);
      float sh = sdCapsule(p, at, ah, 0.0045); if (sh < best) { best = sh; m = M_ARROW; }
      float hd = sdCone(p, ah - dd * 0.01, ah + dd * 0.045, 0.009, 0.001); if (hd < best) { best = hd; m = M_STEEL; }
      vec3 n1 = normalize(cross(dd, vec3(0.0, 1.0, 0.0)));
      vec3 a = at + dd * 0.03, b = at + dd * 0.14;
      float fl = min(min(sdCapsule(p, a + n1 * 0.012, b + n1 * 0.006, 0.004), sdCapsule(p, a - n1 * 0.012, b - n1 * 0.006, 0.004)), sdCapsule(p, a + vec3(0.0, 0.012, 0.0), b + vec3(0.0, 0.006, 0.0), 0.004));
      if (fl < best) { best = fl; m = M_FLETCH; }
    }
  }
  if (SW(H_APPLE) > 0.5) { float a = sdSphere(p - S3(H_APPLE), 0.045); if (a < best) { best = a; m = M_GOLD; } }
  return best;
}

// ---------------------------------------------------------------------------- the zmeu
float zmeuSdf(vec3 pw, out int m) {
  m = M_ZMEU;
  float S = F[Z_PARAM].x;
  vec3 p = rotY(pw - S3(Z_BASE), -SW(Z_BASE)) / S;
  float db = length(p - S3(Z_BOUND)) - SW(Z_BOUND);
  if (db > 0.8) return db * S;
  vec3 hip = S3(Z_HIP), chest = S3(Z_CHEST), head = S3(Z_HEAD), sh = S3(Z_SH), el = S3(Z_EL), wr = S3(Z_WR);
  // gaunt: narrow hips, a long ribbed trunk, shoulders hunched forward
  float d = sdEllipsoid(p - hip, vec3(0.45, 0.6, 0.42));
  d = smin(d, sdCone(p, hip, chest, 0.42, 0.62), 0.3);
  float ribs = 0.025 * sin((p.y - hip.y) * 22.0) * smoothstep(0.2, 0.8, (p.y - hip.y) / max(chest.y - hip.y, 0.1)) * smoothstep(0.0, -0.3, p.x - chest.x + 0.1);
  d += ribs;
  d = smin(d, sdCone(p, chest, head - normalize(head - chest) * 0.25, 0.5, 0.2), 0.2);
  vec3 hq = p - head;
  float hd = sdEllipsoid(hq, vec3(0.3, 0.42, 0.32));
  hd = smin(hd, sdEllipsoid(hq - vec3(-0.22, -0.26, 0.0), vec3(0.26, 0.2, 0.22)), 0.12);   // long jaw
  hd = smin(hd, sdCapsule(hq, vec3(-0.27, 0.12, -0.2), vec3(-0.27, 0.12, 0.2), 0.07), 0.07); // brow
  hd = smax(hd, -sdEllipsoid(hq - vec3(-0.33, -0.3, 0.0), vec3(0.12, 0.03, 0.15)), 0.02);   // a slit of a mouth
  d = smin(d, hd, 0.1);
  for (int s = 0; s < 2; s++) {
    float sg = s == 1 ? 1.0 : -1.0;
    vec3 k = hip + vec3(-0.2, -0.9, 0.3 * sg);
    d = smin(d, sdCone(p, hip + vec3(0.0, -0.2, 0.25 * sg), k, 0.28, 0.18), 0.1);
    d = min(d, sdCone(p, k, vec3(0.0, 0.1, 0.35 * sg), 0.18, 0.13));
  }
  d = smin(d, sdCone(p, sh, el, 0.2, 0.13), 0.12);
  d = smin(d, sdCone(p, el, wr, 0.13, 0.08), 0.06);
  d = smin(d, sdEllipsoid(p - (wr + normalize(wr - el) * 0.07), vec3(0.11)), 0.05);
  vec3 sh2 = chest + vec3(0.1, -0.15, -0.6);
  d = smin(d, sdCone(p, sh2, sh2 + vec3(-0.35, -1.5, -0.2), 0.19, 0.12), 0.1);
  d = min(d, sdCone(p, sh2 + vec3(-0.35, -1.5, -0.2), sh2 + vec3(-0.6, -2.8, -0.1), 0.12, 0.07));
  float mane = smoothstep(hip.y + 0.9, chest.y + 0.3, p.y) * smoothstep(-0.2, 0.3, p.x);
  d -= 0.035 * vnoise(p * 7.0) + 0.02 * vnoise(p * 19.0) + mane * 0.16 * fbm(vec3(p.x * 3.0, p.y * 9.0, p.z * 3.0), 3);
  for (int i = 0; i < 4; i++) {
    vec3 f0 = S3(Z_FING + i * 3), f1 = S3(Z_FING + i * 3 + 1), f2 = S3(Z_FING + i * 3 + 2);
    float fg = sdCone(p, f0, f1, 0.05, 0.04);
    if (fg < d) d = smin(d, fg, 0.02);
    float cl = sdCone(p, f1, f2, 0.04, 0.004);
    if (cl < d) { d = cl; m = M_CLAW; }
  }
  for (int s = 0; s < 2; s++) {
    float hn = min(sdCone(p, S3(Z_HORN + s * 3), S3(Z_HORN + s * 3 + 1), 0.08, 0.05), sdCone(p, S3(Z_HORN + s * 3 + 1), S3(Z_HORN + s * 3 + 2), 0.05, 0.006));
    if (hn < d) { d = hn; m = M_CLAW; }
  }
  for (int s = 0; s < 2; s++) {
    float e = sdSphere(p - (head + vec3(-0.28, 0.05, s == 1 ? 0.12 : -0.12)), 0.05);
    if (e < d) { d = e; m = M_ZEYE; }
  }
  return d * S;
}

// ---------------------------------------------------------------------------- the tree
vec3 sway(vec3 p) {
  float t = TIME_T(), wind = F[WIND].x, shake = F[WIND].y;
  float k = clamp((p.y - 1.4) / 3.5, 0.0, 1.0);
  vec3 off = vec3(sin(t * 1.3 + p.x * 0.7) * 0.03 + sin(t * 2.9 + p.z) * 0.012, 0.0, cos(t * 1.1 + p.z * 0.6) * 0.03) * (wind * k);
  if (shake > 0.0) {
    vec3 sa = S3(SHAKE_AT);
    float w = exp(-dot(p - sa, p - sa) / 1.4);
    off += vec3(sin(t * 31.0), sin(t * 23.0 + 1.0) * 0.5, cos(t * 27.0)) * (shake * 0.12 * w);
  }
  return off;
}
float treeSdf(vec3 p, out int m) {
  m = M_LEAF;
  float db = length(p - TREE_C) - TREE_R;
  if (db > 1.2) return db;
  vec3 q = p - sway(p);
  m = M_BARK;
  float d = max(length(q.xz) - 0.45 + q.y * 1.2, -q.y - 0.05);
  ivec3 ci = ivec3(floor((q - G0) / CELL));
  if (any(lessThan(ci, ivec3(0))) || ci.x >= GX || ci.y >= GY || ci.z >= GZ) { m = M_LEAF; return min(d, max(db, 0.3)); }
  int cell = (ci.z * GY + ci.y) * GX + ci.x;
  vec4 h0 = T(O_CELL + cell * 2), h1 = T(O_CELL + cell * 2 + 1);
  int ob = int(h0.x), nb = int(h0.y), oc = int(h0.z), nc = int(h0.w), oa = int(h1.x), na = int(h1.y);
  for (int k = 0; k < nb; k++) { int bi = int(IDX(ob + k)); vec4 a = T(O_BR + bi * 2), b = T(O_BR + bi * 2 + 1); d = smin(d, sdCone(q, a.xyz, b.xyz, a.w, b.w), 0.04); }
  if (d < 0.05) d += 0.008 * (vnoise(vec3(q.x * 30.0, q.y * 6.0, q.z * 30.0)) - 0.5);
  float dl = 1e9;
  for (int k = 0; k < nc; k++) { vec4 c = T(O_CL + int(IDX(oc + k))); dl = smin(dl, length(q - c.xyz) - c.w, 0.12); }
  if (dl < 0.3) dl += 0.14 * (fbm(q * 5.0, 3) - 0.45) + 0.045 * (vnoise(q * 18.0) - 0.5);
  if (dl < d) { d = dl; m = M_LEAF; }
  int grabbed = int(F[WIND].z), fallen = int(F[WIND].w);
  for (int k = 0; k < na; k++) {
    int i = int(IDX(oa + k));
    if (i == grabbed || i == fallen) continue;
    vec4 a = T(O_AP + i * 2); vec3 stem = T(O_AP + i * 2 + 1).xyz;
    vec3 qa = q - a.xyz;
    float s = sdSphere(vec3(qa.x, qa.y * 1.08, qa.z), a.w);
    if (s - 0.05 > d) continue;
    s = smax(s, -sdSphere(qa - vec3(0.0, a.w * 1.08, 0.0), a.w * 0.32), 0.02);
    if (s < d) { d = s; m = M_GOLD; }
    float st = sdCapsule(q, a.xyz + vec3(0.0, a.w * 0.7, 0.0), stem, 0.006);
    if (st < d) { d = st; m = M_BARK; }
  }
  return min(d, MARGIN);
}

// ---------------------------------------------------------------------------- the world
float arrowSdf(vec3 p, int ti, out int m) {
  m = M_NONE;
  if (SW(ti) < 0.5) return 1e9;
  vec3 at = S3(ti), ah = S3(ti + 1);
  float bd = length(p - (at + ah) * 0.5) - 0.5;
  if (bd > 0.3) return bd;
  vec3 dd = normalize(ah - at);
  float d = sdCapsule(p, at, ah, 0.0045); m = M_ARROW;
  vec3 n1 = normalize(cross(dd, vec3(0.0, 1.0, 0.0)));
  vec3 a = at + dd * 0.03, b = at + dd * 0.14;
  float fl = min(min(sdCapsule(p, a + n1 * 0.013, b + n1 * 0.006, 0.004), sdCapsule(p, a - n1 * 0.013, b - n1 * 0.006, 0.004)), sdCapsule(p, a + vec3(0.0, 0.013, 0.0), b + vec3(0.0, 0.006, 0.0), 0.004));
  if (fl < d) { d = fl; m = M_FLETCH; }
  return d;
}

float pitRadius(vec3 p) {
  vec3 pc = S3(PIT);
  float ang = atan(p.z - pc.z, p.x - pc.x);
  return SW(PIT) * (1.0 + 0.16 * (vnoise(vec3(cos(ang) * 2.0, sin(ang) * 2.0, 0.5)) - 0.5) + 0.05 * sin(ang * 5.0));
}

float sdf(vec3 p, out int m) {
  // ground, torn open by the abyss
  float d = p.y - groundH(p.xz); m = M_GROUND;
  vec3 pc = S3(PIT);
  float pr = length(p.xz - pc.xz);
  if (pr < SW(PIT) * 2.5) {
    float r = pitRadius(p);
    float well = r + 0.25 * min(p.y, 0.0) * -0.15 - pr;   // walls narrow very slowly as they fall
    d = smax(d, well, 0.15);
    // broken stones on the lip
    float rim = abs(pr - r * 1.04) - 0.18 + 0.12 * vnoise(vec3(p.x * 3.0, p.y * 3.0, p.z * 3.0));
    rim = max(rim, abs(p.y - groundH(p.xz) - 0.02) - 0.08 - 0.06 * vnoise(p * 5.0));
    if (rim < d) { d = smin(d, rim, 0.05); if (rim < d + 0.01) m = M_ROCK; }
  }
  int mm;
  float dt = treeSdf(p, mm); if (dt < d) { d = dt; m = mm; }
  if (SW(STUMP) > 0.5) {
    vec3 sp = p - S3(STUMP);
    float s = sdCylY(sp - vec3(0.0, 0.2, 0.0), 0.2, 0.22) - 0.01 + 0.006 * vnoise(vec3(sp.x * 40.0, sp.y * 4.0, sp.z * 40.0));
    if (s < d) { d = s; m = M_STUMP; }
    float tf = SW(STAKE_F), tb = SW(STAKE_B);
    float st = min(sdCylY(p - (S3(STAKE_F) + vec3(0.0, tf * 0.5, 0.0)), 0.028, tf * 0.5), sdCylY(p - (S3(STAKE_B) + vec3(0.0, tb * 0.5, 0.0)), 0.028, tb * 0.5)) - 0.004;
    if (st < d) { d = st; m = M_STAKE; }
    vec3 lp = p - S3(LAMP_BASE);
    float l = sdEllipsoid(lp - vec3(0.0, 0.04, 0.0), vec3(0.07, 0.045, 0.07));
    l = smax(l, -sdEllipsoid(lp - vec3(0.0, 0.08, 0.0), vec3(0.055, 0.035, 0.055)), 0.01);
    l = smin(l, sdCapsule(lp, vec3(0.05, 0.06, 0.0), vec3(0.1, 0.075, 0.0), 0.018), 0.02);
    if (l < d) { d = l; m = M_CLAY; }
    float lv = SW(LAMP_BASE);
    if (lv > 0.02) { float fl = sdEllipsoid(lp - vec3(0.1, 0.1 + 0.01 * sin(TIME_T() * 9.0), 0.0), vec3(0.012, 0.028 * lv, 0.012)); if (fl < d) { d = fl; m = M_FLAME; } }
    vec3 bp = rotY(p - S3(BOOK), 0.5);
    float bk = min(sdBox(rotZ(bp - vec3(0.07, 0.02, 0.0), -0.25), vec3(0.075, 0.006, 0.1), 0.003), sdBox(rotZ(bp + vec3(0.07, -0.02, 0.0), 0.25), vec3(0.075, 0.006, 0.1), 0.003));
    if (bk < d) { d = bk; m = M_PAPER; }
  }
  if (SW(BOOK) > 0.5) { float h = heroSdf(p, mm); if (h < d) { d = h; m = mm; } }
  if (F[Z_PARAM].y > 0.5) { float z = zmeuSdf(p, mm); if (z < d) { d = z; m = mm; } }
  for (int i = 0; i < 3; i++) { int ti = i == 0 ? A0_TAIL : (i == 1 ? A1_TAIL : A2_TAIL); float a = arrowSdf(p, ti, mm); if (a < d) { d = a; m = mm; } }
  if (SW(SHAKE_AT) > 0.5) { float s = sdSphere(p - S3(FALLING), 0.065); if (s < d) { d = s; m = M_GOLD; } }
  int nd = int(SW(FALLING));
  if (nd > 0 && p.y < 0.3) {
    for (int i = 0; i < N_DR; i++) {
      if (i >= nd) break;
      vec4 b = T(O_DR + i);
      vec3 q = p - b.xyz;
      if (abs(q.x) > 0.2 || abs(q.z) > 0.2) continue;
      float s = sdEllipsoid(q, vec3(b.w, b.w * 0.25, b.w * 0.8));
      if (s < d) { d = s; m = M_BLOOD; }
    }
  }
  // the palace, far off on its rise; almost every window dark
  {
    vec3 q = p - vec3(-52.0, 0.0, 44.0);
    if (length(q) - 14.0 < d) {
      float pal = sdBox(q - vec3(0.0, 3.0, 0.0), vec3(7.0, 3.0, 2.5), 0.0);
      pal = min(pal, sdBox(q - vec3(0.0, 7.0, 0.0), vec3(3.0, 1.5, 1.8), 0.0));
      for (int i = -1; i <= 1; i += 2) {
        float fi = float(i);
        pal = min(pal, sdCylY(q - vec3(fi * 8.0, 5.0, 0.0), 1.6, 5.0));
        pal = min(pal, max(length(vec2(q.x - fi * 8.0, q.z)) - (1.9 - (q.y - 10.0) * 0.55), max(10.0 - q.y, q.y - 13.5)));
      }
      pal = min(pal, max(sdSphere(q - vec3(0.0, 8.4, 0.0), 2.2), 8.4 - q.y));
      if (pal < d) { d = pal; m = M_PALACE; }
    }
  }
  // poplars like sentries
  {
    const vec2 P[10] = vec2[10](vec2(-14, -10), vec2(-11, -13), vec2(9, -14), vec2(13, -9), vec2(-16, 6), vec2(-12, 14), vec2(15, 12), vec2(18, 4), vec2(-4, -17), vec2(4, 18));
    for (int i = 0; i < 10; i++) {
      vec3 q = p - vec3(P[i].x, 0.0, P[i].y);
      if (length(q.xz) - 2.5 > d) continue;
      float tr = sdEllipsoid(q - vec3(0.0, 5.5, 0.0), vec3(1.3, 5.5, 1.3)) + 0.12 * vnoise(q * 2.5);
      if (tr < d) { d = tr; m = M_LEAF; }
    }
  }
  return d;
}
float sdf(vec3 p) { int m; return sdf(p, m); }

// ---------------------------------------------------------------------------- tracing
float march(vec3 ro, vec3 rd, float tmax, out int m) {
  float t = 0.02;
  for (int i = 0; i < 240; i++) {
    float d = sdf(ro + rd * t, m);
    if (d < 0.0006 * t + 0.0004) return t;
    t += max(d * 0.85, 0.0004 * t);
    if (t > tmax) break;
  }
  if (t < tmax) { float d = sdf(ro + rd * t, m); if (d < 0.02 * t) return t; }
  m = M_NONE; return 1e9;
}
vec3 normalAt(vec3 p, float t) {
  float e = 0.0008 + 0.0004 * t;
  vec3 k1 = vec3(1, -1, -1), k2 = vec3(-1, -1, 1), k3 = vec3(-1, 1, -1), k4 = vec3(1, 1, 1);
  return normalize(k1 * sdf(p + k1 * e) + k2 * sdf(p + k2 * e) + k3 * sdf(p + k3 * e) + k4 * sdf(p + k4 * e));
}
float softShadow(vec3 ro, vec3 rd, float tmax, float k) {
  float res = 1.0, ph = 1e10;
  float t = 0.05 + 0.03 * rnd(uint(int(ro.x * 997.0) * 7919 + int(ro.y * 991.0) * 104729 + int(ro.z * 983.0)));
  for (int i = 0; i < 64; i++) {
    if (t >= tmax) break;
    float h = sdf(ro + rd * t);
    if (h < 0.0002) return 0.0;
    float y = h * h / (2.0 * ph), d = sqrt(max(h * h - y * y, 0.0));
    if (h < 0.32) res = min(res, k * d / max(0.0001, t - y));
    ph = h;
    t += clamp(h, 0.015, 0.6);
  }
  res = clamp(res, 0.0, 1.0);
  return res * res * (3.0 - 2.0 * res);
}
float ao(vec3 p, vec3 n) {
  float o = 0.0, s = 1.0;
  for (int i = 1; i <= 4; i++) { float h = 0.03 + 0.09 * float(i); o += (h - sdf(p + n * h)) * s; s *= 0.6; }
  return clamp(1.0 - 1.6 * o, 0.0, 1.0);
}

// ---------------------------------------------------------------------------- sky and air
vec3 skyCol(vec3 d, bool objects) {
  float dawn = F[TIME].y, t = TIME_T();
  vec3 sunDir = S3(SUN), moonDir = S3(MOON);
  float y = max(d.y, -0.05);
  // a bruised night; a grey, sickly dawn
  vec3 zenN = vec3(0.003, 0.006, 0.012), horN = vec3(0.022, 0.034, 0.045);
  vec3 zenD = vec3(0.07, 0.085, 0.1), horD = vec3(0.3, 0.3, 0.27);
  float east = clamp(dot(normalize(vec3(d.x, 0.0, d.z)), normalize(vec3(sunDir.x, 0.0, sunDir.z))) * 0.5 + 0.5, 0.0, 1.0);
  east = east * east * east;
  float e = smoothstep(0.0, 1.0, dawn);
  vec3 zen = mix(zenN, zenD, e);
  vec3 hor = mix(horN, horD, e) + vec3(0.55, 0.4, 0.22) * (east * smoothstep(0.3, 1.0, dawn) * 0.8);
  float k = pow(1.0 - clamp(y, 0.0, 1.0), 4.0);
  vec3 c = mix(zen, hor, k);
  if (objects && dawn < 0.6 && d.y > 0.0) {
    vec3 q = d * 380.0; ivec3 iq = ivec3(floor(q));
    float h = h3(iq);
    if (h > 0.998) {
      float dd = length(q - (vec3(iq) + 0.5));
      float tw = 0.7 + 0.3 * sin(t * 3.0 + h * 900.0);
      c += vec3(0.8, 0.85, 1.0) * (smoothstep(0.45, 0.0, dd) * (h - 0.998) * 700.0 * tw * (1.0 - dawn / 0.6) * clamp(d.y * 6.0, 0.0, 1.0));
    }
  }
  float md = dot(d, moonDir);
  float moonFade = 1.0 - smoothstep(0.4, 1.0, dawn) * 0.85;
  if (objects && md > 0.9995) { float crater = 0.8 + 0.2 * vnoise(d * 3000.0); c += vec3(1.5, 1.6, 1.55) * (crater * moonFade * smoothstep(0.9995, 0.99965, md)); }
  c += vec3(0.2, 0.27, 0.32) * (pow(max(md, 0.0), 600.0) * 0.5 * moonFade) + vec3(0.04, 0.06, 0.07) * (pow(max(md, 0.0), 30.0) * moonFade);
  if (dawn > 0.5) {
    float sd = dot(d, sunDir), up = smoothstep(0.5, 1.0, dawn);
    if (objects) c += vec3(1.6, 1.3, 0.9) * (pow(max(sd, 0.0), 2500.0) * 3.0 * up);   // a pale disc behind the overcast
    c += vec3(0.5, 0.42, 0.3) * (pow(max(sd, 0.0), 14.0) * 0.5 * up);
  }
  float az = atan(d.z, d.x);
  float hh = 0.018 + 0.028 * fbm(vec3(az * 3.0, 0.0, 0.0), 3) + 0.01 * sin(az * 2.0);
  if (d.y < hh && d.y > -0.2) c = mix(c, mix(hor, zen, 0.2) * 0.5, smoothstep(hh, hh - 0.004, d.y));
  return c;
}
vec3 fogCol(vec3 rd) { return skyCol(normalize(vec3(rd.x, 0.04, rd.z)), false) * 0.9; }

// ---------------------------------------------------------------------------- materials
vec3 albedo(int m, vec3 p) {
  if (m == M_GROUND) {
    float g = fbm(vec3(p.x * 1.3, 0.0, p.z * 1.3), 3), g2 = vnoise(vec3(p.x * 9.0, 0.0, p.z * 9.0));
    vec3 a = mix(vec3(0.03, 0.045, 0.025), vec3(0.06, 0.075, 0.04), g);
    return mix(a, vec3(0.08, 0.08, 0.05), g2 * 0.35);
  }
  if (m == M_BARK) return vec3(0.05, 0.04, 0.035) * (0.7 + 0.6 * vnoise(vec3(p.x * 20.0, p.y * 3.0, p.z * 20.0)));
  if (m == M_LEAF) { float v = vnoise(p * 9.0), w = vnoise(p * 2.3); return mix(vec3(0.03, 0.06, 0.03), vec3(0.08, 0.12, 0.06), v) * (0.75 + 0.5 * w); }
  if (m == M_SKIN) return vec3(0.40, 0.31, 0.27);
  if (m == M_LIP) return vec3(0.42, 0.24, 0.23);
  if (m == M_LID) return vec3(0.5, 0.35, 0.29);
  if (m == M_LINEN) {
    vec3 base = vec3(0.40, 0.395, 0.37) * (0.95 + 0.05 * vnoise(p * 120.0));
    for (int s = 0; s < 2; s++) {
      vec3 sh = S3(H_SH + s), el = S3(H_EL + s), wr = S3(H_WR + s);
      vec3 ab = el - sh; float tt = dot(p - sh, ab) / dot(ab, ab);
      vec3 cd = wr - el; float t2 = dot(p - el, cd) / dot(cd, cd);
      bool band = (tt > 0.12 && tt < 0.42 && length(p - (sh + ab * tt)) < 0.09) || (t2 > 0.78 && t2 < 0.9 && length(p - (el + cd * t2)) < 0.09);
      if (band) {
        float k = sin(tt * 90.0) * sin(atan(p.y - sh.y, p.x - sh.x) * 12.0);
        return k > 0.2 ? vec3(0.4, 0.03, 0.03) : (k < -0.4 ? vec3(0.03, 0.025, 0.02) : vec3(0.45, 0.35, 0.12));
      }
    }
    return base;
  }
  if (m == M_SASH) return sin(p.y * 260.0) > 0.6 ? vec3(0.5, 0.38, 0.1) : vec3(0.4, 0.03, 0.03);
  if (m == M_WOOL) return vec3(0.022, 0.02, 0.018);
  if (m == M_HAIR) return vec3(0.03, 0.02, 0.013);
  if (m == M_TROUSER) {
    for (int s = 0; s < 2; s++) {
      vec3 kn = S3(H_KNEE + s), an = S3(H_ANKLE + s); vec3 kd = an - kn; float tt = dot(p - kn, kd) / dot(kd, kd);
      if (tt > 0.25 && tt < 1.05 && length(p - (kn + kd * tt)) < 0.08) {
        float ang = atan(p.z - kn.z, p.x - kn.x);
        return sin(tt * 38.0 + ang) > 0.55 ? vec3(0.05, 0.035, 0.025) : vec3(0.30, 0.29, 0.26);
      }
    }
    return vec3(0.34, 0.33, 0.30);
  }
  if (m == M_LEATHER) return vec3(0.18, 0.11, 0.07);
  if (m == M_EYE) return vec3(0.66, 0.65, 0.62);
  if (m == M_STAKE) return vec3(0.24, 0.18, 0.12) * (0.8 + 0.4 * vnoise(vec3(p.x * 60.0, p.y * 4.0, p.z * 60.0)));
  if (m == M_STUMP) return vec3(0.18, 0.13, 0.09) * (0.8 + 0.4 * vnoise(vec3(p.x * 50.0, p.y * 3.0, p.z * 50.0)));
  if (m == M_CLAY) return vec3(0.36, 0.2, 0.12);
  if (m == M_PAPER) return vec3(0.62, 0.58, 0.47);
  if (m == M_ROCK) return vec3(0.09, 0.085, 0.08) * (0.6 + 0.8 * vnoise(p * 6.0));
  if (m == M_ZMEU) return vec3(0.016, 0.017, 0.015) * (0.6 + 0.8 * vnoise(p * 9.0));
  if (m == M_CLAW) return vec3(0.09, 0.08, 0.065);
  if (m == M_ARROW) return vec3(0.5, 0.38, 0.24);
  if (m == M_FLETCH) return vec3(0.12, 0.11, 0.1);
  if (m == M_BLOOD) return vec3(0.05, 0.003, 0.004);
  if (m == M_BOW) return vec3(0.26, 0.14, 0.07);
  if (m == M_STRING) return vec3(0.6, 0.56, 0.48);
  if (m == M_PALACE) return vec3(0.03, 0.03, 0.035);
  if (m == M_STEEL) return vec3(0.4, 0.4, 0.42);
  return vec3(0.5);
}

// reflections in the gold: one bounce, lit by moon, sun and lamp without shadows (GLSL has no recursion)
vec3 traceSimple(vec3 ro, vec3 rd) {
  int m; float t = march(ro, rd, 40.0, m);
  if (m == M_NONE) return skyCol(rd, true);
  vec3 p = ro + rd * t, n = normalAt(p, t), a = albedo(m, p);
  if (m == M_FLAME) return vec3(1.9, 0.95, 0.38) * 2.0 * SW(LAMP);
  if (m == M_ZEYE) return vec3(6.0, 1.3, 0.2) * F[Z_PARAM].z;
  float dawn = F[TIME].y;
  vec3 c = a * mix(vec3(0.008, 0.013, 0.02), vec3(0.11, 0.12, 0.13), dawn);
  c += a * vec3(0.26, 0.36, 0.42) * (SW(MOON) * max(dot(n, S3(MOON)), 0.0));
  c += a * vec3(1.5, 1.25, 0.95) * (SW(SUN) * max(dot(n, S3(SUN)), 0.0));
  if (SW(LAMP) > 0.01) { vec3 lp = S3(LAMP) - p; float dl = length(lp); c += a * vec3(1.9, 0.95, 0.38) * (SW(LAMP) * max(dot(n, lp / dl), 0.0) / (dl * dl + 0.03) * 0.3); }
  float f = 1.0 - exp(-t * 0.02);
  return mix(c, fogCol(rd), f);
}

vec3 shade(vec3 ro, vec3 rd, float t, int m, bool primary) {
  vec3 p = ro + rd * t;
  vec3 n = normalAt(p, t);
  float tm = TIME_T(), dawn = F[TIME].y;
  vec3 lampCol = vec3(1.9, 0.95, 0.38);
  float lamp = SW(LAMP);
  if (m == M_FLAME) return lampCol * (2.5 * max(lamp, 0.2));
  if (m == M_ZEYE) return vec3(7.0, 1.1, 0.12) * F[Z_PARAM].z + vec3(0.01, 0.0, 0.0);
  vec3 a = albedo(m, p);
  bool eye = false;
  if (m == M_EYE) {
    vec3 q = toFrame(H_HD_O, p);
    vec3 c = vec3(q.x > 0.0 ? 0.034 : -0.034, 0.013, 0.082);
    vec3 e = normalize(q - c);
    vec3 g = normalize(vec3(sin(SW(H_HEADC)), sin(F[H_FACE].x), 1.0));
    float k = dot(e, g);
    if (k > 0.86) a = vec3(0.1, 0.06, 0.03);
    if (k > 0.955) a = vec3(0.01, 0.008, 0.006);
    eye = true;
  }
  vec3 v = -rd;
  float occ = ao(p, n);
  // below the lip of the abyss the light simply stops
  float deep = p.y < -0.05 ? exp(p.y * 3.5) : 1.0;
  vec3 skyAmb = mix(vec3(0.008, 0.013, 0.02), vec3(0.11, 0.12, 0.13), smoothstep(0.0, 1.0, dawn));
  vec3 gndAmb = mix(vec3(0.003, 0.004, 0.004), vec3(0.035, 0.035, 0.03), smoothstep(0.0, 1.0, dawn));
  vec3 col = a * mix(gndAmb, skyAmb, n.y * 0.5 + 0.5) * (m == M_LEAF ? 0.35 + 0.65 * occ : occ);
  vec3 moonCol = vec3(0.26, 0.36, 0.42), sunCol = vec3(1.5, 1.25, 0.95);
  if (m == M_LEAF) col += a * (moonCol * (SW(MOON) * 0.12) + sunCol * (SW(SUN) * 0.1));
  float rough = 0.6, spec = 0.04; bool metal = false;
  if (m == M_GOLD) { metal = true; rough = 0.25; }
  else if (m == M_SKIN || m == M_LID || m == M_LIP) { rough = 0.45; spec = 0.03; }
  else if (m == M_EYE) { rough = 0.05; spec = 0.08; }
  else if (m == M_BLOOD) { rough = 0.08; spec = 0.1; }
  else if (m == M_BOW) { rough = 0.3; spec = 0.05; }
  else if (m == M_ZMEU) { rough = 0.5; spec = 0.05; }
  else if (m == M_CLAW) { rough = 0.2; spec = 0.08; }
  else if (m == M_STEEL) { metal = true; rough = 0.2; }
  else if (m == M_LEAF) { rough = 0.5; spec = 0.03; }
  float r3 = rough * rough * rough + 0.001;
  vec3 F0 = metal ? (m == M_GOLD ? vec3(1.0, 0.62, 0.16) : vec3(0.6, 0.6, 0.62)) : vec3(spec);
  bool skin = (m == M_SKIN || m == M_LID || m == M_LIP);
  // three lights: moon, low sun, the lamp
  for (int L = 0; L < 3; L++) {
    vec3 ldir; vec3 lcol; float sh;
    bool fuzzy = m == M_LEAF || m == M_ZMEU;
    vec3 po = p + n * (fuzzy ? 0.09 : 0.025);
    float kLeaf = fuzzy ? 0.5 : 1.0;
    if (L == 0) { if (SW(MOON) < 0.001) continue; ldir = S3(MOON); lcol = moonCol * SW(MOON); sh = softShadow(po, ldir, 30.0, 14.0 * kLeaf); }
    else if (L == 1) { if (SW(SUN) < 0.001) continue; ldir = S3(SUN); lcol = sunCol * SW(SUN); sh = softShadow(po, ldir, 30.0, 18.0 * kLeaf); }
    else {
      if (lamp < 0.01) continue;
      vec3 lp = S3(LAMP) - p; float dl = length(lp); ldir = lp / dl;
      if (dl > 9.0) continue;
      sh = softShadow(po, ldir, dl - 0.05, 10.0);
      lcol = lampCol * (lamp * smoothstep(9.0, 5.0, dl) / (dl * dl + 0.03) * 0.3);
    }
    if (fuzzy) sh = 0.2 + 0.8 * sh;
    float ndl = dot(n, ldir);
    float diff = skin ? clamp((ndl + 0.35) / 1.35, 0.0, 1.0) : (m == M_LEAF ? clamp(ndl, 0.0, 1.0) + 0.35 * clamp(-ndl, 0.0, 1.0) : clamp(ndl, 0.0, 1.0));
    vec3 hv = normalize(ldir + v);
    float sp = pow(clamp(dot(n, hv), 0.0, 1.0), 2.0 / r3) * (2.0 / r3 + 2.0) / 8.0;
    col += ((metal ? vec3(0.0) : a * diff) + F0 * (sp * clamp(ndl, 0.0, 1.0))) * lcol * sh;
  }
  if (m == M_ZMEU || m == M_CLAW) {
    float rim = pow(1.0 - clamp(dot(n, v), 0.0, 1.0), 3.0);
    col += mix(vec3(0.02, 0.035, 0.045), vec3(0.12, 0.12, 0.11), smoothstep(0.0, 1.0, dawn)) * (rim * 0.3);
    // ember light from its own eyes on the brow and jaw
    float S = F[Z_PARAM].x;
    vec3 eyeW = S3(Z_BASE) + rotY(S3(Z_HEAD) * S, SW(Z_BASE)) + rotY(vec3(-0.35, 0.05, 0.0) * S, SW(Z_BASE));
    float de = length(p - eyeW);
    col += vec3(1.2, 0.3, 0.05) * (F[Z_PARAM].z * 0.004 / (de * de + 0.01));
  }
  if (metal || eye || m == M_BLOOD || m == M_CLAW) {
    vec3 r = reflect(rd, n);
    vec3 env = (primary && m == M_GOLD) ? traceSimple(p + n * 0.01, r) : skyCol(r, true) + vec3(0.008);
    float fres = metal ? 1.0 : (0.04 + 0.96 * pow(1.0 - clamp(dot(n, v), 0.0, 1.0), 5.0));
    vec3 Fr = metal ? F0 : vec3(fres);
    col += env * Fr * (metal ? 0.9 : (m == M_BLOOD ? 0.35 : 1.0));
    if (m == M_GOLD) {
      float g = 0.55 + 0.45 * sin(tm * 1.7 + p.x * 3.0 + p.z * 5.0);
      float edge = pow(1.0 - clamp(dot(n, v), 0.0, 1.0), 2.0);
      col += vec3(1.0, 0.62, 0.16) * (F[TIME].w * (0.10 + 0.25 * edge) * g);
      col += vec3(1.0, 0.7, 0.3) * (0.035 * occ);
    }
  }
  if (m == M_PALACE) {
    vec3 q = p - vec3(-52.0, 0.0, 44.0);
    float wx = abs(sin(q.x * 2.2 + q.z * 2.2)), wy = abs(sin(q.y * 2.0));
    float win = (wx > 0.82 && wy > 0.75 && q.y > 0.8 && q.y < 12.0) ? 1.0 : 0.0;
    float lit = h3(ivec3(int(q.x * 2.2 / 3.14), int(q.y * 2.0 / 3.14), int(q.z * 2.2))) > 0.88 ? 1.0 : 0.0;
    col += vec3(1.0, 0.5, 0.18) * (win * lit * 1.1 * (1.0 - smoothstep(0.0, 1.0, dawn)));
  }
  if (m == M_GROUND && SW(SUN) > 0.01) {
    float g = vnoise(p * 70.0);
    vec3 hv = normalize(S3(SUN) + v);
    if (g > 0.82) col += vec3(0.9, 0.85, 0.7) * (pow(clamp(hv.y, 0.0, 1.0), 40.0) * 2.0 * SW(SUN) * (g - 0.82) * 5.0);
  }
  return col * deep;
}

vec3 airAndGlow(vec3 c, vec3 ro, vec3 rd, float t, bool sky) {
  float mistAmt = F[TIME].z;
  float dens = mix(0.014, 0.024, mistAmt);
  float hAvg = max(0.0, (ro.y + (ro + rd * min(t, 60.0)).y) * 0.5);
  float mist = mistAmt * 0.1 * exp(-hAvg / 1.3);
  float f = sky ? 0.0 : 1.0 - exp(-min(t, 140.0) * (dens + mist));
  float hy = (ro + rd * min(t, 140.0)).y;
  if (!sky && hy < -0.05) f *= exp(hy * 2.5);   // the pit swallows even the fog
  c = mix(c, fogCol(rd), f);
  float lamp = SW(LAMP);
  if (lamp > 0.01) {
    vec3 lp = S3(LAMP);
    float s = clamp(dot(lp - ro, rd), 0.0, t);
    float dd = length(ro + rd * s - lp);
    c += vec3(1.9, 0.95, 0.38) * (lamp * 0.0011 / (dd * dd + 0.003)) * (1.0 - f * 0.5);
  }
  // the zmeu's eyes bleed light into the mist
  if (F[Z_PARAM].y > 0.5 && F[Z_PARAM].z > 0.01) {
    float S = F[Z_PARAM].x;
    vec3 eyeW = S3(Z_BASE) + rotY(S3(Z_HEAD) * S, SW(Z_BASE)) + rotY(vec3(-0.35, 0.05, 0.0) * S, SW(Z_BASE));
    float s = clamp(dot(eyeW - ro, rd), 0.0, t);
    float dd = length(ro + rd * s - eyeW);
    c += vec3(1.5, 0.35, 0.05) * (F[Z_PARAM].z * (0.0005 / (dd * dd + 0.0004) + 0.0012 / (dd * dd + 0.05)));
  }
  return c;
}

void main() {
  vec3 cp = S3(CAM_POS), ct = S3(CAM_TGT);
  float fov = SW(CAM_POS), roll = SW(CAM_TGT);
  vec2 frag = gl_FragCoord.xy;
  float aspect = RES.x / RES.y;
  float sx = (2.0 * frag.x / RES.x - 1.0) * aspect, sy = 2.0 * frag.y / RES.y - 1.0;
  float k = tan(fov * 0.5 * 3.14159265 / 180.0);
  vec3 f = normalize(ct - cp);
  vec3 up = rotZ(vec3(0.0, 1.0, 0.0), roll);
  vec3 r = normalize(cross(up, f)), u = cross(f, r);
  vec3 rd = normalize(f + r * (-sx * k) + u * (sy * k));
  int m; float t = march(cp, rd, 140.0, m);
  vec3 c = m == M_NONE ? skyCol(rd, true) : shade(cp, rd, t, m, true);
  c = airAndGlow(c, cp, rd, m == M_NONE ? 140.0 : t, m == M_NONE);
  outColor = vec4(max(c, 0.0), 1.0);
}
