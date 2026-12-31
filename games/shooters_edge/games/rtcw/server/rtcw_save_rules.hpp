// Return to Castle Wolfenstein's single player level described for its saves
// (rtcw_save_fields.hpp): its entities, its bodies, and all the rules keep beside them.
//
// Not described: what the level's start makes anew from the map and the settings (the settings,
// the spawned level, the spots), and what the server reads and empties each frame.
//
// ge:summary Return to Castle Wolfenstein's saves: the rules' entities, bodies, doors, items
// ge:keywords rtcw save load describe savegame rules entity door item switch missile seat
// ge:skill save shooter
// ge:test tests/rtcw_save_test.cpp
#pragma once

#include <array>
#include <string>

#include "shooters_edge/games/rtcw/defs/rtcw_worn_arms.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_casts.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_barrels.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_save_campaign.hpp"

namespace shooters_edge::server {

RTCW_SAVED(RtcwShared, linked, link_count, sv_flags, single_client, brush_model, mins, maxs,
           contents, absmin, absmax, origin, angles, owner, event_time);
RTCW_SAVED(RtcwEnt, s, r);
RTCW_SAVED(RtcwSpEntity, number, spawn, item, scripted, class_name, model, model2, target,
           target_name, target_death, message, team, ai_attributes, ai_name, ai_skin, ai_head,
           light_style, shader, spawn_item, track, script_name, origin, angles, rotate, color,
           speed, close_speed, wait, random, duration, degrees, arc_h, arc_v, delay, spawnflags,
           count, health, damage, ai_team, key, stand, radius, start_size, end_size, pairs);
RTCW_SAVED(RtcwOpenDoor, entity, area, other);
RTCW_SAVED(RtcwGunPost, entity, base, rest, arc_h, arc_v, grab_arc, accuracy, damage, health,
           base_health, user, hold, high, wrecked, wanted, next_think, strained_at, flash,
           flash_until, taken_from, swings_until);
RTCW_SAVED(RtcwAnimSound, slot, sound);

// Each body's figure by its name: its files are read again.
template <class Io>
void describe(Io& io, RtcwBodyAnims& v) {
  auto& [release, files, figures, worn, now, rng, sounds, faults, hushed] = v;
  int32_t slot = 0;
  for (const auto& body : v.worn) {
    std::string figure = body ? body->name : std::string();
    io(figure);
    if constexpr (Io::kReading) rtcw_anims_wear(v, slot, figure);
    ++slot;
  }
  ge::classic::save_all(io, now, rng, sounds, faults, hushed);
}

// Each body's skin and head by name, its clocks and its joints: the figures are read again.
template <class Io>
void save_joints(Io& io, RtcwGame& game) {
  int32_t slot = 0;
  for (RtcwJointBody& body : game.joints.bodies) {
    std::string skin = body.skin, head = body.head;
    ge::classic::save_all(io, skin, head);
    if constexpr (Io::kReading) rtcw_joints_wear(game, slot, skin, head);
    ++slot;
    if (skin.empty()) continue;
    auto& [worn, headed, figure, motion, known, at] = body;
    ge::classic::save_all(io, motion, known, at);
  }
}

template <class Io>
void describe(Io& io, RtcwGame& v) {
  auto& [game_type, skill, level_time, previous_time, start_time, ents, clients, sp, guns, space,
         sight, anims, joints] = v;
  const size_t entities = ents.size();
  const size_t bodies = clients.size();
  ge::classic::save_all(io, game_type, skill, level_time, previous_time, start_time, ents, clients,
                        sp, guns, sight.open, anims);
  if constexpr (Io::kReading) rtcw_sight_rejoin(sight);
  save_joints(io, v);
  if constexpr (Io::kReading) {
    if (ents.size() != entities || sp.size() != entities || clients.size() != bodies)
      io.fail("a level of another size than the game's");
    ents.resize(entities);
    sp.resize(entities);
    clients.resize(bodies);
  }
}

template <class Io>
void describe(Io& io, RtcwSeat& v) {
  auto& [state, info, name, team, ping, keep, last, recoil, tireless, recoil_until, hint_due,
         kick_until, strike_due, strike_weapon, left_barrel] = v;
  ge::classic::save_all(io, state, info, name, team, ping, keep, last, recoil, tireless,
                        recoil_until, hint_due, kick_until);
  io.since(2, strike_due, 0);
  io.since(2, strike_weapon, 0);
  io.since(3, left_barrel, false);
}

RTCW_SAVED(RtcwCamera, entity, at);
RTCW_SAVED(RtcwDoorPart, entity, lead, next, swings, toggle, crusher, no_flip, stays_open,
           always_heard, manner, state, shut, open, axis, degrees, open_ms, shut_ms, wait_ms, key,
           in_use, shut_at, user, leave_until, harm, noise, starts_open, name, team);
RTCW_SAVED(RtcwDoorHeard, entity, noise, manner);
RTCW_SAVED(RtcwDoorPortal, entity, open);
RTCW_SAVED(RtcwDoorOpened, entity, user);
RTCW_SAVED(RtcwDoors, parts, part_of, moved, portals, reached, refused, opened, heard);
RTCW_SAVED(RtcwBreakable, entity, state, by, gives_way, light, health, tough, blast, mass, stuff,
           wait, goes_ms, target);
RTCW_SAVED(RtcwDoorNamed, entity, user, manner, by);
RTCW_SAVED(RtcwBreaks, all, manner, doors, broken, unanswered);
RTCW_SAVED(RtcwItemOut, entity, item, there, dropped, hangs, back_ms, sound, page, by, count,
           gone_ms, home);
RTCW_SAVED(RtcwItems, all, down_ms, taken, stuck);
RTCW_SAVED(RtcwSwitch, entity, on, spent, due_ms, rest_ms, began_ms, user, left, key, sound,
           start_sound, end_sound, wait, spread);
RTCW_SAVED(RtcwSwitches, all, used, touched);
RTCW_SAVED(RtcwFitting, entity, due_ms, since_ms, health, sound, offset, settled, on, levels);
RTCW_SAVED(RtcwFittings, all, used);
RTCW_SAVED(RtcwFurniture, entity, due_ms, health, shards, frames, held_frame, ground, met,
           creaks_ms, left, state, stuff, barrel, released, slick, dealt, dealt_by, blast_ms,
           lid_ms, dry_ms, puff_ms, puffs);
RTCW_SAVED(RtcwFireColumn, entity, wanted);
RTCW_SAVED(RtcwFurnishings, all, columns, carried, broken);
RTCW_SAVED(RtcwDressing, entity, flags, health, shards, last_frame, loop_from, due_ms, strikes_ms,
           steps, damage, stuff, statue, frail, gone);
RTCW_SAVED(RtcwLeak, entity, stuff, force, lasts_ms, left);
RTCW_SAVED(RtcwDressings, all, leaks, spots, broken);
RTCW_SAVED(RtcwDevice, entity, kind, due_ms, mark, hangs_on);
RTCW_SAVED(RtcwHung, entity, on);
RTCW_SAVED(RtcwBat, entity, off);
RTCW_SAVED(RtcwSwarm, entity, out, over, gate, waited, due_ms, corner, from, to, since_ms, takes_ms,
           radius, bats);
RTCW_SAVED(RtcwTarget, entity, health, scripted, blasts_only);
RTCW_SAVED(RtcwPeril, depth, liquid, air_until, choke, heat, heat_at, burner);
RTCW_SAVED(RtcwWounds, taken, way, all_round, quiet_until);
RTCW_SAVED(RtcwTold, entity, since, heard, lent);

// The charge by its weapon: it is a row of the game's table, what a barrel flings, or another
// game's weapon's or monster's by a number of its own.
template <class Io>
void describe(Io& io, RtcwMissileInAir& v) {
  auto& [entity, charge, load, shooter, bursts_ms, health, lid, unarmed, work, left_alone_until,
         calls, trail, burst_at] = v;
  int32_t weapon = charge != nullptr ? charge->weapon : gc::kRtcwWeaponNone;
  if (const int32_t worn = gc::rtcw_worn_charge_number(charge); worn != 0) weapon = worn;
  if (const int32_t guests = gc::rtcw_guest_charge_number(charge); guests != 0) weapon = guests;
  bool flung = charge == &rtcw_flung_charge();
  ge::classic::save_all(io, weapon, flung);
  if constexpr (Io::kReading) {
    charge = flung                             ? &rtcw_flung_charge()
             : weapon >= gc::kRtcwGuestCharges ? gc::rtcw_guest_charge(weapon)
             : weapon >= gc::kRtcwWornCharges  ? gc::rtcw_worn_charge(weapon)
                                               : gc::rtcw_sp_charge(weapon);
    if (charge == nullptr) io.fail("a missile of a weapon that sends none");
  }
  ge::classic::save_all(io, entity, load, shooter, bursts_ms, health, lid, unarmed, work,
                        left_alone_until, calls, trail, burst_at);
}

// A match is never saved: its players are other people.
template <class Io>
void describe(Io& io, RtcwGameRules& v) {
  auto& [set, game, space, tracer, campaign, level, held, fell_at, seats, cast_keep, cast_last,
         aim_was, cast_owner, door_parts, breaks, items, switches, fittings, furnishings, dressings,
         devices, hung, swarms, foreign, targets, flag, match, rounds, camera, noises, wounds,
         perils, fires, crushed, told, speaking, missiles, spots, entity_count, dice, voice, texts,
         texts_changed, out, drops, doors, saves, console, printed, fault] = v;
  const size_t places = seats.size();
  const size_t text_count = texts.size();
  ge::classic::save_all(io, game, space, campaign, fell_at, seats, cast_keep, cast_last, cast_owner,
                        door_parts, breaks, items, switches, fittings, furnishings, dressings,
                        devices, hung, swarms, targets, camera, noises, wounds, perils, told,
                        speaking, missiles, entity_count, dice, voice, texts);
  if constexpr (Io::kReading) {
    aim_was = {};
    fires = {};  // the flames in the air are not kept
    if (seats.size() != places || texts.size() != text_count)
      io.fail("a game of other seats or texts than this one's");
    seats.resize(places);
    texts.resize(text_count);
  }
}

}  // namespace shooters_edge::server
