// Small vector maths, hashing and noise shared by the picture renderer.
#pragma once
#include <cmath>
#include <cstdint>
#include <algorithm>
using std::min; using std::max;

struct V3 {
  float x = 0, y = 0, z = 0;
  V3() = default;
  constexpr V3(float a, float b, float c) : x(a), y(b), z(c) {}
  V3 operator+(V3 o) const { return {x + o.x, y + o.y, z + o.z}; }
  V3 operator-(V3 o) const { return {x - o.x, y - o.y, z - o.z}; }
  V3 operator*(float s) const { return {x * s, y * s, z * s}; }
  V3 operator/(float s) const { return {x / s, y / s, z / s}; }
  V3 operator*(V3 o) const { return {x * o.x, y * o.y, z * o.z}; }
  V3 operator-() const { return {-x, -y, -z}; }
  V3 &operator+=(V3 o) { x += o.x; y += o.y; z += o.z; return *this; }
  V3 &operator*=(float s) { x *= s; y *= s; z *= s; return *this; }
};
inline V3 operator*(float s, V3 v) { return v * s; }
inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float len(V3 a) { return std::sqrt(dot(a, a)); }
inline V3 norm(V3 a) { float l = len(a); return l > 1e-9f ? a / l : V3(0, 1, 0); }
inline V3 mix(V3 a, V3 b, float t) { return a + (b - a) * t; }
inline float mixf(float a, float b, float t) { return a + (b - a) * t; }
inline float clamp01(float x) { return x < 0 ? 0 : (x > 1 ? 1 : x); }
inline float clampf(float x, float a, float b) { return x < a ? a : (x > b ? b : x); }
inline float smooth(float a, float b, float x) { float t = clamp01((x - a) / (b - a)); return t * t * (3 - 2 * t); }
inline float ease(float x) { x = clamp01(x); return x * x * (3 - 2 * x); }
inline V3 vmax(V3 a, float b) { return {max(a.x, b), max(a.y, b), max(a.z, b)}; }
inline V3 vabs(V3 a) { return {std::fabs(a.x), std::fabs(a.y), std::fabs(a.z)}; }
inline V3 rotY(V3 p, float a) { float c = std::cos(a), s = std::sin(a); return {c * p.x + s * p.z, p.y, -s * p.x + c * p.z}; }
inline V3 rotX(V3 p, float a) { float c = std::cos(a), s = std::sin(a); return {p.x, c * p.y - s * p.z, s * p.y + c * p.z}; }
inline V3 rotZ(V3 p, float a) { float c = std::cos(a), s = std::sin(a); return {c * p.x - s * p.y, s * p.x + c * p.y, p.z}; }
inline V3 reflect(V3 d, V3 n) { return d - n * (2 * dot(d, n)); }

inline uint32_t hash32(uint32_t n) { n ^= n >> 16; n *= 0x7feb352dU; n ^= n >> 15; n *= 0x846ca68bU; return n ^ (n >> 16); }
inline float rnd(uint32_t n) { return float(hash32(n) >> 8) * (1.f / 16777216.f); }
inline float h3(int x, int y, int z) { return rnd(uint32_t(x) * 73856093u ^ uint32_t(y) * 19349663u ^ uint32_t(z) * 83492791u); }

inline float vnoise(V3 p) {
  float fx = std::floor(p.x), fy = std::floor(p.y), fz = std::floor(p.z);
  int ix = int(fx), iy = int(fy), iz = int(fz);
  float ux = p.x - fx, uy = p.y - fy, uz = p.z - fz;
  ux = ux * ux * (3 - 2 * ux); uy = uy * uy * (3 - 2 * uy); uz = uz * uz * (3 - 2 * uz);
  float a = h3(ix, iy, iz), b = h3(ix + 1, iy, iz), c = h3(ix, iy + 1, iz), d = h3(ix + 1, iy + 1, iz);
  float e = h3(ix, iy, iz + 1), f = h3(ix + 1, iy, iz + 1), g = h3(ix, iy + 1, iz + 1), h = h3(ix + 1, iy + 1, iz + 1);
  return mixf(mixf(mixf(a, b, ux), mixf(c, d, ux), uy), mixf(mixf(e, f, ux), mixf(g, h, ux), uy), uz);
}
inline float fbm(V3 p, int oct = 4) {
  float s = 0, a = .5f;
  for (int i = 0; i < oct; i++) { s += a * vnoise(p); p = p * 2.03f + V3(1.7f, 9.2f, 3.1f); a *= .5f; }
  return s;
}

// Signed distance primitives.
inline float sdSphere(V3 p, float r) { return len(p) - r; }
inline float sdCapsule(V3 p, V3 a, V3 b, float r) {
  V3 pa = p - a, ba = b - a; float h = clamp01(dot(pa, ba) / max(dot(ba, ba), 1e-8f));
  return len(pa - ba * h) - r;
}
// Capsule whose radius tapers from ra at a to rb at b (approximate, adequate for limbs).
inline float sdCone(V3 p, V3 a, V3 b, float ra, float rb) {
  V3 pa = p - a, ba = b - a; float h = clamp01(dot(pa, ba) / max(dot(ba, ba), 1e-8f));
  return len(pa - ba * h) - mixf(ra, rb, h);
}
inline float sdEllipsoid(V3 p, V3 r) {
  float k0 = len(V3(p.x / r.x, p.y / r.y, p.z / r.z));
  float k1 = len(V3(p.x / (r.x * r.x), p.y / (r.y * r.y), p.z / (r.z * r.z)));
  return k1 > 1e-9f ? k0 * (k0 - 1) / k1 : -min(r.x, min(r.y, r.z));
}
inline float sdBox(V3 p, V3 b, float r = 0) {
  V3 q = vabs(p) - b + V3(r, r, r);
  return len(vmax(q, 0)) + min(max(q.x, max(q.y, q.z)), 0.f) - r;
}
inline float sdCylY(V3 p, float r, float h) { // vertical cylinder centred at origin, half height h
  float dx = std::sqrt(p.x * p.x + p.z * p.z) - r, dy = std::fabs(p.y) - h;
  return min(max(dx, dy), 0.f) + len(V3(max(dx, 0.f), max(dy, 0.f), 0));
}
inline float smin(float a, float b, float k) { float h = clamp01(.5f + .5f * (b - a) / k); return mixf(b, a, h) - k * h * (1 - h); }
inline float smax(float a, float b, float k) { return -smin(-a, -b, k); }

// A local frame: forward f, up u, right r.
struct Frame { V3 o, r, u, f; V3 to(V3 p) const { V3 d = p - o; return {dot(d, r), dot(d, u), dot(d, f)}; } V3 from(V3 l) const { return o + r * l.x + u * l.y + f * l.z; } };
inline Frame frameLook(V3 o, V3 fwd, V3 upHint) { V3 f = norm(fwd); V3 r = norm(cross(upHint, f)); V3 u = cross(f, r); return {o, r, u, f}; }
