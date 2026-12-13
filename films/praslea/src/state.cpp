// Writes everything the GPU needs to draw the film:
//   out/gpu/scene.f32   static geometry (tree, apples, trail, acceleration grid) as RGBA32F texels
//   out/gpu/frames.f32  per-frame state (cameras, skeleton, zmeu, arrows, light), NSLOT vec4 per frame
//   out/gpu/layout.glsl the slot names and data offsets, prepended to gpu/scene.frag
//   out/gpu/meta.json   frame count, shot table and captions
// The C++ side owns the story; the shader only draws.
#include "shots.h"
#include <cstdio>
#include <map>
#include <string>
#include <vector>
#include <filesystem>

struct Packer {
  std::vector<float> v; std::vector<std::pair<std::string, int>> names; bool record = true;
  void slot(const char *n, V3 a, float w = 0) { if (record) names.push_back({n, int(v.size() / 4)}); v.insert(v.end(), {a.x, a.y, a.z, w}); }
  void s4(const char *n, float a, float b = 0, float c = 0, float d = 0) { if (record) names.push_back({n, int(v.size() / 4)}); v.insert(v.end(), {a, b, c, d}); }
  void arr(const char *n, const V3 *p, int k) { if (record) names.push_back({n, int(v.size() / 4)}); for (int i = 0; i < k; i++) v.insert(v.end(), {p[i].x, p[i].y, p[i].z, 0}); }
};

static std::string esc(const std::string &s) { std::string o; for (char c : s) { if (c == '"' || c == '\\') o += '\\'; o += c; } return o; }

int main(int argc, char **argv) {
  std::string dir = argc > 1 ? argv[1] : "out/gpu";
  std::filesystem::create_directories(dir);
  World W; W.build();
  // ---- static scene texture
  std::vector<float> D;
  auto tex = [&](float a, float b, float c, float d) { D.insert(D.end(), {a, b, c, d}); };
  int oBr = 0;
  for (auto &b : W.branches) { tex(b.a.x, b.a.y, b.a.z, b.ra); tex(b.b.x, b.b.y, b.b.z, b.rb); }
  int oCl = D.size() / 4;
  for (auto &c : W.clusters) tex(c.c.x, c.c.y, c.c.z, c.r);
  int oAp = D.size() / 4;
  for (auto &a : W.apples) { tex(a.c.x, a.c.y, a.c.z, a.r); tex(a.stem.x, a.stem.y, a.stem.z, 0); }
  int oDr = D.size() / 4;
  for (auto &d : W.drops) tex(d.c.x, d.c.y + World::groundH(d.c.x, d.c.z), d.c.z, d.r);
  int oCell = D.size() / 4, ncell = W.gx * W.gy * W.gz;
  std::vector<int> idx;
  std::vector<float> cells;
  for (int c = 0; c < ncell; c++) {
    int ob = idx.size(); for (int i : W.cellB[c]) idx.push_back(i);
    int oc = idx.size(); for (int i : W.cellC[c]) idx.push_back(i);
    int oa = idx.size(); for (int i : W.cellA[c]) idx.push_back(i);
    tex(ob, W.cellB[c].size(), oc, W.cellC[c].size()); tex(oa, W.cellA[c].size(), 0, 0);
  }
  int oIdx = D.size() / 4;
  while (idx.size() % 4) idx.push_back(0);
  for (size_t i = 0; i < idx.size(); i += 4) tex(idx[i], idx[i + 1], idx[i + 2], idx[i + 3]);
  const int TW = 2048;
  int TH = (D.size() / 4 + TW - 1) / TW;
  D.resize(size_t(TW) * TH * 4, 0.f);
  { FILE *f = fopen((dir + "/scene.f32").c_str(), "wb"); fwrite(D.data(), 4, D.size(), f); fclose(f); }
  // ---- per-frame state
  int nFrames = int(FILM_END * FPS);
  Packer P;
  std::vector<float> frames;
  std::string capsJson = "[";
  int ta = W.targetApple();
  for (int fr = 0; fr < nFrames; fr++) {
    float t = fr / FPS;
    Cam C; Light L; Captions cap;
    setupFrame(W, L, C, cap, t);
    P.v.clear(); P.record = fr == 0;
    const Hero &h = W.hero; const Zmeu &z = W.zm;
    P.slot("CAM_POS", C.pos, C.fov);
    P.slot("CAM_TGT", C.target, C.roll);
    P.s4("TIME", t, L.dawn, L.mist, L.glow);
    P.slot("MOON", L.moonDir, L.moon);
    P.slot("SUN", L.sunDir, L.sun);
    P.slot("LAMP", W.lampPos + V3(.1f, .11f, 0), L.lamp);
    P.s4("GRADE", L.exposure, L.fade, L.dread, L.flash);
    P.s4("WIND", W.wind, W.shake, W.grabbed, W.fallenIdx);
    P.slot("SHAKE_AT", W.shakeAt, W.appleFalling ? 1.f : 0.f);
    P.slot("FALLING", W.fallingApple, std::floor(W.blood * W.drops.size()));
    P.slot("STAKE_F", W.stakeF, W.topF);
    P.slot("STAKE_B", W.stakeB, W.topB);
    P.slot("STUMP", W.stump, W.watchPost ? 1.f : 0.f);
    P.slot("LAMP_BASE", W.lampPos, W.lampLevel);
    P.slot("BOOK", W.book, W.heroOn ? 1.f : 0.f);
    P.slot("H_BOUND", h.bc, h.br);
    P.slot("H_PEL_O", h.pelvisF.o); P.slot("H_PEL_R", h.pelvisF.r); P.slot("H_PEL_U", h.pelvisF.u); P.slot("H_PEL_F", h.pelvisF.f);
    P.slot("H_CH_O", h.chestF.o); P.slot("H_CH_R", h.chestF.r); P.slot("H_CH_U", h.chestF.u); P.slot("H_CH_F", h.chestF.f);
    P.slot("H_HD_O", h.headF.o); P.slot("H_HD_R", h.headF.r); P.slot("H_HD_U", h.headF.u); P.slot("H_HD_F", h.headF.f);
    P.slot("H_NECK", h.neckBase, h.ps.open);
    P.slot("H_HEADC", h.headC, h.ps.gazeY);
    P.s4("H_FACE", h.ps.gazeP, h.ps.brow, float(h.ps.bowMode), h.hasArrow ? 1.f : 0.f);
    P.slot("H_APPLE", h.applePos, h.ps.apple ? 1.f : 0.f);
    P.arr("H_HIP", h.hip, 2); P.arr("H_KNEE", h.knee, 2); P.arr("H_ANKLE", h.ankle, 2); P.arr("H_TOE", h.toe, 2);
    P.arr("H_SH", h.sh, 2); P.arr("H_EL", h.el, 2); P.arr("H_WR", h.wr, 2); P.arr("H_TIP", h.handTip, 2);
    P.arr("H_BOW", h.bowPts, 9);
    P.slot("H_NOCK", h.nock); P.slot("H_ATAIL", h.arrowTail); P.slot("H_AHEAD", h.arrowHead);
    P.slot("Z_BASE", z.base, z.yaw);
    P.s4("Z_PARAM", z.S, z.on ? 1.f : 0.f, z.eyes, z.grip);
    P.slot("Z_HIP", z.hip); P.slot("Z_CHEST", z.chest); P.slot("Z_HEAD", z.head); P.slot("Z_SH", z.sh); P.slot("Z_EL", z.el); P.slot("Z_WR", z.wr);
    P.arr("Z_FING", &z.fingers[0][0], 12);
    P.arr("Z_HORN", &z.hornA[0][0], 6);
    P.slot("Z_BOUND", z.bc, z.br);
    for (int i = 0; i < 3; i++) {
      static const char *nt[] = {"A0_TAIL", "A1_TAIL", "A2_TAIL"}, *nh[] = {"A0_HEAD", "A1_HEAD", "A2_HEAD"};
      P.slot(nt[i], W.arrows[i].tail, W.arrows[i].on ? 1.f : 0.f); P.slot(nh[i], W.arrows[i].head);
    }
    P.slot("PIT", W.pit, W.pitR);
    frames.insert(frames.end(), P.v.begin(), P.v.end());
    if (cap.n) {
      capsJson += std::string(capsJson.size() > 1 ? "," : "") + "[" + std::to_string(fr) + ",[";
      for (int i = 0; i < cap.n; i++) {
        auto &l = cap.line[i];
        char buf[160]; snprintf(buf, sizeof buf, ",%d,%.2f,%.4f,%.4f,%.3f]", l.italic ? 1 : 0, l.size, l.y, l.alpha, l.track);
        capsJson += std::string(i ? "," : "") + "[\"" + esc(l.text) + "\"" + buf;
      }
      capsJson += "]]";
    }
  }
  capsJson += "]";
  int nslot = P.v.size() / 4;
  { FILE *f = fopen((dir + "/frames.f32").c_str(), "wb"); fwrite(frames.data(), 4, frames.size(), f); fclose(f); }
  // ---- layout header for the shader
  FILE *g = fopen((dir + "/layout.glsl").c_str(), "w");
  fprintf(g, "// generated by src/state.cpp\n#define NSLOT %d\n#define TEXW %d\n", nslot, TW);
  for (auto &n : P.names) fprintf(g, "#define %s %d\n", n.first.c_str(), n.second);
  fprintf(g, "#define O_BR %d\n#define N_BR %zu\n#define O_CL %d\n#define N_CL %zu\n#define O_AP %d\n#define N_AP %zu\n#define O_DR %d\n#define N_DR %zu\n",
          oBr, W.branches.size(), oCl, W.clusters.size(), oAp, W.apples.size(), oDr, W.drops.size());
  fprintf(g, "#define O_CELL %d\n#define O_IDX %d\n#define GX %d\n#define GY %d\n#define GZ %d\n#define CELL %.6f\n#define MARGIN %.6f\n",
          oCell, oIdx, W.gx, W.gy, W.gz, World::CELL, World::MARGIN);
  fprintf(g, "const vec3 G0 = vec3(%.6f, %.6f, %.6f);\nconst vec3 TREE_C = vec3(%.6f, %.6f, %.6f);\nconst float TREE_R = %.6f;\n#define TARGET_APPLE %d\n",
          W.g0.x, W.g0.y, W.g0.z, W.treeC.x, W.treeC.y, W.treeC.z, W.treeR, ta);
  fclose(g);
  FILE *m = fopen((dir + "/meta.json").c_str(), "w");
  fprintf(m, "{\"fps\":%g,\"frames\":%d,\"nslot\":%d,\"texW\":%d,\"texH\":%d,\"shots\":[", FPS, nFrames, nslot, TW, TH);
  for (int i = 0; i < NSHOTS; i++) fprintf(m, "%s[%g,%g,\"%s\"]", i ? "," : "", SHOTS[i].a, SHOTS[i].b, SHOTS[i].name);
  fprintf(m, "],\"captions\":%s}\n", capsJson.c_str());
  fclose(m);
  fprintf(stderr, "state: %d frames x %d slots, scene texture %dx%d\n", nFrames, nslot, TW, TH);
}
