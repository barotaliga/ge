// QUAKE III ARENA'S ROW FOR THE STAGING LAB (labs/stage_hooks.hpp): its things are used and harmed
// by the rules' own calls. The game has nothing that shatters; what harm reaches in its maps (a
// button or a door with health, a gun left standing in a mine) answers as it would to a shot.
//
// ge:summary Quake III Arena's hooks for se-stage: place, burn, use and harm by its rules' calls
// ge:keywords lab se-stage stage-hooks q3 quake3 q3_use q3_damage q3_set_alight func_button
// ge:skill labs shooter
#include "gen3/space.hpp"
#include "shooters_edge/games/q3/defs/q3_player_entity.hpp"
#include "shooters_edge/games/q3/net/q3_dedicated.hpp"
#include "shooters_edge/games/q3/net/q3_serve.hpp"
#include "shooters_edge/games/q3/server/q3_game.hpp"
#include "shooters_edge/games/q3/server/q3_lent_wear.hpp"
#include "shooters_edge/games/q3/server/q3_rules.hpp"
#include "shooters_edge/labs/stage_hooks.hpp"

namespace {

namespace gc = ge::classic;
namespace sh = ge::shooter;
namespace sl = shooters_edge::labs;
namespace sv = shooters_edge::server;

constexpr int32_t kEnough = 100000;  // harm that breaks anything
constexpr int32_t kAlightMs = 150;   // a tenth of a second and the frame after it

sv::Q3Game& rules_of(void* state) { return *shooters_edge::net::q3_dedicated_serve(state).game; }

std::vector<std::string> arm(int) { return {"give all"}; }

void place(void* state, int slot, sh::Vec3f origin, float yaw, float pitch) {
  sv::Q3Game& g = rules_of(state);
  sv::Q3Ent& e = g.ents[slot];
  gc::Q3PlayerState& ps = g.client_of(e).ps;
  sv::q3_unlink(g.space, e);
  gc::q3_put(ps.origin, origin);
  gc::q3_put(ps.velocity, {});
  ps.entity_flags ^= gc::kQ3EfTeleportBit;
  sv::q3_set_view_angle(g, e, {pitch, yaw, 0});
  gc::q3_player_to_entity(ps, e.s, true);
  e.r.origin = origin;
  sv::q3_link(g.space, e);
}

void burn(void* state, int slot) {
  sv::Q3Game& g = rules_of(state);
  sv::q3_set_alight(g, g.ents[slot], kAlightMs);
}

void near(void* state, int slot, sh::Vec3f at, float radius, bool breaks,
          std::vector<sl::StageTouched>& out) {
  sv::Q3Game& g = rules_of(state);
  for (int32_t n = g.level.max_clients; n < g.level.entity_count; ++n) {
    sv::Q3Ent& e = g.ents[n];
    if (!e.in_use || e.never_free || (e.flags & sv::kQ3FlTeamSlave) != 0) continue;
    if (!e.r.linked || !sl::stage_within(at, radius, e.r.absmin, e.r.absmax)) continue;
    if (breaks ? !e.take_damage : e.use == sv::Q3Use::none || e.use == sv::Q3Use::item) continue;
    const sl::StageTouched touched{std::string(e.class_name), (e.r.absmin + e.r.absmax) * 0.5f};
    if (breaks)
      sv::q3_damage(g, e, {.damage = kEnough, .inflictor = slot, .attacker = slot});
    else
      sv::q3_use(g, e, slot);
    out.push_back(touched);
  }
}

const bool kAdded = sl::add_stage_game({
    .id = "q3",
    .eye = 26,
    .arm = &arm,
    .place = &place,
    .burn = &burn,
    .near = &near,
    .sign_typed = true,
    .armour = "give armor",
    .word_gap = 1.1,  // more than a line a second is dropped
    .fixture =
        [](const std::filesystem::path& root, std::string& error) {
          return sl::stage_hall(
              root / "baseq3", ge::bsp::Family::v46,
              {{{"classname", "func_door"},
                {"targetname", "gate"},
                {"angle", "-1"},
                {"wait", "30"},
                {"lip", "0"}},
               {{"classname", "func_button"}, {"target", "gate"}, {"angle", "180"}, {"wait", "1"}},
               {{"classname", "func_button"}, {"health", "1"}, {"angle", "90"}, {"wait", "1"}}},
              error);
        },
});

}  // namespace
