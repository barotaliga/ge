// QUAKE II'S ROW FOR THE STAGING LAB (labs/stage_hooks.hpp): its map's things are used and broken
// by the calls a player's touch and a shot make (`use`, `map_damage`); one that only a name sets
// off (an explosive no shot harms) is used to break it. A deathmatch has nothing that breaks, so
// the level is served as a co-operative game then.
//
// ge:summary Quake II's hooks for se-stage: place, burn, use and break by its map's own calls
// ge:keywords lab se-stage stage-hooks q2 quake2 map_damage map_use func_explosive ge_burning
// ge:skill labs shooter
#include "shooters_edge/games/q2/net/q2_game_internal.hpp"
#include "shooters_edge/games/q2/server/q2_fight.hpp"
#include "shooters_edge/games/q2/server/q2_map.hpp"
#include "shooters_edge/games/q2/server/q2_map_internal.hpp"
#include "shooters_edge/labs/stage_hooks.hpp"

namespace {

namespace sh = ge::shooter;
namespace sl = shooters_edge::labs;
namespace sv = shooters_edge::server;
namespace qm = shooters_edge::server::detail::q2_map;

constexpr int kEnough = 100000;  // harm that breaks anything

// Null when the rules are a mod's own library.
sv::Q2Server* rules_of(void* state) {
  return sv::q2_of(static_cast<shooters_edge::net::detail::q2_game::Game*>(state)->rules);
}

std::vector<std::string> arm(int) { return {"give all"}; }

void place(void* state, int slot, sh::Vec3f origin, float yaw, float pitch) {
  sv::Q2Server* s = rules_of(state);
  if (s == nullptr) return;
  sv::Q2Player& p = s->players[slot];
  // The map's own placing lifts him 10 units and kills whoever stands there: asked for it far
  // from everyone, then put where he belongs.
  sv::map_place_player(*s, slot, {16000, 16000, 16000}, {pitch, yaw, 0});
  qm::pack(p.move.origin, origin);
  p.move.flags &= ~ge::classic::kSqTimeTeleport;
  p.move.time = 0;
}

void burn(void* state, int slot) {
  sv::Q2Server* s = rules_of(state);
  if (s == nullptr) return;
  const sv::Q2Player& p = s->players[slot];
  sv::fight_effect(*s, "ge_burning", qm::unpack(p.move.origin) + (p.mins + p.maxs) * 0.5f);
}

void near(void* state, int slot, sh::Vec3f at, float radius, bool breaks,
          std::vector<sl::StageTouched>& out) {
  sv::Q2Server* s = rules_of(state);
  if (s == nullptr) return;
  const size_t count = s->entities.size();
  for (size_t i = 0; i < count; ++i) {
    const sv::Q2Entity& e = s->entities[i];
    if (e.gone || e.item >= 0 || e.classname.starts_with("monster_")) continue;
    const bool thing = e.classname.starts_with("func_") || e.classname.starts_with("misc_") ||
                       e.classname.starts_with("target_") || e.classname.starts_with("trigger_");
    const bool led = e.team_master >= 0 && size_t(e.team_master) != i;  // its team's first moves it
    if (!thing || led) continue;
    if (!sl::stage_within(at, radius, e.origin + e.mins, e.origin + e.maxs)) continue;
    const sl::StageTouched touched{e.classname, e.origin + (e.mins + e.maxs) * 0.5f};
    if (!breaks) {
      if (e.classname == "func_explosive" || e.classname == "misc_explobox") continue;  // no press
      qm::use(*s, int(i), slot, 0);
    } else if (!sv::map_damage(*s, int(i), slot, kEnough)) {
      if (touched.what != "func_explosive") continue;
      qm::use(*s, int(i), slot, 0);
    }
    out.push_back(touched);
  }
}

const bool kAdded = sl::add_stage_game({
    .id = "q2",
    .eye = 22,
    .arm = &arm,
    .place = &place,
    .burn = &burn,
    .near = &near,
    .break_server = "deathmatch 0;coop 1",
    .fixture =
        [](const std::filesystem::path& root, std::string& error) {
          return sl::stage_hall(
              root / "baseq2", ge::bsp::Family::v38,
              {{{"classname", "func_door"},
                {"targetname", "gate"},
                {"angle", "-1"},
                {"wait", "30"},
                {"lip", "0"}},
               {{"classname", "func_button"}, {"target", "gate"}, {"angle", "180"}, {"wait", "1"}},
               {{"classname", "func_explosive"}, {"health", "20"}, {"mass", "75"}}},
              error);
        },
});

}  // namespace
