// Prâslea cel voinic şi merele de aur — the soundtrack, synthesised from nothing (horror cut).
// Night: crickets, a low beating drone, the lamp. The watch: breath, two knocks, something whispering nearer.
// The crickets stop. The lamp dies. A heart. Eyes open in the tree: a stinger. The bow, three arrows, a scream.
// Dead silence; crows at a grey dawn; something breathing at the bottom of the abyss.
// Usage: sound out.wav     (48 kHz stereo, 104 s; cue times follow src/shots.h)
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <vector>
#include <algorithm>
constexpr double LAMP_OUT_T = 49.6;
using namespace std;

constexpr int SR = 48000;
constexpr double DUR = 104.0;
constexpr double PI = 3.14159265358979;
const int N = int(SR * DUR);
vector<float> Lb(N), Rb(N), Lv(N), Rv(N); // dry bus and reverb send

static uint32_t rs = 12345;
inline float noise() { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return (rs & 0xffffff) / float(0x800000) - 1.f; }
inline double env(double t, double a, double d) { return t < 0 ? 0 : (t < a ? t / a : exp(-(t - a) / d)); }
inline double smooth(double a, double b, double x) { double t = clamp((x - a) / (b - a), 0.0, 1.0); return t * t * (3 - 2 * t); }
inline void put(int i, float s, float pan, float send) {
  if (i < 0 || i >= N) return;
  float l = s * sqrt(.5f * (1 - pan)), r = s * sqrt(.5f * (1 + pan));
  Lb[i] += l; Rb[i] += r; Lv[i] += l * send; Rv[i] += r * send;
}
struct Biquad { // band-pass (constant peak gain)
  double b0, b1, b2, a1, a2, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
  void bp(double f, double q) { double w = 2 * PI * f / SR, al = sin(w) / (2 * q), a0 = 1 + al; b0 = al / a0; b1 = 0; b2 = -al / a0; a1 = -2 * cos(w) / a0; a2 = (1 - al) / a0; }
  void lp(double f, double q) { double w = 2 * PI * f / SR, al = sin(w) / (2 * q), c = cos(w), a0 = 1 + al; b0 = (1 - c) / 2 / a0; b1 = (1 - c) / a0; b2 = b0; a1 = -2 * c / a0; a2 = (1 - al) / a0; }
  float run(float x) { double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2; x2 = x1; x1 = x; y2 = y1; y1 = y; return float(y); }
};
inline int S(double t) { return int(t * SR); }

// ----------------------------------------------------------------------------- ambience
void crickets(double t0, double t1, double fadeIn, double cutAt) {
  struct V { double f, rate, phase, pan, amp; };
  V v[6] = {{4300, 2.6, .1, -.7, .5}, {4650, 3.1, .5, .6, .4}, {4100, 2.2, .3, -.2, .35}, {4900, 3.4, .8, .85, .25}, {3950, 2.8, .2, -.9, .3}, {4480, 1.9, .6, .3, .3}};
  for (auto &c : v) {
    for (int i = S(t0); i < S(t1) && i < N; i++) {
      double t = i / double(SR);
      double g = smooth(t0, t0 + fadeIn, t) * (t < cutAt ? 1 : 0);
      if (g <= 0) continue;
      // chirps: bursts of 3-4 pulses
      double cyc = fmod(t * c.rate + c.phase, 1.0);
      double burst = cyc < .32 ? pow(sin(PI * cyc / .32), 2) : 0;
      double pulse = .5 + .5 * sin(2 * PI * 38 * t);
      double s = sin(2 * PI * c.f * t + .3 * sin(2 * PI * 38 * t)) * burst * pulse * pulse;
      put(i, float(s * c.amp * .03 * g), float(c.pan), .35f);
    }
  }
}
void wind(double t0, double t1, double (*level)(double)) {
  Biquad a, b; a.lp(500, .7); b.bp(1800, .9);
  for (int i = S(t0); i < S(t1) && i < N; i++) {
    double t = i / double(SR);
    float n = noise();
    double lv = level(t);
    double gust = .6 + .4 * sin(t * .37) * sin(t * .23 + 1);
    float low = a.run(n) * float(.05 * lv * gust);
    float leaves = b.run(noise()) * float(.035 * lv * gust * (.5 + .5 * sin(t * 1.7) * sin(t * 2.9)));
    put(i, low, -.2f, .2f); put(i, leaves, .3f, .3f);
  }
}
void lamp(double t0, double t1, double level) {
  // tiny crackles of the oil lamp
  uint32_t seed = 99;
  for (double t = t0; t < t1; t += .03) {
    seed = seed * 1664525 + 1013904223;
    if ((seed >> 24) > 30) continue;
    double a = level * ((seed >> 8 & 255) / 255.0);
    Biquad f; f.bp(2500 + (seed & 2047), 2);
    for (int k = 0; k < 400; k++) { float s = f.run(noise()) * float(a * exp(-k / 60.0) * .04); put(S(t) + k, s, .35f, .2f); }
  }
}

// ----------------------------------------------------------------------------- effects
void knock(double t0, double gain, float pan) {
  // a skull meeting a peeled stake: a few wooden modes and a short click
  double modes[][3] = {{180, .055, 1}, {412, .035, .7}, {735, .02, .45}, {1160, .012, .3}, {1900, .006, .2}};
  for (int k = 0; k < S(.4); k++) {
    double t = k / double(SR), s = 0;
    for (auto &m : modes) s += m[2] * sin(2 * PI * m[0] * t) * exp(-t / m[1]);
    s += noise() * exp(-t / .0025) * .6;
    put(S(t0) + k, float(s * gain * .35), pan, .25f);
  }
}
void breath(double t0, double dur, double gain, bool in) {
  Biquad f; f.bp(in ? 900 : 650, 1.2);
  for (int k = 0; k < S(dur); k++) {
    double t = k / double(SR);
    double e = sin(PI * t / dur); e = e * e;
    put(S(t0) + k, f.run(noise()) * float(e * gain * .12), .1f, .1f);
  }
}
void rustle(double t0, double t1, double gain, float pan, double rate) {
  Biquad f, g; f.bp(3200, .8); g.bp(1100, .9);
  for (int i = S(t0); i < S(t1) && i < N; i++) {
    double t = i / double(SR);
    double e = smooth(t0, t0 + .4, t) * (1 - smooth(t1 - .6, t1, t));
    double flutter = .35 + .65 * pow(.5 + .5 * sin(t * rate * 2 * PI + sin(t * 3.1) * 2), 3);
    float s = (f.run(noise()) * .7f + g.run(noise()) * .5f) * float(e * flutter * gain * .09);
    put(i, s, pan, .35f);
  }
}
void creak(double t0, double dur, double f0, double gain, float pan) {
  Biquad b; b.bp(900, 3);
  double ph = 0;
  for (int k = 0; k < S(dur); k++) {
    double t = k / double(SR);
    double f = f0 * (1 + .15 * sin(t * 5.3) + .05 * noise());
    ph += f / SR;
    double saw = 2 * (ph - floor(ph)) - 1;
    double e = sin(PI * t / dur);
    double stick = .5 + .5 * sin(2 * PI * 7 * t + 3 * sin(t * 2));
    put(S(t0) + k, b.run(float(saw)) * float(e * stick * gain * .25), pan, .4f);
  }
}
void growl(double t0, double dur, double f0, double f1, double gain, float pan) {
  // a low voice: buzzy source through two formants, rough amplitude
  Biquad a, b; a.bp(380, 4); b.bp(820, 5);
  Biquad lp; lp.lp(1400, .7);
  double ph = 0;
  for (int k = 0; k < S(dur); k++) {
    double t = k / double(SR), u = t / dur;
    double f = f0 * pow(f1 / f0, u) * (1 + .03 * sin(t * 31) + .02 * noise());
    ph += f / SR;
    double src = 2 * (ph - floor(ph)) - 1;
    src += .25 * noise();
    double rough = .7 + .3 * sin(2 * PI * 23 * t) * sin(2 * PI * 7 * t);
    double e = smooth(0, .08, t) * (1 - smooth(dur * .55, dur, t));
    float s = lp.run(float(a.run(float(src)) * 1.4 + b.run(float(src)) * .8 + src * .15)) * float(e * rough * gain);
    put(S(t0) + k, s, pan, .55f);
  }
}
void thump(double t0, double f, double gain, double decay, float pan) {
  for (int k = 0; k < S(decay * 6); k++) {
    double t = k / double(SR);
    double s = sin(2 * PI * f * t * (1 + .5 * exp(-t / .02))) * exp(-t / decay) + noise() * exp(-t / .004) * .3;
    put(S(t0) + k, float(s * gain), pan, .3f);
  }
}
void twang(double t0, double gain) {
  // bow string release: a plucked low string with a fast body knock
  double fs[] = {98, 196, 294, 392, 520};
  for (int k = 0; k < S(1.2); k++) {
    double t = k / double(SR), s = 0;
    for (int h = 0; h < 5; h++) s += sin(2 * PI * fs[h] * t * (1 + .01 * exp(-t / .05))) * exp(-t / (.25 / (h + 1))) / (h + 1);
    s += noise() * exp(-t / .006) * .5;
    put(S(t0) + k, float(s * gain * .3), -.25f, .25f);
  }
}
void drawCreak(double t0, double dur, double gain) { creak(t0, dur, 140, gain * .6, -.2f); }
void whoosh(double t0, double dur, float p0, float p1, double gain) {
  Biquad f;
  for (int k = 0; k < S(dur); k++) {
    double t = k / double(SR), u = t / dur;
    if (k % 64 == 0) f.bp(2500 - 1400 * u, 1.5);
    double e = sin(PI * u); e *= e;
    put(S(t0) + k, f.run(noise()) * float(e * gain * .25), p0 + (p1 - p0) * float(u), .2f);
  }
}
void thock(double t0, double gain, float pan) {
  // arrowhead into green wood
  double modes[][2] = {{240, .05}, {530, .03}, {1250, .012}};
  for (int k = 0; k < S(.5); k++) {
    double t = k / double(SR), s = 0;
    for (auto &m : modes) s += sin(2 * PI * m[0] * t) * exp(-t / m[1]);
    s += noise() * exp(-t / .004) * .8;
    // shaft quiver
    s += .25 * sin(2 * PI * 38 * t) * sin(2 * PI * 610 * t) * exp(-t / .12);
    put(S(t0) + k, float(s * gain * .3), pan, .3f);
  }
}
void bird(double t0, double base, float pan, int notes, uint32_t seed, double gain) {
  double t = t0;
  for (int n = 0; n < notes; n++) {
    seed = seed * 1664525 + 1013904223;
    double d = .06 + (seed >> 28) * .012, f0 = base * (1 + ((seed >> 20) & 15) / 30.0), f1 = f0 * (.8 + ((seed >> 12) & 15) / 25.0);
    double ph = 0;
    for (int k = 0; k < S(d); k++) {
      double u = k / double(S(d));
      double f = f0 + (f1 - f0) * u + 180 * sin(2 * PI * 35 * k / double(SR));
      ph += f / SR;
      double e = sin(PI * u);
      put(S(t) + k, float(sin(2 * PI * ph) * e * gain * .05), pan, .45f);
    }
    t += d + .03 + ((seed >> 4) & 7) * .01;
  }
}

// ----------------------------------------------------------------------------- dread
void heartbeat(double t0, double t1, double bpm0, double bpm1, double gain) {
  double t = t0;
  while (t < t1) {
    double u = (t - t0) / (t1 - t0), bpm = bpm0 + (bpm1 - bpm0) * u;
    double g = gain * (1 - smooth(t1 - 2, t1, t));
    thump(t, 48, .9 * g, .07, 0); thump(t + .23, 42, .6 * g, .07, 0);
    t += 60 / bpm;
  }
}
void whisper(double t0, double t1, double gain, float pan) {
  // breathy formant noise that seems to shape words without ever forming one
  Biquad a, b; double fa = 700, fb = 1500;
  for (int i = S(t0); i < S(t1) && i < N; i++) {
    double t = i / double(SR);
    if (i % 256 == 0) { fa = 500 + 400 * (.5 + .5 * sin(t * 5.1 + sin(t * 1.7) * 3)); fb = 1300 + 900 * (.5 + .5 * sin(t * 3.7 + 2)); a.bp(fa, 6); b.bp(fb, 7); }
    double e = smooth(t0, t1, t) * smooth(0, .3, t1 - t);
    double syl = pow(.5 + .5 * sin(t * 2 * PI * 3.3 + sin(t * 2.1) * 4), 2);
    float n = noise();
    put(i, (a.run(n) + b.run(n) * .7f) * float(e * syl * gain * .5), pan + .2f * float(sin(t * .9)), .6f);
  }
}
void darkDrone(double t0, double t1, double m, double gain, double fade, double (*swell)(double)) {
  // two low saws a semitone apart, beating, under a slowly opening filter
  Biquad lp; double ph[4] = {0, 0, 0, 0};
  double fr[4] = {440 * pow(2, (m - 69) / 12), 440 * pow(2, (m - 69) / 12) * 1.003, 440 * pow(2, (m + 1 - 69) / 12), 440 * pow(2, (m - 12 - 69) / 12)};
  for (int i = S(t0); i < S(t1) && i < N; i++) {
    double t = i / double(SR);
    double sw = swell ? swell(t) : 1;
    if (i % 128 == 0) lp.lp(140 + 500 * sw, .9);
    double e = smooth(t0, t0 + fade, t) * (1 - smooth(t1 - fade, t1, t));
    double s = 0;
    for (int k = 0; k < 4; k++) { ph[k] += fr[k] / SR; s += (2 * (ph[k] - floor(ph[k])) - 1) * (k == 2 ? .6 : 1); }
    put(i, lp.run(float(s)) * float(e * gain * (.4 + .6 * sw) * .05), 0, .5f);
  }
}
void stinger(double t0) {
  // the eyes: a screech of clustered high partials, a noise tear and a sub hit
  double fs[] = {1870, 1990, 2230, 2950, 3320};
  for (int k = 0; k < S(2.6); k++) {
    double t = k / double(SR), s = 0;
    for (int h = 0; h < 5; h++) s += sin(2 * PI * fs[h] * t * (1 - .04 * t) + 2 * sin(2 * PI * (7 + h) * t)) * exp(-t / (.5 + .15 * h));
    s = s * .12 + noise() * exp(-t / .25) * .25;
    put(S(t0) + k, float(s * smooth(0, .01, t)), (k & 1) ? .3f : -.3f, .7f);
  }
  thump(t0, 32, 1.4, .45, 0);
  growl(t0 + .05, 1.6, 65, 40, .7, .5f);
}
void scream(double t0) {
  growl(t0, 3.0, 160, 45, 1.3, .5f);
  Biquad b; b.bp(2600, 3);
  double ph = 0;
  for (int k = 0; k < S(2.2); k++) {
    double t = k / double(SR), f = 900 * pow(.45, t / 2.2) * (1 + .06 * sin(2 * PI * 13 * t));
    ph += f / SR;
    double src = 2 * (ph - floor(ph)) - 1 + .4 * noise();
    double e = smooth(0, .05, t) * exp(-t / .8);
    put(S(t0) + k, b.run(float(src)) * float(e * .9), .5f, .7f);
  }
}
void crow(double t0, float pan, double gain) {
  for (int c = 0; c < 3; c++) {
    Biquad a, b; a.bp(1100, 4); b.bp(2300, 5);
    double ph = 0, st = t0 + c * .42, d = .28;
    for (int k = 0; k < S(d); k++) {
      double t = k / double(SR), f = 520 * (1 - .25 * t / d);
      ph += f / SR;
      double src = 2 * (ph - floor(ph)) - 1 + .6 * noise();
      double e = sin(PI * t / d);
      put(S(st) + k, (a.run(float(src)) + b.run(float(src)) * .6f) * float(e * gain * .35), pan, .6f);
    }
  }
}
void pitBreath(double t0, double t1, double gain) {
  // something vast breathing far below: slow swells of filtered noise over a sub tone
  Biquad lp; lp.lp(260, .7);
  for (int i = S(t0); i < S(t1) && i < N; i++) {
    double t = i / double(SR), u = t - t0;
    double br = pow(.5 + .5 * sin(2 * PI * u / 4.2 - PI / 2), 3);
    double e = smooth(t0, t0 + 3, t) * (1 - smooth(t1 - .5, t1, t));
    double sub = sin(2 * PI * 31 * t) * .5;
    put(i, (lp.run(noise()) * 1.4f + float(sub)) * float(br * e * gain * .2), 0, .5f);
  }
}

// ----------------------------------------------------------------------------- music
inline double mtof(double m) { return 440 * pow(2, (m - 69) / 12); }
struct Note { double t, m, d, v; };
void caval(const vector<Note> &ns, double gain, float pan) {
  // an end-blown shepherd's flute: soft fundamental, little upper harmonics, a lot of breath
  for (auto &n : ns) {
    double f = mtof(n.m);
    Biquad br; br.bp(f * 2, 6);
    double ph = 0;
    int len = S(n.d + .35);
    for (int k = 0; k < len; k++) {
      double t = k / double(SR);
      double a = smooth(0, .07, t) * (1 - smooth(n.d, n.d + .33, t));
      double vib = 1 + .006 * smooth(.25, .7, t) * sin(2 * PI * 5.3 * t);
      // little grace from a semitone below at the onset
      double gr = t < .05 ? pow(2, -1.0 / 12) : 1;
      ph += f * vib * gr / SR;
      double s = sin(2 * PI * ph) + .18 * sin(4 * PI * ph) + .06 * sin(6 * PI * ph);
      s = s * .8 + br.run(noise()) * 2.2;
      put(S(n.t) + k, float(s * a * n.v * gain), pan, .6f);
    }
  }
}
void drone(double t0, double t1, double m, double gain, double fade) {
  Biquad lp; lp.lp(520, .6);
  double ph[3] = {0, 0, 0}; double fr[3] = {mtof(m), mtof(m) * 1.004, mtof(m + 7) * .998};
  for (int i = S(t0); i < S(t1) && i < N; i++) {
    double t = i / double(SR);
    double e = smooth(t0, t0 + fade, t) * (1 - smooth(t1 - fade, t1, t));
    double s = 0;
    for (int k = 0; k < 3; k++) { ph[k] += fr[k] / SR; s += 2 * (ph[k] - floor(ph[k])) - 1; }
    put(i, lp.run(float(s)) * float(e * gain * .05), 0, .5f);
  }
}

// ----------------------------------------------------------------------------- reverb
void reverb() {
  const int cl[4] = {1557, 1617, 1491, 1422}, al[2] = {225, 556};
  for (int ch = 0; ch < 2; ch++) {
    vector<float> &in = ch ? Rv : Lv, &out = ch ? Rb : Lb;
    vector<float> acc(N, 0.f);
    for (int c = 0; c < 4; c++) {
      int d = int((cl[c] + ch * 23) * 2.2); vector<float> buf(d, 0.f); int p = 0; float lpz = 0;
      for (int i = 0; i < N; i++) { float y = buf[p]; lpz = y * .7f + lpz * .3f; buf[p] = in[i] + lpz * .86f; p = (p + 1) % d; acc[i] += y; }
    }
    for (int a = 0; a < 2; a++) {
      int d = int(al[a] * 2.2); vector<float> buf(d, 0.f); int p = 0;
      for (int i = 0; i < N; i++) { float b = buf[p]; float y = -acc[i] + b; buf[p] = acc[i] + b * .5f; p = (p + 1) % d; acc[i] = y; }
    }
    for (int i = 0; i < N; i++) out[i] += acc[i] * .11f;
  }
}

double nightSwell(double t) {
  double s = .25;
  s += .5 * smooth(37.2, 41.4, t) * (t < 41.42 ? 1 : 0);        // it comes closer while he sleeps
  if (t > 41.42) s = .35 + .3 * smooth(46, 49.6, t);
  if (t > 52) s = .5 + .5 * smooth(52, 55, t);
  if (t > 62) s = .7;
  if (t > 70) s = .3 * (1 - smooth(70, 72, t));
  return s;
}
double dawnSwell(double t) { return .2 + .8 * smooth(88, 99, t); }
double windLevel(double t) {
  if (t < 39.6) return .45;
  if (t < 52) return 0;
  if (t < 66) return .5 + .5 * smooth(52, 58, t);
  if (t < 72) return .6 * (1 - smooth(66, 72, t));
  return .3 * smooth(78, 84, t);
}

int main(int argc, char **argv) {
  const char *path = argc > 1 ? argv[1] : "sound.wav";
  const double D3 = 50;
  auto sc = [&](int deg) { static const int st[] = {0, 1, 3, 5, 7, 8, 10}; int o = deg >= 0 ? deg / 7 : -((-deg + 6) / 7); int r = deg - o * 7; return D3 + o * 12 + st[r]; };
  // title on black: a low drone and a lonely, wrong-sounding caval (Phrygian, low)
  darkDrone(0.0, 72.0, 26, .9, 4.0, nightSwell);
  vector<Note> open = {{2.0, sc(4), 2.2, .7}, {4.4, sc(5), 1.2, .6}, {5.7, sc(4), .5, .5}, {6.3, sc(1), 3.2, .7}, {10.0, sc(0), 3.0, .55}};
  caval(open, .05, -.2f);
  crickets(5.0, 104, 3.0, 39.6);
  wind(0, 104, windLevel);
  lamp(18.5, 49.6, 1.0);
  // drowsing breath, the first knock
  for (double t = 28.6; t < 33.2; t += 1.9) { breath(t, .9, .7, true); breath(t + .95, 1.1, .8, false); }
  knock(33.42, 1.0, .1f);
  breath(33.6, .35, 1.4, true);
  // the second sleep: the crickets stop, something whispers nearer, the knock cuts it off
  for (double t = 37.4; t < 41.2; t += 1.7) { breath(t, .8, .6, true); breath(t + .85, 1.0, .7, false); }
  whisper(37.6, 41.42, .9, -.5f);
  knock(41.42, .9, -.05f);
  breath(41.55, .3, 1.6, true);
  for (double t = 42.2; t < 51; t += .75) { breath(t, .35, 1.1, true); breath(t + .37, .35, 1.0, false); }
  heartbeat(42.0, 55.0, 92, 118, .8);
  // the lamp sputters and dies
  { Biquad f; f.bp(3000, .7); for (int k = 0; k < S(1.2); k++) { double t = k / double(SR); put(S(48.6) + k, f.run(noise()) * float(.08 * (.5 + .5 * sin(t * 60)) * (1 - t / 1.2)), .3f, .3f); } }
  thump(LAMP_OUT_T, 120, .08, .02, .3f);
  // the tree: rustle, then the eyes
  rustle(52.0, 55.0, .5, .4f, 3.0);
  creak(53.2, 1.4, 80, .6, .55f);
  stinger(55.0);
  rustle(55.2, 62.0, .7, .5f, 4.0);
  growl(56.0, 3.5, 52, 46, .45, .5f);
  creak(57.0, 1.8, 140, .7, .55f);     // claws dragged over bark
  creak(59.3, 1.6, 75, .9, .6f);       // the branch gives
  // the bow
  creak(62.2, 2.0, 140, .6, -.2f);
  twang(65.4, 1.0); whoosh(65.42, .58, -.6f, .4f, 1.0); thock(66.0, 1.0, .35f);
  creak(66.6, .8, 140, .5, -.2f);
  twang(67.5, .9); whoosh(67.52, .53, -.6f, .4f, 1.0); thock(68.05, .9, .4f);
  creak(68.4, .7, 140, .5, -.2f);
  twang(69.2, 1.0); whoosh(69.22, .58, -.6f, .5f, 1.0);
  thump(69.8, 70, .9, .06, .5f);
  scream(69.83);
  rustle(69.85, 71.8, 1.6, .55f, 9.0);
  thump(70.8, 95, .45, .05, .3f);
  thump(71.1, 140, .12, .03, .25f);
  // grey dawn: crows
  crow(76.5, .7f, .8); crow(81.8, -.6f, .6); crow(86.3, .4f, .5); crow(93.5, -.8f, .35);
  // the abyss breathes
  darkDrone(86.0, 100.6, 26, 1.0, 5.0, dawnSwell);
  pitBreath(89.0, 100.4, 1.0);
  growl(98.6, 2.2, 38, 30, 1.0, 0);
  thump(99.2, 28, 1.2, .6, 0);
  reverb();
  // master: gentle limiter and fades, 16-bit
  float peak = 0; for (int i = 0; i < N; i++) peak = max(peak, max(fabs(Lb[i]), fabs(Rb[i])));
  float g = peak > 0 ? .7f / max(peak, .3f) : 1.f;
  vector<int16_t> pcm(N * 2);
  for (int i = 0; i < N; i++) {
    double t = i / double(SR);
    double fade = smooth(0, .3, t) * (1 - smooth(103.0, 103.9, t));
    auto lim = [](float x) { return tanh(x * 1.1f) / 1.1f; };
    pcm[2 * i] = int16_t(lim(Lb[i] * g * float(fade)) * 32000);
    pcm[2 * i + 1] = int16_t(lim(Rb[i] * g * float(fade)) * 32000);
  }
  FILE *f = fopen(path, "wb");
  auto w32 = [&](uint32_t v) { fwrite(&v, 4, 1, f); }; auto w16 = [&](uint16_t v) { fwrite(&v, 2, 1, f); };
  fwrite("RIFF", 1, 4, f); w32(36 + N * 4); fwrite("WAVEfmt ", 1, 8, f); w32(16); w16(1); w16(2); w32(SR); w32(SR * 4); w16(4); w16(16);
  fwrite("data", 1, 4, f); w32(N * 4); fwrite(pcm.data(), 2, pcm.size(), f); fclose(f);
  fprintf(stderr, "wrote %s (peak before gain %.3f)\n", path, peak);
}
