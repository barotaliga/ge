// A barrel burnt in a match: it and the lid off it say that they smoke, and the server blows none.
//
// ge:summary Test: a Wolfenstein match's burnt barrel and its lid flagged to smoke at each client
// ge:keywords test rtcw match props_flamebarrel burnt-barrel lid smoke flag
// ge:skill shooter testing
#include <algorithm>

#include "check.hpp"
#include "rtcw_match_field.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_breaks.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_told.hpp"

namespace {

namespace gc = ge::classic;
namespace sv = shooters_edge::server;

}  // namespace

TEST(a_burnt_barrel_and_its_lid_smoke_by_their_flag) {
  rtcw_test::RtcwMatchField f(
      R"({ "classname" "worldspawn"}
         { "classname" "team_CTF_redspawn" "origin" "0 0 24"}
         { "classname" "team_CTF_bluespawn" "origin" "0 100 24"}
         { "classname" "props_flamebarrel" "origin" "-500 0 1" "spawnflags" "1"})",
      "red", "blue");
  f.frames(200);
  CHECK(f.rules->furnishings.all.size() == 1);
  if (f.rules->furnishings.all.empty()) return;
  const int32_t at = f.rules->furnishings.all[0].entity;
  const auto& barrel = f.rules->game.ents[size_t(at)];
  CHECK(barrel.s.flags == 0);
  sv::rtcw_break_harm(*f.rules, at, 0, 500, gc::kRtcwDeathMachinegun);
  f.frames(100);
  CHECK(barrel.s.flags == gc::kRtcwMpFlagSmokesBlack && barrel.r.linked);
  CHECK(f.rules->missiles.size() == 1);
  if (!f.rules->missiles.empty()) {
    const auto& lid = f.rules->game.ents[size_t(f.rules->missiles[0].entity)];
    CHECK((lid.s.flags & gc::kRtcwMpFlagSmokesBlack) != 0);
  }
  f.frames(500);
  CHECK(f.rules->furnishings.all[0].puffs <= 0);
}
