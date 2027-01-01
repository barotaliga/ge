// Tests: the hits a player dealt (games/shooters_edge/games/q1/server/hits_dealt.hpp) read off a
// program that keeps no such field, as Quake's own campaign and a mod: what its T_Damage took of
// another player is told to the one who shot, once, and to nobody for a blow on himself, on a
// teammate or one that took nothing.
//
// ge:summary Tests: a program's T_Damage watched: who is told of a hit, how much, and when nobody
// ge:keywords test hits-dealt t_damage watch hit-marker teammate hit_dealt_event
// ge:skill shooter testing
#include "shooters_edge/games/q1/server/hits_dealt.hpp"

#include <memory>
#include <string>

#include "check.hpp"
#include "quakec/vm.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "shooters_edge/games/q1/server/mod_match.hpp"
#include "shooters_edge/games/q1/server/test_mod.hpp"

namespace cl = shooters_edge::client;
namespace sv = shooters_edge::server;
namespace pg = ge::quakec;

TEST(a_programs_own_damage_tells_the_player_who_dealt_it) {
  pg::Progs mod;
  std::string error;
  CHECK_MSG(sv::build_test_mod(mod, error), error);
  auto map = std::make_unique<cl::LoadedMap>();
  map->name = map->spec.name = "arena";
  map->spec.models = sv::arena_models();
  map->spec.entities = sv::kStubEntities;
  cl::Listen l;
  CHECK_MSG(cl::listen_start(l, mod, std::move(map), shooters_edge::net::listen_options(), error),
            error);
  sv::QcServer& s = *sv::qc_of(*l.rules);
  s.clients[1].active = true;  // another player, stood in for
  const int health = s.q.layout->f.health;
  const int fn = pg::find_function(mod, "T_Damage");
  CHECK(fn > 0);
  // The points told to each player for a blow of `points` by `attacker` on `target`.
  const auto blow = [&](int target, int attacker, float points) {
    *pg::entity_field(s.q.vm, target, health) = pg::as_word(100);
    const int who[] = {target, attacker, attacker};
    for (int i = 0; i < 3; i++)
      s.q.vm.globals[static_cast<size_t>(pg::parm(i))] =
          static_cast<uint32_t>(who[i] * s.q.vm.entity_bytes);
    pg::set_global_float(s.q.vm, pg::parm(3), points);
    CHECK(pg::call_function(s.q.vm, fn));
    s.out.events.clear();
    sv::tell_hits(s);
    std::string told;
    for (const sv::NetEvent& ev : s.out.events)
      if (ev.text == sv::kHitDealt)
        told += std::to_string(ev.to) + ":" + std::to_string(static_cast<int>(ev.values[0])) + " ";
    return told;
  };
  CHECK_MSG(blow(2, 1, 9) == "1:9 ", blow(2, 1, 9));
  CHECK(blow(1, 2, 30) == "2:30 ");
  CHECK(blow(1, 1, 9).empty());  // himself
  CHECK(blow(2, 1, 0).empty());  // nothing taken
  CHECK(blow(2, 0, 9).empty());  // the world's
  s.cvars.set("teamplay", "2", ge::console::Source::local);
  s.clients[0].userinfo = {{"team", "red"}};
  s.clients[1].userinfo = {{"team", "red"}};
  CHECK(blow(2, 1, 9).empty());  // a teammate
  s.clients[1].userinfo = {{"team", "blue"}};
  CHECK(blow(2, 1, 9) == "1:9 ");
}
