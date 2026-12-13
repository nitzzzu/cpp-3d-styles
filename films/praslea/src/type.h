// Caption type set with FreeType, composited by the finishing pass.
#pragma once
#include <ft2build.h>
#include FT_FREETYPE_H
#include <string>
#include <vector>
#include <cstdio>
#include <cmath>
#include <algorithm>

struct Type {
  FT_Library lib = nullptr; FT_Face face = nullptr;
  explicit Type(const char *path) {
    if (FT_Init_FreeType(&lib) || FT_New_Face(lib, path, 0, &face)) { fprintf(stderr, "font %s missing\n", path); face = nullptr; }
  }
  static std::vector<uint32_t> utf8(const std::string &s) {
    std::vector<uint32_t> o;
    for (size_t i = 0; i < s.size();) {
      unsigned char c = s[i];
      uint32_t cp; int n;
      if (c < 0x80) { cp = c; n = 1; } else if ((c >> 5) == 6) { cp = c & 31; n = 2; } else if ((c >> 4) == 14) { cp = c & 15; n = 3; } else { cp = c & 7; n = 4; }
      for (int k = 1; k < n && i + k < s.size(); k++) cp = (cp << 6) | (s[i + k] & 63);
      o.push_back(cp); i += n;
    }
    return o;
  }
  // Draws text centred at (cx, baseline) into an alpha mask of the frame size, with letter spacing.
  void draw(std::vector<float> &mask, int W, int H, const std::string &text, float px, float cx, float base, float track = 0) {
    if (!face) return;
    FT_Set_Pixel_Sizes(face, 0, (int)std::lround(px));
    auto cps = utf8(text);
    float width = 0;
    for (auto cp : cps) { if (FT_Load_Char(face, cp, FT_LOAD_DEFAULT)) continue; width += face->glyph->advance.x / 64.f + track * px; }
    width -= track * px;
    float pen = cx - width / 2;
    for (auto cp : cps) {
      if (FT_Load_Char(face, cp, FT_LOAD_RENDER)) continue;
      auto g = face->glyph; auto &bm = g->bitmap;
      int x0 = (int)std::lround(pen) + g->bitmap_left, y0 = (int)std::lround(base) - g->bitmap_top;
      for (unsigned r = 0; r < bm.rows; r++) for (unsigned c = 0; c < bm.width; c++) {
        int x = x0 + c, y = y0 + r; if (x < 0 || y < 0 || x >= W || y >= H) continue;
        float a = bm.buffer[r * bm.pitch + c] / 255.f;
        mask[y * W + x] = std::max(mask[y * W + x], a);
      }
      pen += g->advance.x / 64.f + track * px;
    }
  }
};
