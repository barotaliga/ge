// Tests: sebot clients as the companions of the window's Quake II single-player game
// (client/listen/listen.hpp's `listen_company_port`, the window's `addbot`; the rig
// bot/squad/company.hpp). The game turns cooperative while a companion plays and opens its own port
// for it: a sebot client of `--coop=escort` joins over the network, takes the window's player for
// its leader, keeps near him as he walks off and stays through a level change; once it leaves the
// game is single player again. A helper (`--coop=helper`) keeps within the leash of the people. A
// recording of the game becomes every player's view once a companion joins.
//
// ge:summary Tests: a sebot companion in the window's Quake II single-player game
// ge:keywords test coop co-op sebot companion escort q2 single-player listen_company_port
// ge:skill bots testing
// test-links: bot_company
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "bot/brain/party.hpp"
#include "bot/q2/squad_q2.hpp"
#include "bot/squad/company.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "console/console.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/listen/listen_record.hpp"
#include "shooters_edge/games/q2/client/q2_demo_mvd2.hpp"
#include "shooters_edge/net/module_listen.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace se = shooters_edge::net;
namespace br = ge::bsp;
namespace sh = ge::shooter;

br::Entity entity(std::vector<std::pair<std::string, std::string>> pairs) {
  br::Entity e;
  e.pairs = std::move(pairs);
  return e;
}

// A floored hall of brushes walled round, a start in the middle and a co-op start beside it.
std::vector<uint8_t> brush_hall() {
  br::BrushWorld world;
  world.models.resize(1);
  const auto box = [&](float x0, float y0, float z0, float x1, float y1, float z1) {
    const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
    world.models[0].push_back(br::box_brush(lo, hi, sh::kSqSolid, "world/wall"));
  };
  box(-512, -512, -16, 512, 512, 0);
  box(-528, -512, -16, -512, 512, 256);
  box(512, -512, -16, 528, 512, 256);
  box(-528, 512, -16, 528, 528, 256);
  box(-528, -528, -16, 528, -512, 256);
  world.entities.push_back(entity({{"classname", "worldspawn"}}));
  world.entities.push_back(
      entity({{"classname", "info_player_start"}, {"origin", "0 0 24"}, {"angle", "90"}}));
  world.entities.push_back(
      entity({{"classname", "info_player_coop"}, {"origin", "96 0 24"}, {"angle", "90"}}));
  std::vector<uint8_t> bsp;
  std::string error;
  CHECK_MSG(br::write_brush_world(world, &bsp, &error), error);
  return bsp;
}

const ge::quakec::Progs& baseline() {
  static const ge::quakec::Progs p = [] {
    ge::quakec::Progs out;
    std::string error;
    CHECK_MSG(cl::baseline_progs(out, error), error);
    return out;
  }();
  return p;
}

// The window's Quake II single-player game on the hall (and a second map, "next"), its port on the
// company's network.
struct Game {
  std::vector<uint8_t> hall = brush_hall();
  cl::SearchPath files;
  se::Company company;
  cl::Listen l;
  bool up = false;

  Game() {
    std::string error;
    std::vector<uint8_t> pak;
    CHECK_MSG(ge::vfs::write_pak({{"maps/hall.bsp", hall}, {"maps/next.bsp", hall}}, &pak, &error),
              error);
    CHECK(cl::add_archive(files, "pak0.pak", pak, error));
    cl::ListenOptions opt = se::game_listen_options("q2");
    opt.console = {"deathmatch 0", "coop 0"};
    se::company_open(company, se::squad_q2(), files, opt);
    std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, "hall", error);
    CHECK_MSG(map != nullptr, error);
    if (!map) return;
    CHECK_MSG(cl::listen_start(l, baseline(), std::move(map), opt, error), error);
    up = l.rules != nullptr && l.server != nullptr;
  }
  ~Game() {
    while (se::company_remove(company)) {
    }
    if (up) cl::listen_stop(l);
  }
  bool coop() const { return l.server->cvars.find("coop")->on(); }
  void run(int n, const sh::MoveCmd& cmd = {}) {
    for (int f = 0; f < n; f++) se::company_frame(company, l, cmd);
  }
  float apart(int slot) const {
    const sh::Vec3f me = l.server->sv.edicts[1].origin;
    const sh::Vec3f mate = l.server->sv.edicts[static_cast<size_t>(slot) + 1].origin;
    return std::hypot(me.x - mate.x, me.y - mate.y);
  }
};

}  // namespace

TEST(the_window_s_q2_single_player_game_takes_a_sebot_companion_over_the_network) {
  Game g;
  if (!g.up) return;
  std::string error;
  CHECK(!g.coop());
  CHECK_MSG(se::company_add(g.company, g.l, "expert", "escort", error), error);
  CHECK(g.coop() && g.l.companion_coop);
  CHECK(se::company_wait(g.company, g.l));
  g.run(200);
  const se::BotSeat* seat = se::company_seat(g.company, 0);
  CHECK(seat != nullptr && seat->fighter != nullptr && seat->fighter->escort.leader == 0);
  if (seat == nullptr) return;
  // The player walks north a while; the companion keeps up.
  sh::MoveCmd walk;
  walk.forward = 400;
  g.run(160, walk);
  g.run(240);
  CHECK_MSG(g.l.server->sv.edicts[1].origin.y > 200,
            "the player walked to y " + std::to_string(g.l.server->sv.edicts[1].origin.y));
  const float apart = g.apart(seat->c->slot());
  CHECK_MSG(apart < 300, "the companion is " + std::to_string(apart) + " units off");
  // A level change on the same rules: it comes along, set up afresh on the next map.
  CHECK(g.l.rules->console("changelevel next"));
  for (int i = 0; i < 30 && g.l.pending_map.empty(); i++) g.run(1);
  std::unique_ptr<cl::LoadedMap> next = cl::load_named_map(g.files, "next", error);
  CHECK_MSG(next != nullptr, error);
  if (!next) return;
  CHECK_MSG(cl::listen_change(g.l, std::move(next), error), error);
  g.run(30);
  CHECK(g.l.map->name == "next");
  const se::BotSeat* again = se::company_seat(g.company, 0);
  const auto on_next = [&] {
    return again->c->stage() == se::ClientStage::active && again->set_up &&
           again->c->map_file() == "maps/next.bsp";
  };
  for (int f = 0; f < 3000 && !on_next(); f++) g.run(1);
  CHECK_MSG(on_next(), "the companion is not on the next map");
  CHECK(se::company_remove(g.company));  // it says goodbye: the game is single player again
  for (int f = 0; f < 2000 && g.l.companion_coop; f++) g.run(1);
  CHECK(!g.l.companion_coop && !g.coop());
}

// A HELPER works the level near the people rather than at the player's shoulder
// (shooterbots/party.hpp): with nothing left near him in the hall it keeps within the leash.
TEST(a_sebot_helper_joins_q2_s_single_player_game_and_keeps_to_the_people) {
  Game g;
  if (!g.up) return;
  std::string error;
  CHECK_MSG(se::company_add(g.company, g.l, "expert", "helper", error), error);
  CHECK(se::company_wait(g.company, g.l));
  const se::BotSeat* seat = se::company_seat(g.company, 0);
  CHECK(seat != nullptr && seat->work != nullptr);
  if (seat == nullptr) return;
  float farthest = 0;
  for (int i = 0; i < 600; i++) {
    g.run(1);
    farthest = std::max(farthest, g.apart(seat->c->slot()));
  }
  CHECK_MSG(farthest < ge::shooterbots::kPartyLeash,
            "the helper went " + std::to_string(farthest) + " units off");
  CHECK(se::company_on_map(g.company) == 1);
}

// A recording of the single-player game: a companion joining ends that level's entry, and the
// level goes on as Quake II's multiview recording of every player, so a viewer can follow the
// companion's view.
TEST(a_q2_game_s_recording_takes_every_player_s_view_once_a_sebot_companion_joins) {
  Game g;
  if (!g.up) return;
  std::string error;
  g.files.folder = (std::filesystem::temp_directory_path() / "ge_q2_coop_sebot_record").string();
  cl::ListenRecorder r;
  CHECK_MSG(cl::record_open(r, g.l, g.files, "coop1", {}, error), error);
  ge::console::Console con{false};
  const auto play = [&](int frames) {
    for (int i = 0; i < frames; i++) {
      g.run(1);
      cl::record_tick(r, g.l, 1, con);
    }
  };
  play(20);
  CHECK(r.game != nullptr && !r.game->everyone());  // the player's view alone
  CHECK_MSG(se::company_add(g.company, g.l, "expert", "escort", error), error);
  for (int f = 0; f < 3000 && se::company_on_map(g.company) < 1; f++) play(1);
  play(300);
  CHECK(r.game != nullptr && r.game->everyone());  // every player's view
  const std::string path = r.path;
  con.print(cl::record_close(r));
  CHECK_MSG(con.output().back().find("2 levels,") != std::string::npos, con.output().back());
  std::ifstream in(path, std::ios::binary);
  const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), {});
  cl::Demo d;
  CHECK_MSG(cl::open_demo(bytes, d, error), error);
  CHECK(d.series != nullptr && d.multiview_source.empty());  // the player's view alone
  while (cl::next_frame(d, error) == cl::DemoRead::frame) {
  }
  CHECK_MSG(cl::demo_series_next(d, error) == 1, error);
  CHECK(!d.multiview_source.empty());  // every player's: the companion's view followed
  int frames = 0;
  for (; frames < 20 && cl::next_frame(d, error) == cl::DemoRead::frame; frames++) {
  }
  CHECK_MSG(frames == 20, std::to_string(frames) + " " + error);
  CHECK_MSG(cl::mvd2_follow(d, 1, error), error);
  ge::test::clear_dir(g.files.folder);
}
