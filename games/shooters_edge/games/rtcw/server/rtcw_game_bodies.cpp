// Return to Castle Wolfenstein's players put into a level (rtcw_game_bodies.hpp).
//
// ge:summary Return to Castle Wolfenstein's spawn spots read and picked, bodies placed and linked
// ge:keywords rtcw spawn-spot spot-taken appear player-entity rtcw_appear rtcw_pick_spot
// ge:skill shooter
// ge:test tests/rtcw_serve_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_game_bodies.hpp"

#include <algorithm>
#include <cstdlib>
#include <string>
#include <utility>

#include "gen3/angles.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_cast_table.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move_scenarios.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_move.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_perils.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_past.hpp"
#include "shooters_edge/server/game_module.hpp"

namespace shooters_edge::server {

namespace g3 = ge::gen3;

namespace {

constexpr std::string_view kMpFigure = "multi";  // the figure every multiplayer body wears
constexpr float kAboveSpot = 9;                  // a player appears this far above the spot's point

// Where the first block named `name` stands; null when none is.
const RtcwSpawnPairs* named_block(const std::vector<RtcwSpawnPairs>& blocks,
                                  std::string_view name) {
  const auto at = std::ranges::find_if(blocks, [&](const RtcwSpawnPairs& b) {
    return rtcw_sp_spawn_value(b, "targetname") == name;
  });
  return at == blocks.end() ? nullptr : &*at;
}

}  // namespace

sh::Vec3f rtcw_spawn_vector(std::string_view text) {
  sh::Vec3f v{};
  std::string owned(text);
  char* at = owned.data();
  for (float* part : {&v.x, &v.y, &v.z}) *part = std::strtof(at, &at);
  return v;
}

sh::Vec3f rtcw_spawn_facing(const RtcwSpawnPairs& pairs) {
  const std::string_view angles = rtcw_sp_spawn_value(pairs, "angles");
  if (!angles.empty()) return rtcw_spawn_vector(angles);
  return {0, rtcw_spawn_vector(rtcw_sp_spawn_value(pairs, "angle")).x, 0};
}

void rtcw_read_spots(RtcwGameRules& r, const std::vector<RtcwSpawnPairs>& blocks) {
  static constexpr std::string_view kClasses[] = {"info_player_deathmatch",   "info_player_start",
                                                  "info_player_intermission", "team_CTF_redspawn",
                                                  "team_CTF_bluespawn",       "team_CTF_redplayer",
                                                  "team_CTF_blueplayer"};
  auto next = r.level.entities.begin();  // in the blocks' order, those left out missing
  for (const RtcwSpawnPairs& b : blocks) {
    const bool spawned = next != r.level.entities.end() && next->pairs == b;
    const int32_t entity = spawned ? (next++)->number : -1;
    if (rtcw_sp_spawn_left_out(b, r.set.game_type)) continue;
    const std::string_view class_name = rtcw_sp_spawn_value(b, "classname");
    if (std::find(std::begin(kClasses), std::end(kClasses), class_name) == std::end(kClasses))
      continue;
    RtcwSpot spot;
    spot.entity = entity;
    spot.name = rtcw_sp_spawn_value(b, "targetname");
    // A start is a deathmatch spot by another name.
    spot.class_name = class_name == "info_player_start" ? "info_player_deathmatch" : class_name;
    spot.origin = rtcw_spawn_vector(rtcw_sp_spawn_value(b, "origin"));
    spot.angles = rtcw_spawn_facing(b);
    if (const std::string_view aim = rtcw_sp_spawn_value(b, "target"); !aim.empty())
      if (const RtcwSpawnPairs* to = named_block(blocks, aim)) {
        const sh::Vec3f at = rtcw_spawn_vector(rtcw_sp_spawn_value(*to, "origin"));
        spot.angles =
            g3::to_angles({at.x - spot.origin.x, at.y - spot.origin.y, at.z - spot.origin.z});
      }
    spot.spawnflags = std::atoi(std::string(rtcw_sp_spawn_value(b, "spawnflags")).c_str());
    r.spots.push_back(std::move(spot));
  }
}

bool rtcw_spot_taken(const RtcwGameRules& r, sh::Vec3f at) {
  const sh::Vec3f mins{at.x - gc::kRtcwBoxHalf, at.y - gc::kRtcwBoxHalf, at.z + gc::kRtcwBoxLow};
  const sh::Vec3f maxs{at.x + gc::kRtcwBoxHalf, at.y + gc::kRtcwBoxHalf, at.z + gc::kRtcwBoxHigh};
  int32_t found[64];
  const int n = g3::space_entities_in_box(r.space, r.game.ents.data(), mins, maxs, found, 64);
  for (int i = 0; i < n; ++i)
    if (found[i] < r.set.max_clients && r.game.ents[size_t(found[i])].r.contents == gc::kRtcwBody)
      return true;
  return false;
}

const RtcwSpot* rtcw_pick_spot(RtcwGameRules& r, std::string_view class_name, bool initial) {
  std::vector<const RtcwSpot*> free, all;
  for (const RtcwSpot& s : r.spots) {
    if (s.class_name != class_name) continue;
    all.push_back(&s);
    if (!rtcw_spot_taken(r, s.origin)) free.push_back(&s);
  }
  if (all.empty()) return nullptr;
  if (initial)
    for (const RtcwSpot* s : free)
      if ((s->spawnflags & 1) != 0) return s;
  if (free.empty()) return all.front();
  return free[size_t(ge::core::int_in(r.dice, 0, int32_t(free.size()) - 1))];
}

// Whether a living player's body and another's fill the same place, as when one gets up under the
// feet of the other: they may then walk out of each other.
bool stands_in_another(const RtcwGameRules& r, int slot) {
  const RtcwEnt& e = r.game.ents[size_t(slot)];
  for (int i = 0; i < int(r.seats.size()); ++i) {
    const RtcwEnt& other = r.game.ents[size_t(i)];
    if (i == slot || !other.r.linked || (other.r.contents & gc::kRtcwBody) == 0) continue;
    bool apart = false;
    for (int k = 0; k < 3; ++k)
      apart |= e.r.origin[k] + e.r.mins[k] >= other.r.origin[k] + other.r.maxs[k] ||
               e.r.origin[k] + e.r.maxs[k] <= other.r.origin[k] + other.r.mins[k];
    if (!apart) return true;
  }
  return false;
}

void rtcw_show_player(RtcwGameRules& r, int slot, bool snap) {
  gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  RtcwEnt& e = r.game.ents[size_t(slot)];
  gc::rtcw_player_to_entity(ps, r.seats[size_t(slot)].keep, e.s, r.set.release, snap);
  if (!r.game.single() && r.set.smooth_others) {
    constexpr int32_t kAheadMs = 50;
    e.s.pos.kind = gc::kRtcwTrLinearStop;
    e.s.pos.time = ps.command_time;
    e.s.pos.duration = kAheadMs;
    for (int i = 0; i < 3; ++i) e.s.pos.delta[i] = ps.velocity[i];
  }
  e.s.anim_move = rtcw_anims_movetype(r.game.anims, ps);
  // In a match he stands where the others are told he stands, or a client that foresees its own
  // step against him would foresee another one.
  const float* at = r.game.single() ? ps.origin : e.s.pos.base;
  e.r.origin = {at[0], at[1], at[2]};
  for (int i = 0; i < 3; ++i) e.s.origin[i] = ps.origin[i];
  // Who is held still, as while a scene plays, is a point: a trigger he only just reached does not
  // go off again and again under him.
  const bool point = ps.move_type == gc::kRtcwMoveFreeze;
  e.r.mins = point ? sh::Vec3f{} : sh::Vec3f{ps.mins[0], ps.mins[1], ps.mins[2]};
  e.r.maxs = point ? sh::Vec3f{} : sh::Vec3f{ps.maxs[0], ps.maxs[1], ps.maxs[2]};
  // One watching, or blown apart, is not there to be met; the dead lie as corpses.
  const bool there = e.s.type == gc::kRtcwTypePlayer;
  const bool dead = ps.move_type == gc::kRtcwMoveDead;
  e.r.contents = !there ? 0 : dead ? gc::kRtcwCorpse : gc::kRtcwBody;
  e.r.sv_flags = r.set.release == gc::RtcwRelease::kSingle ? kRtcwSvCapsule : 0;
  // A multiplayer watcher is nowhere in the level.
  if (!r.game.single() && r.match.players[size_t(slot)].watching != RtcwWatching::kNone) {
    if (e.r.linked) g3::space_unlink(r.space, e);
    return;
  }
  g3::space_link(r.space, e);
  if (!r.game.single() && there && !dead && stands_in_another(r, slot))
    e.r.contents = gc::kRtcwCorpse;
}

void rtcw_appear(RtcwGameRules& r, int slot, const RtcwSpot* spot, bool watch) {
  RtcwSeat& seat = r.seats[size_t(slot)];
  const sh::Vec3f at =
      spot ? sh::Vec3f{spot->origin.x, spot->origin.y, spot->origin.z + kAboveSpot} : sh::Vec3f{};
  gc::RtcwPlayerState ps = gc::rtcw_spawn_state(at);
  gc::rtcw_wear_body(ps, sh::body_boxes(r.set.body));
  ps.client = slot;
  ps.ai_state = gc::kRtcwCombat;  // a player always moves as one in a fight
  if (!r.game.single()) rtcw_anims_wear(r.game.anims, slot, kMpFigure);
  ps.command_time = r.game.level_time;
  ps.persistant[kRtcwKeptTeam] = seat.team;
  // In the campaign the player is the allies', which is how lightning knows its foes.
  ps.team = r.game.single() ? static_cast<int32_t>(gc::RtcwCastTeam::kAllies) : seat.team;
  if (watch) {
    ps.move_type = gc::kRtcwMoveSpectator;
    ps.stats[gc::kRtcwStatHealth] = 100;
  }
  r.game.clients[size_t(slot)] = ps;
  const sh::Vec3f facing = spot ? spot->angles : sh::Vec3f{};
  rtcw_turn_view(r, slot, {facing.x, facing.y, facing.z});
  seat.keep = {};
  seat.strike_due = 0;
  r.wounds[size_t(slot)] = {};
  rtcw_peril_clear(r, slot);
  seat.state = RtcwSeatState::kPlaying;
  rtcw_show_player(r, slot, true);
}

void rtcw_turn_view(RtcwGameRules& r, int slot, const float (&angles)[3]) {
  gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  for (int i = 0; i < 3; ++i) {
    ps.delta_angles[i] =
        (gc::rtcw_angle_to_short(angles[i]) - r.seats[size_t(slot)].last.angles[i]) & 65535;
    ps.view_angles[i] = angles[i];
  }
}

namespace {

// In the level with a body of his own: not one who watches or waits to come in.
bool plays(const RtcwGameRules& r, int slot) {
  if (slot < 0 || size_t(slot) >= r.seats.size()) return false;
  if (r.seats[size_t(slot)].state != RtcwSeatState::kPlaying) return false;
  return r.game.single() || r.match.players[size_t(slot)].watching == RtcwWatching::kNone;
}

// What his last move left him in, as every game's rules number it; 0 dry.
int liquid_round(const RtcwPeril& p) {
  if (p.depth <= 0) return 0;
  if ((p.liquid & gc::kRtcwLava) != 0) return sh::kContentsLava;
  return (p.liquid & gc::kRtcwSlime) != 0 ? sh::kContentsSlime : sh::kContentsWater;
}

}  // namespace

bool rtcw_stands(const RtcwGameRules& r, int slot) {
  return plays(r, slot) && r.game.clients[size_t(slot)].move_type == gc::kRtcwMoveNormal;
}

bool rtcw_place_of(const RtcwGameRules& r, int slot, PlayerPlace& out) {
  if (!plays(r, slot)) return false;
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  const bool dead = ps.move_type == gc::kRtcwMoveDead;
  if (!dead && ps.move_type != gc::kRtcwMoveNormal) return false;
  out.origin = {ps.origin[0], ps.origin[1], ps.origin[2]};
  out.view = {ps.view_angles[0], ps.view_angles[1], ps.view_angles[2]};
  out.velocity = {ps.velocity[0], ps.velocity[1], ps.velocity[2]};
  out.eye = float(ps.view_height);
  out.health = float(ps.stats[gc::kRtcwStatHealth]);
  out.on_ground = ps.ground_entity != gc::kRtcwEntityNone;
  out.dead = dead;
  out.liquid = liquid_round(r.perils[size_t(slot)]);
  return true;
}

bool rtcw_stand_player(RtcwGameRules& r, int slot, const PlayerPlace& at) {
  constexpr int32_t kJumped = 0x4;  // turned over: nobody is to draw him on his way
  if (!rtcw_stands(r, slot)) return false;
  gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  ps.origin[0] = at.origin.x, ps.origin[1] = at.origin.y, ps.origin[2] = at.origin.z;
  ps.velocity[0] = at.velocity.x, ps.velocity[1] = at.velocity.y, ps.velocity[2] = at.velocity.z;
  ps.entity_flags ^= kJumped;
  rtcw_turn_view(r, slot, {at.view.x, at.view.y, at.view.z});
  rtcw_show_player(r, slot, true);
  if (!r.game.single()) rtcw_match_past_dropped(r, slot);
  return true;
}

}  // namespace shooters_edge::server
