// Return to Castle Wolfenstein's rules on the server (rtcw_game_rules.hpp): the level read and
// linked, clients in, their commands moved through the space, the frame with the campaign's step.
//
// ge:summary Return to Castle Wolfenstein's rules on the server: level, clients, moves, the frame
// ge:keywords rtcw rules level-start spawn-spot connect begin team move frame campaign-step
// ge:skill shooter net
// ge:test tests/rtcw_serve_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/classic/match_log.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_move.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_opening.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <utility>

#include "gen3/oob.hpp"
#include "gen3/push.hpp"
#include "gen3/server_message.hpp"
#include "gen3/text.hpp"
#include "shooters_edge/classic/protocol/directions.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move_noise.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move_scenarios.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_barred.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_guest.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_arms.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_bodies.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_camera.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_cheats.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_corpses.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_hints.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_mounted.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_movers.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_guest_shots.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_flags.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_gate.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_grounds.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_harm.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_hints.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_items.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_log.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_mounted.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_round.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_script.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_stage.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_where.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_script.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_script_mover.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_server_message.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_worn_shots.hpp"

namespace shooters_edge::server {

namespace g3 = ge::gen3;

namespace {

// An entity's type when it is a brush that moves, and when it is anything else.
constexpr int32_t kFlagPassable = 0x2;  // single player: a brush model nobody is stopped by
// A sound heard from a body: the event, and multiplayer's first sound text.
constexpr int32_t kTypeGeneral = 0, kTypeItem = 2, kTypeMissile = 3, kTypeMover = 4,
                  kTypeAlarmBox = 16, kTypeLeaky = 21;  // the last two single player's
constexpr int32_t kRtcwFlagMoverStop = 0x10000000;      // a mover that carries only its riders
// How far a door is heard: a swinging one opened or kicked open, one found locked by a hand or by
// a kick.
constexpr float kDoorHeard = 256, kDoorKickHeard = 768, kLockHeard = 128, kLockKickHeard = 512;
constexpr float kReach = 96;       // how far ahead of the eye a player uses or kicks things
constexpr int32_t kKickMs = 1000;  // a kick, from its start until the next may start
constexpr int32_t kSurfaceNoImpact = 0x10;
constexpr int32_t kDoorsQuietMs = 4000;  // no door is heard while the level's clock is this young

bool starts_with(std::string_view s, std::string_view head) {
  return s.size() >= head.size() && s.substr(0, head.size()) == head;
}

void place(RtcwEnt& e, sh::Vec3f origin, sh::Vec3f angles) {
  e.r.origin = origin;
  e.r.angles = angles;
  e.s.origin[0] = origin.x, e.s.origin[1] = origin.y, e.s.origin[2] = origin.z;
  e.s.angles[0] = angles.x, e.s.angles[1] = angles.y, e.s.angles[2] = angles.z;
  e.s.pos.base[0] = origin.x, e.s.pos.base[1] = origin.y, e.s.pos.base[2] = origin.z;
  e.s.apos.base[0] = angles.x, e.s.apos.base[1] = angles.y, e.s.apos.base[2] = angles.z;
}

// The classes whose brushes only touch.
bool is_trigger(std::string_view class_name) {
  return starts_with(class_name, "trigger_") || class_name == "ai_trigger" ||
         class_name == "func_invisible_user" || class_name == "sniper_brush" ||
         class_name == "camera_reset_player";
}

// A block's brush model, linked: a trigger is never sent, a door or a lift is a mover. Single
// player: what its script moves stops people only when the map says so, and it or a character's
// trigger may wait unseen for something to use it.
void link_brush(RtcwGameRules& r, int32_t number, const RtcwSpawnPairs& pairs) {
  const std::string_view model = rtcw_sp_spawn_value(pairs, "model");
  if (model.size() < 2 || model[0] != '*') return;
  const std::string_view class_name = rtcw_sp_spawn_value(pairs, "classname");
  RtcwEnt& e = r.game.ents[size_t(number)];
  e.s.number = number;
  place(e, rtcw_spawn_vector(rtcw_sp_spawn_value(pairs, "origin")), rtcw_spawn_facing(pairs));
  // A trigger's or a breakable's angle says which way it throws, never how its brushes stand: a
  // turned one would be linked in a box wide enough for every turn, and hold down whoever lies
  // near.
  if (is_trigger(class_name) || class_name == "func_explosive") {
    e.r.angles = {};
    std::fill_n(e.s.apos.base, 3, 0.0f);
  }
  const int32_t index = std::atoi(std::string(model.substr(1)).c_str());
  e.s.model = index;
  e.s.type = starts_with(class_name, "func_") || starts_with(class_name, "script_mover")
                 ? kTypeMover
                 : kTypeGeneral;
  g3::space_set_brush_model(r.space, e, index);
  // A trigger's brushes only touch: it holds the trigger's contents, and is never sent.
  if (is_trigger(class_name)) {
    e.s.type = kTypeGeneral;
    e.r.contents = gc::kRtcwTrigger;
    e.r.sv_flags |= kRtcwSvNoClient;
  }
  constexpr int32_t kWaits = 1, kStops = 2;
  const bool scripted = class_name == "script_mover";
  if (class_name == "alarm_box") e.s.type = rtcw_type_of(r, kTypeAlarmBox);
  if (class_name == "func_leaky") e.s.type = rtcw_type_of(r, kTypeLeaky);
  if (scripted || class_name == "ai_trigger") {
    const int32_t flags = std::atoi(std::string(rtcw_sp_spawn_value(pairs, "spawnflags")).c_str());
    if (scripted) {
      e.r.contents = (flags & kStops) != 0 ? gc::kRtcwSolid : 0;
      if ((flags & kStops) == 0) e.s.flags |= kFlagPassable;
    }
    if ((flags & kWaits) != 0) g3::space_unlink(r.space, e);
  }
  r.entity_count = std::max(r.entity_count, number + 1);
}

sh::Vec3f path_at(const gc::RtcwTrajectory& path, int32_t ms) {
  float at[3];
  rtcw_path_at(path, ms, at);
  return {at[0], at[1], at[2]};
}

// A mover's place and angles written where the space and the wire read them (the paths keep
// their bases), and linked there.
void stand_mover(RtcwGameRules& r, RtcwEnt& e, sh::Vec3f origin, sh::Vec3f angles) {
  e.r.origin = origin;
  e.r.angles = angles;
  for (int i = 0; i < 3; ++i) e.s.origin[i] = origin[i], e.s.angles[i] = angles[i];
  g3::space_link(r.space, e);
}

// What the kit's push (gen3/push.hpp) asks of the game: players and the cast, items and missiles
// are pushed; a client's place is its player state's, any other's its path's base.
struct RtcwPushes {
  RtcwGameRules& r;
  bool client(const RtcwEnt& e) const {
    return e.s.number < kRtcwGameClients && e.s.type == gc::kRtcwTypePlayer;
  }
  gc::RtcwPlayerState& ps(const RtcwEnt& e) const { return r.game.clients[size_t(e.s.number)]; }
  bool pushable(RtcwEnt& check, const RtcwEnt& /*pusher*/, sh::Vec3f /*by*/) const {
    const int32_t type = check.s.type;
    return type == gc::kRtcwTypePlayer || type == kTypeItem || type == kTypeMissile;
  }
  sh::Vec3f body_at(const RtcwEnt& e) const {
    const float* at = client(e) ? ps(e).origin : e.s.pos.base;
    return {at[0], at[1], at[2]};
  }
  void body_put(RtcwEnt& e, sh::Vec3f at) const {
    for (int i = 0; i < 3; ++i) {
      e.s.pos.base[i] = at[i];
      if (client(e)) ps(e).origin[i] = at[i];
    }
  }
  void body_push(RtcwEnt& e, sh::Vec3f move, sh::Vec3f shift) const {
    body_put(e, body_at(e) + move + shift);
  }
  int32_t turn_view(RtcwEnt& e, float yaw) const {
    if (!client(e)) return 0;
    int32_t& turn = ps(e).delta_angles[1];
    const int32_t was = turn;
    turn += int32_t(yaw * 65536.0f / 360.0f) & 65535;
    return was;
  }
  void set_view_turn(RtcwEnt& e, int32_t turn) const {
    if (client(e)) ps(e).delta_angles[1] = turn;
  }
  int32_t clip_mask(const RtcwEnt& e) const {
    if (!client(e)) return gc::kRtcwMaskSolid;
    if (ps(e).stats[gc::kRtcwStatHealth] > 0) return gc::kRtcwMaskPlayerSolid;
    // The campaign's dead stop no door and no lift: nothing holds them, so they are never stuck.
    return r.game.single() ? 0 : gc::kRtcwMaskDeadSolid;
  }
  // A client's round foot does not dig into a floor that tilts under him, as a box's corner does.
  bool capsule(const RtcwEnt& e) const { return client(e); }
  int32_t ground_of(const RtcwEnt& e) const {
    return client(e) ? ps(e).ground_entity : e.s.ground_entity;
  }
  void lose_ground(RtcwEnt& e) const {
    e.s.ground_entity = gc::kRtcwEntityNone;
    if (client(e)) ps(e).ground_entity = gc::kRtcwEntityNone;
  }
  static bool stops(const RtcwEnt& pusher) { return (pusher.s.flags & kRtcwFlagMoverStop) != 0; }
  // A part that swings or bobs never stops for what is in its way.
  static bool crushes(const RtcwEnt& pusher) {
    return pusher.s.pos.kind == gc::kRtcwTrSine || pusher.s.apos.kind == gc::kRtcwTrSine;
  }
  void crush(RtcwEnt& victim, RtcwEnt& by) const {
    r.crushed.push_back({victim.s.number, by.s.number});
  }
  void fault(const char* what) const { r.fault = what; }
  static bool push_search() { return true; }
  // A door's team moves as one; any other mover is its own team.
  int32_t next_part(const RtcwEnt& e) const {
    const RtcwDoorPart* door = rtcw_door_of(r.door_parts, e.s.number);
    return door ? door->next : -1;
  }
  void part_move(const RtcwEnt& part, sh::Vec3f& move, sh::Vec3f& amove) const {
    move = path_at(part.s.pos, r.game.level_time) - part.r.origin;
    amove = path_at(part.s.apos, r.game.level_time) - part.r.angles;
  }
  // Blocked: the whole team loses the frame, its paths shifted by it.
  void lose_frame(RtcwEnt& part) const {
    const int32_t lost = r.game.level_time - r.game.previous_time;
    part.s.pos.time += lost;
    part.s.apos.time += lost;
    stand_mover(r, part, path_at(part.s.pos, r.game.level_time),
                path_at(part.s.apos, r.game.level_time));
  }
  void blocked(RtcwEnt& lead, RtcwEnt& obstacle) const {
    const bool scripted = r.game.sp[size_t(lead.s.number)].spawn == kRtcwSpawnScriptMover;
    if (scripted || rtcw_door_of(r.door_parts, lead.s.number)) crush(obstacle, lead);
    rtcw_door_blocked(r.door_parts, r.game.ents.data(), lead.s.number, r.game.level_time);
  }
};

// Movers on a path (a script's gotomarker, a door) move to where the path is now, carrying their
// riders and shoving what is in their way; one that is blocked loses the frame.
void follow_paths(RtcwGameRules& r) {
  RtcwPushes game{r};
  for (int32_t n = int32_t(r.seats.size()); n < r.entity_count; ++n) {
    RtcwEnt& e = r.game.ents[size_t(n)];
    if (e.s.type != kTypeMover || !e.r.linked) continue;
    if (e.s.pos.kind == gc::kRtcwTrStationary && e.s.apos.kind == gc::kRtcwTrStationary) continue;
    if (rtcw_is_furniture(r, n)) continue;
    const RtcwDoorPart* door = rtcw_door_of(r.door_parts, n);
    if (door && door->lead != n) continue;  // its lead moves it
    g3::Push<RtcwSpaceGame, RtcwPushes> push(r.space, r.game.ents.data(), game);
    if (g3::push_team(push, e)) stand_mover(r, e, e.r.origin, e.r.angles);
  }
  // Once all have moved: a blow may take a body out of the world.
  for (const RtcwCrush& c : std::exchange(r.crushed, {})) rtcw_crushed(r, c);
}

// The doors' changes: each part whose path changed placed where it is now, and the leads that
// opened or shut told to the server's sight.
void settle_doors(RtcwGameRules& r) {
  for (const int32_t n : r.door_parts.moved) {
    RtcwEnt& e = r.game.ents[size_t(n)];
    stand_mover(r, e, path_at(e.s.pos, r.game.level_time), path_at(e.s.apos, r.game.level_time));
  }
  r.door_parts.moved.clear();
  for (const RtcwDoorPortal& p : r.door_parts.portals) {
    rtcw_sight_door(r.game.sight, r.game.ents[size_t(p.entity)], p.open);
    r.doors.push_back({p.entity, p.open});
  }
  r.door_parts.portals.clear();
}

int32_t roll(void* ctx) { return ge::core::int_in(*static_cast<ge::core::Rng*>(ctx), 0, 0x7fff); }

struct MoveCtx {
  const RtcwGameRules* r;
  bool capsule;
};

gc::RtcwTrace move_trace(void* ctx, sh::Vec3f start, sh::Vec3f mins, sh::Vec3f maxs, sh::Vec3f end,
                         int32_t pass, int32_t mask) {
  const auto& c = *static_cast<const MoveCtx*>(ctx);
  const RtcwTrace t = c.capsule ? g3::space_trace_capsule(c.r->space, c.r->game.ents.data(), start,
                                                          mins, maxs, end, pass, mask)
                                : g3::space_trace(c.r->space, c.r->game.ents.data(), start, mins,
                                                  maxs, end, pass, mask);
  gc::RtcwTrace out;
  out.all_solid = t.all_solid;
  out.start_solid = t.start_solid;
  out.fraction = t.fraction;
  out.end = t.end;
  out.normal = t.normal;
  out.surface_flags = t.surface_flags;
  out.contents = t.contents;
  out.entity = t.entity;
  return out;
}

int32_t move_contents(void* ctx, sh::Vec3f point, int32_t pass) {
  const auto& c = *static_cast<const MoveCtx*>(ctx);
  return g3::space_point_contents(c.r->space, c.r->game.ents.data(), point, pass);
}

std::string player_text(const RtcwGameRules& r, int slot) {
  if (!r.game.single()) return rtcw_match_player_text(r, slot);
  const RtcwSeat& seat = r.seats[size_t(slot)];
  return "n\\" + seat.name + "\\t\\" + std::to_string(seat.team) +
         "\\model\\multi\\head\\default\\c1\\4\\hc\\100\\w\\0\\l\\0";
}

// How the character in `slot` looks, told once it is seated: what a client draws it by.
void tell_look(RtcwGameRules& r, int slot) {
  const int32_t owner = r.campaign.cast_in[size_t(slot)];
  const int32_t text = rtcw_player_text(r.set.release) + slot;
  if (owner >= int32_t(r.campaign.casts.size())) return;  // a body with no character behind it
  if (owner < 0 || (owner == r.cast_owner[size_t(slot)] && !r.texts[size_t(text)].empty())) return;
  const RtcwCampaignCast& cast = r.campaign.casts[size_t(owner)];
  std::string told = "n\\";
  told.append(cast.name).append("\\t\\0\\model\\").append(cast.setup.skin);
  told.append("\\head\\").append(cast.setup.head).append("\\c1\\4\\hc\\100\\w\\0\\l\\0");
  rtcw_set_text(r, text, std::move(told));
}

// One client's command through the player move; its own body is out of the space while it
// moves, so it never stops itself (the caller links it again where it ends).
constexpr int32_t kClockBehindMs = 1000, kClockAheadMs = 200;

// What the move touched is left in `touched`; the move is returned as it ended.
gc::RtcwMove move_body(RtcwGameRules& r, int slot, const gc::RtcwCommand& cmd,
                       const gc::RtcwCommand& last, gc::RtcwMoveKeep& keep,
                       std::vector<int32_t>& touched) {
  const bool single = r.set.release == gc::RtcwRelease::kSingle;
  const bool cast = (r.game.ents[size_t(slot)].r.sv_flags & kRtcwSvCast) != 0;
  const gc::RtcwWornMove* physics = cast ? nullptr : gc::rtcw_worn_move(r.set.physics);
  // The older games sweep a box, whatever the campaign sweeps.
  MoveCtx ctx{&r, single && physics == nullptr};
  const gc::RtcwWorld world{&ctx, move_trace, move_contents};
  gc::RtcwMoveRules rules = gc::rtcw_move_rules(r.set.release);
  rules.game_type = r.set.game_type;
  if (!single) {
    rules.soldier_charge_ms = r.set.soldier_charge_ms;
    rules.medic_charge_ms = r.set.medic_charge_ms;
    rules.engineer_charge_ms = r.set.engineer_charge_ms;
    rules.lieutenant_charge_ms = r.set.lieutenant_charge_ms;
  }
  gc::RtcwMove m;
  if (!single) {
    m.gun = rtcw_match_gun_hold(r, slot);
    const std::string& told = r.seats[size_t(slot)].info;
    m.auto_reload = std::atoi(g3::info_get(told, "cg_autoReload").c_str()) != 0;
    m.no_footsteps = (r.set.play_flags & kRtcwPlaySilent) != 0;
    m.no_weapon_clips = (r.set.play_flags & kRtcwPlayNoClips) != 0;
    m.fixed_msec = rtcw_step_of(r.set);
  }
  m.worn = gc::rtcw_worn(r.set.wear, r.set.release);
  m.physics = physics;
  m.body = cast ? nullptr : sh::body_boxes(r.set.body);
  m.cmd = cmd;
  m.old_cmd = last;
  m.dice = {&r.dice, roll};
  m.voice = &r.voice;
  m.anim = rtcw_anims_for_move(r.game.anims);
  // Every move runs at the map's gravity, or a match's own, and the server's running speed.
  gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  ps.gravity = !single && r.set.own_gravity != 0 ? r.set.own_gravity : int32_t(r.level.gravity);
  ps.speed = single ? gc::kRtcwDefaultSpeed : r.set.run_speed;
  if (physics != nullptr && ps.move_type == gc::kRtcwMoveNormal) ps.speed = physics->speed;
  g3::space_unlink(r.space, r.game.ents[size_t(slot)]);
  if (physics != nullptr) {
    const RtcwRulesHeld held(r.tracer, physics->collision().trace_rules);
    gc::rtcw_move(ps, keep, m, world, rules);
  } else {
    gc::rtcw_move(ps, keep, m, world, rules);
  }
  touched.assign(m.touch, m.touch + m.touch_count);
  return m;
}

void make_noise(RtcwGameRules& r, int32_t from, sh::Vec3f at, float range) {
  if (!r.game.single()) return;  // nobody but the campaign's characters listens
  ++r.noises;
  rtcw_campaign_noise(r.game, r.campaign, {.from = from, .at = at, .range = range});
}

// Single player: what the move of the client in `slot` made its state's events say, as noises.
void hear_move(RtcwGameRules& r, int slot, int32_t events_before, int32_t buttons) {
  if (!r.game.single()) return;
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  for (int32_t n = gc::rtcw_move_noises(ps, events_before, buttons); n > 0; --n)
    make_noise(r, slot, {ps.origin[0], ps.origin[1], ps.origin[2]}, gc::kRtcwStepHeard);
}

// A door used by `user` in `manner`, with what the characters hear of it: a swinging one opening
// (at its hinge), or one found locked (at `locked_at`).
void use_door(RtcwGameRules& r, int32_t entity, int32_t user, RtcwDoorManner manner,
              sh::Vec3f locked_at, RtcwDoorBy by = RtcwDoorBy::kHand) {
  const sh::Vec3f at = r.game.ents[size_t(user)].r.origin;
  const float user_at[3] = {at.x, at.y, at.z};
  const RtcwDoorUse came = rtcw_door_use(r.door_parts, r.game.ents.data(), entity, user_at,
                                         r.game.clients[size_t(user)].stats[gc::kRtcwStatKeys],
                                         manner, r.game.level_time, by);
  const bool kicked = manner == RtcwDoorManner::kKicked;
  // A character lets a locked door be without a sound; only a player's hand or foot rattles it.
  const bool player = (r.game.ents[size_t(user)].r.sv_flags & kRtcwSvCast) == 0;
  if (came == RtcwDoorUse::kLocked && player)
    r.door_parts.heard.push_back({entity, RtcwDoorNoise::kLocked, manner});
  if (came == RtcwDoorUse::kLocked && player && manner != RtcwDoorManner::kSoft)
    make_noise(r, user, locked_at, kicked ? kLockKickHeard : kLockHeard);
  const RtcwDoorPart* part = rtcw_door_of(r.door_parts, entity);
  if (came == RtcwDoorUse::kOpens) rtcw_door_of(r.door_parts, part->lead)->user = user;
  if (came != RtcwDoorUse::kOpens || !part->swings || r.game.level_time <= kDoorsQuietMs) return;
  const RtcwDoorManner heard = rtcw_door_of(r.door_parts, part->lead)->manner;
  if (heard == RtcwDoorManner::kSoft) return;
  const float(&hinge)[3] = r.game.ents[size_t(part->lead)].s.origin;
  make_noise(r, user, {hinge[0], hinge[1], hinge[2]},
             heard == RtcwDoorManner::kKicked ? kDoorKickHeard : kDoorHeard);
}

// What lies ahead of the player in `slot` within his reach.
RtcwTrace reach_of(const RtcwGameRules& r, int slot) {
  return rtcw_look_ahead(r, slot, kReach,
                         gc::kRtcwSolid | gc::kRtcwBody | gc::kRtcwCorpse | gc::kRtcwTrigger);
}

// The doors that what was used or broke names, opened for whoever did it; what the map itself does,
// a script's order or a wall that fell to nobody, opens them whatever locks them.
void open_named_doors(RtcwGameRules& r) {
  for (const RtcwDoorOpened& d : std::exchange(r.door_parts.reached, {}))
    rtcw_use_named(r, r.game.sp[size_t(d.entity)].target, d.entity, d.user);
  for (const RtcwDoorNamed& d : r.breaks.doors) {
    if (d.user < 0) {
      const sh::Vec3f at = r.game.ents[size_t(d.by < 0 ? d.entity : d.by)].r.origin;
      const float from[3] = {at.x, at.y, at.z};
      rtcw_door_by_map(r.door_parts, r.game.ents.data(), d.entity, from, r.game.level_time);
    } else if (rtcw_is_body(r, d.user)) {
      use_door(r, d.entity, d.user, d.manner, {}, RtcwDoorBy::kNamed);
    } else {
      use_door(r, d.entity, 0, d.manner, {}, RtcwDoorBy::kNobody);
    }
  }
  r.breaks.doors.clear();
}
// The unseen use area `entity` used by the player in `slot`, the doors it names opening in the
// same manner; false when it is none.
bool use_area(RtcwGameRules& r, int32_t entity, int slot, RtcwDoorManner manner) {
  r.breaks.manner = manner;
  const bool used = rtcw_switch_ahead(r, entity, slot);
  r.breaks.manner = RtcwDoorManner::kPlain;
  if (!used) return false;
  open_named_doors(r);
  settle_doors(r);
  return true;
}

// The player's activate button went down in `cmd`.
void use_ahead(RtcwGameRules& r, int slot, const gc::RtcwCommand& cmd) {
  if (!r.game.single() && rtcw_match_gun_leave(r, slot)) return;
  const RtcwTrace ahead = reach_of(r, slot);
  if ((ahead.surface_flags & kSurfaceNoImpact) != 0) return;
  if (rtcw_furniture_ahead(r, ahead, slot)) return;
  if (!r.game.single() && rtcw_flag_used(r, ahead.entity, slot)) return;
  if (size_t(ahead.entity) < r.game.sp.size() &&
      r.game.sp[size_t(ahead.entity)].spawn == kRtcwSpawnScriptMover) {
    r.campaign.things.push_back({ahead.entity, RtcwEntityEvent::kActivate, "player"});
    return;
  }
  if (rtcw_is_body(r, ahead.entity) && ahead.entity != slot) {
    if (r.game.single()) rtcw_campaign_used(r.game, r.campaign, ahead.entity, slot);
    return;
  }
  if (r.game.single() ? rtcw_mounted_activate(r, ahead.entity, slot)
                      : rtcw_match_gun_take(r, ahead.entity, slot)) {
    open_named_doors(r);
    settle_doors(r);
    return;
  }
  if (r.game.single()) rtcw_mounted_leave(r, slot);
  if (rtcw_item_activate(r, ahead.entity, slot) || rtcw_fitting_ahead(r, ahead.entity, slot))
    return;
  if (use_area(r, ahead.entity, slot,
               (cmd.buttons & gc::kRtcwButtonWalking) != 0 ? RtcwDoorManner::kSoft
                                                           : RtcwDoorManner::kPlain))
    return;
  if (rtcw_door_of(r.door_parts, ahead.entity) == nullptr) return;
  const bool soft = (cmd.buttons & gc::kRtcwButtonWalking) != 0;
  const float(&at)[3] = r.game.ents[size_t(ahead.entity)].s.origin;
  use_door(r, ahead.entity, slot, soft ? RtcwDoorManner::kSoft : RtcwDoorManner::kPlain,
           {at[0], at[1], at[2]});
  settle_doors(r);
}

// Single player: what the player's foot in `slot` met, told and hurt.
void foot_lands(RtcwGameRules& r, int slot, const RtcwTrace& ahead, bool solid) {
  constexpr int32_t kFlesh = 109, kWall = 110, kMiss = 111, kHurts = 15;
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  const sh::Vec3f way =
      sh::angle_vectors({ps.view_angles[0], ps.view_angles[1], ps.view_angles[2]}).forward;
  if (ahead.fraction == 1 || (ahead.surface_flags & kSurfaceNoImpact) != 0) {
    RtcwEnt& e = rtcw_tell(r, ahead.end, kMiss);
    e.s.event_parm = e.s.other_entity = slot;
    return;
  }
  const bool body = rtcw_is_body(r, ahead.entity);
  const bool map = ahead.entity >= gc::kRtcwEntityWorld;
  const bool air =
      !map && !solid && (r.game.ents[size_t(ahead.entity)].r.contents & gc::kRtcwTrigger) != 0;
  RtcwEnt& e = rtcw_tell(r, ahead.end, body ? kFlesh : air ? kMiss : kWall);
  e.s.other_entity = slot;
  if (body) {
    e.s.event_parm = ahead.entity;
  } else {
    sh::Vec3f back = way - ahead.normal * (2 * sh::dot(way, ahead.normal));
    sh::normalize(back);
    const float to[3] = {back.x, back.y, back.z};
    e.s.event_parm = gc::protocol::direction_index(to);
  }
  rtcw_furniture_let_go(r);  // a chair in the hand went with the foot
  if (body)
    rtcw_harm(r, {.target = ahead.entity,
                  .attacker = slot,
                  .way = way,
                  .at = ahead.end,
                  .damage = kHurts,
                  .cause = gc::kRtcwDeathKicked});
  else if (!map)
    rtcw_break_harm(r, ahead.entity, slot, kHurts, gc::kRtcwDeathKicked);
}

// Single player: the player's leg, thrown out by `cmd` or still on its way back.
void kick_ahead(RtcwGameRules& r, int slot, const gc::RtcwCommand& cmd) {
  constexpr int32_t kLastFrame = 8;
  RtcwSeat& seat = r.seats[size_t(slot)];
  gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  const int32_t now = r.game.level_time;
  if (cmd.kick != 0 && !rtcw_gun_of(r.game.guns, slot) && ps.stats[gc::kRtcwStatHealth] > 0 &&
      ps.lean == 0 && now >= seat.kick_until) {
    seat.kick_until = now + kKickMs;
    ps.persistant[kRtcwKeptKick] = 1;
    const RtcwTrace ahead = reach_of(r, slot);
    bool solid = false;
    // Nobody opens a door with a chair.
    if (ahead.fraction < 1 && (ahead.surface_flags & kSurfaceNoImpact) == 0 &&
        r.furnishings.carried < 0) {
      const RtcwDoorPart* door = rtcw_door_of(r.door_parts, ahead.entity);
      if (door && door->swings) {
        use_door(r, ahead.entity, slot, RtcwDoorManner::kKicked, ahead.end);
        settle_doors(r);
      } else if (door && r.game.sp[size_t(ahead.entity)].spawn == kRtcwSpawnFuncButton) {
        use_door(r, ahead.entity, slot, RtcwDoorManner::kPlain, {});
        settle_doors(r);
      } else {
        solid = use_area(r, ahead.entity, slot, RtcwDoorManner::kKicked);
      }
    }
    foot_lands(r, slot, ahead, solid);
  }
  const bool out = seat.kick_until >= now;
  const int32_t frame = out ? 22 - (seat.kick_until - now) / 50 : 0;
  const bool carries = r.furnishings.carried >= 0;
  if (carries) rtcw_furniture_swing(r, out ? frame : 1);
  if (ps.persistant[kRtcwKeptKick] != 0)
    ps.persistant[kRtcwKeptKick] = carries || frame > kLastFrame ? 0 : frame;
}

// The doors the campaign's characters are to use, used as them.
void use_as_characters(RtcwGameRules& r) {
  for (const RtcwUse& use : std::exchange(r.campaign.uses, {})) {
    if (use.user < 0 || use.user >= kRtcwGameClients) continue;
    use_door(r, use.entity, use.user, RtcwDoorManner::kPlain, {});
  }
}

// After a client's move with its body linked where it ends: the campaign looks at what it touched,
// the doors its characters are to use are used as them, and it takes what it reaches.
void after_move(RtcwGameRules& r, int slot, const std::vector<int32_t>& touched) {
  // One that only watches touches nothing.
  if (!r.game.single() && r.match.players[size_t(slot)].watching != RtcwWatching::kNone) return;
  if (r.game.single()) rtcw_campaign_moved(r.game, r.campaign, slot, touched);
  use_as_characters(r);
  for (const int32_t entity : touched) rtcw_break_touch(r, entity, slot);
  for (const int32_t entity : touched) {
    constexpr int32_t kPressed = 8;
    if (entity < 0 || size_t(entity) >= r.game.sp.size()) continue;
    const RtcwSpEntity& e = r.game.sp[size_t(entity)];
    if (e.spawn == kRtcwSpawnFuncButton && (e.spawnflags & kPressed) != 0)
      use_door(r, entity, slot, RtcwDoorManner::kPlain, {});
  }
  rtcw_furniture_moved(r, slot, touched);
  for (const int32_t entity : touched) rtcw_flag_touched(r, entity, slot);
  rtcw_switches_touched(r, slot);
  if (r.set.foreign) rtcw_foreign_moved(r, slot);
  r.game.single() ? rtcw_mounted_touch(r, slot) : rtcw_match_gun_touch(r, slot);
  use_as_characters(r);
  rtcw_items_reached(r, slot);
  open_named_doors(r);
  settle_doors(r);
}

// One thing of the map's, by its class.
void spawn_block(RtcwGameRules& r, const RtcwSpEntity& e) {
  r.game.sp[size_t(e.number)] = e;
  RtcwEnt& ent = r.game.ents[size_t(e.number)];
  place(ent, {e.origin[0], e.origin[1], e.origin[2]}, {e.angles[0], e.angles[1], e.angles[2]});
  r.entity_count = std::max(r.entity_count, e.number + 1);
  if (e.spawn == kRtcwSpawnTeamWOLFObjective && !r.game.single())
    rtcw_match_place(r, e.number, {e.origin[0], e.origin[1], e.origin[2]},
                     rtcw_sp_spawn_value(e.pairs, "description"));
  rtcw_match_where_spawn(r, e);
  link_brush(r, e.number, e.pairs);
  rtcw_mover_look(r, e);
  rtcw_target_spawn(r, e);
  if (r.set.foreign && rtcw_foreign_spawn(r, e)) return;
  if (rtcw_door_spawn(r.door_parts, ent, e.pairs)) {
    g3::space_link(r.space, ent);
  } else if (e.item > 0) {
    rtcw_item_spawn(r, e);
  } else if (!rtcw_ground_spawn(r, e) && !rtcw_flag_spawn(r, e) && !rtcw_break_spawn(r, e) &&
             !rtcw_mounted_spawn(r, e) && !rtcw_switch_spawn(r, e) && !rtcw_fitting_spawn(r, e) &&
             !rtcw_device_spawn(r, e) && !rtcw_swarm_spawn(r, e) && !rtcw_dressing_spawn(r, e)) {
    rtcw_furniture_spawn(r, e);
  }
}

}  // namespace

bool rtcw_rules_start(RtcwGameRules& r, std::string_view entities, const RtcwCollide& map,
                      int32_t time, uint32_t seed) {
  const RtcwRulesSettings set = r.set;
  std::vector<RtcwSeat> seats = std::move(r.seats);
  const RtcwMatch before = std::move(r.match);
  const RtcwRounds rounds = r.rounds;
  r = RtcwGameRules{};
  r.rounds = rounds;
  rtcw_match_carry_over(before, r.match);
  r.set = set;
  r.dice = ge::core::make_rng(seed);
  r.seats = std::move(seats);
  r.seats.resize(size_t(set.max_clients));
  for (RtcwSeat& seat : r.seats)
    if (seat.state == RtcwSeatState::kPlaying) seat.state = RtcwSeatState::kConnected;
  r.texts.assign(
      size_t(set.release == gc::RtcwRelease::kSingle ? g3::kConfigStringsOf<net::RtcwSpRecords>
                                                     : g3::kConfigStringsOf<net::RtcwMpRecords>),
      std::string());
  rtcw_game_begin(r.game, set.game_type, set.skill);
  r.game.level_time = r.game.previous_time = r.game.start_time = time;
  r.game.space = &r.space;
  r.game.anims.files = set.anims;
  g3::space_clear(r.space, map);
  r.tracer = map.tracer;
  rtcw_sight_start(r.game.sight, map.level);
  for (size_t n = 0; n < r.game.ents.size(); ++n) r.game.ents[n].s.number = int32_t(n);
  r.entity_count = set.max_clients;
  r.texts[size_t(kRtcwTextLevelStart)] = std::to_string(time);

  std::vector<RtcwSpawnPairs> blocks;
  std::string why;
  if (!rtcw_read_blocks(entities, blocks, why)) {
    r.fault = "the map's entities do not read: " + why;
    return false;
  }
  // Multiplayer: the first eight numbers after the players' are the fallen's.
  const bool multi = !r.game.single();
  const int32_t first = kRtcwSpFirstEntity + (multi ? kRtcwMatchBodies : 0);
  r.entity_count = std::max(r.entity_count, first);
  r.level = rtcw_sp_spawn_level(blocks, set.game_type, first, multi);
  if (!r.level.fault.empty()) {
    r.fault = r.level.fault;
    return false;
  }
  rtcw_read_spots(r, blocks);
  for (const RtcwSpEntity& e : r.level.entities) {
    if (e.number < 0 || size_t(e.number) >= r.game.sp.size()) continue;
    spawn_block(r, e);
  }
  rtcw_mounted_finish(r);
  std::vector<const RtcwSpawnPairs*> named(size_t(r.entity_count), nullptr);
  for (const RtcwSpEntity& e : r.level.entities)
    if (e.number >= 0 && e.number < r.entity_count) named[size_t(e.number)] = &e.pairs;
  rtcw_doors_finish(r.door_parts, r.game.ents.data(), named, time);
  for (const RtcwDoorPart& p : r.door_parts.parts) r.game.sp[size_t(p.entity)].target_name = p.name;
  rtcw_door_noises_known(r);
  settle_doors(r);
  if (r.set.foreign) rtcw_foreign_finish(r);
  rtcw_grounds_marked(r);
  const std::string script = multi ? rtcw_match_script_file(set.map_name, set.game_type)
                                   : "maps/" + set.map_name + ".script";
  const RtcwScriptFile entity_file(RtcwScriptKind::kEntity, script, set.entity_script);
  const RtcwScriptFile cast_file(RtcwScriptKind::kCast, "maps/" + set.map_name + ".ai",
                                 multi ? std::string() : set.cast_script);
  rtcw_campaign_start(r.game, r.campaign, r.level, entity_file, cast_file,
                      RtcwBotMaps{set.bot_small, set.bot_large},
                      RtcwRouteCaches{set.route_small, set.route_large},
                      rtcw_guests_on(set.map_name, set.monsters), set.monsters_match);
  // Whoever draws the level reads the models of the monsters it is to hold.
  for (const RtcwCampaignCast& cast : r.campaign.casts)
    if (cast.guest != 0) rtcw_file_number(r, kRtcwSpTextModels, gc::rtcw_guest(cast.guest).model);
  if (multi) {
    rtcw_match_stage_opens(r);
    rtcw_match_script_starts(r);
  }
  r.campaign.gathering = !multi;
  r.campaign.warriors_sink = !multi && set.map_name.starts_with("end");
  rtcw_items_known(r);
  rtcw_flag_start(r);
  if (r.spots.empty()) {
    r.fault = "the map has no spot for a player to appear at";
    return false;
  }
  return true;
}

void rtcw_rules_end(RtcwGameRules& r) {
  rtcw_match_logs(r, gc::log_ends());
  rtcw_match_logs(r, gc::kLogRule);
  for (int slot = 0; slot < int(r.seats.size()); ++slot)
    if (r.game.ents.size() > size_t(slot) && r.game.ents[size_t(slot)].r.linked)
      g3::space_unlink(r.space, r.game.ents[size_t(slot)]);
}

// The characters' commands the campaign made this frame, each through the same move as a
// player's; the body keeps the flags its seat gave it, and stays out of the space while it waits.
void rtcw_rules_run_casts(RtcwGameRules& r) {
  for (int slot = 1; slot < kRtcwGameClients; ++slot) {
    RtcwEnt& e = r.game.ents[size_t(slot)];
    // The dead are given no command: they lie still, and fall where nothing holds them.
    if (slot < kRtcwWatchSlots) tell_look(r, slot);
    const bool dead = r.game.clients[size_t(slot)].move_type == gc::kRtcwMoveDead;
    if (!r.campaign.cast_fresh[size_t(slot)] && !dead) continue;
    r.campaign.cast_fresh[size_t(slot)] = false;
    const bool seated = e.s.type == gc::kRtcwTypePlayer && (e.r.sv_flags & kRtcwSvCast) != 0;
    if (!seated || !e.r.linked) continue;
    const int32_t owner = slot < kRtcwWatchSlots ? r.campaign.cast_in[size_t(slot)] : -1;
    if (owner != r.cast_owner[size_t(slot)]) {
      r.cast_owner[size_t(slot)] = owner;
      r.cast_keep[size_t(slot)] = {};
      r.cast_last[size_t(slot)] = {};
      r.wounds[size_t(slot)] = {};
      rtcw_peril_clear(r, slot);
    }
    gc::RtcwCommand cmd;
    cmd.server_time = r.game.level_time;
    if (!dead) cmd = r.campaign.cast_commands[size_t(slot)];
    std::vector<int32_t> touched;
    const int32_t events = r.game.clients[size_t(slot)].event_sequence;
    const gc::RtcwMove moved =
        move_body(r, slot, cmd, r.cast_last[size_t(slot)], r.cast_keep[size_t(slot)], touched);
    if (dead) rtcw_corpse_pushed(r, slot);
    r.cast_last[size_t(slot)] = cmd;
    const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
    gc::rtcw_player_to_entity(r.game.clients[size_t(slot)], r.cast_keep[size_t(slot)], e.s,
                              r.set.release, true);
    e.s.anim_move = rtcw_anims_movetype(r.game.anims, ps);
    e.r.origin = {ps.origin[0], ps.origin[1], ps.origin[2]};
    for (int i = 0; i < 3; ++i) e.s.origin[i] = ps.origin[i];
    g3::space_link(r.space, e);
    rtcw_peril_moved(r, slot, moved.water_level, moved.water_type, events);
    rtcw_fire_events(r, slot, events);
    hear_move(r, slot, events, cmd.buttons);
    after_move(r, slot, touched);
  }
}

namespace {
// The characters whose use key went down this frame.
void press_uses(RtcwGameRules& r) {
  for (const int32_t slot : std::exchange(r.campaign.presses, {}))
    if (r.game.clients[size_t(slot)].stats[gc::kRtcwStatHealth] > 0)
      use_ahead(r, slot, r.cast_last[size_t(slot)]);
}

// The blows and blasts monsters' own moves brought this frame.
void land_strikes(RtcwGameRules& r) {
  for (const RtcwStrike& s : std::exchange(r.campaign.strikes, {})) {
    if (s.reach > 0) {
      rtcw_blast(r, {.at = s.at,
                     .shooter = s.slot,
                     .damage = s.damage,
                     .reach = s.reach,
                     .cause = s.cause,
                     .spared = s.slot});
      continue;
    }
    if (!rtcw_is_body(r, s.target)) continue;
    rtcw_harm(r, {.target = s.target,
                  .attacker = s.slot,
                  .way = s.way,
                  .at = s.at,
                  .damage = s.damage,
                  .cause = s.cause});
    float(&speed)[3] = r.game.clients[size_t(s.target)].velocity;
    speed[0] += s.thrown.x;
    speed[1] += s.thrown.y;
    speed[2] += s.thrown.z;
  }
}

}  // namespace

void rtcw_rules_frame(RtcwGameRules& r, int32_t level_ms) {
  if (r.held) return;
  r.game.previous_time = r.game.level_time;
  r.game.level_time = level_ms;
  const bool opened = r.game.single() && rtcw_level_opens(r);
  // What moves on its own moves first, with its riders: a script that asks where its lift is now
  // would otherwise find it there already, and leave them behind.
  follow_paths(r);
  rtcw_foreign_frame(r);
  rtcw_doors_frame(r.door_parts, r.game.ents.data(), r.game.level_time);
  settle_doors(r);
  if (r.game.single()) {
    if (!r.seats.empty()) {
      r.campaign.player_buttons = r.seats[0].last.buttons;
      r.campaign.cast_commands[0] = r.seats[0].last;
    }
    rtcw_campaign_bar_ground(r);
    rtcw_campaign_frame(r.game, r.campaign);
    press_uses(r);
    land_strikes(r);
    rtcw_guest_shots(r);
    for (const int32_t slot : std::exchange(r.campaign.bursts, {})) rtcw_burst(r, slot);
    rtcw_rules_run_casts(r);
  } else {
    rtcw_match_script_frame(r);
  }
  rtcw_worn_frame(r);
  rtcw_missiles_frame(r);
  rtcw_flag_frame(r);
  r.game.single() ? rtcw_fires_frame(r) : rtcw_match_flames_frame(r);
  r.game.single() ? rtcw_mounted_frame(r) : rtcw_match_guns_frame(r);
  rtcw_switches_frame(r);
  rtcw_fittings_frame(r);
  rtcw_devices_frame(r);
  if (r.game.single()) rtcw_swarms_frame(r);
  rtcw_furniture_frame(r);
  rtcw_dressings_frame(r);
  rtcw_breaks_frame(r);
  rtcw_items_frame(r);
  open_named_doors(r);
  settle_doors(r);
  rtcw_perils_frame(r);
  rtcw_door_noises(r);
  rtcw_scene_told(r);
  if (!r.game.single()) rtcw_match_frame(r);
  rtcw_sounds_told(r);
  rtcw_told_frame(r);
  for (int slot = 0; slot < int(r.seats.size()); ++slot) {
    if (r.seats[size_t(slot)].state != RtcwSeatState::kPlaying) continue;
    if (rtcw_match_unseen(r, slot)) continue;
    rtcw_show_wounds(r, slot);
    rtcw_show_player(r, slot, true);
  }
  RtcwCampaign& c = r.campaign;
  for (; c.faults_told < c.faults.size(); ++c.faults_told)
    r.console.push_back("Level script: " + c.faults[c.faults_told]);
  if (r.game.single()) {
    // Nobody sees the level before the player is in it.
    if (!c.gathering) rtcw_joints_frame(r.game);
    rtcw_camera_frame(r);
    rtcw_level_goes_on(r, opened);
  }
}

std::string rtcw_seemly_name(std::string_view asked) {
  constexpr size_t kLongest = 35;
  constexpr int kMostSpaces = 3;
  std::string name;
  int spaces = 0;
  bool letters = false;
  for (size_t at = 0; at < asked.size(); ++at) {
    const char c = asked[at];
    if (c == '^') {
      if (at + 1 == asked.size()) break;
      const char colour = asked[++at];
      if (((colour - '0') & 7) == 0) continue;  // black is not to be had
      if (name.size() + 2 > kLongest) break;
      name.append({c, colour});
      continue;
    }
    spaces = c == ' ' ? spaces + 1 : 0;
    if (spaces > kMostSpaces || (c == ' ' && name.empty())) continue;
    if (name.size() == kLongest) break;
    name += c;
    letters = true;
  }
  return letters ? name : "UnnamedPlayer";
}

std::string rtcw_rules_connect(RtcwGameRules& r, int slot, std::string info, bool first) {
  if (slot < 0 || slot >= int(r.seats.size())) return "The server is full.";
  RtcwSeat& seat = r.seats[size_t(slot)];
  if (first && !r.held) seat = RtcwSeat{};
  seat.state = RtcwSeatState::kConnected;
  seat.info = std::move(info);
  seat.name = rtcw_seemly_name(g3::info_get(seat.info, "name"));
  // Multiplayer: a new client watches until it picks a side; single player has one side.
  if (r.set.release == gc::RtcwRelease::kMulti && seat.team == kRtcwTeamFree)
    seat.team = kRtcwTeamSpectator;
  rtcw_match_connected(r, slot, first);
  rtcw_set_text(r, rtcw_player_text(r.set.release) + slot, player_text(r, slot));
  return {};
}

void rtcw_rules_begin(RtcwGameRules& r, int slot) {
  if (r.set.release == gc::RtcwRelease::kSingle) {
    rtcw_appear(r, slot, rtcw_pick_spot(r, "info_player_deathmatch", true), false);
    if (slot == 0) rtcw_campaign_player_spawns(r.game, r.campaign);
    return;
  }
  rtcw_match_begin(r, slot);
}

void rtcw_rules_resume(RtcwGameRules& r, int slot) {
  if (!r.held) return rtcw_rules_begin(r, slot);
  RtcwSeat& seat = r.seats[size_t(slot)];
  gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  // A game saved in one box may be played on in another.
  const sh::BodyBoxes* body = sh::body_boxes(r.set.body);
  const bool same = ps.maxs[0] == (body != nullptr ? body->half : gc::kRtcwBoxHalf);
  if (!same && ps.stats[gc::kRtcwStatHealth] > 0) gc::rtcw_wear_body(ps, body);
  seat.last = {};
  rtcw_turn_view(r, slot, {ps.view_angles[0], ps.view_angles[1], ps.view_angles[2]});
  seat.state = RtcwSeatState::kPlaying;
  r.held = false;
  rtcw_level_resumed(r);
  rtcw_flag_resumed(r);
}

void rtcw_rules_move(RtcwGameRules& r, int slot, const gc::RtcwCommand& asked) {
  RtcwSeat& seat = r.seats[size_t(slot)];
  gc::RtcwCommand cmd = rtcw_held_command(r, slot, asked);
  // A client's clock may run a little off the level's, never further.
  cmd.server_time = std::clamp(cmd.server_time, r.game.level_time - kClockBehindMs,
                               r.game.level_time + kClockAheadMs);
  r.match.players[size_t(slot)].aimed_ms = cmd.server_time;
  if (const int32_t step = rtcw_step_of(r.set); step > 0)
    cmd.server_time = (cmd.server_time + step - 1) / step * step;
  const int32_t pressed = cmd.buttons & ~seat.last.buttons;
  if (rtcw_match_at_end(r)) {
    seat.last = cmd;
    return;
  }
  const bool playing = seat.state == RtcwSeatState::kPlaying;
  const bool looks_on =
      playing && !r.game.single() && rtcw_match_watch(r, slot, pressed, cmd.server_time);
  const bool fights = !r.game.single() && !looks_on && seat.team != kRtcwTeamSpectator;
  if (playing && fights && !rtcw_match_awake(r, slot, cmd)) return;
  if (playing && !looks_on) {
    std::vector<int32_t> touched;
    const int32_t events = r.game.clients[size_t(slot)].event_sequence;
    r.aim_was[size_t(slot)] = r.game.clients[size_t(slot)].aim_spread;
    rtcw_recoil(r, slot, cmd);
    constexpr int32_t kFreshMs = 20000;
    if (seat.tireless) r.game.clients[size_t(slot)].sprint_time = kFreshMs;
    const gc::RtcwMove moved = move_body(r, slot, cmd, seat.last, seat.keep, touched);
    if (!r.game.single())
      rtcw_match_lived(r, slot, std::clamp(cmd.server_time - seat.last.server_time, 0, 200));
    rtcw_show_player(r, slot, true);
    rtcw_peril_moved(r, slot, moved.water_level, moved.water_type, events);
    rtcw_fire_events(r, slot, events);
    if (!r.game.single()) {
      rtcw_match_down(r, slot, cmd.up_move > 0);
      rtcw_match_look_for_medic(r, slot);
      rtcw_match_drop_button(r, slot, (cmd.weapon_buttons & gc::kRtcwWeaponDrop) != 0);
    }
    if (r.game.single()) {
      rtcw_held_used(r, slot, events);
      kick_ahead(r, slot, cmd);
    }
    hear_move(r, slot, events, cmd.buttons);
    after_move(r, slot, touched);
    rtcw_flag_moved(r, slot);
    if ((cmd.buttons & ~seat.last.buttons & gc::kRtcwButtonActivate) != 0) use_ahead(r, slot, cmd);
    r.game.single() ? rtcw_hints_look(r, slot) : rtcw_match_hints_look(r, slot);
  }
  seat.last = cmd;
}

void rtcw_rules_typed(RtcwGameRules& r, int slot, const std::vector<std::string_view>& words) {
  if (rtcw_peril_told(r, words) || rtcw_camera_told(r, slot, words) ||
      rtcw_cheat_typed(r, slot, words) || rtcw_flag_typed(r, slot, words))
    return;
  if (words.empty()) return;
  const auto no_such_word = [&](std::string_view mark) {
    std::string told = "print \"unknown cmd";
    told.append(mark).append(" ").append(words[0]).append("\n\"");
    r.out.push_back({slot, std::move(told)});
  };
  if (r.set.release == gc::RtcwRelease::kMulti) {
    if (!rtcw_match_typed(r, slot, words)) no_such_word("[lof]");
    return;
  }
  // Words a lone player has no use for are let be; others are told they are none.
  constexpr std::array<std::string_view, 14> kLetBe = {
      "aicast",    "say",    "say_team",   "say_limbo",  "tell", "score", "fogswitch",
      "levelshot", "follow", "follownext", "followprev", "team", "gc",    "setspawnpt"};
  if (std::ranges::any_of(kLetBe,
                          [&](std::string_view word) { return g3::same_word(word, words[0]); }))
    return;
  no_such_word("");
}

void rtcw_rules_info(RtcwGameRules& r, int slot, std::string info) {
  RtcwSeat& seat = r.seats[size_t(slot)];
  seat.info = std::move(info);
  std::string name = rtcw_seemly_name(g3::info_get(seat.info, "name"));
  if (!r.game.single() && seat.state == RtcwSeatState::kPlaying && name != seat.name)
    r.out.push_back({-1, "print \"[lof]" + seat.name + "^7 [lon]renamed to[lof] " + name + "\n\""});
  seat.name = std::move(name);
  rtcw_set_text(r, rtcw_player_text(r.set.release) + slot, player_text(r, slot));
}

void rtcw_rules_gone(RtcwGameRules& r, int slot) {
  rtcw_flag_leaves(r, slot);
  if (!r.game.single()) rtcw_match_left(r, slot);
  RtcwEnt& e = r.game.ents[size_t(slot)];
  if (e.r.linked) g3::space_unlink(r.space, e);
  e = RtcwEnt{};
  e.s.number = slot;
  r.game.clients[size_t(slot)] = gc::RtcwPlayerState{};
  r.seats[size_t(slot)] = RtcwSeat{};
  rtcw_set_text(r, rtcw_player_text(r.set.release) + slot, std::string());
}

}  // namespace shooters_edge::server
