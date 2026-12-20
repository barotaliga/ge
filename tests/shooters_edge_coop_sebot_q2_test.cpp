// Tests: a sebot client as the companion of the window's Quake II single-player game
// (client/listen.hpp's `listen_company_port`). The game turns cooperative while the companion
// plays and opens its own port for it; a sebot client of `--coop=escort` joins over the
// network, takes the window's player for its leader and keeps near him as he walks off; once it
// leaves the game is single player again.
//
// ge:summary Tests: a sebot companion in the window's Quake II single-player game
// ge:keywords test coop co-op sebot companion escort q2 single-player listen_company_port
// ge:skill bots testing
// test-links: bot_company
#include <cmath>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "bot/q2/squad_q2.hpp"
#include "bot/squad/company.hpp"
#include "brush/write.hpp"
#include "check.hpp"
#include "shooters_edge/client/files.hpp"
#include "shooters_edge/client/listen.hpp"
#include "shooters_edge/net/module_listen.hpp"
#include "vfs/pak.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace se = shooters_edge::net;
namespace br = ge::brush;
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

const ge::progs::Progs& baseline() {
  static const ge::progs::Progs p = [] {
    ge::progs::Progs out;
    std::string error;
    CHECK_MSG(cl::baseline_progs(out, error), error);
    return out;
  }();
  return p;
}

}  // namespace

TEST(the_window_s_q2_single_player_game_takes_a_sebot_companion_over_the_network) {
  std::string error;
  const std::vector<uint8_t> hall = brush_hall();
  std::vector<uint8_t> pak;
  CHECK_MSG(ge::vfs::write_pak({{"maps/hall.bsp", hall}}, &pak, &error), error);
  cl::SearchPath files;
  CHECK(cl::add_archive(files, "pak0.pak", pak, error));
  se::Company company;
  cl::ListenOptions opt = se::game_listen_options("q2");
  opt.console = {"deathmatch 0", "coop 0"};
  se::company_open(company, se::squad_q2(), files, opt);
  cl::Listen l;
  std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, "hall", error);
  CHECK_MSG(map != nullptr, error);
  if (!map) return;
  CHECK_MSG(cl::listen_start(l, baseline(), std::move(map), opt, error), error);
  if (l.rules == nullptr || l.server == nullptr) return;
  const auto coop = [&] { return l.server->cvars.find("coop")->on(); };
  CHECK(!coop());
  CHECK_MSG(se::company_add(company, l, "expert", "escort", error), error);
  CHECK(coop() && l.companion_coop);
  CHECK(se::company_wait(company, l));
  for (int f = 0; f < 200; f++) se::company_frame(company, l, {});
  const se::BotSeat* seat = se::company_seat(company, 0);
  CHECK(seat != nullptr && seat->fighter != nullptr && seat->fighter->escort.leader == 0);
  if (seat == nullptr) return;
  // The player walks north a while; the companion keeps up.
  sh::MoveCmd walk;
  walk.forward = 400;
  for (int f = 0; f < 160; f++) se::company_frame(company, l, walk);
  for (int f = 0; f < 240; f++) se::company_frame(company, l, {});
  const sh::Vec3f me = l.server->sv.edicts[1].origin;
  const int slot = seat->c->slot();
  const sh::Vec3f mate = l.server->sv.edicts[static_cast<size_t>(slot) + 1].origin;
  CHECK_MSG(me.y > 200, "the player walked to y " + std::to_string(me.y));
  const float apart = std::hypot(me.x - mate.x, me.y - mate.y);
  CHECK_MSG(apart < 300, "the companion is " + std::to_string(apart) + " units off");
  CHECK(se::company_remove(company));  // it says goodbye: the game is single player again
  for (int f = 0; f < 2000 && l.companion_coop; f++) se::company_frame(company, l, {});
  CHECK(!l.companion_coop && !coop());
  cl::listen_stop(l);
}
