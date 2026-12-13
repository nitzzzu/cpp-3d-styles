// Prâslea cel voinic şi merele de aur — the soundtrack, synthesised from nothing.
// Night: crickets, wind, the lamp, a caval-like flute over a drone. The watch: breathing and two wooden knocks.
// The thief: rustle, creak, growl; the bow, three arrows, a groan; then dead silence until the birds.
// Usage: sound out.wav     (48 kHz stereo, 97 s; cue times follow src/shots.h)
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <vector>
#include <algorithm>
using namespace std;

constexpr int SR = 48000;
constexpr double DUR = 97.0;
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
double windLevel(double t) {
  double a = .55;
  if (t > 40) a = .55 + .5 * smooth(40, 47, t);
  if (t > 56) a = 1.05 - .6 * smooth(56, 60, t);
  if (t > 63.8 && t < 68.5) a = 0;              // dead silence
  if (t >= 68.5) a = .35 * smooth(68.5, 75, t) + .1;
  return a;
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

int main(int argc, char **argv) {
  const char *path = argc > 1 ? argv[1] : "sound.wav";
  // D "Romanian minor": D E F G# A B C
  const double D4 = 62;
  auto sc = [&](int deg) { static const int st[] = {0, 2, 3, 6, 7, 9, 10}; int o = deg >= 0 ? deg / 7 : -((-deg + 6) / 7); int r = deg - o * 7; return D4 + o * 12 + st[r]; };
  // opening doina: free and slow over the drone (0 - 16.5 s)
  vector<Note> open = {
    {1.6, sc(4), 1.6, .8}, {3.3, sc(5), .35, .6}, {3.65, sc(4), .35, .6}, {4.0, sc(3), .9, .7}, {5.0, sc(2), 1.8, .75},
    {7.2, sc(4), .5, .7}, {7.7, sc(6), .6, .7}, {8.3, sc(7), 1.9, .85}, {10.4, sc(6), .3, .6}, {10.7, sc(5), .3, .6},
    {11.0, sc(4), .5, .65}, {11.6, sc(3), .45, .6}, {12.1, sc(2), .5, .6}, {12.7, sc(1), .5, .6}, {13.3, sc(0), 2.8, .75},
  };
  caval(open, .055, -.15f);
  drone(0.5, 24.0, 38, .45, 3.0);
  // a few quiet notes as he settles at his post
  vector<Note> watch = {{18.2, sc(4), 1.2, .45}, {19.6, sc(3), .7, .4}, {20.4, sc(2), 2.2, .45}};
  caval(watch, .05, -.1f);
  // night ambience
  crickets(0, 97, 3.0, 63.8);
  wind(0, 97, windLevel);
  lamp(16.5, 47, 1.0);
  // drowsing breath and the two knocks
  for (double t = 26.6; t < 31.2; t += 1.9) { breath(t, .9, .7, true); breath(t + .95, 1.1, .8, false); }
  knock(31.42, 1.0, .1f);
  breath(31.6, .35, 1.4, true);            // startled inhale
  for (double t = 35.6; t < 38.2; t += 1.6) { breath(t, .8, .6, true); breath(t + .8, 1.0, .7, false); }
  knock(38.42, .85, -.05f);
  breath(38.55, .3, 1.3, true);
  // before dawn: a rustle in the tree, growing; the thief rises
  rustle(43.3, 45.0, .4, .4f, 3.0);
  rustle(45.5, 56.0, .5, .5f, 4.0);
  growl(47.6, 3.2, 55, 48, .5, .5f);       // a breath like a bellows as it straightens
  thump(48.0, 40, .5, .15, .4f);
  creak(51.0, 1.6, 95, .7, .55f);
  creak(53.4, 2.0, 80, .9, .6f);           // the branch bends under the claws
  growl(54.0, 1.4, 70, 62, .3, .6f);
  // the bow
  drawCreak(56.2, 2.0, 1.0);
  twang(59.4, 1.0); whoosh(59.42, .58, -.6f, .4f, 1.0); thock(60.0, 1.0, .35f);
  drawCreak(60.4, .9, .8);
  twang(61.5, .9);  whoosh(61.52, .53, -.6f, .4f, 1.0); thock(62.05, .9, .4f);
  creak(62.1, .6, 110, .5, .5f);
  drawCreak(62.15, .8, .8);
  twang(63.2, 1.0); whoosh(63.22, .58, -.6f, .5f, 1.0);
  thump(63.8, 70, .7, .06, .5f);
  growl(63.83, 2.8, 120, 42, 1.2, .5f);   // the groan
  rustle(63.85, 65.6, 1.6, .55f, 9.0);    // branches thrash
  thump(64.8, 95, .45, .05, .3f);          // the apple lands
  thump(65.1, 140, .12, .03, .25f);        // and bounces
  // silence, then morning
  for (int b = 0; b < 26; b++) {
    double t = 68.6 + b * 1.1 + (b % 3) * .37;
    bird(t, 2800 + (b % 5) * 400, (b % 2 ? .6f : -.5f) * (b % 3 ? 1 : .5f), 3 + b % 4, 777 + b * 31, b < 3 ? .5 : 1.0);
  }
  // ending: the doina returns, fuller, as he sets out (80 - 97 s)
  drone(80.0, 96.8, 38, .5, 4.0);
  drone(84.0, 96.8, 45, .3, 4.0);
  vector<Note> end = {
    {81.0, sc(0), .5, .6}, {81.5, sc(2), .5, .65}, {82.0, sc(4), 1.6, .8}, {83.8, sc(5), .4, .65}, {84.2, sc(4), .4, .6}, {84.6, sc(3), 1.1, .7},
    {85.9, sc(4), 2.0, .85}, {88.2, sc(7), .6, .8}, {88.8, sc(8), .5, .8}, {89.3, sc(7), .5, .7}, {89.8, sc(6), .5, .7}, {90.3, sc(5), .6, .7},
    {91.0, sc(4), 1.0, .75}, {92.1, sc(2), .8, .65}, {93.0, sc(0), 3.4, .8},
  };
  caval(end, .06, -.1f);
  reverb();
  // master: gentle limiter and fades, 16-bit
  float peak = 0; for (int i = 0; i < N; i++) peak = max(peak, max(fabs(Lb[i]), fabs(Rb[i])));
  float g = peak > 0 ? .7f / max(peak, .3f) : 1.f;
  vector<int16_t> pcm(N * 2);
  for (int i = 0; i < N; i++) {
    double t = i / double(SR);
    double fade = smooth(0, .3, t) * (1 - smooth(96.0, 96.9, t));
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
