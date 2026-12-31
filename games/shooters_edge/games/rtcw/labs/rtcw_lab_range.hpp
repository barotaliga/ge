// RETURN TO CASTLE WOLFENSTEIN ON THE SHOOTER'S GUN RANGE (shooter/gun_range.hpp): its campaign and
// a match of it, each with a player on the mark in slot 0 and a body in slot 1, driven a command at
// a time. The labs `gun-range-rtcw` (guns always full and cold) and `rtcw-weapons` (guns left to
// run dry and hot) share it. Header-only, beside its labs.
//
//   RtcwLabRange range;
//   std::string why = rtcw_range_open(range);           // empty when both games started
//   rtcw_range_arm(range, {.match = true, .weapon = gc::kRtcwMpWeaponMp40});
//   bool fired = rtcw_range_command(range, true);       // the trigger held for one command
//
// ge:summary Return to Castle Wolfenstein's rules on the gun range: the marks, a command at a time
// ge:keywords rtcw lab gun-range range rtcw_range_open rtcw_range_arm rtcw_range_command
// ge:skill shooter labs
// ge:test tests/shooter_gun_range_test.cpp
#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <string>

#include "bsp/map.hpp"
#include "bsp/trace.hpp"
#include "shooter/gun_range.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_arms.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_bodies.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"

namespace shooters_edge::labs {

namespace gc = ge::classic;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;

// The lengths of the commands the game's own client sent as it was measured (11 ms on the whole, 90
// pictures a second), over and over: a gun fires at the end of the command its wait is over in, so
// the lengths are in its pace and in how steady the aim gets between two rounds. One in a hundred
// was out of turn as the client's clock was put right, which keeps the round and the lengths from
// falling into step. A frame of the server each 50 ms.
inline constexpr int32_t kRtcwRangeCommandMs[] = {9, 9, 12, 12, 12, 9, 12, 12, 12};
inline int32_t rtcw_range_command_ms(size_t sent) {
  constexpr size_t kTurn = 100;
  const size_t n = sent % kTurn;
  if (n == kTurn - 1) return (sent / kTurn) % 2 == 0 ? 12 : 9;
  return kRtcwRangeCommandMs[n % std::size(kRtcwRangeCommandMs)];
}
inline constexpr int32_t kRtcwRangeLongestMs = 12, kRtcwRangeFrameMs = 50, kRtcwRangeBegins = 1000;
inline constexpr int32_t kRtcwRangeSound = 5000;  // the health both are put back to

// One of the two games on the range: the shooter in slot 0, the body in slot 1.
struct RtcwLabGame {
  std::unique_ptr<sv::RtcwGameRules> r;
  int32_t told = kRtcwRangeBegins, framed = kRtcwRangeBegins;
  size_t sent = 0;
};

// What is in the shooter's hands and who stands where.
struct RtcwRangeHold {
  bool match = false;  // a match's gun, by its number there; else the campaign's
  int32_t weapon = 0;
  bool body = false;      // the body in the line of fire
  bool runs_dry = false;  // the clip and the barrel are left as they are; the pockets stay full
};

struct RtcwLabRange {
  std::shared_ptr<const ge::bsp::Map> map;
  std::unique_ptr<ge::bsp::BrushTracer> tracer;
  std::array<RtcwLabGame, 2> games;  // the campaign, a match
  RtcwRangeHold hold;

  RtcwLabGame& game() { return games[hold.match ? 1 : 0]; }
};

// One of the two started; the reason when it does not.
inline std::string rtcw_range_start(RtcwLabRange& range, bool match) {
  RtcwLabGame& game = range.games[match ? 1 : 0];
  game.r = std::make_unique<sv::RtcwGameRules>();
  sv::RtcwGameRules& r = *game.r;
  r.set.map_name = "range";
  r.set.max_clients = 8;
  if (match) {
    r.set.release = gc::RtcwRelease::kMulti;
    r.set.game_type = gc::kRtcwGameObjective;
  }
  std::string level = "{\n\"classname\" \"worldspawn\"\n}\n";
  for (const char* start : {"info_player_start", "team_CTF_redspawn", "team_CTF_bluespawn"})
    level.append("{\n\"classname\" \"").append(start).append("\"\n\"origin\" \"0 0 24\"\n}\n");
  if (!sv::rtcw_rules_start(r, level, sv::rtcw_brush_collide(*range.tracer), kRtcwRangeBegins, 3))
    return r.fault;
  for (int slot = 0; slot < 2; ++slot) {
    if (std::string why = sv::rtcw_rules_connect(r, slot, "\\name\\p\\cg_autoReload\\1", true);
        !why.empty())
      return why;
    sv::rtcw_rules_begin(r, slot);
    if (match)
      sv::rtcw_rules_typed(r, slot, {"team", slot == 0 ? "r" : "b", "0", "0", "0", "0", "0"});
  }
  r.campaign.gathering = false;  // or nobody in a campaign takes harm
  return {};
}

inline void rtcw_range_put(sv::RtcwGameRules& r, int slot, sh::Vec3f at, float faces) {
  gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  for (int k = 0; k < 3; ++k) ps.origin[k] = at[k];
  std::ranges::fill(ps.velocity, 0.0f);
  std::ranges::fill(ps.powerups, 0);
  std::ranges::fill(ps.view_angles, 0.0f);
  std::ranges::fill(ps.delta_angles, 0);
  ps.view_angles[1] = faces;
  ps.delta_angles[1] = gc::rtcw_angle_to_short(faces);
  ps.stats[gc::kRtcwStatHealth] = ps.stats[gc::kRtcwStatMaxHealth] = kRtcwRangeSound;
  ps.stats[gc::kRtcwStatArmor] = 0;
  sv::rtcw_show_player(r, slot, true);
}

// The map and both games. Empty when they started, else the reason.
inline std::string rtcw_range_open(RtcwLabRange& range) {
  std::string error;
  range.map = sh::range_map(&error);
  if (!range.map) return error;
  range.tracer = std::make_unique<ge::bsp::BrushTracer>(*range.map);
  for (const bool match : {false, true})
    if (error.empty()) error = rtcw_range_start(range, match);
  return error;
}

// Both on their marks and whole, the gun full and cold unless it runs dry. The body stands high
// enough for the aim to meet its middle (a head takes more), and faces the shooter (so does a
// back).
inline void rtcw_range_place(RtcwLabRange& range, bool full) {
  constexpr int32_t kStock = 300;
  constexpr float kBodyUp = 36, kAbout = 180;
  sv::RtcwGameRules& r = *range.game().r;
  rtcw_range_put(r, 0, sh::kRangeMark, 0);
  rtcw_range_put(r, 1, range.hold.body ? sh::kRangeBody + sh::Vec3f{0, 0, kBodyUp} : sh::kRangeAway,
                 kAbout);
  gc::RtcwPlayerState& ps = r.game.clients[0];
  std::ranges::fill(ps.ammo, kStock);
  if (!full) return;
  for (size_t n = 0; n < std::size(ps.ammo_clip); ++n)
    ps.ammo_clip[n] = range.hold.match ? gc::rtcw_mp_weapon(int32_t(n)).clip_most
                                       : gc::rtcw_sp_weapon(int32_t(n)).clip_most;
  ps.weapon_heat = 0;
  std::ranges::fill(r.seats[0].keep.weapon_heats, 0);
}

// Both put back, then one command of each; true when the shooter fired.
inline bool rtcw_range_command(RtcwLabRange& range, bool held) {
  rtcw_range_place(range, !range.hold.runs_dry || !held);
  RtcwLabGame& game = range.game();
  sv::RtcwGameRules& r = *game.r;
  game.told += rtcw_range_command_ms(game.sent++);
  // The server's clock runs ahead of the commands it is sent, as it does for a player.
  if (game.told > game.framed) {
    game.framed += kRtcwRangeFrameMs;
    sv::rtcw_rules_frame(r, game.framed);
  }
  const int32_t events = r.game.clients[0].event_sequence;
  bool fired = false;
  for (int slot = 0; slot < 2; ++slot) {
    gc::RtcwCommand cmd{};
    cmd.server_time = game.told;
    cmd.weapon = uint8_t(slot == 0 ? range.hold.weapon : r.game.clients[1].weapon);
    cmd.buttons = slot == 0 && held ? gc::kRtcwButtonAttack : 0;
    sv::rtcw_rules_move(r, slot, cmd);
    if (slot == 0) fired = sv::rtcw_fired_since(r, 0, events);
  }
  return fired;
}

// The gun in hand, full, cold and steady after four seconds' rest. False when it cannot be held.
inline bool rtcw_range_arm(RtcwLabRange& range, const RtcwRangeHold& hold) {
  constexpr int kRest = 360;  // commands
  range.hold = hold;
  gc::RtcwPlayerState& ps = range.game().r->game.clients[0];
  std::ranges::fill(ps.weapons, -1);
  ps.weapon = hold.weapon;
  ps.weapon_state = 0;
  ps.weapon_time = 0;
  // A gun comes up at its least steady: a scope is still not steady after the rest.
  ps.aim_spread = 255;
  range.game().r->seats[0].keep.aim_spread_float = 255;
  for (int n = 0; n < kRest; ++n) rtcw_range_command(range, false);
  return ps.weapon == hold.weapon;
}

}  // namespace shooters_edge::labs
