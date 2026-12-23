// LAB `enhance`: what the texture enhancer makes of a texture. Each texture is a captioned sheet:
// the source as the classic renderer draws it (nearest texels), the enhanced albedo, the albedo lit
// from the upper left through the generated normal map with the glow added, then the normal,
// height, roughness and (when anything glows) emissive maps; and an overview of every enhanced
// albedo tiled 2 × 2, where a seam would show. The numbers: how far each enhanced albedo, shrunk
// back to the source's size, is from the source, as PSNR.
//
// The map views (enhance_map.hpp): the fixture map from its starts, its own textures beside the
// enhanced; with `--source`, the `--maps` read out of the pack with the cache's textures
// (`--cache`: the root the pipeline wrote to), as the game draws them under r_textures_upscale.
//
// By default it runs on the lab's own painted fixtures (fixtures.hpp), so its pictures and digest
// are the same everywhere and may be published. `--source=<path>` runs it on the classic pack
// found there (source.hpp: any pack that reads); those pictures are derived from the
// pack and stay on this machine: never attach them to a PR or publish them.
//
// ge:summary Lab: textures beside their enhanced albedo, lit view and maps; PSNR shrunk back
// ge:keywords lab enhance texture upscale normal height roughness emissive psnr sheet
// ge:skill classicenhance labs
// ge:test tests/lab_runner_test.cpp
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "brush/srgb.hpp"
#include "core/libm/libm.hpp"
#include "lab/lab.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"
#include "shooters_edge/classicenhance/labs/enhance_map.hpp"
#include "shooters_edge/classicenhance/labs/fixtures.hpp"
#include "shooters_edge/classicenhance/pipeline.hpp"
#include "shooters_edge/classicenhance/source.hpp"
#include "shooters_edge/classicenhance/texture.hpp"

namespace {

namespace ce = ge::classicenhance;
using ge::lab::Picture;

struct Tex {
  std::string name;
  int w, h;
  std::vector<uint8_t> indexed;
};

double linear(uint8_t v) { return ge::brush::srgb_decode(v / 255.0); }
uint8_t srgb8(double v) {
  return uint8_t(std::floor(255.0 * ge::brush::srgb_encode(std::min(1.0, v)) + 0.5));
}

Picture pic(const ge::assets::Image& img) { return {img.width, img.height, img.rgba}; }

Picture nearest(const Tex& t, const ge::classic::Palette& p, int scale) {
  const auto img = ge::classic::to_rgba(t.indexed, t.w, t.h, p);
  return ge::lab::resized({img.width, img.height, img.rgba}, t.w * scale, t.h * scale);
}

// The albedo lit by a light from the upper left and in front, through the normal map, plus glow.
Picture lit(const ce::Enhanced& e) {
  Picture out = pic(e.albedo);
  if (e.normal.width == 0) return out;
  const double lx = -0.5, ly = 0.5, lz = 0.7071;
  for (size_t i = 0; i < size_t(out.width) * size_t(out.height); i++) {
    const double nx = e.normal.rgba[4 * i] / 127.5 - 1, ny = e.normal.rgba[4 * i + 1] / 127.5 - 1,
                 nz = e.normal.rgba[4 * i + 2] / 127.5 - 1;
    const double d = std::max(0.0, nx * lx + ny * ly + nz * lz);
    const double k = 0.25 + 0.95 * d;
    for (int c = 0; c < 3; c++) {
      const double base = linear(e.albedo.rgba[4 * i + size_t(c)]) * k;
      const double glow = e.glows ? linear(e.emissive.rgba[4 * i + size_t(c)]) : 0.0;
      out.rgba[4 * i + size_t(c)] = srgb8(base + glow);
    }
  }
  return out;
}

// `large`, `k` times the texture's size, averaged back to it in linear light, against the texture
// it was drawn from: PSNR, dB.
double shrunk_back(const ge::assets::Image& large, const Tex& t, const ge::classic::Palette& p,
                   int k) {
  double se = 0;
  for (int y = 0; y < t.h; y++) {
    for (int x = 0; x < t.w; x++) {
      const uint8_t index = t.indexed[size_t(y) * size_t(t.w) + size_t(x)];
      for (size_t c = 0; c < 3; c++) {
        double sum = 0;
        for (int j = 0; j < k; j++)
          for (int i = 0; i < k; i++)
            sum += linear(
                large.rgba[(size_t(y * k + j) * size_t(large.width) + size_t(x * k + i)) * 4 + c]);
        const double d = double(srgb8(sum / (k * k))) - p.rgb[size_t(index) * 3 + c];
        se += d * d;
      }
    }
  }
  const double mse = std::max(1e-9, se / (double(t.w) * t.h * 3));
  return 10 * ge::core::libm::log(255.0 * 255.0 / mse) / ge::core::libm::log(10.0);
}

std::string f2(double v) {
  char b[32];
  std::snprintf(b, sizeof b, "%.2f", v);
  return b;
}

void run(ge::lab::Lab& lab) {
  const int scale = ce::fitted_scale(1, 1, int(lab.arg_num("scale")));
  const std::string path = lab.arg("source");
  ge::classic::Palette palette;
  std::vector<Tex> textures;
  if (path.empty()) {
    palette = ce::labs::fixture_palette();
    for (auto& f : ce::labs::fixture_textures(palette)) {
      textures.push_back({f.name, f.width, f.height, f.indexed});
    }
  } else {
    ce::Source src;
    std::string error;
    if (!ce::open_source(path, &src, &error)) {
      lab.fail(error, "next: give --source a release zip, an installed folder or its pack.");
      return;
    }
    std::vector<ce::PackTexture> all;
    if (!ce::pack_textures(src.content(), &palette, &all, &error)) {
      lab.fail(
          error,
          "next: check the pack with `ge tool classicenhance -- verify`; skill: classicenhance.");
      return;
    }
    const std::string names = "," + lab.arg("names") + ",";
    for (auto& t : all) {
      if (names != ",," && names.find("," + t.name + ",") == std::string::npos) continue;
      textures.push_back({t.name, t.width, t.height, t.indexed});
      if (names == ",," && textures.size() >= size_t(lab.arg_num("limit"))) break;
    }
    lab.note(
        "local run on the classic pack: these pictures are derived from it; keep them on "
        "this machine");
  }

  ce::EnhanceOptions opts;
  opts.scale = scale;
  ge::lab::LabTable table{"each enhanced albedo shrunk back to the source's size, against it",
                          {"texture", "size", "material", "PSNR, dB"},
                          {}};
  double sum_back = 0, seconds = 0;
  size_t texels = 0;
  std::vector<Picture> tiled;
  for (const Tex& t : textures) {
    const auto t0 = std::chrono::steady_clock::now();
    const ce::Enhanced e = ce::enhance_texture(t.name, t.indexed, t.w, t.h, palette, opts);
    seconds += std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    texels += size_t(t.w) * size_t(t.h);
    std::vector<std::pair<std::string, Picture>> cols = {
        {"SOURCE", nearest(t, palette, scale)}, {"ENHANCED", pic(e.albedo)}, {"LIT", lit(e)}};
    if (e.normal.width > 0) {
      cols.push_back({"NORMAL", pic(e.normal)});
      cols.push_back({"HEIGHT", pic(e.height)});
      cols.push_back({"ROUGHNESS", pic(e.roughness)});
    }
    if (e.glows) cols.push_back({"EMISSIVE", pic(e.emissive)});
    const int cw = t.w * scale, ch = t.h * scale, gap = 6, label = 14;
    Picture sheet =
        ge::lab::create_picture(int(cols.size()) * (cw + gap) - gap, ch + label, {24, 24, 28});
    for (size_t i = 0; i < cols.size(); i++) {
      const int x = int(i) * (cw + gap);
      ge::lab::draw_text(sheet, x + 2, 3, cols[i].first, {230, 230, 230});
      ge::lab::blit(sheet, cols[i].second, x, label);
    }
    const std::string id = ge::classic::safe_name(t.name);
    lab.shot(
        {id,
         t.name + " ENHANCED " + std::to_string(scale) + "X",
         "Texture '" + t.name + "' (" + std::to_string(t.w) + " x " + std::to_string(t.h) + ", " +
             ce::material_name(e.material) + ") at " + std::to_string(scale) +
             "x: the source's texels, the enhancer's albedo, that albedo lit "
             "from the upper left through the generated normal map (with any glow), and "
             "the generated maps.",
         "edges as crisp as the source's without stair steps or halos; the lit view's "
         "relief reading the right way (seams and mortar sunk, panels and bricks raised); "
         "glow only where the source's fullbright texels were",
         {{"scale", std::to_string(scale)}, {"source", path.empty() ? "fixtures" : "local pack"}}},
        sheet);

    Picture tile = ge::lab::create_picture(2 * e.albedo.width, 2 * e.albedo.height, {0, 0, 0});
    for (int k = 0; k < 4; k++) {
      ge::lab::blit(tile, pic(e.albedo), (k % 2) * e.albedo.width, (k / 2) * e.albedo.height);
    }
    tiled.push_back(ge::lab::resized(tile, 256, 256 * tile.height / std::max(1, tile.width)));

    const double back = shrunk_back(e.albedo, t, palette, scale);
    table.rows.push_back({t.name, std::to_string(t.w) + "x" + std::to_string(t.h),
                          ce::material_name(e.material), f2(back)});
    sum_back += back;
  }
  lab.metric("psnr-shrunk-back", sum_back / std::max(1.0, double(textures.size())), "dB");
  lab.metric("enhance-seconds-per-kilotexel", seconds / std::max(1.0, double(texels) / 1000), "s",
             ge::lab::Det::measured);
  lab.metric("textures", double(textures.size()), "count");
  lab.metric("enhance-seconds", seconds, "s", ge::lab::Det::measured);
  lab.table(std::move(table));

  if (!tiled.empty()) {
    const int cols = std::min<int>(6, int(tiled.size()));
    const int rows = (int(tiled.size()) + cols - 1) / cols;
    int cell_h = 0;
    for (const Picture& p : tiled) cell_h = std::max(cell_h, p.height);
    Picture over = ge::lab::create_picture(cols * 262 - 6, rows * (cell_h + 6) - 6, {24, 24, 28});
    for (size_t i = 0; i < tiled.size(); i++) {
      ge::lab::blit(over, tiled[i], int(i % size_t(cols)) * 262,
                    int(i / size_t(cols)) * (cell_h + 6));
    }
    lab.shot({"tiled",
              "EVERY ALBEDO TILED 2 X 2",
              "Each enhanced albedo repeated twice across and twice down, as a wall repeats it.",
              "no seam where the copies meet: the enhancer wraps at the edges",
              {{"scale", std::to_string(scale)}}},
             over);
  }

  // The map views: a map drawn from its starts with its own textures and the enhanced ones.
  if (path.empty() || !lab.arg("maps").empty()) {
    ce::labs::map_views(lab, path, lab.arg("maps"), lab.arg("cache"), opts);
  }
}

const ge::lab::LabSpec kSpec{
    "enhance",
    ge::lab::LabKind::picture,
    "game:shooters_edge",
    "games/shooters_edge/classicenhance/texture",
    "classicenhance",
    "What does the enhancer make of a texture: are its edges sharp, does its relief read, does it "
    "tile, is it still the texture it was?",
    {
        {"scale", "4", "output texels a source texel: 1, 2, 4 or 8"},
        {"source", "", "the classic pack (zip, folder or pack); empty: the lab's fixtures"},
        {"limit", "8", "with --source, how many textures (in the pack's order)"},
        {"names", "", "with --source, texture names, comma-separated, in place of --limit"},
        {"maps", "start",
         "with --source, the maps drawn from their starts with the cache's textures (comma "
         "separated, without maps/ and .bsp; none: no map views)"},
        {"cache", "",
         "with --source, the cache root the pipeline wrote to (empty: the default root)"},
    },
    "--scale=2",
    run,
};
GE_LAB(kSpec);

}  // namespace
