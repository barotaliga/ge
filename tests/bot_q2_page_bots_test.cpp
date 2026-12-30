// bot/squad/page_bots.hpp with Quake II's row: a Quake II match hosted in one process as the hub's
// Play page hosts it takes bots at the page's button, they learn the map from the page's files, and
// the player's `ready` begins the match.
//
// ge:summary Test: Quake II's bots added to a match a page hosts, and the match begun by `ready`
// ge:keywords test page_bots q2 quake-ii addbot play-in-browser lobby warmup
// ge:skill bots net testing
// test-links: bot_page bot_games
#include <memory>
#include <string>
#include <vector>

#include "bot/squad/page_bots.hpp"
#include "bot/squad/squad_games.hpp"
#include "brush/write.hpp"
#include "check.hpp"
#include "shooters_edge/net/module_listen.hpp"
#include "shooters_edge/server/lobby.hpp"
#include "vfs/pak.hpp"

namespace br = ge::brush;
namespace cl = shooters_edge::client;
namespace se = shooters_edge::net;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;

namespace {

br::WorldBrush box(float x0, float y0, float z0, float x1, float y1, float z1) {
  const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
  return br::box_brush(lo, hi, sh::kSqSolid, "world/wall");
}

br::Entity entity(std::vector<std::pair<std::string, std::string>> pairs) {
  br::Entity e;
  e.pairs = std::move(pairs);
  return e;
}

// A walled hall with four deathmatch spots, a rocket launcher and rockets: the map's bytes.
std::vector<uint8_t> hall() {
  br::BrushWorld w;
  w.models.resize(1);
  auto& m = w.models[0];
  m.push_back(box(-512, -512, -16, 512, 512, 0));
  m.push_back(box(-528, -512, -16, -512, 512, 256));
  m.push_back(box(512, -512, -16, 528, 512, 256));
  m.push_back(box(-528, 512, -16, 528, 528, 256));
  m.push_back(box(-528, -528, -16, 528, -512, 256));
  w.entities.push_back(entity({{"classname", "worldspawn"}}));
  for (const char* at : {"-300 -300 24", "300 300 24", "-300 300 24", "300 -300 24"})
    w.entities.push_back(
        entity({{"classname", "info_player_deathmatch"}, {"origin", at}, {"angle", "0"}}));
  w.entities.push_back(entity({{"classname", "weapon_rocketlauncher"}, {"origin", "0 0 16"}}));
  w.entities.push_back(entity({{"classname", "ammo_rockets"}, {"origin", "64 0 16"}}));
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_brush_world(w, &bytes, &error), error);
  return bytes;
}

}  // namespace

TEST(quake_iis_bots_join_a_pages_match_and_ready_begins_it) {
  std::string error;
  std::vector<uint8_t> pak;
  CHECK_MSG(ge::vfs::write_pak({{"maps/hall.bsp", hall()}}, &pak, &error), error);
  cl::SearchPath files;
  CHECK_MSG(cl::add_archive(files, "hall.pak", std::move(pak), error), error);
  ge::progs::Progs progs;
  CHECK_MSG(cl::baseline_progs(progs, error), error);

  se::PageBots bots;  // before the match: a closing match still sends on the bots' network
  cl::Listen l;
  cl::ListenOptions opt = se::game_listen_options("q2");
  opt.files = &files;
  opt.lobby = true;
  opt.lobby_settings.min_players = 1;
  opt.lobby_settings.countdown_s = 1;
  opt.lobby_settings.warm_on_join = true;
  se::page_bots_open(bots, se::squad_game("q2"), files, opt);
  std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, "hall", error);
  CHECK_MSG(map != nullptr, error);
  CHECK_MSG(cl::listen_start(l, progs, std::move(map), opt, error), error);
  cl::listen_lobby(l, "warmup");

  CHECK_MSG(se::page_bots_add(bots, l, "", error), error);
  CHECK_MSG(se::page_bots_add(bots, l, "", error), error);
  const auto run = [&](int s) {
    for (int i = 0; i < s * 50; i++) se::page_bots_advance(bots, l, 0.02, {});
  };
  run(5);
  int on = 0;
  for (const auto& s : bots.team->seats) on += s->set_up ? 1 : 0;
  CHECK_MSG(on == 2, std::to_string(on) + " of 2 bots play");
  CHECK(l.room != nullptr);
  if (l.room == nullptr) return;
  CHECK(l.room->lobby.phase != sv::LobbyPhase::match);  // the player is not ready yet
  cl::listen_lobby(l, "ready");
  run(4);
  CHECK(l.room->lobby.phase == sv::LobbyPhase::match);
}
