// Whom single player's fire and lightning reach (games/rtcw/server/rtcw_game_fires.hpp): a
// flamethrower held on a character sets it alight after about a second, but not past its range nor
// through a wall; a lit trap burns the player; a tesla strikes the four nearest foes ahead.
//
// ge:summary Test: flamethrower, fire trap, burning zombie and tesla on bodies, near, far, walled
// ge:keywords test rtcw rtcw_fires flamethrower tesla fire-trap zombie flame harm reach
// ge:skill shooter testing
#include <memory>
#include <string>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move_scenarios.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_fires.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_perils.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"

namespace {

namespace br = ge::bsp;
namespace gc = ge::classic;
namespace sv = shooters_edge::server;
using Who = gc::RtcwCastCharacter;

// Open ground; west of the middle a wall stands across x -100. The player is at the middle.
class Range {
 public:
  Range() {
    br::BrushWorld world;
    const float low[2][3] = {{-3000, -3000, -64}, {-116, -500, 0}};
    const float high[2][3] = {{3000, 3000, 0}, {-100, 500, 300}};
    auto& solids = world.models.emplace_back();
    for (int n = 0; n < 2; ++n) solids.push_back(br::box_brush(low[n], high[n]));
    std::vector<uint8_t> bytes;
    std::string why;
    CHECK_MSG(br::write_brush_world(world, &bytes, &why, br::Family::v46), why);
    CHECK_MSG(br::read_bsp(bytes, &map_, &why), why);
    tracer_ = std::make_unique<br::BrushTracer>(map_);
    r.set.map_name = "range";
    r.set.max_clients = 16;
    const std::string level =
        "{\n\"classname\" \"worldspawn\"\n}\n"
        "{\n\"classname\" \"info_player_start\"\n\"origin\" \"0 0 24\"\n}\n";
    CHECK_MSG(sv::rtcw_rules_start(r, level, sv::rtcw_brush_collide(*tracer_), 1000, 3), r.fault);
    CHECK(sv::rtcw_rules_connect(r, 0, "\\name\\BJ", true).empty());
    sv::rtcw_rules_begin(r, 0);
    ps(0).origin[2] = 24.125f;
    sv::rtcw_rules_frame(r, 1000);
    r.game.ents[0].s.team = 1;
    r.campaign.gathering = false;
    r.campaign.mission.leaving = sv::RtcwLeaving::kNone;
  }

  gc::RtcwPlayerState& ps(int slot) { return r.game.clients[size_t(slot)]; }
  gc::RtcwEntityState& told(int slot) { return r.game.ents[size_t(slot)].s; }
  int32_t health(int slot) { return ps(slot).stats[gc::kRtcwStatHealth]; }
  bool alight(int slot) { return told(slot).fire_end > r.game.level_time; }

  void add(int slot, Who who, float x, float y, float yaw = 0) {
    ps(slot) = gc::rtcw_spawn_state({x, y, 24.125f});
    ps(slot).client = slot;
    ps(slot).view_angles[1] = yaw;
    ps(slot).stats[gc::kRtcwStatHealth] = 100;
    sv::RtcwEnt& e = r.game.ents[size_t(slot)];
    e.s.type = gc::kRtcwTypePlayer;
    e.s.number = slot;
    e.r.origin = {x, y, 24.125f};
    e.r.mins = {-gc::kRtcwBoxHalf, -gc::kRtcwBoxHalf, gc::kRtcwBoxLow};
    e.r.maxs = {gc::kRtcwBoxHalf, gc::kRtcwBoxHalf, gc::kRtcwBoxHigh};
    e.r.contents = gc::kRtcwBody;
    e.r.sv_flags = sv::kRtcwSvCast;
    ge::gen3::space_link(r.space, e);
    r.campaign.cast_in[size_t(slot)] = int32_t(r.campaign.casts.size());
    sv::RtcwCampaignCast& cast = r.campaign.casts.emplace_back();
    cast.slot = slot;
    cast.setup.character = who;
  }

  void holds(int slot, int32_t weapon, float yaw) {
    ps(slot).weapon = weapon;
    ps(slot).entity_flags |= gc::kRtcwFlagBurns;
    ps(slot).view_angles[1] = yaw;
  }

  // 50 ms frames until `slot` is alight; ms it took, or `most_ms`.
  int32_t until_alight(int slot, int32_t most_ms) {
    int32_t ran = 0;
    for (; ran < most_ms && !alight(slot); ran += 50) step();
    return ran;
  }
  void step() {
    r.game.level_time += 50;
    sv::rtcw_fires_frame(r);
  }

 private:
  br::Map map_;
  std::unique_ptr<br::BrushTracer> tracer_;
  std::unique_ptr<sv::RtcwGameRules> kept_ = std::make_unique<sv::RtcwGameRules>();

 public:
  sv::RtcwGameRules& r = *kept_;
};

}  // namespace

TEST(rtcw_a_flamethrower_sets_a_character_alight_after_a_second) {
  Range g;
  g.add(1, Who::kSoldier, 200, 0);
  g.holds(0, gc::kRtcwWeaponFlamethrower, 0);
  const int32_t took = g.until_alight(1, 4000);
  CHECK_MSG(took >= 1000 && took <= 1800, std::to_string(took));
  CHECK(!g.alight(0));
}

TEST(rtcw_fire_stops_at_a_wall_and_spares_the_one_made_for_it) {
  Range g;
  g.add(1, Who::kSoldier, -200, 0);
  g.holds(0, gc::kRtcwWeaponFlamethrower, 180);
  CHECK(g.until_alight(1, 3000) == 3000);

  Range open;
  open.add(1, Who::kVenom, 200, 0);
  open.holds(0, gc::kRtcwWeaponFlamethrower, 0);
  CHECK(open.until_alight(1, 3000) == 3000);
  CHECK(open.r.perils[1].heat == 0);
}

TEST(rtcw_a_character_s_fire_lights_the_player_at_once_but_not_from_afar) {
  Range near;
  near.add(1, Who::kVenom, 300, 0);
  near.holds(1, gc::kRtcwWeaponFlamethrower, 180);
  const int32_t took = near.until_alight(0, 3000);
  CHECK_MSG(took <= 700, std::to_string(took));
  CHECK(near.r.perils[0].burner == 1);

  Range far;
  far.add(1, Who::kVenom, 2200, 0);
  far.holds(1, gc::kRtcwWeaponFlamethrower, 180);
  CHECK(far.until_alight(0, 3000) == 3000);
}

TEST(rtcw_a_burning_zombie_breathes_on_the_player) {
  Range g;
  g.add(1, Who::kZombie, 70, 0, 180);
  g.told(1).frame = 1;
  g.told(1).time = 1 << 30;
  const int32_t took = g.until_alight(0, 3000);
  CHECK_MSG(took <= 1200, std::to_string(took));
}

TEST(rtcw_a_tesla_strikes_the_four_nearest_ahead_five_times_a_second) {
  Range g;
  for (int n = 0; n < 5; ++n) g.add(1 + n, Who::kSoldier, 300 + 60.0f * float(n), 60.0f * float(n));
  g.add(6, Who::kSoldier, 0, 300);   // beside
  g.add(7, Who::kSoldier, 1000, 0);  // out of reach
  g.add(8, Who::kSoldier, 200, -40);
  g.told(8).team = 1;  // a friend
  g.holds(0, gc::kRtcwWeaponTesla, 0);
  g.r.game.level_time = 2000;
  sv::rtcw_fires_frame(g.r);
  for (int slot = 1; slot <= 4; ++slot)
    CHECK_MSG(g.health(slot) == 92, std::to_string(g.health(slot)));
  for (int slot = 5; slot <= 8; ++slot) CHECK(g.health(slot) == 100);
  g.step();
  CHECK_MSG(g.health(1) == 92, std::to_string(g.health(1)));
  for (int n = 0; n < 3; ++n) g.step();
  CHECK_MSG(g.health(1) == 84, std::to_string(g.health(1)));
}
