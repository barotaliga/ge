// The walls redrawn (games/shooters_edge/classicenhance/redrawn.hpp), on pictures painted here: a
// paletted wall and a full-colour one each come back at the size asked for with every map the
// picture reads, still the painted picture when shrunk back; a lamp's glow is the textures stage's
// own; what moves or is too small is left alone; and several at once write the same files as one.
//
// ge:summary Tests the redrawn walls: maps and sizes, the glow, what is left alone, several at once
// ge:keywords test classicenhance redrawn redraw_texture blueprint r_upscaler workers glow liquid
// ge:skill classicenhance testing
#include <atomic>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"
#include "shooters_edge/classicenhance/pipeline.hpp"
#include "shooters_edge/classicenhance/redrawn.hpp"
#include "shooters_edge/classicenhance/stage_run.hpp"
#include "shooters_edge/classicenhance/texture.hpp"
#include "shooters_edge/classicenhance/texture_set.hpp"
#include "temp_dir.hpp"

namespace fs = std::filesystem;
namespace ce = ge::classicenhance;

namespace {

constexpr int kSide = 32;
constexpr int kScale = 2;  // quick; the drawing's own tests are the grower's

// Browns up the first ramp, and the bright end the game never shades.
ge::classic::Palette palette() {
  ge::classic::Palette p;
  for (size_t i = 0; i < 256; i++) {
    p.rgb[i * 3] = uint8_t(i);
    p.rgb[i * 3 + 1] = uint8_t(i * 3 / 4);
    p.rgb[i * 3 + 2] = uint8_t(i / 2);
  }
  return p;
}

// Two rows of blocks with dark seams; `lamp`: a square of glowing texels in the middle.
ce::PackTexture blocks(const std::string& name, bool lamp = false) {
  ce::PackTexture t;
  t.name = name;
  t.map = "hall";
  t.width = t.height = kSide;
  for (int y = 0; y < kSide; y++) {
    for (int x = 0; x < kSide; x++) {
      const bool seam = y % 16 == 0 || (x + (y / 16) * 8) % 16 == 0;
      uint8_t k = uint8_t(seam ? 40 : 120 + (x * 7 + y * 13) % 11);
      if (lamp && x >= 12 && x < 20 && y >= 12 && y < 20) k = 250;
      t.indexed.push_back(k);
    }
  }
  return t;
}

// The same as a full-colour game holds it.
ce::PackTexture coloured(const std::string& name) {
  ce::PackTexture t = blocks(name);
  t.rgba = ge::classic::to_rgba(t.indexed, t.width, t.height, palette());
  t.indexed.clear();
  return t;
}

const ge::classic::UpscalerRow& row() { return ge::classic::upscaler_row(2); }

ce::EnhanceOptions options() {
  ce::EnhanceOptions o;
  o.scale = kScale;
  return o;
}

bool sized(const ge::assets::Image& i) {
  const int side = kSide * kScale;
  return i.width == side && i.height == side && i.rgba.size() == size_t(side) * size_t(side) * 4;
}

double mean_red(const ge::assets::Image& i) {
  double sum = 0;
  for (size_t k = 0; k < i.rgba.size(); k += 4) sum += i.rgba[k];
  return sum / (double(i.rgba.size()) / 4);
}

std::string bytes_of(const fs::path& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

}  // namespace

TEST(a_wall_is_redrawn_with_every_map_from_either_kind_of_picture) {
  const ge::classic::Palette pal = palette();
  for (const ce::PackTexture& t : {blocks("wbrick1"), coloured("textures/base/wbrick1")}) {
    const ce::Enhanced e = ce::redraw_texture(t, ce::Material::stone, pal, row(), options());
    CHECK_MSG(sized(e.albedo) && sized(e.height) && sized(e.normal) && sized(e.roughness), t.name);
    CHECK(!e.glows && e.emissive.width == 0);
    CHECK(e.material == ce::Material::stone);
    CHECK(std::fabs(mean_red(e.albedo) - mean_red(ce::picture_of(t, pal))) < 6);
  }
}

TEST(a_lamp_glows_as_the_textures_stage_has_it) {
  const ge::classic::Palette pal = palette();
  const ce::PackTexture t = blocks("wlamp", true);
  const ce::Enhanced e = ce::redraw_texture(t, ce::Material::other, pal, row(), options());
  const ce::Enhanced today = ce::enhance_texture(t.name, ce::Material::other, t.indexed, t.width,
                                                 t.height, pal, options());
  CHECK(e.glows && today.glows);
  CHECK(e.emissive.rgba == today.emissive.rgba);
}

// A texture of `name`, `side` texels square (0: as the fixture has it), paletted or full colour.
struct LeftCase {
  const char* name;
  ce::Material material;
  bool paletted;
  int side;
  bool left;
  const char* why;
};

TEST(what_moves_or_is_too_small_is_left_to_the_textures_stage) {
  using M = ce::Material;
  constexpr LeftCase kCases[] = {
      {"wbrick1", M::stone, true, 0, false, "a wall is redrawn"},
      {"wbrick1", M::stone, true, 8, true, "under 16 texels there is no shape to trace"},
      {"*water0", M::liquid, true, 0, true, "a liquid"},
      {"sky1", M::sky, true, 0, true, "a sky"},
      // A full-colour game marks its skies and liquids by their paths.
      {"textures/base/wall", M::other, false, 0, false, "a full-colour wall"},
      {"textures/base/skylight1", M::other, false, 0, false, "a window, not a sky"},
      {"textures/base/wall", M::other, false, 2048, true, "too large drawn four times the size"},
      {"textures/skies/dim", M::other, false, 0, true, "a sky by its path"},
      {"textures/liquids/pool", M::other, false, 0, true, "a liquid by its path"},
      {"textures/sfx/Flame1", M::other, false, 0, true, "a flame, whatever the case"},
      {"textures/base/chrome_env", M::other, false, 0, true, "what a shiny wall mirrors"},
  };
  for (const LeftCase& c : kCases) {
    ce::PackTexture t = c.paletted ? blocks(c.name) : coloured(c.name);
    if (c.side > 0) t.width = t.height = c.side;
    CHECK_MSG(ce::left_as_enhanced(t, c.material, 4) == c.left, std::string(c.name) + ": " + c.why);
  }
}

TEST(several_at_once_write_what_one_at_a_time_does) {
  const ge::classic::Palette pal = palette();
  const std::vector<ce::PackTexture> textures = {blocks("wbrick1"), blocks("metal2_1"),
                                                 blocks("wlamp", true), blocks("wood1"),
                                                 blocks("rock3")};
  const fs::path root = fs::temp_directory_path() / "shooters_edge_classicenhance_redrawn";
  ge::test::clear_dir(root);
  const auto run = [&](const char* name, size_t workers, const std::atomic<bool>* cancel,
                       ce::StageResult* r) {
    ce::RunOptions o;
    o.textures = options();
    o.cancel = cancel;
    std::atomic<int> busy{0};
    o.progress = [&busy](const ce::Progress&) {  // never two reports at once
      CHECK(busy.fetch_add(1) == 0);
      busy.fetch_sub(1);
    };
    ce::Journal journal;
    journal.open(root / name, "set", "key", false);
    ce::Reports rep{o, ce::Stage::redrawn, &journal};
    ce::TextureSet set{root / name,
                       "walls",
                       textures,
                       &pal,
                       [&](const ce::PackTexture& t) {
                         return ce::redraw_texture(t, ce::Material::stone, pal, row(), o.textures);
                       },
                       workers};
    uint32_t glowing = 0;
    std::string error;
    const bool ok = ce::enhance_set(set, o, rep, *r, &glowing, &error);
    CHECK_MSG(ok ? glowing == 1 : error == "cancelled", error);
    return ok;
  };
  ce::StageResult one, four;
  CHECK(run("one", 1, nullptr, &one) && run("four", 4, nullptr, &four));
  CHECK(one.files == four.files);
  CHECK(bytes_of(root / "one/walls/index.txt") == bytes_of(root / "four/walls/index.txt"));
  for (const ce::PackTexture& t : textures)
    for (const char* map : {"albedo.png", "height.png", "normal.png", "roughness.png"}) {
      const fs::path file = fs::path("walls") / t.name / map;
      const std::string got = bytes_of(root / "four" / file);
      CHECK_MSG(!got.empty() && got == bytes_of(root / "one" / file), file.string());
    }
  // Stopped part way with several running, then run again: the journal's are kept and the index is
  // an uncut run's.
  std::atomic<bool> stop{true};
  ce::StageResult cut, again;
  CHECK(!run("cut", 3, &stop, &cut));
  CHECK(run("cut", 3, nullptr, &again));
  CHECK(again.files == one.files);
  CHECK(bytes_of(root / "cut/walls/index.txt") == bytes_of(root / "one/walls/index.txt"));
  ge::test::clear_dir(root);
}
