// Return to Castle Wolfenstein's checkpoint flags (rtcw_match_flags.hpp).
//
// ge:summary Return to Castle Wolfenstein's checkpoint flags raised, turned, pulled down, counted
// ge:keywords rtcw match checkpoint flagpole capture reinforcement-flag capture-and-hold score
// ge:skill shooter
// ge:test tests/rtcw_match_flags_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_match_flags.hpp"

#include <algorithm>
#include <cstdlib>
#include <string>

#include "gen3/space.hpp"
#include "gen3/text.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_classes.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_items.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_harm.hpp"

namespace shooters_edge::server {

namespace {

constexpr int32_t kTypeFlag = 21;  // multiplayer's own: its frame is the pole's movement
constexpr int32_t kForPlaces = 1, kByHand = 2, kAxisAlone = 4, kAlliesAlone = 8;
constexpr int32_t kMovesMs = 1000, kCountsMs = 5000;
constexpr int32_t kHolds = 10;

// How a flag is taken by hand: nobody's at the first press; a side's by one for each hold and one
// more. Many hands in one frame are as good as one.
sh::HeldPointRule rule_of(const RtcwFlag& f) {
  return {.presses = f.side == 0 ? 1 : kHolds + 1, .gap_ms = 1, .slip_ms = 2000};
}

// What the pole shows, by the side (0 the Axis, 1 the Allies) it does it for.
constexpr int32_t kBare = 0;
constexpr int32_t kRises[2] = {1, 2}, kFlies[2] = {3, 4};
constexpr int32_t kTakenFrom[2] = {5, 6}, kFalls[2] = {7, 8};

size_t row_of(int32_t team) { return team == kRtcwTeamAxis ? 0 : 1; }

// The frame that follows `was` as `side` takes the flag; `alone`: only the other side flies it.
int32_t taken(int32_t was, size_t side, bool alone) {
  const size_t other = 1 - side;
  if (was == kBare) return alone ? kBare : kRises[side];
  if (was == kFlies[other]) return alone ? kFalls[other] : kTakenFrom[other];
  return kFlies[side];
}

int32_t at_rest(int32_t frame) {
  for (size_t side = 0; side < 2; ++side) {
    if (frame == kRises[side] || frame == kTakenFrom[1 - side]) return kFlies[side];
    if (frame == kFalls[side]) return kBare;
  }
  return frame;
}

// The places the flag goes with now belong to `team`.
void turn_places(RtcwGameRules& r, const std::string& name, int32_t team) {
  constexpr int32_t kHeld = 2, kNotFirst = 4;
  const bool axis = team == kRtcwTeamAxis;
  for (RtcwSpot& s : r.spots) {
    if (!ge::gen3::same_text(s.name, name)) continue;
    const bool reds = s.class_name == "team_CTF_redspawn" || s.class_name == "team_CTF_redplayer";
    const bool own = reds == axis;
    if (s.class_name == "team_CTF_redspawn" || s.class_name == "team_CTF_bluespawn")
      s.spawnflags = own ? s.spawnflags | kHeld : s.spawnflags & ~kHeld;
    else if (reds || s.class_name == "team_CTF_blueplayer")
      s.spawnflags = own ? s.spawnflags & ~kNotFirst : s.spawnflags | kNotFirst;
  }
}

bool by_hand(const RtcwFlag& f) { return (f.spawnflags & (kByHand | kForPlaces)) == kByHand; }

// The flag `entity` when the player in `slot` could take it now; null otherwise.
RtcwFlag* flag_for(RtcwGameRules& r, int32_t entity, int32_t slot) {
  if (size_t(slot) >= r.seats.size()) return nullptr;
  if (r.game.clients[size_t(slot)].stats[gc::kRtcwStatHealth] <= 0) return nullptr;
  for (RtcwFlag& f : r.match.flags)
    if (f.entity == entity)
      return f.settles_ms != 0 || f.side == r.seats[size_t(slot)].team ? nullptr : &f;
  return nullptr;
}

// `f` goes over to the side of the player in `slot`.
void change_hands(RtcwGameRules& r, RtcwFlag& f, int32_t slot) {
  const int32_t team = r.seats[size_t(slot)].team;
  constexpr int32_t kFree[2] = {3, 1}, kEnemys[2] = {5, 2};  // a checkpoint, a place's flag
  const size_t kind = (f.spawnflags & kForPlaces) != 0 ? 1 : 0;
  RtcwEnt& e = r.game.ents[size_t(f.entity)];
  const int32_t was = e.s.frame;
  rtcw_match_score(r, slot, was == kBare ? kFree[kind] : kEnemys[kind]);
  const size_t side = row_of(team);
  const int32_t others = side == 0 ? kAlliesAlone : kAxisAlone;
  e.s.frame = taken(was, side, kind == 1 && (f.spawnflags & others) != 0);
  const bool still = was == kBare && e.s.frame == kBare;
  const bool first = f.side == 0;
  f.side = team;
  if (still && first) return;
  if (!still) rtcw_tell_on(r, e, kRtcwSpEventSound, f.sound);
  r.campaign.things.push_back(
      {f.entity, RtcwEntityEvent::kTrigger, side == 0 ? "axis_capture" : "allied_capture"});
  f.settles_ms = r.game.level_time + kMovesMs;
  if (kind == 1 && !f.target.empty()) turn_places(r, f.target, team);
}

}  // namespace

bool rtcw_flag_spawn(RtcwGameRules& r, const RtcwSpEntity& e) {
  if (e.spawn != kRtcwSpawnTeamWOLFCheckpoint) return false;
  constexpr std::string_view kModel = "models/multiplayer/flagpole/flagpole.md3";
  RtcwEnt& ent = r.game.ents[size_t(e.number)];
  RtcwFlag f;
  f.entity = e.number;
  f.spawnflags = e.spawnflags;
  f.target = e.target;
  f.sound =
      rtcw_file_number(r, kRtcwSpTextSounds,
                       rtcw_sp_spawn_value(e.pairs, "noise", "sound/movers/doors/door6_open.wav"));
  ent.s.type = kTypeFlag;
  ent.s.model =
      rtcw_file_number(r, kRtcwSpTextModels, e.model.empty() ? kModel : std::string_view(e.model));
  ent.s.frame = kBare;
  ent.s.team = 1;  // the one set of movements there is
  ent.r.contents = gc::kRtcwSolid;
  ent.r.mins = {-8, -8, 0};
  ent.r.maxs = {8, 8, 128};
  ge::gen3::space_link(r.space, ent);
  r.match.flags.push_back(std::move(f));
  return true;
}

void rtcw_flag_touched(RtcwGameRules& r, int32_t entity, int32_t slot) {
  RtcwFlag* f = flag_for(r, entity, slot);
  if (f != nullptr && !by_hand(*f)) change_hands(r, *f, slot);
}

bool rtcw_flag_used(RtcwGameRules& r, int32_t entity, int32_t slot) {
  if (std::ranges::find(r.match.flags, entity, &RtcwFlag::entity) == r.match.flags.end())
    return false;
  RtcwFlag* f = flag_for(r, entity, slot);
  if (f == nullptr || !by_hand(*f)) return true;
  const int32_t team = r.seats[size_t(slot)].team;
  if (sh::held_press(*f, rule_of(*f), team, r.game.level_time) == sh::HeldChange::taken) {
    change_hands(r, *f, slot);
    return true;
  }
  const int32_t left = (kHolds - f->presses) / 2 + 1;
  r.out.push_back({slot, "cp \"Flag will be held in " + std::to_string(left) + " seconds!\n\""});
  return true;
}

bool rtcw_flag_field_touched(RtcwGameRules& r, int32_t entity, int32_t slot) {
  constexpr int32_t kAxis = 1, kAllies = 2;
  const RtcwSpEntity& e = r.game.sp[size_t(entity)];
  if (e.spawn != kRtcwSpawnTriggerFlagonly) return false;
  const auto carries = [&](int32_t power) {
    return r.game.clients[size_t(slot)].powerups[power] != 0;
  };
  if (((e.spawnflags & kAxis) == 0 || !carries(gc::kRtcwMpPowerRedflag)) &&
      ((e.spawnflags & kAllies) == 0 || !carries(gc::kRtcwMpPowerBlueflag)))
    return true;
  rtcw_match_score(r, slot,
                   std::atoi(std::string(rtcw_sp_spawn_value(e.pairs, "score", "20")).c_str()));
  r.campaign.things.push_back({entity, RtcwEntityEvent::kDeath, {}});
  ge::gen3::space_unlink(r.space, r.game.ents[size_t(entity)]);
  return true;
}

void rtcw_flags_guarded(RtcwGameRules& r, int32_t victim, int32_t killer) {
  constexpr float kNear = 600;
  const float(&fell)[3] = r.game.clients[size_t(victim)].origin;
  for (const RtcwFlag& f : r.match.flags) {
    const RtcwEnt& e = r.game.ents[size_t(f.entity)];
    if (e.s.frame == kBare || f.side != r.seats[size_t(killer)].team) continue;
    if (sh::length(sh::Vec3f{fell[0], fell[1], fell[2]} - e.r.origin) < kNear)
      rtcw_match_score(r, killer, (f.spawnflags & kForPlaces) != 0 ? 1 : 3);
  }
}

void rtcw_flags_frame(RtcwGameRules& r) {
  const int32_t now = r.game.level_time;
  for (RtcwFlag& f : r.match.flags) {
    RtcwEnt& e = r.game.ents[size_t(f.entity)];
    if (f.counts_ms != 0 && now >= f.counts_ms) {
      for (size_t side = 0; side < 2; ++side)
        r.match.round.held[side] += e.s.frame == kRises[side] || e.s.frame == kFlies[side];
      f.counts_ms = now + kCountsMs;
    }
    sh::held_frame(f, rule_of(f), now);
    if (f.settles_ms == 0 || now < f.settles_ms) continue;
    f.settles_ms = 0;
    e.s.frame = at_rest(e.s.frame);
    const bool counts = r.set.game_type == gc::kRtcwGameCaptureHold;
    f.counts_ms = counts && (f.spawnflags & kForPlaces) == 0 ? now + kCountsMs : 0;
  }
}

}  // namespace shooters_edge::server
