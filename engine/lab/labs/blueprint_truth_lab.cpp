// LAB `blueprint-truth`: the grower held against textures whose bumps are KNOWN. A recipe from
// the texture library is baked (its normal map is the truth), painted as an old texture is (a
// lamp from the upper left, shrunk to a few texels, dithered to a handful of shades), and grown
// back from that picture alone. How like the true bumps are the grown ones? Beside it stands the
// plain way, lightness taken for height, so the number has something to beat.
//
// `--files` grows pictures kept outside the tree instead (no truth, the sheet alone).
//
// ge:summary Lab: known textures painted small, grown back and scored against their true bumps
// ge:keywords lab blueprint grow upscale truth normal likeness proof seam sheet dither texture
// ge:skill textures labs
// ge:test tests/blueprint_grow_test.cpp
#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <sstream>
#include <string>
#include <vector>

#include "blueprint/maps.hpp"
#include "core/num_text.hpp"
#include "lab/lab.hpp"
#include "lab/png.hpp"
#include "texgen/bake.hpp"
#include "texgen/library.hpp"
#include "texgen/preview.hpp"

namespace {

using namespace ge;
namespace bp = ge::blueprint;

struct Vec {
  float x, y, z;
};
Vec normal_at(const std::vector<uint8_t>& map, size_t i) {
  const Vec n{static_cast<float>(map[4 * i]) / 127.5f - 1,
              static_cast<float>(map[4 * i + 1]) / 127.5f - 1,
              static_cast<float>(map[4 * i + 2]) / 127.5f - 1};
  const float k = 1 / std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z + 1e-9f);
  return {n.x * k, n.y * k, n.z * k};
}

// The bake as a painter would have painted it, `texels` wide: lit, averaged, dithered to steps.
std::vector<uint8_t> painted_small(const texgen::Maps& m, int texels) {
  const int k = m.size / texels;
  std::vector<uint8_t> out(static_cast<size_t>(texels) * static_cast<size_t>(texels) * 4, 255);
  constexpr float kDither[4] = {-0.375f, 0.125f, 0.375f, -0.125f};
  constexpr float kStep = 0.05f;  // the shades a palette has between black and white
  for (int y = 0; y < texels; ++y)
    for (int x = 0; x < texels; ++x) {
      bp::Rgb sum;
      for (int j = 0; j < k; ++j)
        for (int i = 0; i < k; ++i) {
          const size_t p = static_cast<size_t>(y * k + j) * static_cast<size_t>(m.size) +
                           static_cast<size_t>(x * k + i);
          const Vec n = normal_at(m.rgba[1], p);
          const float day = std::max(0.0f, -0.45f * n.x + 0.6f * n.y + 0.66f * n.z);
          const float light = (0.25f + 1.15f * day) * static_cast<float>(m.rgba[2][4 * p]) / 255.0f;
          sum.r += std::min(1.0f, light * bp::to_linear(m.rgba[0][4 * p]));
          sum.g += std::min(1.0f, light * bp::to_linear(m.rgba[0][4 * p + 1]));
          sum.b += std::min(1.0f, light * bp::to_linear(m.rgba[0][4 * p + 2]));
        }
      const float share = 1.0f / static_cast<float>(k * k);
      bp::Lab c = bp::lab_of({sum.r * share, sum.g * share, sum.b * share});
      c.l = kStep * std::floor(c.l / kStep + 0.5f + kDither[(x & 1) + 2 * (y & 1)]);
      const bp::Rgb q = bp::rgb_of(c);
      uint8_t* o =
          &out[4 * (static_cast<size_t>(y) * static_cast<size_t>(texels) + static_cast<size_t>(x))];
      o[0] = bp::to_srgb(q.r), o[1] = bp::to_srgb(q.g), o[2] = bp::to_srgb(q.b);
    }
  return out;
}

// How alike two fields of slopes are, -1..1: the cosine between them over the whole picture.
template <class A, class B>
double likeness(size_t count, const A& truth, const B& ours) {
  double both = 0, a2 = 0, b2 = 0;
  const auto slope = [](float side, float out) {
    return static_cast<double>(std::clamp(side / std::max(out, 0.1f), -3.0f, 3.0f));
  };
  for (size_t i = 0; i < count; ++i) {
    const Vec a = truth(i), b = ours(i);
    const double ax = slope(a.x, a.z), ay = slope(a.y, a.z), bx = slope(b.x, b.z),
                 by = slope(b.y, b.z);
    both += ax * bx + ay * by, a2 += ax * ax + ay * ay, b2 += bx * bx + by * by;
  }
  return both / std::sqrt(a2 * b2 + 1e-12);
}

// The largest square of a grown texture's maps, for the shared preview.
texgen::Maps square_of(const bp::MapSet& m) {
  texgen::Maps s;
  s.size = std::min(m.w, m.h);
  const std::vector<uint8_t>* from[texgen::kMapCount] = {&m.colour, &m.normal, &m.orm, nullptr,
                                                         &m.height};
  for (int k = 0; k < texgen::kMapCount; ++k) {
    s.rgba[k].assign(static_cast<size_t>(s.size) * static_cast<size_t>(s.size) * 4, 0);
    if (!from[k]) continue;
    for (int y = 0; y < s.size; ++y)
      std::copy_n(from[k]->begin() + 4 * static_cast<std::ptrdiff_t>(y) * m.w, 4 * s.size,
                  s.rgba[k].begin() + 4 * static_cast<std::ptrdiff_t>(y) * s.size);
  }
  return s;
}

struct Panel {
  const char* name;
  lab::Picture picture;
};
lab::Picture sheet_of(const std::vector<Panel>& panels, int side) {
  const int gap = 8, label = 14, n = static_cast<int>(panels.size());
  lab::Picture sheet =
      lab::create_picture(n * (side + gap) + gap, side + label + 2 * gap, {24, 24, 26});
  for (int i = 0; i < n; ++i) {
    const int x = gap + i * (side + gap);
    lab::draw_text(sheet, x, gap, panels[static_cast<size_t>(i)].name, {220, 220, 220});
    lab::blit(sheet, panels[static_cast<size_t>(i)].picture, x, gap + label);
  }
  return sheet;
}

lab::Picture blocks(const std::vector<uint8_t>& rgba, int w, int texels, int side) {
  lab::Picture p = lab::create_picture(side, side, {0, 0, 0});
  for (int y = 0; y < side; ++y)
    for (int x = 0; x < side; ++x)
      std::copy_n(&rgba[4 * (static_cast<size_t>(y * texels / side) * static_cast<size_t>(w) +
                             static_cast<size_t>(x * texels / side))],
                  4,
                  &p.rgba[4 * (static_cast<size_t>(y) * static_cast<size_t>(side) +
                               static_cast<size_t>(x))]);
  return p;
}

std::vector<std::string> words_of(const std::string& commas) {
  std::vector<std::string> out;
  std::stringstream in(commas);
  for (std::string w; std::getline(in, w, ',');)
    if (!w.empty()) out.push_back(w);
  return out;
}

bp::Grown timed_grow(lab::Lab& lab, const std::string& name, const std::vector<uint8_t>& rgba,
                     int w, int h, int scale) {
  bp::GrowOptions how;
  how.scale = scale;
  how.kind = bp::kind_of_name(name);
  const auto t0 = std::chrono::steady_clock::now();
  bp::Grown g = bp::grow(bp::planes_of(rgba, w, h), how);
  lab.metric(
      name + ".grow-ms",
      std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(),
      "ms", lab::Det::measured);
  return g;
}

void run(lab::Lab& lab) {
  const int texels = static_cast<int>(lab.arg_num("texels")),
            scale = static_cast<int>(lab.arg_num("scale"));
  const int side = static_cast<int>(lab.arg_num("panel"));
  const auto sizes = std::vector<std::pair<std::string, std::string>>{
      {"texels", std::to_string(texels)}, {"scale", std::to_string(scale)}};
  for (const std::string& file : words_of(lab.arg("files"))) {
    const auto p = lab::read_png(file);
    const std::string name = std::filesystem::path(file).stem().string();
    if (!p) {
      lab.fail("cannot read " + file,
               "next: pass --files 8-bit RGB or RGBA PNG files kept outside the tree");
      continue;
    }
    const texgen::Maps m =
        square_of(bp::pack(timed_grow(lab, name, p->rgba, p->width, p->height, scale)));
    lab.shot({name, "GROWN " + name,
              "The picture as it came, then grown " + std::to_string(scale) +
                  "x: lit from the upper left, and its colour, normal and ORM (occlusion red, "
                  "roughness green, metal blue).",
              "edges are clean curves, the grain is of its material, rivets are round; nothing is "
              "a ripple of the source's dither",
              sizes},
             sheet_of({{"SOURCE", blocks(p->rgba, p->width, std::min(p->width, p->height), side)},
                       {"GROWN LIT", texgen::lit_preview(m, side)},
                       {"COLOUR", texgen::map_picture(m, texgen::MapKind::albedo, side)},
                       {"NORMAL", texgen::map_picture(m, texgen::MapKind::normal, side)},
                       {"ORM", texgen::map_picture(m, texgen::MapKind::orm, side)}},
                      side));
  }
  if (!lab.arg("files").empty()) return;

  lab::LabTable table{
      "GROWN AGAINST THE TRUTH", {"recipe", "material", "bumps alike", "plain way", "proof"}, {}};
  const std::vector<std::string> only = words_of(lab.arg("only"));
  double sum = 0, plain_sum = 0;
  int count = 0;
  for (const std::string& path : texgen::list_recipes(lab.arg("library"))) {
    const std::string name = std::filesystem::path(path).stem().string();
    if (!only.empty() && std::find(only.begin(), only.end(), name) == only.end()) continue;
    texgen::ParseResult parsed = texgen::load_recipe(path);
    if (!parsed.ok()) {
      lab.fail(texgen::format_diagnostics(parsed.errors, path),
               "run `ge texture check " + path + "`. Skill: textures.");
      continue;
    }
    parsed.recipe.size = texels * scale;
    const texgen::BakeResult truth = texgen::bake(parsed.recipe, {});
    const std::vector<uint8_t> small = painted_small(truth.maps, texels);
    const bp::Grown g = timed_grow(lab, name, small, texels, texels, scale);
    const texgen::Maps ours = square_of(bp::pack(g));
    const size_t pixels = static_cast<size_t>(g.w) * static_cast<size_t>(g.h);
    const auto known = [&](size_t i) { return normal_at(truth.maps.rgba[1], i); };
    const double alike =
        likeness(pixels, known, [&](size_t i) { return normal_at(ours.rgba[1], i); });
    // The plain way: the small picture's lightness, smoothly enlarged, taken for height.
    const bp::Plane height = bp::grown(bp::planes_of(small, texels, texels).l, scale);
    const double plain = likeness(pixels, known, [&](size_t i) {
      const int x = static_cast<int>(i) % g.w, y = static_cast<int>(i) / g.w;
      const float k = 4.0f * static_cast<float>(scale);
      return Vec{-k * (height.wrapped(x + 1, y) - height.wrapped(x - 1, y)),
                 k * (height.wrapped(x, y + 1) - height.wrapped(x, y - 1)), 1};
    });
    sum += alike, plain_sum += plain, ++count;
    lab.metric(name + ".bumps-alike", alike, "cosine");
    lab.metric(name + ".proof", static_cast<double>(g.proof), "OKLab");
    table.rows.push_back({name, std::string(bp::kind_name(g.kind)), core::num::to_fixed(alike, 3),
                          core::num::to_fixed(plain, 3),
                          core::num::to_fixed(static_cast<double>(g.proof), 4)});
    lab.shot(
        {name, "GROWN BACK: " + name,
         "The recipe painted at " + std::to_string(texels) + " texels, grown " +
             std::to_string(scale) +
             "x from that alone, beside the recipe as it was. Bumps alike " +
             core::num::to_fixed(alike, 2) +
             " (1 is the truth); lightness taken for height gives " +
             core::num::to_fixed(plain, 2) + ".",
         "the same joints and lumps stand out in both normal maps; no ripples from the dither",
         sizes},
        sheet_of({{"PAINTED SMALL", blocks(small, texels, texels, side)},
                  {"GROWN LIT", texgen::lit_preview(ours, side)},
                  {"TRUTH LIT", texgen::lit_preview(truth.maps, side)},
                  {"GROWN NORMAL", texgen::map_picture(ours, texgen::MapKind::normal, side)},
                  {"TRUTH NORMAL", texgen::map_picture(truth.maps, texgen::MapKind::normal, side)}},
                 side));
  }
  if (count == 0) {
    lab.fail("no recipe grown from " + lab.arg("library"),
             "run from the tree's root, or pass --library=<dir of .tex files>");
    return;
  }
  lab.table(table);
  lab.metric("bumps-alike", sum / count, "cosine");
  lab.metric("plain-way", plain_sum / count, "cosine");
  if (sum <= plain_sum)
    lab.fail("the grown bumps are no better than lightness taken for height",
             "look at the sheets, then at engine/blueprint/reader.weights and docs/blueprint.md "
             "(Training the reader). Skill: textures.");
}

const lab::LabSpec kSpec{
    "blueprint-truth",
    lab::LabKind::picture,
    "engine",
    "engine/blueprint",
    "textures",
    "Grown from a few painted texels, how much of a texture's true relief comes back?",
    {
        {"library", texgen::kLibraryDir, "the directory of .tex recipes"},
        {"only", "", "recipe names, comma-separated (empty: all)"},
        {"files", "", "PNG files kept outside the tree to grow instead, comma-separated"},
        {"texels", "64", "how wide each recipe is painted, texels"},
        {"scale", "4", "how many pixels a texel grows to, a side"},
        {"panel", "256", "each picture's side on the sheet, px"},
    },
    "--texels=32 --scale=4 --panel=96 --only=brick_wall,bolted_iron,cobbles",
    run,
};
GE_LAB(kSpec);

}  // namespace
