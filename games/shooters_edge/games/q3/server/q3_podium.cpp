// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// QUAKE III ARENA'S SINGLE-PLAYER ENDING: what the rules do as a single-player match reaches its
// intermission, before anyone is moved there.
//
// - **The report** (`postgame`): the rules ask the server's console to show the person's result:
//   how many played, his slot, then (unless he only watched) his accuracy in percent, his
//   impressive, excellent and gauntlet awards, his score and whether it was perfect (first, never
//   killed), then each player's slot, rank and score in rank order. Bots are never the person.
// - **The winners' stand**: the stand's model is put `g_podiumDist` in front of the
//   intermission's view and `g_podiumDrop` below it, turned to face the view, and put there again
//   every tenth of a second (the view may still be settling). The first three by rank stand on it
//   as still figures of themselves facing the view, the winner on top, second to the right and
//   third (with more than two playing) to the left, each idle with the weapon in hand (a
//   machinegun when none; the gauntlet's own stance with that). Two seconds in, the winner
//   gestures and taunts, and stands again once the gesture is over; `abort_podium` cuts the
//   gesture short.
//
// ge:summary Quake III Arena's single-player ending: the postgame report and the winners' stand
// ge:keywords q3 single-player podium winners-stand postgame abort_podium g_podiumdist
// ge:keywords g_podiumdrop celebrate taunt intermission q3_podium_begin q3_podium_think
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_single_test.cpp
#include <string>

#include "shooters_edge/games/q3/defs/q3_player_entity.hpp"
#include "shooters_edge/games/q3/server/q3_rules.hpp"

namespace shooters_edge::server {

namespace {

constexpr std::string_view kStandModel = "models/mapobjects/podium/podium4.md3";
constexpr int32_t kStandEveryMs = 100, kGestureAfterMs = 2000, kGestureMs = 34 * 66 + 50;

// Where each place stands on the stand, along the figure's own facing: ahead, to the right, up.
constexpr sh::Vec3f kPlaces[3] = {{0, 0, 74}, {-10, 60, 54}, {-19, -60, 45}};

// The figure's torso at rest: the gauntlet is held its own way.
int32_t resting(const gc::Q3EntityState& s) {
  return s.weapon == gc::kQ3Gauntlet ? gc::kQ3TorsoStand2 : gc::kQ3TorsoStand;
}

// The torso starting `anim` afresh (the restart mark flipped).
int32_t fresh(int32_t now, int32_t anim) {
  return ((now & gc::kQ3AnimToggle) ^ gc::kQ3AnimToggle) | anim;
}

sh::Vec3f stand_origin(const Q3Game& g) {
  const sh::Vec3f ahead = sh::angle_vectors(g.level.intermission_angle).forward;
  sh::Vec3f at = g.level.intermission_origin + ahead * static_cast<float>(g.set.podium_dist);
  at.z -= static_cast<float>(g.set.podium_drop);
  return at;
}

// A figure turned to face the view from the stand at `stand`, and put at its place there.
void place_figure(Q3Game& g, Q3Ent& figure, sh::Vec3f stand, int place) {
  const float yaw = gc::q3_yaw_of(g.level.intermission_origin - stand);
  figure.s.apos.base[0] = 0;
  figure.s.apos.base[1] = yaw;
  figure.s.apos.base[2] = 0;
  const sh::ViewAxes axes = sh::angle_vectors({0, yaw, 0});
  const sh::Vec3f off = kPlaces[place];
  q3_set_origin(figure, stand + axes.forward * off.x + axes.right * off.y + axes.up * off.z);
}

// A still figure of the player in `slot`, standing at `place` (0: first) on the stand.
int32_t spawn_figure(Q3Game& g, const Q3Ent& stand, int32_t slot, int place) {
  const Q3Ent& player = g.ents[slot];
  const Q3Client& c = g.clients[slot];
  Q3Ent& figure = q3_spawn(g);
  figure.class_name = q3_keep(g, c.pers.name);
  const int32_t number = figure.s.number;
  figure.s = player.s;
  figure.s.number = number;
  figure.s.type = gc::kQ3KindPlayer;
  figure.s.flags = figure.s.powerups = figure.s.loop_sound = figure.s.event = 0;
  figure.s.pos.kind = gc::kQ3TrStationary;
  figure.s.ground_entity = gc::kQ3EntityWorld;
  figure.s.legs_anim = gc::kQ3LegsIdle;
  if (figure.s.weapon == gc::kQ3WeaponNone) figure.s.weapon = gc::kQ3Machinegun;
  figure.s.torso_anim = resting(figure.s);
  figure.timestamp = g.level.time;
  figure.physics_object = true;
  figure.physics_bounce = 0;
  figure.r.sv_flags = player.r.sv_flags;
  figure.r.mins = player.r.mins;
  figure.r.maxs = player.r.maxs;
  figure.clip_mask = gc::kQ3Solid | gc::kQ3PlayerClip;
  figure.r.contents = gc::kQ3Body;
  figure.r.owner = player.r.owner;
  figure.take_damage = false;
  figure.count = c.ps.persistant[gc::kQ3PersRank] & ~kQ3RankTied;
  place_figure(g, figure, stand.r.origin, place);
  q3_link(g.space, figure);
  return figure.s.number;
}

// The person playing: the first slot in use that is not a bot's; -1 when there is none.
int32_t person(const Q3Game& g) {
  for (int32_t n = 0; n < g.level.max_clients; ++n)
    if (g.ents[n].in_use && !q3_is_bot(g.ents[n])) return n;
  return -1;
}

void ask_postgame(Q3Game& g) {
  const int32_t me = person(g);
  if (me < 0) return;
  q3_calculate_ranks(g);
  const Q3Level& level = g.level;
  const Q3Client& c = g.clients[me];
  const auto& kept = c.ps.persistant;
  std::string line =
      "postgame " + std::to_string(level.non_spectator_clients) + " " + std::to_string(me);
  if (c.sess.team == gc::kQ3TeamSpectator) {
    line += " 0 0 0 0 0 0";
  } else {
    const int32_t accuracy = c.accuracy_shots != 0 ? c.accuracy_hits * 100 / c.accuracy_shots : 0;
    const bool perfect = kept[gc::kQ3PersRank] == 0 && kept[gc::kQ3PersKilled] == 0;
    for (const int32_t n :
         {accuracy, kept[gc::kQ3PersImpressive], kept[gc::kQ3PersExcellent],
          kept[gc::kQ3PersGauntletFrag], kept[gc::kQ3PersScore], static_cast<int32_t>(perfect)})
      line += " " + std::to_string(n);
  }
  constexpr size_t kLineMost = 1023;
  for (int32_t i = 0; i < level.non_spectator_clients; ++i) {
    const int32_t n = level.sorted_clients[i];
    const auto& theirs = g.clients[n].ps.persistant;
    const std::string row = " " + std::to_string(n) + " " +
                            std::to_string(theirs[gc::kQ3PersRank]) + " " +
                            std::to_string(theirs[gc::kQ3PersScore]);
    if (line.size() + row.size() >= kLineMost) break;
    line += row;
  }
  g.console.push_back(std::move(line));
}

void celebrate(Q3Game& g, Q3Ent& figure) {
  figure.s.torso_anim = fresh(figure.s.torso_anim, gc::kQ3TorsoGesture);
  figure.think = Q3Think::podium_rest;
  figure.next_think = g.level.time + kGestureMs;
  // The taunt is the player's own, heard where he is.
  q3_add_event(g, g.ents[figure.s.client], gc::kQ3EvTaunt, 0);
}

}  // namespace

void q3_podium_begin(Q3Game& g) {
  if (g.set.game_type != gc::kQ3GameSinglePlayer) return;
  ask_postgame(g);
  Q3Level& level = g.level;
  for (int32_t& f : level.podium) f = -1;
  Q3Ent& stand = q3_spawn(g);
  stand.class_name = "podium";
  stand.s.type = gc::kQ3KindGeneral;
  stand.clip_mask = gc::kQ3Solid;
  stand.r.contents = gc::kQ3Solid;
  stand.s.model = q3_model_index(g, kStandModel);
  q3_set_origin(stand, stand_origin(g));
  stand.s.apos.base[1] = gc::q3_yaw_of(level.intermission_origin - stand.r.origin);
  q3_link(g.space, stand);
  stand.think = Q3Think::podium_place;
  stand.next_think = level.time + kStandEveryMs;
  const int places = level.non_spectator_clients > 2 ? 3 : 2;
  for (int place = 0; place < places && place < level.non_spectator_clients; ++place)
    level.podium[place] = spawn_figure(g, stand, level.sorted_clients[place], place);
  if (level.podium[0] >= 0) {
    Q3Ent& first = g.ents[level.podium[0]];
    first.think = Q3Think::podium_celebrate;
    first.next_think = level.time + kGestureAfterMs;
  }
}

void q3_podium_think(Q3Game& g, Q3Ent& e) {
  switch (e.think) {
    case Q3Think::podium_place: {
      e.next_think = g.level.time + kStandEveryMs;
      q3_set_origin(e, stand_origin(g));
      for (int place = 0; place < 3; ++place)
        if (g.level.podium[place] >= 0)
          place_figure(g, g.ents[g.level.podium[place]], e.r.origin, place);
      return;
    }
    case Q3Think::podium_celebrate:
      return celebrate(g, e);
    default:  // podium_rest: the gesture is over
      e.s.torso_anim = fresh(e.s.torso_anim, resting(e.s));
      return;
  }
}

void q3_podium_abort(Q3Game& g) {
  if (g.set.game_type != gc::kQ3GameSinglePlayer || g.level.podium[0] < 0) return;
  Q3Ent& first = g.ents[g.level.podium[0]];
  first.think = Q3Think::podium_rest;
  first.next_think = g.level.time;
}

}  // namespace shooters_edge::server
