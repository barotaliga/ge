// The played game and the ones it borrows from enhanced in order
// (games/shooters_edge/enhance/queue.hpp), on two installs of the fixture pack: the pictures
// of both come before the played game's textures; a borrowed menu's game is made no further than
// its pictures; one borrowed later is made then; a folder that is no game says why and holds
// nothing up; and what an older version drew is made again by a plain start.
//
// ge:summary Tests the enhancing's order over a borrowed game, a late one, a failure and a remake
// ge:keywords test enhance queue borrowed order pictures-first stale-cache remake poll
// ge:skill enhance testing
#include "shooters_edge/enhance/queue.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "assets/sha256.hpp"
#include "check.hpp"
#include "core/busy.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"
#include "shooters_edge_fixture_pack.hpp"
#include "shooters_edge_quick_drawer.hpp"
#include "temp_dir.hpp"

namespace ce = ge::enhance;
namespace fs = std::filesystem;
using News = ce::EnhanceQueue::News;

namespace {

// What the console listed while each picture was drawn, and whether every share made sense.
struct Heard {
  std::mutex mutex;
  std::set<std::string> words;
  bool shares_say = true;
};
Heard heard;

ge::blueprint::MapSet listening_drawer(const ge::assets::Image& rgba,
                                       const ge::blueprint::PictureOptions& how,
                                       const std::vector<uint8_t>& glow) {
  for (const ge::core::BusyRow& row : ge::core::busy_rows()) {
    const std::scoped_lock lock(heard.mutex);
    heard.words.insert(row.words);
    heard.shares_say = heard.shares_say && row.share >= 0 && row.share < 1;
  }
  return ge::test::quick_drawer(rgba, how, glow);
}

ce::RunOptions quick() {
  ce::RunOptions o;
  o.textures.draw = ge::test::quick_drawer;
  o.textures.scale = 2;
  o.sounds.extend = 0;
  return o;
}

// An install of the fixture pack at `at`; its cache's name.
std::string install(const fs::path& at, uint8_t shade) {
  fs::create_directories(at / "id1");
  const std::vector<uint8_t> pack = ge::test::fixture_pack(shade);
  std::ofstream(at / "id1" / "pak0.pak", std::ios::binary)
      .write(reinterpret_cast<const char*>(pack.data()), std::streamsize(pack.size()));
  return ge::assets::sha256_hex(pack);
}

// The queue asked each few milliseconds until it is done.
std::vector<News> played_out(ce::EnhanceQueue& q) {
  std::vector<News> out;
  for (int i = 0; i < 60000 && (out.empty() || !out.back().done); i++) {
    if (const auto news = q.poll()) out.push_back(*news);
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
  CHECK(!out.empty() && out.back().done);
  return out;
}

bool has(const fs::path& dir, const char* stage) {
  return !ge::classic::recorded_key(dir, stage).empty();
}

}  // namespace

TEST(the_played_game_and_a_borrowed_menu_are_made_pictures_first) {
  const fs::path root = fs::temp_directory_path() / "shooters_edge_enhance_queue";
  ge::test::clear_dir(root);
  const fs::path cache = root / "cache";
  const fs::path one = ge::classic::pack_dir(cache, install(root / "one", 9));
  const fs::path two = ge::classic::pack_dir(cache, install(root / "two", 11));

  ce::RunOptions how = quick();
  how.textures.draw = listening_drawer;
  ce::EnhanceQueue q(how);
  CHECK(!q.poll());
  ce::Wants wants;
  wants.install = (root / "one").string(), wants.name = "One";
  wants.borrowed = {{(root / "two").string(), "Two", false}};
  CHECK(!q.working() && q.rounds() == 0);
  q.start(wants, cache);
  CHECK(q.working());
  const std::vector<News> made = played_out(q);
  CHECK(!q.working() && q.rounds() == 1);  // a film's picture waits no longer, and reads it all
  std::string order;
  for (const News& n : made) {
    CHECK_MSG(n.error.empty(), n.error);
    if (n.pictures) order += n.name + "'s pictures, ";
    if (n.world && order.find("world") == std::string::npos) order += n.name + "'s world";
  }
  CHECK_MSG(order == "One's pictures, Two's pictures, One's world", order);
  for (const char* s : {"pack", "pictures", "textures", "models", "sounds"})
    CHECK_MSG(has(one, s), s);
  CHECK(heard.words.count("Upscaling HUD") == 1 && heard.words.count("Upscaling textures") == 1);
  CHECK(heard.shares_say && !ge::core::anyone_busy());
  CHECK(!has(one, "lightmaps"));  // nothing asked for the rebaked light
  CHECK(has(two, "pictures") && !has(two, "textures") && !has(two, "models"));

  // Its monsters borrowed too, later: its models and sounds are made then, nothing else again.
  q.borrow({{(root / "two").string(), "Two", true}});
  for (const News& n : played_out(q)) CHECK(n.name == "Two" && !n.pictures && n.error.empty());
  CHECK(has(two, "models") && has(two, "sounds") && !has(two, "textures"));

  // One of its maps played: its walls and floors too, before the played game's go on.
  CHECK(ge::classic::write_record(one, "textures", "older"));
  wants.borrowed = {{(root / "two").string(), "Two", false, true}};
  q.start(wants, cache);
  std::string walls;
  for (const News& n : played_out(q))
    if (n.world) walls += n.name + " ";
  CHECK_MSG(walls.starts_with("Two One"), walls);
  CHECK(has(two, "textures") && ge::classic::recorded_key(one, "textures") != "older");
  wants.borrowed[0].map = false;

  // The borrowed game's pictures drawn by an older version: a plain start makes those again.
  CHECK(ge::classic::write_record(two, "pictures", "older"));
  q.start(wants, cache);
  int pictures = 0;
  for (const News& n : played_out(q)) {
    pictures += n.pictures ? 1 : 0;
    CHECK(!n.pictures || n.name == "Two");
    CHECK(!n.world);
  }
  CHECK(pictures == 1);
  CHECK(!q.working() && q.rounds() == 3);  // nothing new for the world
  CHECK(ge::classic::recorded_key(two, "pictures") != "older");

  // A folder that is no game: said once, the played game's own go on.
  fs::create_directories(root / "none");
  CHECK(ge::classic::write_record(one, "sounds", "older"));
  wants.borrowed = {{(root / "none").string(), "Nothing", true}};
  q.start(wants, cache);
  int failed = 0;
  for (const News& n : played_out(q))
    if (!n.error.empty()) failed++, CHECK(n.name == "Nothing");
  CHECK(failed == 1);
  CHECK(!q.working() && q.rounds() == 4);  // one that failed holds nobody up
  CHECK(ge::classic::recorded_key(one, "sounds") != "older");
  ge::test::clear_dir(root);
}
