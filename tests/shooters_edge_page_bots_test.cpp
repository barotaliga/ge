// bot/squad/page_bots.hpp: a match hosted in one process with bots added by a button: one, then
// another who is no mate of the first, both ready on their own, the match begun with the player's
// `ready`, and none taken once it runs.
//
// ge:summary Test: bots added to a match a page hosts, strangers to each other, on one map learnt
// ge:keywords test page_bots addbot play-in-browser strangers lobby warmup
// ge:skill bots net testing
#include "bot/squad/page_bots.hpp"

#include <memory>
#include <string>

#include "bot/q1/match.hpp"
#include "bot/q1/squad_q1.hpp"
#include "check.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "shooters_edge/server/lobby.hpp"
#include "vfs/pak.hpp"

namespace cl = shooters_edge::client;
namespace se = shooters_edge::net;
namespace sv = shooters_edge::server;

TEST(bots_join_a_pages_match_at_a_button_and_the_match_begins) {
  std::string error;
  std::vector<uint8_t> bsp, pak;
  CHECK_MSG(se::team_halls_bsp(bsp, error), error);
  CHECK_MSG(ge::vfs::write_pak({{"maps/halls.bsp", bsp}}, &pak, &error), error);
  cl::SearchPath files;
  CHECK_MSG(cl::add_archive(files, "halls.pak", std::move(pak), error), error);
  ge::quakec::Progs progs;
  CHECK_MSG(cl::baseline_progs(progs, error), error);

  se::PageBots bots;  // before the match: a closing match still sends on the bots' network
  cl::Listen l;
  cl::ListenOptions opt = se::listen_options();
  opt.files = &files;
  opt.lobby = true;
  opt.lobby_settings.min_players = 1;
  opt.lobby_settings.countdown_s = 1;
  opt.lobby_settings.warm_on_join = true;
  se::page_bots_open(bots, &se::squad_q1(), files, opt);
  std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, "halls", error);
  CHECK_MSG(map != nullptr, error);
  CHECK_MSG(cl::listen_start(l, progs, std::move(map), opt, error), error);

  CHECK_MSG(se::page_bots_add(bots, l, "", error), error);
  const auto run = [&](int s) {
    for (int i = 0; i < s * 50; i++) se::page_bots_advance(bots, l, 0.02, {});
  };
  const auto on = [&] {
    int n = 0;
    for (const auto& s : bots.team->seats) n += s->set_up ? 1 : 0;
    return n;
  };
  run(3);
  CHECK(on() == 1);
  CHECK_MSG(se::page_bots_add(bots, l, "expert", error), error);
  run(3);
  CHECK(on() == 2 && se::page_bots_count(bots) == 2);
  CHECK(bots.team->maps == 1);  // learnt once
  const auto& a = *bots.team->seats[0];
  const auto& b = *bots.team->seats[1];
  // A free for all: no two bots are mates (a bot with no team has none).
  CHECK(a.name != b.name && a.c->team().empty() && b.c->team().empty());
  CHECK(a.fighter->team.empty() && b.fighter->team.empty());
  CHECK(l.room->lobby.phase != sv::LobbyPhase::match);  // the player is not ready yet

  cl::listen_lobby(l, "ready");
  run(4);
  CHECK(l.room->lobby.phase == sv::LobbyPhase::match);
  CHECK(!se::page_bots_add(bots, l, "", error));
  CHECK(error.find("warmup") != std::string::npos);
  CHECK(se::page_bots_count(bots) == 2);
}
