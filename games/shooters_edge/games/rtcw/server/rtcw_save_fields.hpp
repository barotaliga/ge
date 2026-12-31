// How Return to Castle Wolfenstein's saves describe a type (engine/save/io.hpp), and the types the
// game's rules share with its clients and the kit: the player's and an entity's records, a
// command, a script's text and run, the bot library's state.
//
// - **A field cannot be forgotten.** `RTCW_SAVED(Type, field, ...)` unpacks the type into every one
//   of its fields by name: a field added to the type and not to its line does not compile, and the
//   compiler names the line. A type that keeps something a save must not hold (a pointer, what the
//   level's start works out again) spells its describe out and says so beside it.
// - **The bot library** over a bot map: the bot map, the ways across its areas and the brush
//   models come from the level; what is saved is the areas shut, who stands in which area, the
//   entities as last handed over, its clock, its dice and its bots' hands.
//
// ge:summary Return to Castle Wolfenstein's saves: the fields of player, entities and bots
// ge:keywords rtcw save load describe savegame field structured-binding bot-library rtcw_saved
// ge:skill save shooter
// ge:test tests/rtcw_save_test.cpp
#pragma once

#include "gen3/bot_move.hpp"
#include "gen3/level_script.hpp"
#include "gen3/space.hpp"
#include "save/io.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_anim_play.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_figure_motion.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_figure_pose.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_shots.hpp"

// `Type`'s fields, all of them, walked in the order given.
#define RTCW_SAVED(Type, ...)               \
  template <class Io>                       \
  void describe(Io& io, Type& v) {          \
    auto& [__VA_ARGS__] = v;                \
    ge::classic::save_all(io, __VA_ARGS__); \
  }

namespace ge::classic {

template <class Io, class... Fields>
void save_all(Io& io, Fields&... fields) {
  (io(fields), ...);
}

}  // namespace ge::classic

namespace ge::shooter {

RTCW_SAVED(Vec3f, x, y, z);

}  // namespace ge::shooter

namespace ge::classic {

RTCW_SAVED(RtcwTrajectory, kind, time, duration, base, delta);
RTCW_SAVED(RtcwEntityState, number, type, flags, pos, apos, time, time2, origin, origin2, angles,
           angles2, other_entity, other_entity2, ground_entity, loop_sound, constant_light,
           light_intensity, model, model2, frame, client, solid, event, event_parm, event_sequence,
           events, event_parms, powerups, weapon, legs_anim, torso_anim, density, damage_flags,
           fire_start, fire_end, ai_character, team, effect_times, ai_state, anim_move);
RTCW_SAVED(RtcwPlayerState, command_time, move_type, bob_cycle, move_flags, move_time, origin,
           velocity, weapon_time, weapon_delay, grenade_time_left, gravity, lean, speed,
           delta_angles, ground_entity, legs_timer, torso_timer, legs_anim, torso_anim,
           movement_dir, entity_flags, event_sequence, events, event_parms, client, weapons, weapon,
           weapon_state, weapon_anim, view_angles, view_height, damage_event, damage_yaw,
           damage_pitch, damage_count, mins, maxs, crouch_max_z, crouch_view_height,
           stand_view_height, dead_view_height, run_speed_scale, sprint_speed_scale,
           crouch_speed_scale, friction, view_locked, view_locked_entity, ai_character, team,
           gun_fx, fire_start, weapon_heat, sprint_time, aim_spread, ai_state, cursor_hint,
           cursor_hint_value, footstep_count, class_weapon_time, stats, persistant, powerups,
           holdable, ammo, ammo_clip);
RTCW_SAVED(RtcwCommand, server_time, angles, buttons, weapon_buttons, weapon, holdable,
           forward_move, right_move, up_move, kick, client_damage, class_setup, identify_client);

template <class Io>
void describe(Io& io, RtcwMoveKeep& v) {
  auto& [old_event_sequence, external_event, external_event_parm, external_event_time, item,
         holding, ping, move_frame_count, entity_event_sequence, sprint_exert_time, jump_time,
         weapon_anim_timer, released_fire, aim_spread_float, last_fire_time, quick_grenade_time,
         lean_stop_time, weapon_heats, venom_time, accuracy_show, accuracy_hide, identify_client,
         block_center_view_time, run_frame, run_shots] = v;
  save_all(io, old_event_sequence, external_event, external_event_parm, external_event_time, item,
           holding, ping, move_frame_count, entity_event_sequence, sprint_exert_time, jump_time,
           weapon_anim_timer, released_fire, aim_spread_float, last_fire_time, quick_grenade_time,
           lean_stop_time, weapon_heats, venom_time, accuracy_show, accuracy_hide, identify_client,
           block_center_view_time);
  io.since(2, run_frame, 0);
  io.since(2, run_shots, 0);
}

RTCW_SAVED(RtcwAnimNow, value);
RTCW_SAVED(RtcwHeadClock, frame, old_frame, frame_ms, old_frame_ms, voice_sum, voice_steps,
           blink_ms);
RTCW_SAVED(RtcwFigureMotion, turn_rate, shuts_ms, seen_ms, legs, torso, legs_yaw, torso_yaw,
           torso_pitch, head, at, speed, rise, events, shot_ms, hot_ms, hurt_ms, hurt_left,
           legs_way);
RTCW_SAVED(RtcwJointAt, has, at, axes);
RTCW_SAVED(RtcwExertVoice, last_time, last);
RTCW_SAVED(RtcwRecoil, up, aside);
RTCW_SAVED(RtcwLoad, strike, blast, reach, speed);

}  // namespace ge::classic

namespace ge::gen3 {

RTCW_SAVED(PartClock, playing, frame, before, frame_at, before_at, clip_from, back);
RTCW_SAVED(Swing, angle, turning);
RTCW_SAVED(ScriptAction, action, argument, line);
RTCW_SAVED(ScriptEvent, event, argument, actions);
RTCW_SAVED(ScriptBlock, events);
RTCW_SAVED(ScriptRunner, event, action, changed_ms, run_id);
RTCW_SAVED(BotHands, think_time, dir, speed, view, actions, weapon);
RTCW_SAVED(BotAvoidSpot, at, radius, kind);
RTCW_SAVED(BotMoveState, origin, velocity, view_offset, view, entity, client, presence, think_time,
           area, last_area, last_goal_area, last_way, last_origin, way_area, flags, jumped_way,
           way_until, avoid_way, avoid_tries, avoid_until, spots, grapple_distance, grapple_seen,
           look_ahead);
RTCW_SAVED(BotEntityState, kind, flags, origin, angles, old_origin, mins, maxs, ground, solid,
           model, model2, frame, event, event_parm, powerups, weapon, legs, torso);
RTCW_SAVED(BotEntity, state, seen, number, since, at, before);

// The brush models are the map's.
template <class Io>
void describe(Io& io, BotEntities& v) {
  auto& [models, entities, frames] = v;
  ge::classic::save_all(io, entities, frames);
}

// What asks an entity's model belongs to the running level.
template <class Io>
void describe(Io& io, AasLinks& v) {
  auto& [in_area, of_entity, clip, world] = v;
  ge::classic::save_all(io, in_area, of_entity);
}

// The areas shut to routing. The rest is the bot map's, and the tables are worked out as asked.
template <class Io>
void describe(Io& io, AasRoutes& v) {
  auto& [aas, area_tfl, ins, across, goal_across, portal_most, disabled, area_tables,
         portal_tables] = v;
  const size_t areas = disabled.size();
  io(disabled);
  if constexpr (Io::kReading) {
    if (disabled.size() != areas) io.fail("a bot map of other areas than the level's");
    disabled.resize(areas);
    area_tables.clear();
    portal_tables.clear();
  }
}

// The bot map, the world and the numbers come from the level and its settings.
template <class Io>
void describe(Io& io, BotLib& v) {
  auto& [aas, routes, links, world, physics, entities, time, step, barrier, gravity, rocket_weapon,
         bfg_weapon, grapple_weapon, missile_kind, rng, hands] = v;
  ge::classic::save_all(io, routes, links, entities, time, rng, hands);
}

// Who is kept where, in what order: a trace meets them in it. The map's half and the way the
// space is parted are the level's.
template <class Io, class G>
void describe(Io& io, Space<G>& v) {
  auto& [sectors, sector_count, sector_of, next, map] = v;
  for (auto& sector : sectors) io(sector.head);
  ge::classic::save_all(io, sector_of, next);
}

}  // namespace ge::gen3
