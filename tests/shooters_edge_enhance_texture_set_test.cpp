// A set of textures made into the cache (games/shooters_edge/enhance/texture_set.hpp), on
// pictures painted here: several at once write the same files, index and counts as one at a time,
// never report two items at once, and a run stopped part way goes on from its journal; two names
// of one folder are made once; a picture keeps its own alpha.
//
// ge:summary Tests a set of textures: several at once as one by one, resumed, one a folder, alpha
// ge:keywords test enhance texture-set enhance_set workers one_a_file journal alpha glow
// ge:skill enhance testing
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>
#include <string>
#include <vector>

#include "check.hpp"
#include "core/side_work.hpp"
#include "lab/png.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"
#include "shooters_edge/classic/enhance/layout.hpp"
#include "shooters_edge/enhance/pipeline.hpp"
#include "shooters_edge/enhance/stage_run.hpp"
#include "shooters_edge/enhance/texture.hpp"
#include "shooters_edge/enhance/texture_set.hpp"
#include "shooters_edge_quick_drawer.hpp"
#include "temp_dir.hpp"

namespace fs = std::filesystem;
namespace ce = ge::enhance;

namespace {

constexpr int kSide = 32;
constexpr int kScale = 2;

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

// The same as a full-colour game holds it, see-through at the left.
ce::PackTexture coloured(const std::string& name) {
  ce::PackTexture t = blocks(name);
  t.rgba = ge::classic::to_rgba(t.indexed, t.width, t.height, palette());
  t.indexed.clear();
  for (int y = 0; y < kSide; y++)
    for (int x = 0; x < kSide / 2; x++) t.rgba.rgba[size_t(y * kSide + x) * 4 + 3] = 0;
  return t;
}

ce::EnhanceOptions options() {
  ce::EnhanceOptions o;
  o.scale = kScale;
  o.draw = ge::test::quick_drawer;
  return o;
}

std::string bytes_of(const fs::path& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

}  // namespace

TEST(several_at_once_write_what_one_at_a_time_does) {
  const ge::classic::Palette pal = palette();
  const std::vector<ce::PackTexture> textures = {blocks("wbrick1"), blocks("metal2_1"),
                                                 blocks("wlamp", true), blocks("wood1"),
                                                 blocks("rock3")};
  const fs::path root = fs::temp_directory_path() / "shooters_edge_enhance_texture_set";
  ge::test::clear_dir(root);
  const auto run = [&](const char* name, size_t workers, ge::core::SideJob* job,
                       ce::StageResult* r) {
    ce::RunOptions o;
    o.textures = options();
    o.textures.workers = workers;
    if (job != nullptr) o.leg = job->leg();
    std::atomic<int> busy{0};
    o.progress = [&busy](const ce::Progress&) {  // never two reports at once
      CHECK(busy.fetch_add(1) == 0);
      busy.fetch_sub(1);
    };
    ce::Journal journal;
    journal.open(root / name, "set", "key", false);
    ce::Reports rep{o, ce::Stage::textures, &journal};
    ce::TextureSet set{root / name,
                       "walls",
                       ge::classic::texture_file,
                       textures,
                       &pal,
                       [&](const ce::PackTexture& t) {
                         return ce::enhance_texture(t.name, ce::Material::stone, t.indexed, t.width,
                                                    t.height, pal, o.textures);
                       }};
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
    for (const fs::path& file : {ge::classic::texture_file(t.name),
                                 ge::classic::relief_file(ge::classic::texture_file(t.name))}) {
      const std::string got = bytes_of(root / "four" / file);
      CHECK_MSG(!got.empty() && got == bytes_of(root / "one" / file), file.string());
    }
  // Stopped part way with several running, then run again: the journal's are kept and the index is
  // an uncut run's.
  ge::core::SideJob stop;
  stop.give_up();
  ce::StageResult cut, again;
  CHECK(!run("cut", 3, &stop, &cut));
  CHECK(run("cut", 3, nullptr, &again));
  CHECK(again.files == one.files);
  CHECK(bytes_of(root / "cut/walls/index.txt") == bytes_of(root / "one/walls/index.txt"));
  ge::test::clear_dir(root);
}

TEST(two_names_of_one_file_are_made_once) {
  std::vector<ce::PackTexture> textures = {blocks("Wall1"), blocks("rock"), blocks("wall1")};
  ce::one_a_file(&textures);
  CHECK(textures.size() == 2 && textures[0].name == "Wall1" && textures[1].name == "rock");
}

TEST(those_someone_waits_for_are_made_first) {
  const fs::path root = fs::temp_directory_path() / "shooters_edge_enhance_sooner";
  ge::test::clear_dir(root);
  const std::vector<ce::PackTexture> textures = {blocks("a"), blocks("b"), blocks("c"),
                                                 blocks("d")};
  const ge::classic::Palette pal = palette();
  ce::RunOptions o;
  o.textures = options();
  o.textures.workers = 1;
  o.sooner = [](const std::string& name) { return name == "walls/b" || name == "walls/d"; };
  ce::Reports rep{o, ce::Stage::textures, nullptr};
  ce::StageResult r;
  uint32_t glowing = 0;
  std::string error, order;
  std::mutex lock;
  const auto make = [&](const ce::PackTexture& t) {
    const std::scoped_lock hold(lock);
    order += t.name;
    return ce::enhance_texture(t.name, t.indexed, t.width, t.height, pal, o.textures);
  };
  CHECK_MSG(ce::enhance_set({root, "walls", ge::classic::texture_file, textures, &pal, make}, o,
                            rep, r, &glowing, &error),
            error);
  CHECK_MSG(order == "bdac", order);
  // Those alone: no index yet.
  order.clear();
  o.only_sooner = true;
  CHECK_MSG(
      ce::enhance_set({root / "alone", "walls", ge::classic::texture_file, textures, &pal, make}, o,
                      rep, r, &glowing, &error),
      error);
  CHECK_MSG(order == "bd", order);
  CHECK(!fs::exists(root / "alone/walls/index.txt"));
  ge::test::clear_dir(root);
}

TEST(a_picture_keeps_its_own_alpha) {
  const fs::path root = fs::temp_directory_path() / "shooters_edge_enhance_alpha";
  ge::test::clear_dir(root);
  const std::vector<ce::PackTexture> textures = {coloured("grate"), blocks("wbrick1")};
  const ge::classic::Palette pal = palette();
  ce::RunOptions o;
  ce::Reports rep{o, ce::Stage::textures, nullptr};
  ce::StageResult r;
  uint32_t glowing = 0;
  std::string error;
  const auto make = [](const ce::PackTexture& t) {
    return t.indexed.empty()
               ? ce::enhance_texture(t.name, ce::Material::metal, t.rgba, t.glow, options())
               : ce::enhance_texture(t.name, t.indexed, t.width, t.height, palette(), options());
  };
  CHECK_MSG(ce::enhance_set({root, "walls", ge::classic::texture_file, textures, &pal, make}, o,
                            rep, r, &glowing, &error),
            error);
  const auto alpha = ge::lab::read_png((root / ge::classic::texture_file("grate")).string());
  CHECK(alpha && alpha->width == kSide * kScale && alpha->height == kSide * kScale);
  if (alpha) {
    const auto at = [&](int x) { return alpha->rgba[size_t(20 * alpha->width + x) * 4 + 3]; };
    CHECK(at(kScale * 6) == 0 && at(kScale * 24) == 255);  // cut where the picture is cut
  }
  ge::test::clear_dir(root);
}
