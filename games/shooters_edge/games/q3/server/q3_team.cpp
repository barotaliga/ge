// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// TEAMS AND FLAGS IN QUAKE III ARENA'S RULES: whose side a player is on, where each flag is,
// what touching one does, what a kill near one earns, and what a team is told about itself.
//
// - **Where a flag is** (`Q3Level::flag_at`) is told to every client in one numbered text, a
//   character a flag, and only when it changes: at its base, taken, or lying where it was
//   dropped.
// - **A flag touched** (`q3_team_pickup`): the other side's is taken (it never runs out, and is
//   called out unless the same side's was already called within ten seconds while away from
//   its base). One's own lying dropped goes home at a point to whoever touched it; at its base
//   it does nothing unless he carries the other side's, which is a capture: a point to the
//   side, five to him, a gesture from the whole team, an assist to every mate who brought the
//   flag back or killed its carrier in the last ten seconds, and both flags go home.
// - **A flag goes home** (`q3_team_return_flag`, `q3_team_flag_home`) by every dropped copy of
//   it being removed and the one at its base shown again. A flag dropped for thirty seconds,
//   one lost where nothing may lie and one a door shut on all end that way.
// - **A kill's bonus** (`q3_team_frag_bonuses`) is one of, in this order: two points for the
//   other side's flag carrier (and his side forgets who hurt theirs); two for someone who hurt
//   a carrier within the last eight seconds; one for a kill within 1000 units of one's own
//   flag at its base, the flag seeing whoever it is measured to; one likewise near one's own
//   side's carrier.
// - **Points** (`q3_team_points`): the base game's, or under Team Arena its own for the same
//   deeds (a capture 100, a flag brought back 10, a carrier killed 20, every mate of a capturer
//   25, a flag taken 10). Harvester's skull carrier killed earns the carrier bonus times the
//   square of the cubes he held; Overload's and Harvester's bases are their obelisks.
// - **A team's state** (`q3_team_check_status`): once a second every team player's place (the
//   nearest named place of the map he can see) is looked up, and whoever asked for it is sent
//   his mates' places, health, armour, weapon and powers, in slot order.
//
// ge:summary Quake III Arena's team rules: flags taken, captured and returned, bonuses, team state
// ge:keywords q3 q3-team capture-the-flag flag-status flag-taken flag-return capture assist
// ge:keywords frag-bonus carrier-defense base-defense hurt-carrier team-score team-sound
// ge:keywords team-overlay location nearest-place same-team
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_game_test.cpp
#include <algorithm>
#include <limits>
#include <string>
#include <utility>

#include "shooter/places.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"
#include "shooters_edge/games/q3/server/q3_rules.hpp"

namespace shooters_edge::server {

namespace {

constexpr int32_t kRed = gc::kQ3TeamRed, kBlue = gc::kQ3TeamBlue;

// A side as players read it, its flag on the map and its flag in a carrier's hands. Slot 0 is
// nobody's: the one flag of a one-flag game.
struct Side {
  std::string_view name;
  std::string_view flag_class;
  int32_t flag_power = 0;
};
constexpr Side kSides[gc::kQ3TeamCount] = {
    {"FREE", "team_CTF_neutralflag", gc::kQ3PowerNeutralFlag},
    {"RED", "team_CTF_redflag", gc::kQ3PowerRedFlag},
    {"BLUE", "team_CTF_blueflag", gc::kQ3PowerBlueFlag},
    {"SPECTATOR", {}, 0},
};

// What each deed is worth: the base game's points, and Team Arena's, the same deeds worth more.
constexpr sh::FlagPoints kBasePoints{.capture = 5,
                                     .flag_brought_back = 1,
                                     .carrier_killed = 2,
                                     .carrier_avenged = 2,
                                     .base_held = 1,
                                     .carrier_guarded = 1,
                                     .assist_by_return = 1,
                                     .assist_by_kill = 2,
                                     .mates = 0,
                                     .taking = 0};
constexpr sh::FlagPoints kTeamArenaPoints{.capture = 100,
                                          .flag_brought_back = 10,
                                          .carrier_killed = 20,
                                          .carrier_avenged = 5,
                                          .base_held = 10,
                                          .carrier_guarded = 2,
                                          .assist_by_return = 10,
                                          .assist_by_kill = 10,
                                          .mates = 25,
                                          .taking = 10};
constexpr float kGuardedWithin = 1000.0f;
constexpr int32_t kTakingCalledEveryMs = 10000, kStateEveryMs = 1000;
constexpr int kStateRows = 32;

bool has_a_flag(int32_t team) { return team == kRed || team == kBlue; }
int32_t rival(int32_t team) { return team == kRed ? kBlue : team == kBlue ? kRed : team; }

// A line for a console (-1: everyone's). A quote in it would end the command early.
void tell(Q3Game& g, int32_t client, std::string line) {
  std::ranges::replace(line, '"', '\'');
  q3_send(g, client, "print \"" + line + "\"");
}

// One of the team calls, heard by everyone wherever it is made.
void call_out(Q3Game& g, sh::Vec3f at, int32_t call) {
  Q3Ent& heard = q3_temp_entity(g, at, gc::kQ3EvGlobalTeamSound);
  heard.r.sv_flags |= kQ3SvBroadcast;
  heard.s.event_parm = call;
}

void tell_flags(Q3Game& g) {
  constexpr std::string_view kTwoFlags = "01**2", kOneFlag = "01234";
  const int32_t* const at = g.level.flag_at;
  std::string text;
  if (g.set.game_type == gc::kQ3GameCaptureTheFlag)
    text = {kTwoFlags[static_cast<size_t>(at[kRed])], kTwoFlags[static_cast<size_t>(at[kBlue])]};
  else
    text = {kOneFlag[static_cast<size_t>(at[gc::kQ3TeamFree])]};
  q3_set_config(g, kQ3CsFlagStatus, std::move(text));
}

void flag_is_now(Q3Game& g, int32_t team, Q3FlagAt where) {
  if (team < 0 || team >= gc::kQ3TeamSpectator) return;
  if (std::exchange(g.level.flag_at[team], where) != where) tell_flags(g);
}

// Every copy of `team`'s flag lying about goes, and the one at its base shows again: that one's
// slot, -1 when the map has none.
int32_t send_home(Q3Game& g, int32_t team) {
  if (team < 0 || team >= gc::kQ3TeamSpectator) return -1;
  int32_t base = -1;
  for (int32_t at = -1; (at = q3_find_class(g, at, kSides[team].flag_class)) >= 0;) {
    Q3Ent& flag = g.ents[at];
    if (flag.flags & kQ3FlDroppedItem) {
      q3_free(g, flag);
      continue;
    }
    q3_think_item_respawn(g, flag);
    base = at;
  }
  flag_is_now(g, team, kQ3FlagAtBase);
  return base;
}

void call_return(Q3Game& g, int32_t base, int32_t team) {
  if (base < 0) return q3_print(g, "A flag went home on a map that has no base for it.\n");
  call_out(g, gc::q3_vec(g.ents[base].s.pos.base),
           team == kBlue ? gc::kQ3CallRedReturn : gc::kQ3CallBlueReturn);
}

// A flag's taking is called out, but not again within ten seconds while the flag whose notes
// are kept for it (the other colour's) is away from its base.
void call_taking(Q3Game& g, const Q3Ent& flag, int32_t team) {
  Q3Level& level = g.level;
  if (has_a_flag(team)) {
    const int32_t noted = rival(team);
    const bool away = level.flag_at[noted] != kQ3FlagAtBase;
    if (away && level.flag_called_time[noted] > level.time - kTakingCalledEveryMs) return;
    level.flag_called_time[noted] = level.time;
  }
  call_out(g, gc::q3_vec(flag.s.pos.base),
           team == kBlue ? gc::kQ3CallRedTaken : gc::kQ3CallBlueTaken);
}

// A point for a side in the flag games: what the call says is read off the scores before it.
void score_for_side(Q3Game& g, sh::Vec3f at, int32_t team, int32_t points) {
  int32_t* const scores = g.level.team_scores;
  const bool red = team == kRed;
  const int32_t theirs = scores[red ? kBlue : kRed];
  const int32_t before = scores[red ? kRed : kBlue], after = before + points;
  int32_t call = red ? gc::kQ3CallRedScored : gc::kQ3CallBlueScored;
  if (after == theirs)
    call = gc::kQ3CallTeamsTied;
  else if (before <= theirs && after > theirs)
    call = red ? gc::kQ3CallRedTookLead : gc::kQ3CallBlueTookLead;
  call_out(g, at, call);
  scores[team] += points;
}

// The flag a flag item is (its power's number), 0 for any other item.
int32_t flag_of(const Q3Ent& e) {
  const int32_t tag = gc::q3_items(true)[static_cast<size_t>(e.item)].tag;
  for (const Side& side : kSides)
    if (side.flag_power && side.flag_power == tag) return tag;
  return 0;
}

// The map's named place nearest `e` among those it sees (a tie goes to the later found): its
// slot, -1 for none.
int32_t nearest_place(const Q3Game& g, const Q3Ent& e) {
  const auto each = [&](auto&& visit) {
    for (int32_t at = g.level.location_head; at >= 0; at = g.ents[at].next_train)
      visit(at, g.ents[at].r.origin);
  };
  const auto seen = [&](sh::Vec3f from, sh::Vec3f at) { return q3_sees(g.space, from, at); };
  return sh::nearest_place(e.r.origin, int32_t{-1}, each, seen, true);
}

// A kill between two players of different sides.
struct Kill {
  Q3Game& g;
  Q3Ent& victim;
  Q3Ent& by;
  Q3Client& dead;
  Q3Client& killer;

  // The killer defended something: points, the deed counted, the shield over his head.
  void defended(int32_t points, int32_t Q3TeamNotes::*deed) const {
    q3_add_score(g, by, victim.r.origin, points);
    ++(killer.pers.team_notes.*deed);
    q3_award(g, killer, gc::kQ3EfAwardDefend, gc::kQ3PersDefend);
  }
};

void carrier_killed(const Kill& k) {
  Q3Game& g = k.g;
  const int32_t side = k.dead.sess.team;
  Q3TeamNotes& credit = k.killer.pers.team_notes;
  credit.last_fragged_carrier = static_cast<float>(g.level.time);
  q3_add_score(g, k.by, k.victim.r.origin, q3_team_points(g).carrier_killed);
  ++credit.frag_carrier;
  tell(g, -1,
       k.killer.pers.name + "^7 fragged " + std::string(kSides[side].name) + "'s flag carrier!\n");
  // Whoever hurt him is no longer owed anything.
  const int32_t avengers = rival(side);
  for (int32_t n = 0; n < g.level.max_clients; ++n)
    if (g.ents[n].in_use && g.clients[n].sess.team == avengers)
      g.clients[n].pers.team_notes.last_hurt_carrier = 0;
}

// A harvest carrier killed: the points grow with the square of the cubes he carried.
void skull_carrier_killed(const Kill& k, int32_t cubes) {
  Q3Game& g = k.g;
  Q3TeamNotes& credit = k.killer.pers.team_notes;
  credit.last_fragged_carrier = static_cast<float>(g.level.time);
  q3_add_score(g, k.by, k.victim.r.origin, q3_team_points(g).carrier_killed * cubes * cubes);
  ++credit.frag_carrier;
  tell(g, -1,
       k.killer.pers.name + "^7 fragged " + std::string(kSides[k.dead.sess.team].name) +
           "'s skull carrier!\n");
  const int32_t avengers = rival(k.dead.sess.team);
  for (int32_t n = 0; n < g.level.max_clients; ++n)
    if (g.ents[n].in_use && g.clients[n].sess.team == avengers)
      g.clients[n].pers.team_notes.last_hurt_carrier = 0;
}

// What a side guards: its flag at its base; in Overload its obelisk, in Harvester the middle one.
std::string_view guarded_class(const Q3Game& g, int32_t home) {
  if (g.set.game_type == gc::kQ3GameObelisk)
    return home == kRed ? "team_redobelisk" : "team_blueobelisk";
  if (g.set.game_type == gc::kQ3GameHarvester) return "team_neutralobelisk";
  return kSides[home].flag_class;
}

// Where a kill is measured from: the killer's own flag at its base (what his side guards) and the
// first mate carrying the other side's flag, -1 for none. With no flag at its base neither bonus is
// earned.
struct Guard {
  int32_t base = -1, carrier = -1;
};
Guard guard_of(const Kill& k, int32_t carried_by_mates) {
  Q3Game& g = k.g;
  Guard at;
  const int32_t home = k.killer.sess.team;
  if (!has_a_flag(home) || home == k.dead.sess.team) return at;
  const std::string_view held = guarded_class(g, home);
  at.base = q3_find_class(g, -1, held);
  while (at.base >= 0 && (g.ents[at.base].flags & kQ3FlDroppedItem))
    at.base = q3_find_class(g, at.base, held);
  for (int32_t n = 0; n < g.level.max_clients && at.carrier < 0; ++n)
    if (g.ents[n].in_use && g.clients[n].ps.powerups[carried_by_mates]) at.carrier = n;
  return at;
}

bool guards(const Kill& k, float away, sh::Vec3f hub, sh::Vec3f seen) {
  return away < kGuardedWithin && q3_sees(k.g.space, hub, seen);
}

bool near_flag(const Kill& k, const Guard& at) {
  if (at.base < 0) return false;
  const sh::Vec3f flag = k.g.ents[at.base].r.origin;
  const sh::Vec3f fell = k.victim.r.origin, stood = k.by.r.origin;
  return guards(k, sh::length(fell - flag), flag, fell) ||
         guards(k, sh::length(stood - flag), flag, stood);
}

// Near the carrier is measured the way it always was: the killer's distance to the carrier counts
// when the carrier sees the victim, and the killer's distance to the flag when the carrier sees
// the killer.
bool near_carrier(const Kill& k, const Guard& at) {
  if (at.base < 0 || at.carrier < 0 || &k.g.ents[at.carrier] == &k.by) return false;
  const sh::Vec3f flag = k.g.ents[at.base].r.origin, mate = k.g.ents[at.carrier].r.origin;
  const sh::Vec3f fell = k.victim.r.origin, stood = k.by.r.origin;
  return guards(k, sh::length(stood - mate), mate, fell) ||
         guards(k, sh::length(stood - flag), mate, stood);
}

// A dropped flag touched by one of its own side goes home.
void bring_back(Q3Game& g, Q3Ent& flag, Q3Ent& other, int32_t team) {
  Q3Client& c = g.client_of(other);
  tell(g, -1, c.pers.name + "^7 returned the " + std::string(kSides[team].name) + " flag!\n");
  q3_add_score(g, other, flag.r.origin, q3_team_points(g).flag_brought_back);
  Q3TeamNotes& notes = c.pers.team_notes;
  notes.last_returned_flag = static_cast<float>(g.level.time);
  ++notes.flag_recovery;
  call_return(g, send_home(g, team), team);  // the touched flag itself is gone by now
}

// What a capture means to everyone else: the other side's grudges are void, and a mate who
// helped within the last ten seconds has an assist.
void share_capture(Q3Game& g, Q3Ent& scorer, sh::Vec3f at) {
  Q3Client& c = g.client_of(scorer);
  const float now = static_cast<float>(g.level.time);
  for (int32_t n = 0; n < g.level.max_clients; ++n) {
    Q3Ent& mate = g.ents[n];
    if (!mate.in_use) continue;
    Q3Client& m = g.clients[n];
    Q3TeamNotes& notes = m.pers.team_notes;
    if (m.sess.team != c.sess.team) {
      notes.last_hurt_carrier = 0;
      continue;
    }
    if (n != scorer.s.number) q3_add_score(g, mate, at, q3_team_points(g).mates);
    int32_t helped = 0;
    const sh::FlagHelp help =
        sh::flag_help(notes.last_returned_flag, notes.last_fragged_carrier, now);
    if (help.returned)  // the return alone when he did both
      helped = q3_team_points(g).assist_by_return;
    else if (help.killed_carrier)
      helped = q3_team_points(g).assist_by_kill;
    else
      continue;
    q3_add_score(g, mate, at, helped);
    ++c.pers.team_notes.assists;
    q3_award(g, m, gc::kQ3EfAwardAssist, gc::kQ3PersAssist);
  }
}

bool one_flag(const Q3Game& g) { return g.set.game_type == gc::kQ3GameOneFlag; }

// The flag the scorer carried brought where it scores: one's own flag at its base in capture the
// flag, the other side's flag at its base in the one-flag game. `team` is the side the call is
// made for.
void capture(Q3Game& g, Q3Ent& flag, Q3Ent& other, int32_t team, int32_t prize) {
  Q3Client& c = g.client_of(other);
  const int32_t side = c.sess.team;
  const sh::Vec3f base = gc::q3_vec(flag.s.pos.base), at = flag.r.origin;
  tell(g, -1,
       one_flag(g)
           ? c.pers.name + "^7 captured the flag!\n"
           : c.pers.name + "^7 captured the " + std::string(kSides[rival(team)].name) + " flag!\n");
  c.ps.powerups[prize] = 0;
  q3_team_score(g, base, side, 1);
  q3_team_gesture(g, side);
  ++c.pers.team_notes.captures;
  q3_award(g, c, gc::kQ3EfAwardCapture, gc::kQ3PersCaptures);
  q3_add_score(g, other, at, q3_team_points(g).capture);
  call_out(g, base, team == kBlue ? gc::kQ3CallBlueCapture : gc::kQ3CallRedCapture);
  share_capture(g, other, at);
  if (g.set.game_type == gc::kQ3GameCaptureTheFlag)
    for (const int32_t each : {kRed, kBlue}) send_home(g, each);
  else if (one_flag(g))
    send_home(g, gc::kQ3TeamFree);
  q3_calculate_ranks(g);
}

// A flag taken: `team`'s in capture the flag, the one flag (by a player of `team`) in the
// one-flag game, where the flag's state says which side holds it.
void take(Q3Game& g, Q3Ent& flag, Q3Ent& other, int32_t team) {
  Q3Client& c = g.client_of(other);
  const bool neutral = one_flag(g);
  tell(g, -1,
       neutral ? c.pers.name + "^7 got the flag!\n"
               : c.pers.name + "^7 got the " + std::string(kSides[team].name) + " flag!\n");
  const int32_t held = neutral ? gc::kQ3TeamFree : team;
  c.ps.powerups[kSides[held].flag_power] = std::numeric_limits<int32_t>::max();  // never runs out
  flag_is_now(g, held, !neutral ? kQ3FlagTaken : team == kRed ? kQ3FlagTakenRed : kQ3FlagTakenBlue);
  q3_add_score(g, other, flag.r.origin, q3_team_points(g).taking);
  c.pers.team_notes.flag_since = static_cast<float>(g.level.time);
  call_taking(g, flag, team);
}

// What a player is sent of his side: a row a mate, in slot order.
void send_state(Q3Game& g, int32_t to) {
  const Q3Client& c = g.clients[to];
  if (!c.pers.team_info) return;
  std::string rows;
  int count = 0;
  for (int32_t n = 0; n < g.level.max_clients && count < kStateRows; ++n) {
    const Q3Client& mate = g.clients[n];
    if (!g.ents[n].in_use || mate.sess.team != c.sess.team) continue;
    const int32_t shown[] = {n,
                             mate.pers.team_notes.location,
                             std::max(mate.ps.stats[gc::kQ3StatHealth], 0),
                             std::max(mate.ps.stats[gc::kQ3StatArmor], 0),
                             mate.ps.weapon,
                             g.ents[n].s.powerups};
    for (const int32_t number : shown) rows += " " + std::to_string(number);
    ++count;
  }
  q3_send(g, to, "tinfo " + std::to_string(count) + " " + rows);
}

}  // namespace

bool q3_same_team(const Q3Game& g, const Q3Ent& a, const Q3Ent& b) {
  if (g.set.game_type < gc::kQ3GameTeam || !a.is_client || !b.is_client) return false;
  return g.client_of(a).sess.team == g.client_of(b).sess.team;
}

const sh::FlagPoints& q3_team_points(const Q3Game& g) {
  return g.set.team_arena ? kTeamArenaPoints : kBasePoints;
}

void q3_team_score(Q3Game& g, sh::Vec3f at, int32_t team, int32_t points) {
  score_for_side(g, at, team, points);
}

void q3_team_gesture(Q3Game& g, int32_t team) {
  for (int32_t n = 0; n < gc::kQ3MaxClients; ++n)
    if (g.ents[n].in_use && g.ents[n].is_client && g.clients[n].sess.team == team)
      g.ents[n].flags |= kQ3FlForceGesture;
}

void q3_team_tell(Q3Game& g, int32_t client, std::string line) { tell(g, client, std::move(line)); }

void q3_team_flags_start(Q3Game& g) {
  g.level.flag_at[gc::kQ3TeamFree] = g.level.flag_at[kRed] = g.level.flag_at[kBlue] = kQ3FlagAtBase;
  tell_flags(g);
}

void q3_team_frag_bonuses(Q3Game& g, Q3Ent& victim, int32_t /*inflictor*/, int32_t attacker) {
  Q3Client* const killer = q3_player(g, attacker);
  if (!killer || !victim.is_client) return;
  Q3Ent& by = g.ents[attacker];
  if (&by == &victim || q3_same_team(g, victim, by)) return;
  const Kill k{g, victim, by, g.client_of(victim), *killer};

  // What the dead player may have carried, and what his killer's mates may carry.
  const bool red_died = k.dead.sess.team == kRed;
  const int32_t carried_by_mates = kSides[red_died ? kRed : kBlue].flag_power;
  const int32_t carried = g.set.game_type == gc::kQ3GameOneFlag
                              ? gc::kQ3PowerNeutralFlag
                              : kSides[red_died ? kBlue : kRed].flag_power;
  // Harvester's cubes are carried as a flag is, and pay by how many.
  if (!k.dead.ps.powerups[carried] && g.set.game_type == gc::kQ3GameHarvester &&
      k.dead.ps.generic1 > 0)
    return skull_carrier_killed(k, k.dead.ps.generic1);

  float& grudge = k.dead.pers.team_notes.last_hurt_carrier;
  const bool owed = sh::flag_recent(grudge, g.level.time, sh::kFlagGrudgeMs);
  const Guard at = guard_of(k, carried_by_mates);
  switch (sh::flag_kill(
      k.dead.ps.powerups[carried] != 0, owed, [&] { return near_flag(k, at); },
      [&] { return near_carrier(k, at); })) {
    case sh::FlagKill::carrier_killed:
      return carrier_killed(k);
    case sh::FlagKill::carrier_avenged:
      k.defended(q3_team_points(g).carrier_avenged, &Q3TeamNotes::carrier_defense);
      grudge = 0;
      return;
    case sh::FlagKill::base_held:
      return k.defended(q3_team_points(g).base_held, &Q3TeamNotes::base_defense);
    case sh::FlagKill::carrier_guarded:
      return k.defended(q3_team_points(g).carrier_guarded, &Q3TeamNotes::carrier_defense);
    case sh::FlagKill::none:
      return;
  }
}

void q3_team_check_hurt_carrier(Q3Game& g, Q3Ent& victim, Q3Ent& attacker) {
  if (!victim.is_client || !attacker.is_client) return;
  const Q3Client& hurt = g.client_of(victim);
  Q3Client& by = g.client_of(attacker);
  if (hurt.sess.team == by.sess.team) return;
  const int32_t prize = kSides[hurt.sess.team == kRed ? kBlue : kRed].flag_power;
  if (hurt.ps.powerups[prize] || hurt.ps.generic1)
    by.pers.team_notes.last_hurt_carrier = static_cast<float>(g.level.time);
}

void q3_team_return_flag(Q3Game& g, int32_t team) {
  call_return(g, send_home(g, team), team);
  const bool named = team != gc::kQ3TeamFree;
  tell(g, -1,
       named ? "The " + std::string(kSides[team].name) + " flag has returned!\n"
             : std::string("The flag has returned!\n"));
}

void q3_team_free_entity(Q3Game& g, Q3Ent& e) {
  if (const int32_t flag = flag_of(e)) q3_team_return_flag(g, q3_flag_team(flag));
}

void q3_team_flag_home(Q3Game& g, Q3Ent& flag) {
  const int32_t team = q3_flag_team(flag_of(flag));
  call_return(g, send_home(g, team), team);  // `flag` itself is gone by now
}

void q3_team_dropped_flag(Q3Game& g, Q3Ent& dropped) {
  if (const int32_t flag = flag_of(dropped)) flag_is_now(g, q3_flag_team(flag), kQ3FlagDropped);
}

int32_t q3_team_pickup(Q3Game& g, Q3Ent& flag, Q3Ent& other) {
  // Overload has nothing to pick up; the harvest's cubes are gathered (the other side's) or
  // cleared away (one's own).
  if (g.set.game_type == gc::kQ3GameObelisk || g.set.game_type == gc::kQ3GameHarvester) {
    Q3Client& c = g.client_of(other);
    if (g.set.game_type == gc::kQ3GameHarvester && flag.spawn_flags != c.sess.team) ++c.ps.generic1;
    q3_free(g, flag);
    return 0;
  }
  // The one flag is a flag only in the one-flag game.
  int32_t team = one_flag(g) ? gc::kQ3TeamFree : kRed;
  while (team <= kBlue && flag.class_name != kSides[team].flag_class) ++team;
  if (team > kBlue) {
    tell(g, other.s.number, "Don't know what team the flag is on.\n");
    return 0;
  }
  Q3Client& c = g.client_of(other);
  if (one_flag(g)) {
    // The one flag is taken wherever it lies; it scores at the other side's flag.
    if (team == gc::kQ3TeamFree) {
      take(g, flag, other, c.sess.team);
      return -1;
    }
    if (team != c.sess.team && c.ps.powerups[gc::kQ3PowerNeutralFlag])
      capture(g, flag, other, c.sess.team, gc::kQ3PowerNeutralFlag);
    return 0;
  }
  const int32_t prize = kSides[c.sess.team == kRed ? kBlue : kRed].flag_power;
  switch (sh::flag_touch(team == c.sess.team, (flag.flags & kQ3FlDroppedItem) != 0,
                         c.ps.powerups[prize] != 0)) {
    case sh::FlagTouch::take:
      take(g, flag, other, team);
      return -1;
    case sh::FlagTouch::bring_back:
      bring_back(g, flag, other, team);
      break;
    case sh::FlagTouch::capture:
      capture(g, flag, other, team, prize);
      break;
    case sh::FlagTouch::nothing:
      break;
  }
  return 0;
}

bool q3_team_place_text(Q3Game& g, const Q3Ent& e, std::string& text) {
  const int32_t at = nearest_place(g, e);
  if (at < 0) return false;
  Q3Ent& place = g.ents[at];
  text = q3_has(place.message) ? std::string(place.message) : "(null)";
  if (!place.count) return true;
  // A place's colour is one of eight.
  place.count = std::clamp(place.count, 0, 7);
  text = "^" + std::to_string(place.count) + text + "^7";
  return true;
}

void q3_team_check_status(Q3Game& g) {
  Q3Level& level = g.level;
  if (!sh::side_list_due(level.last_team_location_time, level.time, kStateEveryMs)) return;
  int32_t sided[gc::kQ3MaxClients];
  int count = 0;
  for (int32_t n = 0; n < level.max_clients; ++n) {
    Q3Client& c = g.clients[n];
    if (c.pers.connected != Q3Connected::yes || !g.ents[n].in_use || !has_a_flag(c.sess.team))
      continue;
    const int32_t place = nearest_place(g, g.ents[n]);
    c.pers.team_notes.location = place < 0 ? 0 : g.ents[place].health;
    sided[count++] = n;
  }
  for (int i = 0; i < count; ++i) send_state(g, sided[i]);
}

}  // namespace shooters_edge::server
