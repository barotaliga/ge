// A remixed weapon's hit told by name (classic/told_shot.hpp): the name taken apart, what a viewer
// that knows no such name is sent for it, and the word carried over Quake II's wire.
//
// ge:summary A remixed weapon's told hit: its name, its stand-ins, Quake II's wire
// ge:keywords told_shot q2_told_te qw_temp_entity quake2-told-shot temp_entity remix
// ge:skill classic testing
#include <cstdint>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/classic/told_shot.hpp"
#include "shooters_edge/games/q2/client/q2_demo_dm2_internal.hpp"
#include "shooters_edge/games/q2/defs/q2_told_shot.hpp"
#include "shooters_edge/games/q2/server/q2_wire.hpp"
#include "shooters_edge/server/messages.hpp"

namespace cl = shooters_edge::client;
namespace sv = shooters_edge::server;
namespace gc = ge::classic;

TEST(a_told_shots_name_is_taken_apart) {
  const gc::ToldShot shot = gc::told_shot("q3_flesh7");
  CHECK(shot.end == gc::ShotEnd::flesh && shot.weapon == 7 && shot.game == "q3");
  CHECK(gc::told_shot("rtcw_wall12").weapon == 12);
  CHECK(gc::told_name("rtcw", gc::ShotEnd::wall, 12) == "rtcw_wall12");
  CHECK(gc::told_name("rtcw", gc::ShotEnd::wall, 0).empty());
  for (const char* other : {"", "q3_", "q3_wall", "q3_wall0", "q3_wallx", "q3_wall123", "_wall2",
                            "q9_wall2", "q3_railtrail", "q1_gunshot", "te_gunshot"})
    CHECK_MSG(gc::told_shot(other).end == gc::ShotEnd::none, other);
}

TEST(a_viewer_without_the_names_is_sent_the_played_games_own) {
  uint8_t kind = 99;
  CHECK(sv::qw_temp_entity("q3_wall2", kind) && kind == 2);
  CHECK(sv::qw_temp_entity("q3_flesh2", kind) && kind == 12);
  CHECK(sv::qw_temp_entity("q3_spark8", kind) && kind == 0);
  CHECK(sv::qw_temp_entity("q3_burst5", kind) && kind == 3);
  CHECK(std::string(gc::q2_told_te(gc::told_shot("q3_wall3"))) == "te_shotgun");
  CHECK(std::string(gc::q2_told_te(gc::told_shot("q3_burst4"))) == "te_grenade_explosion");
  CHECK(gc::q2_told_te({}) == nullptr);
}

TEST(quake_iis_wire_carries_whose_shot_it_was_to_our_client_alone) {
  sv::NetEvent e;
  e.kind = sv::EventKind::point_effect;
  e.origin = {8, 16, 24};
  e.values[0] = -1;
  e.text = "q3_wall2";
  std::vector<uint8_t> stock, ours;
  CHECK(sv::q2_write_effect(stock, e, false) && sv::q2_write_effect(ours, e, true));
  CHECK(ours.size() == stock.size() + 4 && stock[1] == 0);  // a gunshot of Quake II's
  for (const bool told : {false, true}) {
    const std::vector<uint8_t>& bytes = told ? ours : stock;
    cl::DemoState s;
    cl::DemoMsg m{std::span<const uint8_t>(bytes).subspan(1)};
    std::string error;
    CHECK_MSG(cl::detail::q2_demo_dm2::temp_entity(s, m, error), error);
    CHECK(s.effects.size() == 1);
    if (s.effects.empty()) continue;
    const cl::DemoEffect& back = s.effects[0];
    CHECK(back.kind == cl::DemoEffectKind::gunshot && back.at.x == 8 && back.way.x == -1);
    CHECK(back.told.weapon == (told ? 2 : 0));
    CHECK((back.told.end == gc::ShotEnd::wall) == told);
  }
}
