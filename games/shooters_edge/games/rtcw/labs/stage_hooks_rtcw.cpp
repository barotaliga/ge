// RETURN TO CASTLE WOLFENSTEIN'S ROW FOR THE STAGING LAB (labs/stage_hooks.hpp): a served match,
// its bodies all on the Axis side, its things used and harmed by the rules' own calls. The camera
// stays among the watchers, who are drawn to nobody. A level of the campaign is staged as a match
// too when there are bodies in it (`--server="g_gametype 5"`): the campaign lets one player in.
//
// ge:summary Return to Castle Wolfenstein's hooks for se-stage: place, burn, use and break
// ge:keywords lab se-stage stage-hooks rtcw rtcw_use_entity rtcw_break_harm fire_end func_explosive
// ge:skill labs shooter
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "gen3/space.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo_play.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_classes.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_server_game.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_bodies.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_breaks.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/labs/stage_hooks.hpp"

namespace {

namespace gc = ge::classic;
namespace sh = ge::shooter;
namespace sl = shooters_edge::labs;
namespace sv = shooters_edge::server;

constexpr int32_t kEnough = 100000;   // harm that breaks anything
constexpr int32_t kAlightMs = 1100;   // a fire that ends within the second is drawn going out
constexpr int32_t kTeleported = 0x4;  // turns over whenever a body jumps to another place

constexpr size_t kSide = 3;  // of a player's lasting numbers

sv::RtcwGameRules& rules_of(void* state) { return shooters_edge::net::rtcw_server_rules(state); }

// A soldier of the Axis: who is on no side holds nothing.
void take_side(sv::RtcwGameRules& r, int slot) {
  const int32_t team = r.seats[size_t(slot)].team;
  if (team != sv::kRtcwTeamAxis && team != sv::kRtcwTeamAllies)
    sv::rtcw_rules_typed(r, slot, {"team", "r", "0", "0", "0", "0", "0"});
}

constexpr const char* kTakeSide = "team r 0 0 0 0 0";

// A gun is asked for with the side: the heavy ones only a soldier holds, and none is given later.
std::vector<std::string> arm(int key) {
  static constexpr std::pair<int, gc::RtcwMpGun> kGuns[] = {
      {gc::kRtcwMpWeaponMauser, gc::kRtcwMpGunMauser},
      {gc::kRtcwMpWeaponPanzerfaust, gc::kRtcwMpGunPanzerfaust},
      {gc::kRtcwMpWeaponVenom, gc::kRtcwMpGunVenom},
      {gc::kRtcwMpWeaponFlamethrower, gc::kRtcwMpGunFlamethrower},
      {gc::kRtcwMpWeaponThompson, gc::kRtcwMpGunThompson},
      {gc::kRtcwMpWeaponSten, gc::kRtcwMpGunSten},
  };
  const auto* const gun = std::ranges::find(kGuns, key, &std::pair<int, gc::RtcwMpGun>::first);
  if (gun == std::end(kGuns)) return {kTakeSide, "give all"};
  return {"team r 0 " + std::to_string(gun->second) + " 0 0 0 0", "give all"};
}

void place(void* state, int slot, sh::Vec3f origin, float yaw, float pitch) {
  sv::RtcwGameRules& r = rules_of(state);
  if (slot > 0 && !r.game.single()) take_side(r, slot);
  if (!r.game.single()) {  // past the warmup's count, through which nothing hurts
    r.rounds.stage = sv::RtcwStage::kFight;
    r.match.count_ends_ms = 0;
  }
  sv::RtcwEnt& e = r.game.ents[size_t(slot)];
  gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  ge::gen3::space_unlink(r.space, e);
  const float at[3] = {origin.x, origin.y, origin.z};
  for (size_t i = 0; i < 3; ++i) ps.origin[i] = e.s.origin[i] = at[i], ps.velocity[i] = 0;
  ps.entity_flags ^= kTeleported;
  // Some signs are told to a player's own side alone: the camera, on none, counts as the bodies'.
  if (slot == 0) ps.persistant[kSide] = sv::kRtcwTeamAxis;
  sv::rtcw_turn_view(r, slot, {pitch, yaw, 0});
  // A side taken late gives a new body. The camera on a side is one who stands and can be hurt.
  if (slot > 0) r.campaign.marks[size_t(slot)].unharmed = true;
  ps.powerups[gc::kRtcwPowerInvulnerable] = 0;  // the shield of one who has just entered
  e.r.origin = origin;
  sv::rtcw_show_player(r, slot, true);
}

void burn(void* state, int slot) {
  sv::RtcwGameRules& r = rules_of(state);
  gc::RtcwEntityState& s = r.game.ents[size_t(slot)].s;
  const int32_t now = r.game.level_time;
  if (s.fire_end < now) s.fire_start = now;
  s.fire_end = now + kAlightMs;
}

void near(void* state, int slot, sh::Vec3f at, float radius, bool breaks,
          std::vector<sl::StageTouched>& out) {
  sv::RtcwGameRules& r = rules_of(state);
  for (int32_t n = sv::kRtcwSpFirstEntity; n < r.entity_count; ++n) {
    const sv::RtcwEnt& e = r.game.ents[size_t(n)];
    if (!e.r.linked || !sl::stage_within(at, radius, e.r.absmin, e.r.absmax)) continue;
    const sl::StageTouched touched{r.game.sp[size_t(n)].class_name,
                                   (e.r.absmin + e.r.absmax) * 0.5f};
    if (touched.what.empty()) continue;
    if (breaks) {
      if (!sv::rtcw_break_frail(r, n)) continue;
      sv::rtcw_break_harm(r, n, slot, kEnough, gc::kRtcwDeathUnknown);
    } else {
      if (r.game.sp[size_t(n)].item != 0 || sv::rtcw_break_frail(r, n)) continue;
      const int32_t before = r.breaks.unanswered;
      sv::rtcw_use_entity(r, n, slot);
      if (r.breaks.unanswered != before) continue;
    }
    out.push_back(touched);
  }
}

// The game's own flames, drawn from each body's fire and told by no effect's name.
int alight(const shooters_edge::client::DemoState& seen) {
  const auto* view =
      dynamic_cast<const shooters_edge::client::RtcwDemoView*>(seen.module_view.get());
  if (view == nullptr) return 0;
  return static_cast<int>(std::ranges::count_if(
      view->scene.figures, [](const auto& figure) { return figure.alight > 0; }));
}

const bool kAdded = sl::add_stage_game({
    .id = "rtcw",
    .eye = 40,
    .arm = &arm,
    .place = &place,
    .burn = &burn,
    .near = &near,
    .sign_typed = true,
    .armour = kTakeSide,  // who watches is on no side: he floats and nothing harms him
    .word_gap = 1.1,      // more than a line a second is dropped
    .alight = &alight,
    .fixture =
        [](const std::filesystem::path& root, std::string& error) {
          std::string map = sl::stage_hall(
              root / "main", ge::bsp::Family::v46,
              {{{"classname", "func_door"},
                {"targetname", "gate"},
                {"angle", "-1"},
                {"wait", "30"},
                {"lip", "0"}},
               {{"classname", "func_button"}, {"target", "gate"}, {"angle", "180"}, {"wait", "1"}},
               {{"classname", "func_explosive"}, {"health", "20"}, {"mass", "75"}}},
              error);
          if (map.empty()) return map;
          // By its name a match's: the campaign lets one player in.
          const std::filesystem::path maps = root / "main" / "maps";
          std::error_code ec;
          std::filesystem::rename(maps / (map + ".bsp"), maps / ("mp_" + map + ".bsp"), ec);
          if (ec) error = "cannot name the level a match's: " + ec.message();
          return ec ? std::string() : "mp_" + map;
        },
});

}  // namespace
