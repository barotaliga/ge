// games/shooters_edge/hub/enhancer.hpp on two installs of the fixture pack: both games' pictures
// come before either's textures, a map someone looks at goes before the rest, each job is listed by
// its game's name, and an enhancer stopped part way is taken up by the next.
//
// ge:summary Test: the hub's enhancer makes every game's pictures first, then what is looked at
// ge:keywords test hub enhancer order pictures-first sooner busy-words resume
// ge:skill net classicenhance testing
#include "shooters_edge/hub/enhancer.hpp"

#include "check.hpp"

#if SE_CLASSIC_ENHANCE
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "assets/sha256.hpp"
#include "core/busy.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"
#include "shooters_edge/classicenhance/pipeline.hpp"
#include "shooters_edge_fixture_pack.hpp"
#include "shooters_edge_quick_drawer.hpp"
#include "temp_dir.hpp"

namespace ce = ge::classicenhance;
namespace fs = std::filesystem;
namespace hub = shooters_edge::hub;

namespace {

std::mutex heard_lock;
std::vector<std::string> heard;  // the jobs listed, each time another one was

ge::blueprint::MapSet listening(const ge::assets::Image& rgba,
                                const ge::blueprint::PictureOptions& how,
                                const std::vector<uint8_t>& glow) {
  for (const ge::core::BusyRow& row : ge::core::busy_rows()) {
    const std::scoped_lock hold(heard_lock);
    if (heard.empty() || heard.back() != row.words) heard.push_back(row.words);
  }
  return ge::test::quick_drawer(rgba, how, glow);
}

std::string install(const fs::path& at, uint8_t shade) {
  fs::create_directories(at / "id1");
  const std::vector<uint8_t> pack = ge::test::fixture_pack(shade);
  std::ofstream(at / "id1" / "pak0.pak", std::ios::binary)
      .write(reinterpret_cast<const char*>(pack.data()), std::streamsize(pack.size()));
  return ge::assets::sha256_hex(pack);
}

template <class Done>
bool within_a_minute(Done&& done) {
  for (int i = 0; i < 30000 && !done(); i++)
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  return done();
}

ce::RunOptions quick() {
  ce::RunOptions o;
  o.textures.draw = listening;
  o.textures.scale = 2;
  return o;
}

}  // namespace

TEST(every_game_s_pictures_come_before_any_game_s_textures) {
  const fs::path root = fs::temp_directory_path() / "shooters_edge_hub_enhancer";
  ge::test::clear_dir(root);
  heard.clear();
  const std::string a = install(root / "a", 9), b = install(root / "b", 11);
  const ce::RunOptions how = quick();
  hub::Enhancer e(root / "cache", &how);
  CHECK(!e.making("a"));
  e.want("a", "Alpha", (root / "a").string());
  e.want("b", "Beta", (root / "b").string());
  e.want("b", "Beta", (root / "b").string());  // asked twice, made once
  CHECK(e.making("a") && e.making_pictures("b"));
  CHECK(within_a_minute([&] { return !e.making("a") && !e.making("b"); }));
  for (const std::string& pack : {a, b}) {
    const fs::path dir = ge::classic::pack_dir(root / "cache", pack);
    CHECK(!ge::classic::recorded_key(dir, "pictures").empty());
    CHECK(!ge::classic::recorded_key(dir, "textures").empty());
    CHECK(!ge::classic::recorded_key(dir, "models").empty());
    CHECK(ge::classic::recorded_key(dir, "sounds").empty());  // the page's picture is silent
  }
  const auto at = [&](const char* words) {
    return std::ranges::find(heard, words) - heard.begin();
  };
  CHECK(at("Upscaling Alpha's HUD") < at("Upscaling Beta's HUD"));
  CHECK(at("Upscaling Beta's HUD") < at("Upscaling Alpha's textures"));
  CHECK(at("Upscaling Alpha's textures") < at("Upscaling Beta's textures"));
  CHECK(at("Upscaling Beta's textures") < std::ptrdiff_t(heard.size()));
}

TEST(a_match_s_own_walls_and_figures_come_before_the_other_walls) {
  const fs::path root = fs::temp_directory_path() / "shooters_edge_hub_enhancer_first";
  ge::test::clear_dir(root);
  const fs::path dir = ge::classic::pack_dir(root / "cache", install(root / "a", 9));
  heard.clear();
  const ce::RunOptions how = quick();
  hub::Enhancer e(root / "cache", &how);
  e.want("a", "Alpha", (root / "a").string());
  e.sooner("a", {"models/thing"});  // while the HUD is made
  CHECK(within_a_minute([&] { return !e.making("a"); }));
  const auto models = std::ranges::find(heard, "Upscaling Alpha's models");
  const auto walls = std::ranges::find(heard, "Upscaling Alpha's textures");
  CHECK(models != heard.end() && walls != heard.end() && models < walls);
  CHECK(!ge::classic::recorded_key(dir, "textures").empty());
  CHECK(!ge::classic::recorded_key(dir, "models").empty());
  CHECK(fs::exists(dir / "models/index.txt") && !fs::exists(dir / "models.partial"));
}

TEST(one_that_was_stopped_is_taken_up_by_the_next) {
  const fs::path root = fs::temp_directory_path() / "shooters_edge_hub_enhancer_again";
  ge::test::clear_dir(root);
  const fs::path dir = ge::classic::pack_dir(root / "cache", install(root / "a", 9));
  const ce::RunOptions how = quick();
  {
    hub::Enhancer e(root / "cache", &how);
    e.want("a", "Alpha", (root / "a").string());
  }
  hub::Enhancer e(root / "cache", &how);
  e.want("a", "Alpha", (root / "a").string());
  e.sooner("a", {"textures/wall"});
  e.sooner("nobody", {"textures/wall"});  // a game never asked for
  CHECK(within_a_minute([&] { return !e.making("a"); }));
  CHECK(!ge::classic::recorded_key(dir, "textures").empty());
}

#else

TEST(a_build_without_classic_enhance_makes_nothing) {
  shooters_edge::hub::Enhancer e;
  e.want("q1", "Quake", "/no/such/folder");
  CHECK(!e.making("q1") && !e.making_pictures("q1"));
}

#endif
