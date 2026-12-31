// Return to Castle Wolfenstein's multiplayer spots and bodies (rtcw_match_spots.hpp).
//
// ge:summary Return to Castle Wolfenstein's team spots by objective, corpses laid, fallen, sunk
// ge:keywords rtcw match spawn-spot spawn-target team-spawn defender corpse body-queue body-sink
// ge:skill shooter
// ge:test tests/rtcw_match_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_match_spots.hpp"

#include <algorithm>
#include <cstdlib>
#include <string>
#include <utility>

#include "gen3/oob.hpp"
#include "gen3/text.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_bodies.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_told.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_script_mover.hpp"

namespace shooters_edge::server {

namespace g3 = ge::gen3;

namespace {

// What the clients are told of the match as a whole, and of each place to appear by.
constexpr int32_t kTextMatch = 15, kTextPlaces = 832;
constexpr size_t kMostPlaces = 16;
constexpr int32_t kPlacesAfterMs = 150;  // told this long into the level

constexpr int32_t kSpotLasting = 1;   // a side never loses it
constexpr int32_t kSpotHeld = 2;      // a side has it now
constexpr int32_t kSpotNotFirst = 4;  // nobody starts the match from it

constexpr int32_t kTypeCorpse = 36;
constexpr int32_t kLiesMs = 5000, kGoneMs = 6500, kSinkEveryMs = 100;

float distance(sh::Vec3f a, sh::Vec3f b) {
  const sh::Vec3f d = a - b;
  return sh::dot(d, d);
}

// Of the match's objectives, the nearest to `from`, or the farthest.
sh::Vec3f place_from(const RtcwMatch& match, sh::Vec3f from, bool nearest) {
  const auto by = [&](const RtcwObjectivePlace& p) {
    return nearest ? distance(p.origin, from) : -distance(p.origin, from);
  };
  return std::ranges::min_element(match.places, {}, by)->origin;
}

// Whether `team` holds the ground the match is fought over; the Axis (0), the Allies (1), or
// neither side, for all the map's script has said.
bool guards(const RtcwGameRules& r, int32_t team) {
  const std::string said = g3::info_get(r.texts[size_t(kTextMatch)], "defender");
  if (said.empty()) return false;
  return (std::atoi(said.c_str()) == 0) == (team == kRtcwTeamAxis);
}

// The clip a body lies in after the fall it was in.
int32_t lying_clip(int32_t legs) {
  constexpr int32_t kFalls = 3;  // each fall is two clips and one of three
  constexpr int32_t kClip = gc::kRtcwAnimToggle - 1;
  const int32_t fall = std::min((legs & kClip) / kFalls, kFalls - 1);
  return fall * kFalls + 1;
}

RtcwEnt& body_at(RtcwGameRules& r, size_t i) { return r.game.ents[size_t(kRtcwGameClients) + i]; }

// A body in the air carried on down; it rests where it lands.
void drop_on(RtcwGameRules& r, RtcwEnt& e) {
  float to[3];
  rtcw_path_at(e.s.pos, r.game.level_time, to);
  const RtcwTrace t =
      g3::space_trace(r.space, r.game.ents.data(), e.r.origin, e.r.mins, e.r.maxs,
                      {to[0], to[1], to[2]}, e.s.number, gc::kRtcwSolid | gc::kRtcwPlayerClip);
  e.r.origin = t.end;
  for (int i = 0; i < 3; ++i) e.s.origin[i] = (&t.end.x)[i];
  if (t.fraction < 1) {
    e.s.pos = {};
    for (int i = 0; i < 3; ++i) e.s.pos.base[i] = (&t.end.x)[i];
    e.s.ground_entity = t.entity;
  }
  g3::space_link(r.space, e);
}

}  // namespace

void rtcw_match_place(RtcwGameRules& r, int32_t entity, sh::Vec3f origin, std::string_view words) {
  if (r.match.places.size() == kMostPlaces) {
    r.printed.append("this map has more than " + std::to_string(kMostPlaces) +
                     " objectives to appear by; the rest are left out\n");
    return;
  }
  r.match.places.push_back({entity, origin, std::string(words)});
}

void rtcw_match_tell_places(RtcwGameRules& r) {
  if (r.match.places_told || r.game.level_time - r.game.start_time < kPlacesAfterMs) return;
  r.match.places_told = true;
  for (size_t i = 0; i < r.match.places.size(); ++i) {
    std::string text;
    g3::packet_info_set(text, "spawn_targ", r.match.places[i].words);
    rtcw_set_text(r, kTextPlaces + int32_t(i), std::move(text));
  }
  if (r.match.places.empty()) return;
  std::string text = r.texts[size_t(kTextMatch)];
  g3::packet_info_set(text, "numspawntargets", std::to_string(r.match.places.size()));
  rtcw_set_text(r, kTextMatch, std::move(text));
}

const RtcwSpot* rtcw_match_spot(RtcwGameRules& r, int32_t team, bool first, int32_t objective) {
  const bool axis = team == kRtcwTeamAxis;
  const std::string_view wanted = first ? (axis ? "team_CTF_redplayer" : "team_CTF_blueplayer")
                                        : (axis ? "team_CTF_redspawn" : "team_CTF_bluespawn");
  const RtcwSpot* any = nullptr;
  std::vector<const RtcwSpot*> open;
  for (const RtcwSpot& s : r.spots) {
    if (s.class_name != wanted) continue;
    if (!any) any = &s;
    const bool usable = first ? (s.spawnflags & kSpotNotFirst) == 0  //
                              : (s.spawnflags & kSpotHeld) != 0;
    if (usable && !rtcw_spot_taken(r, s.origin)) open.push_back(&s);
  }
  if (open.empty() && r.set.foreign) return rtcw_foreign_spot(r, any);
  if (open.empty()) return any ? any : rtcw_pick_spot(r, "info_player_deathmatch", false);
  const RtcwMatch& match = r.match;
  if (first || match.places.empty())
    return open[size_t(ge::core::int_in(r.dice, 0, int32_t(open.size()) - 1))];

  sh::Vec3f by = match.places.front().origin;
  if (objective > 0 && size_t(objective) <= match.places.size()) {
    by = match.places[size_t(objective) - 1].origin;
  } else {
    // Judged from the side's own ground: the defenders by what is near it, the rest by what is far.
    const auto home = std::ranges::find_if(
        open, [](const RtcwSpot* s) { return (s->spawnflags & kSpotLasting) != 0; });
    if (home != open.end()) by = place_from(match, (*home)->origin, guards(r, team));
  }
  return *std::ranges::min_element(open, {},
                                   [&](const RtcwSpot* s) { return distance(s->origin, by); });
}

void rtcw_match_lay_body(RtcwGameRules& r, int slot) {
  const RtcwEnt& from = r.game.ents[size_t(slot)];
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  constexpr auto kNoDrop = int32_t(g3::kContentsNoDrop);
  if ((g3::space_point_contents(r.space, r.game.ents.data(), from.r.origin, -1) & kNoDrop) != 0)
    return;
  const auto n =
      size_t(std::exchange(r.match.next_body, (r.match.next_body + 1) % kRtcwMatchBodies));
  RtcwEnt& body = body_at(r, n);
  if (body.r.linked) g3::space_unlink(r.space, body);
  body.s = from.s;
  body.s.number = kRtcwGameClients + int32_t(n);
  body.s.type = kTypeCorpse;
  body.s.flags = gc::kRtcwFlagDead | (ps.entity_flags & kRtcwFlagHatOff);
  body.s.powerups = body.s.loop_sound = 0;
  body.s.event = body.s.event_sequence = 0;
  std::fill(std::begin(body.s.events), std::end(body.s.events), 0);
  body.s.legs_anim = body.s.torso_anim = lying_clip(ps.legs_anim);
  body.s.pos.kind = gc::kRtcwTrStationary;
  if (ps.ground_entity == gc::kRtcwEntityNone) {
    body.s.pos.kind = gc::kRtcwTrGravity;
    body.s.pos.time = r.game.level_time;
    for (int i = 0; i < 3; ++i) body.s.pos.delta[i] = ps.velocity[i];
  }
  body.r.origin = from.r.origin;
  body.r.mins = from.r.mins;
  body.r.maxs = from.r.maxs;
  body.r.contents = 0;
  body.r.sv_flags = from.r.sv_flags;
  g3::space_link(r.space, body);
  r.match.laid_at[n] = r.game.level_time;
}

void rtcw_match_bodies_frame(RtcwGameRules& r) {
  const int32_t now = r.game.level_time;
  for (size_t i = 0; i < r.match.laid_at.size(); ++i) {
    RtcwEnt& e = body_at(r, i);
    if (!e.r.linked) continue;
    if (e.s.pos.kind == gc::kRtcwTrGravity) drop_on(r, e);
    const int32_t lain = now - r.match.laid_at[i];
    if (lain > kGoneMs) {
      g3::space_unlink(r.space, e);
      continue;
    }
    // A unit down every tenth of a second: only what is drawn sinks.
    const int32_t before = lain - (now - r.game.previous_time);
    if (lain < kLiesMs) continue;
    const int32_t sunk = lain / kSinkEveryMs - std::max(before, kLiesMs - 1) / kSinkEveryMs;
    e.s.pos.base[2] -= float(sunk);
  }
}

}  // namespace shooters_edge::server
