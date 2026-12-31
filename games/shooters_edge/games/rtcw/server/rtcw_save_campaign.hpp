// Return to Castle Wolfenstein's campaign described for its saves (rtcw_save_fields.hpp): the
// mission, the scripts and where each stands, the characters and all they have in mind.
//
// ge:summary Return to Castle Wolfenstein's saves: the campaign's scripts, mission and characters
// ge:keywords rtcw save load describe savegame campaign script cast mission mood fight
// ge:skill save shooter
// ge:test tests/rtcw_save_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/server/rtcw_campaign_frame.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_save_fields.hpp"

namespace shooters_edge::server {

RTCW_SAVED(RtcwMission, needed, met, secrets, secrets_found, treasure, treasure_found, attempts,
           play_ms, aged_at, leaving, leave_at, settle_at, next_map);
RTCW_SAVED(RtcwScriptAction, op, name, text, words, line);
RTCW_SAVED(RtcwScriptEvent, kind, params, actions, line);
RTCW_SAVED(RtcwScriptStatus, run, flags, goto_id, goto_entity);
RTCW_SAVED(RtcwScript, kind, name, events, shape, status, at_frame, backup, counters, pause_until,
           player, tag);
RTCW_SAVED(RtcwEntityCommand, op, target, reaches, flags, name, speed, angles, ms, first, last,
           rate, health);
RTCW_SAVED(RtcwCampaignScript, script, number, commands, first, plays_on);
RTCW_SAVED(RtcwCastWeapon, weapon, ammo);
RTCW_SAVED(RtcwCastSetup, character, attributes, team, skin, head, weapons, health, flags, state,
           inactive, no_revive, usable, quiet_feet, crouch_scale, friction, mins, maxs, crouch_z);
RTCW_SAVED(RtcwScriptBlock, name, events, attribute_set, attribute, corpse_sharing_off, secrets,
           kit);
RTCW_SAVED(RtcwScriptRead, found, fault, block);
template <class Io>
void describe(Io& io, RtcwCampaignCast& v) {
  auto& [spawner, slot, script, name, target_name, target, setup, read, world, guest, harm] = v;
  ge::classic::save_all(io, spawner, slot, script, name, target_name, target, setup, read, world,
                        guest);
  io.since(5, harm, 1.0F);
}
RTCW_SAVED(RtcwCastWaiting, spawner, try_at);
RTCW_SAVED(RtcwCastQueue, waiting, taken, queued, joins_at, joins_then);
RTCW_SAVED(RtcwSeen, trail, seen_pos, seen_vel, direct_pos, seen_at, checked_at, missed_at,
           direct_at, direct_checked_at, direct_missed_at, health_seen, marks, trail_count);
RTCW_SAVED(RtcwWatchMind, seen, state, corpse_said);
RTCW_SAVED(RtcwWatchCursor, next);
RTCW_SAVED(RtcwMood, enemy, last_enemy, attack_count, pause_until, hold_fire_until,
           script_hold_fire_until, script_blind_until, script_target, query_began, query_count,
           query_count_until, query_lock_at, heard_at, impact_at);
RTCW_SAVED(RtcwPace, scale, walk, speed);
RTCW_SAVED(RtcwCastDrive, view, ideal, pace, hands);
RTCW_SAVED(RtcwCastThink, func, changed_at, follow, reach, slow, is_goto, asked_until, after,
           stride, stride_frame, pace, view_locked, lock, place);
RTCW_SAVED(RtcwCastMove, ms, went, has_went, blocked, area, area_at);
RTCW_SAVED(RtcwBlock, steer_until, steer_yaw, search_after, aside_until, aside_at, keeps_place);
RTCW_SAVED(RtcwIdle, yaw, yaw_left, next_look_at, no_head_look, inspect, on_way, route_at,
           route_seen);
RTCW_SAVED(RtcwHearing, noise_at, impact_start, impact_end, impact_from, impact_ignore_until,
           wait_until, hunt_look_at, turning, look_back, on_way, looking);
RTCW_SAVED(RtcwArms, weapon, by_script, last_fired_at, fired_at);
RTCW_SAVED(RtcwFight, cover_at, crouch_until, chase_began, pain_at, rolled_at, released_until,
           no_reload_until, health_last, hit_at, hit_enemy, hit_weapon, hit, crouches, attacks,
           reloads, crouched);
RTCW_SAVED(RtcwHold, still_until, back_until, goes_back, at);
RTCW_SAVED(RtcwCover, place, watch, spot, spot_until, spot_look_at, hunted_at, mark, stop_until,
           turn_at, has_place, ducks, settled);
RTCW_SAVED(RtcwDanger, at, keep_away, entity, until, sidestep_at);
RTCW_SAVED(RtcwLife, died_at, rises_at, rising_till, sinks_at, last, over, rests);
RTCW_SAVED(RtcwToss, flushed_at, throws, grenade, bursts, foot_back, kicked);
RTCW_SAVED(RtcwPain, free_at, sum, sum_at);
RTCW_SAVED(RtcwActing, clip_until, clip, view_until, view_held_until, view, pain);
RTCW_SAVED(RtcwOwnMove, move, struck, act, landed);
RTCW_SAVED(RtcwCry, next_at, due);
RTCW_SAVED(RtcwGuestDuck, duck_frame, duck_fresh, duck_shoot, ducked, duck_hold);
template <class Io>
void describe(Io& io, RtcwGuestNow& v) {
  auto& [attack, burst_frame, loops, aimed, struck, leapt, fire_at, burst_until, busy_until,
         attack_finished, aim_at, guest, thought_at, asked_at, feels_at, strides, run_first,
         run_last, run_frame, held, posed_at, falls, bursts, fell_by, gait, harm, harm_left, duck] =
      v;
  ge::classic::save_all(io, attack, burst_frame, loops, aimed, struck, leapt, fire_at, burst_until,
                        busy_until, attack_finished, aim_at, guest, thought_at, asked_at, feels_at,
                        strides, run_first, run_last, run_frame, held, posed_at, falls, bursts,
                        fell_by, gait);
  io.since(4, duck, RtcwGuestDuck{});
  io.since(5, harm, 1.0F);
  io.since(5, harm_left, 0.0F);
}
RTCW_SAVED(RtcwGuestShot, what, slot, attack, damage, reach, from, way);
RTCW_SAVED(RtcwMarks, unharmed, not_target, steady, zooming, routed, parachute);
RTCW_SAVED(RtcwCompany, leader, asked_at);
RTCW_SAVED(RtcwDoorway, marker, door, asked_at, resume);
RTCW_SAVED(RtcwHeinrich, stomped_at, taunted_at, raised_at, kills_at, to_raise, spirits_loose);
RTCW_SAVED(RtcwBlockShared, searched_at);
RTCW_SAVED(RtcwUse, entity, user);
RTCW_SAVED(RtcwAlert, entity, by_cast);
RTCW_SAVED(RtcwCastCall, name, event);
RTCW_SAVED(RtcwThingCall, entity, event, params);
RTCW_SAVED(RtcwMatchOrder, op, entity, words);
RTCW_SAVED(RtcwDrop, slot, weapon);
RTCW_SAVED(RtcwScene::Loop, entity, sound);
RTCW_SAVED(RtcwScene::Setting, name, value);
RTCW_SAVED(RtcwScene::Hanging, entity, on, tag);
RTCW_SAVED(RtcwScene, loops, hangings, words, music, settings, fade, stats);
RTCW_SAVED(RtcwLuggage, map, weapon, weapons, ammo, clips, stats, kept, powerups, holdable);
RTCW_SAVED(RtcwBarred, entity, areas);
RTCW_SAVED(RtcwStrike, slot, target, damage, reach, cause, way, at, normal, thrown);

// The bot map and its route cache are the level's; the searches' buffers start over each search.
template <class Io>
void describe(Io& io, RtcwBotWorld& v) {
  auto& [aas, lib, routes, hide, attack] = v;
  bool walked = lib != nullptr;
  io(walked);
  if (walked != (lib != nullptr))
    io.fail(walked ? "a bot map the level lacks"
                   : "a level with no bot map, where this one has it");
  else if (walked)
    io(*lib);
}

RTCW_SAVED(RtcwCampaign, mission, scripts, script_of, number_of, entity_scripts, leave, gathering,
           warriors_sink, track, carried, waiting, faults, faults_told, rng, casts, cast_of,
           cast_in, depths, queue, minds, watch, moods, denied, drives, thinks, moves, worlds,
           blocks, idles, hearings, arms, fights, holds, covers, dangers, lives, tosses, acting,
           dodged_at, waking, own_moves, guards, cries, marks, company, doorways, dismounting,
           guests, heinrich, spirits_at, guarded_at, flushed_at, kicked_at, spot_asked_at,
           block_shared, player_buttons, cast_commands, cast_fresh, uses, alerts, presses, calls,
           things, orders, drops, bursts, scene, strikes, guest_shots, barred);

}  // namespace shooters_edge::server
