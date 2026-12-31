// Quake II's grapple and techs in this game's rules (rtcw_flag_things.hpp).
//
// ge:summary Quake II's hook thrown on a word and its techs carried in Wolfenstein's rules
// ge:keywords rtcw grapple hook techs cr_grapple cr_techs classic-remix tech-touch tech-flung
// ge:skill shooter classic
// ge:test tests/rtcw_flag_things_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_flag_things.hpp"

#include <algorithm>
#include <cmath>
#include <string>

#include "core/prng.hpp"
#include "gen3/oob.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_round.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_missile_path.hpp"
#if SE_BUILT_Q2
#include "shooters_edge/games/q2/defs/q2_hook.hpp"
#include "shooters_edge/games/q2/defs/q2_tech_rules.hpp"
#endif

namespace shooters_edge::server {

#if SE_BUILT_Q2

namespace {

namespace g3 = ge::gen3;
using gc::Q2Tech;
static_assert(gc::kRtcwTechAccel == int32_t(Q2Tech::accel));

constexpr int32_t kTypeGeneral = 0;
constexpr float kTechHalf = 15, kTechTurn = 100;  // its box, and degrees a second it turns
constexpr int32_t kOutOfHandMs = 1000;            // nobody is handed back what he just threw
constexpr float kThrownAhead = 200;
constexpr float kEyesAhead = 14, kEyesUnder = 6;  // where the hook leaves, off his eyes

int32_t ms(double seconds) { return static_cast<int32_t>(seconds * 1000); }
double seconds_in(const RtcwGameRules& r) {
  return static_cast<double>(r.game.level_time - r.game.start_time) / 1000;
}
gc::RtcwPlayerState& state_of(RtcwGameRules& r, int32_t slot) {
  return r.game.clients[size_t(slot)];
}
RtcwFlagPlayer& about(RtcwGameRules& r, int32_t slot) { return r.flag.players[size_t(slot)]; }
bool is_seat(const RtcwGameRules& r, int32_t slot) {
  return slot >= 0 && size_t(slot) < r.seats.size() && r.flag.players.size() > size_t(slot);
}

// He fights with a state of his own: one who waits or watches has that of whoever he looks at.
bool in_his_own_body(const RtcwGameRules& r, int32_t slot) {
  if (!is_seat(r, slot) || r.seats[size_t(slot)].state != RtcwSeatState::kPlaying) return false;
  if (r.game.single()) return true;
  const int32_t team = r.seats[size_t(slot)].team;
  return (team == kRtcwTeamAxis || team == kRtcwTeamAllies) && !rtcw_match_in_limbo(r, slot);
}

bool plays(const RtcwGameRules& r, int32_t slot) {
  if (!in_his_own_body(r, slot)) return false;
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  if (ps.move_type == gc::kRtcwMoveDead || ps.stats[gc::kRtcwStatHealth] <= 0) return false;
  return r.game.single() || !rtcw_match_at_end(r);
}

Q2Tech tech_of(const RtcwGameRules& r, int32_t slot) {
  return r.flag.techs && plays(r, slot)
             ? Q2Tech(r.game.clients[size_t(slot)].stats[gc::kRtcwStatTech])
             : Q2Tech::none;
}

void heard(RtcwGameRules& r, int32_t slot, const char* sample) {
  rtcw_tell_player(r, slot, kRtcwSpEventSound,
                   rtcw_file_number(r, kRtcwSpTextSounds, "sound/" + std::string(sample)));
}
void tech_heard(RtcwGameRules& r, int32_t slot, const char* sample) {
  int32_t& next = about(r, slot).heard_at;
  if (r.game.level_time < next) return;
  next = r.game.level_time + ms(gc::kQ2TechHeardEvery_s);
  heard(r, slot, sample);
}
void told(RtcwGameRules& r, int32_t slot, std::string_view line) {
  while (line.ends_with('\n')) line.remove_suffix(1);
  r.out.push_back({slot, "cp \"" + std::string(line) + "\""});
}

void put3(float (&to)[3], sh::Vec3f v) { to[0] = v.x, to[1] = v.y, to[2] = v.z; }

// THE HOOK.

void end_hook(RtcwGameRules& r, int32_t slot) {
  RtcwFlagPlayer& p = about(r, slot);
  state_of(r, slot).stats[gc::kRtcwStatHookSpeed] = 0;
  if (p.hook < 0) return;
  if (p.bitten >= 0) p.soft_until = r.game.level_time + ms(gc::kQ2HookSoft_s);
  rtcw_give_back(r, p.hook);
  p.hook = p.bitten = -1;
  heard(r, slot, gc::kQ2HookFiles.comes_back);
}

void throw_hook(RtcwGameRules& r, int32_t slot) {
  if (!r.flag.hooks) return told(r, slot, gc::kQ2HookNone);
  if (!plays(r, slot)) return;
  if (about(r, slot).hook >= 0) end_hook(r, slot);
  const gc::RtcwPlayerState& ps = state_of(r, slot);
  const sh::Vec3f ahead =
      sh::angle_vectors({ps.view_angles[0], ps.view_angles[1], ps.view_angles[2]}).forward;
  const sh::Vec3f eyes{ps.origin[0], ps.origin[1], ps.origin[2] + float(ps.view_height)};
  // A wall between him and the hand: the hook starts short of it, and meets it at once.
  const RtcwTrace clear = g3::space_trace(r.space, r.game.ents.data(), eyes, {}, {},
                                          eyes + ahead * kEyesAhead - sh::Vec3f{0, 0, kEyesUnder},
                                          slot, gc::rtcw_mask_shot(r.game.single()));
  RtcwEnt& e = rtcw_borrow(r);
  e.s.type = kTypeGeneral;
  e.s.model = rtcw_file_number(r, kRtcwSpTextModels, gc::kQ2HookFiles.hook);
  e.s.other_entity = slot;
  e.s.pos.kind = gc::kRtcwTrLinear;
  e.s.pos.time = r.game.level_time;
  put3(e.s.pos.base, clear.end);
  put3(e.s.pos.delta, ahead * gc::kQ2HookSpeed);
  std::copy_n(ps.view_angles, 2, e.s.apos.base);  // it points the way it was thrown
  e.r.owner = slot;
  e.r.origin = clear.end;
  g3::space_link(r.space, e);
  about(r, slot).hook = e.s.number;
  heard(r, slot, gc::kQ2HookFiles.thrown);
}

// What it met takes it, or it bites there.
void hook_meets(RtcwGameRules& r, int32_t slot, const RtcwTrace& met) {
  RtcwFlagPlayer& p = about(r, slot);
  RtcwEnt& e = r.game.ents[size_t(p.hook)];
  const bool flesh = rtcw_is_body(r, met.entity);
  const auto kind = (met.surface_flags & kRtcwSurfaceSwallows) != 0 ? gc::Q2HookMet::sky
                    : flesh                                         ? gc::Q2HookMet::flesh
                                                                    : gc::Q2HookMet::solid;
  if (flesh) {
    sh::Vec3f way{e.s.pos.delta[0], e.s.pos.delta[1], e.s.pos.delta[2]};
    sh::normalize(way);
    const int32_t hook = p.hook;
    rtcw_harm(r, {.target = met.entity,
                  .attacker = slot,
                  .way = way,
                  .at = met.end,
                  .damage = gc::kQ2HookHurts,
                  .cause = gc::kRtcwDeathGrapple,
                  .inflictor = hook,
                  .headless = true});
    if (p.hook != hook) return;  // the blow ended his own hook
  }
  if (!gc::q2_hook_bites(kind)) return end_hook(r, slot);
  e.s.pos = {};
  put3(e.s.pos.base, met.end);
  e.r.origin = met.end;
  g3::space_link(r.space, e);
  p.bitten = met.entity;
  p.bitten_off = met.end - r.game.ents[size_t(met.entity)].r.origin;
  heard(r, slot, gc::kQ2HookFiles.bites);
}

void hook_frame(RtcwGameRules& r, int32_t slot) {
  RtcwFlagPlayer& p = about(r, slot);
  int32_t* const stats = state_of(r, slot).stats;
  if (p.hook >= 0 && !plays(r, slot)) end_hook(r, slot);
  if (p.hook < 0) {
    if (stats[gc::kRtcwStatHookSpeed] != 0) stats[gc::kRtcwStatHookSpeed] = 0;
    return;
  }
  RtcwEnt& e = r.game.ents[size_t(p.hook)];
  if (p.bitten < 0) {
    RtcwFlight flight = rtcw_missile_flight(e);
    const RtcwTrace met = rtcw_missile_advance(r.game, flight, r.game.level_time);
    if (met.fraction >= 1) {
      e.r.origin = flight.at;
      g3::space_link(r.space, e);
      return;
    }
    hook_meets(r, slot, met);
    if (p.hook < 0) return;
  } else if (p.bitten != gc::kRtcwEntityWorld) {
    // It goes where what it holds goes, and comes back when that is gone.
    const RtcwEnt& on = r.game.ents[size_t(p.bitten)];
    if (!on.r.linked) return end_hook(r, slot);
    const sh::Vec3f at = on.r.origin + p.bitten_off;
    if (at.x != e.r.origin.x || at.y != e.r.origin.y || at.z != e.r.origin.z) {
      put3(e.s.pos.base, at);
      e.r.origin = at;
      g3::space_link(r.space, e);
    }
  }
  static constexpr float kMostWhole = 32767;  // what a stat holds on its way to a client
  const auto whole = [](float v) {
    return int32_t(std::lround(std::clamp(v, -kMostWhole, kMostWhole)));
  };
  stats[gc::kRtcwStatHookSpeed] = int32_t(gc::kQ2HookSpeed);
  stats[gc::kRtcwStatHookPoint] = whole(e.r.origin.x);
  stats[gc::kRtcwStatHookPoint + 1] = whole(e.r.origin.y);
  stats[gc::kRtcwStatHookPoint + 2] = whole(e.r.origin.z);
}

// THE TECHS.

// One in the world at `at`, going `way`; `from` threw it (-1: nobody).
void throw_tech(RtcwGameRules& r, Q2Tech tech, sh::Vec3f at, sh::Vec3f way, int32_t from) {
  RtcwEnt& e = rtcw_borrow(r);
  e.s.type = kTypeGeneral;
  e.s.model = rtcw_file_number(r, kRtcwSpTextModels, gc::q2_tech_row(tech).model);
  e.s.pos.kind = gc::kRtcwTrGravity;
  e.s.pos.time = r.game.level_time;
  put3(e.s.pos.base, at);
  put3(e.s.pos.delta, way);
  e.s.apos.kind = gc::kRtcwTrLinear;
  e.s.apos.time = r.game.level_time;
  e.s.apos.delta[1] = kTechTurn;
  e.r.origin = at;
  e.r.mins = {-kTechHalf, -kTechHalf, -kTechHalf};
  e.r.maxs = {kTechHalf, kTechHalf, kTechHalf};
  e.r.owner = from >= 0 ? from : gc::kRtcwEntityNone;
  g3::space_link(r.space, e);
  r.flag.lying.push_back(
      {.entity = e.s.number, .tech = int32_t(tech), .thrown_by = from, .since = r.game.level_time});
}

void tech_leaves(RtcwGameRules& r, int32_t slot, sh::Vec3f way, int32_t from) {
  gc::RtcwPlayerState& ps = state_of(r, slot);
  const auto tech = Q2Tech(std::exchange(ps.stats[gc::kRtcwStatTech], 0));
  if (!r.flag.techs || tech == Q2Tech::none) return;
  throw_tech(r, tech, {ps.origin[0], ps.origin[1], ps.origin[2]}, way, from);
}

void drop_tech(RtcwGameRules& r, int32_t slot) {
  if (tech_of(r, slot) == Q2Tech::none) return told(r, slot, "You have no tech to drop.");
  const sh::Vec3f way =
      sh::angle_vectors({0, state_of(r, slot).view_angles[1], 0}).forward * kThrownAhead;
  tech_leaves(r, slot, {way.x, way.y, gc::kQ2TechHop}, slot);
}

// It flies, bounces and lies; false: a minute untouched, it is gone.
bool tech_frame(RtcwGameRules& r, const RtcwTechLying& t) {
  RtcwEnt& e = r.game.ents[size_t(t.entity)];
  const int32_t now = r.game.level_time;
  if (now - t.since >= ms(gc::kQ2TechLies_s)) return false;
  if (e.s.pos.kind != gc::kRtcwTrGravity) return true;
  RtcwFlight flight = rtcw_missile_flight(e);
  flight.flags = kRtcwMissileBouncesHalf;
  const RtcwTrace met = rtcw_missile_advance(r.game, flight, now);
  if (met.fraction < 1) {
    const int32_t before = r.game.previous_time;
    const auto into = int32_t(float(now - before) * met.fraction);
    rtcw_missile_bounce(flight, met, {.hit_ms = before + into, .now = now});
    e.s.pos = flight.path;
  }
  e.r.origin = flight.at;
  g3::space_link(r.space, e);
  return true;
}

bool touches(const RtcwEnt& a, const RtcwEnt& b) {
  const sh::Vec3f lo = a.r.origin + a.r.mins - (b.r.origin + b.r.maxs);
  const sh::Vec3f hi = b.r.origin + b.r.mins - (a.r.origin + a.r.maxs);
  return lo.x <= 0 && lo.y <= 0 && lo.z <= 0 && hi.x <= 0 && hi.y <= 0 && hi.z <= 0;
}

// True: he has it now.
bool takes(RtcwGameRules& r, int32_t slot, const RtcwTechLying& t) {
  RtcwFlagPlayer& p = about(r, slot);
  if (t.thrown_by == slot && r.game.level_time - t.since < kOutOfHandMs) return false;
  if (tech_of(r, slot) != Q2Tech::none) {
    if (r.game.level_time >= p.told_at) {
      p.told_at = r.game.level_time + ms(gc::kQ2TechToldEvery_s);
      told(r, slot, gc::kQ2TechOneEach);
    }
    return false;
  }
  state_of(r, slot).stats[gc::kRtcwStatTech] = t.tech;
  p.heals_s = 0;
  told(r, slot, gc::q2_tech_row(Q2Tech(t.tech)).name);
  heard(r, slot, gc::kQ2TechTaken);
  rtcw_give_back(r, t.entity);
  return true;
}

// The set kept whole over this world (`q2_techs_whole`'s host).
struct TechSet {
  RtcwGameRules& r;
  bool tech_about(Q2Tech t) const {
    if (std::ranges::find(r.flag.lying, int32_t(t), &RtcwTechLying::tech) != r.flag.lying.end())
      return true;
    for (int32_t slot = 0; is_seat(r, slot); ++slot)
      if (tech_of(r, slot) == t) return true;
    return false;
  }
  void tech_place(Q2Tech t) const {
    if (r.spots.empty()) return;
    const RtcwSpot& spot =
        r.spots[size_t(ge::core::int_in(r.dice, 0, int32_t(r.spots.size()) - 1))];
    const auto yaw = float(ge::core::range(r.dice, 0, 360));
    const sh::Vec3f way = sh::angle_vectors({0, yaw, 0}).forward * gc::kQ2TechDrift;
    throw_tech(r, t, spot.origin + sh::Vec3f{0, 0, gc::kQ2TechAbove},
               {way.x, way.y, gc::kQ2TechHop}, -1);
  }
};

}  // namespace

void rtcw_flag_start(RtcwGameRules& r) {
  r.flag = {};
  r.flag.hooks = r.set.grapple == "q2";
  r.flag.techs = r.set.techs == "q2" && !r.game.single();
  const auto model = [&](const char* name) { rtcw_file_number(r, kRtcwSpTextModels, name); };
  const auto sound = [&](const char* name) {
    rtcw_file_number(r, kRtcwSpTextSounds, "sound/" + std::string(name));
  };
  if (r.flag.hooks) {
    const gc::Q2HookFiles& f = gc::kQ2HookFiles;
    model(f.hook);
    for (const char* name : {f.thrown, f.bites, f.comes_back}) sound(name);
  }
  if (!r.flag.techs) return;
  for (const gc::Q2TechRow& row : gc::kQ2TechRows) model(row.model), sound(row.sound);
  sound(gc::kQ2TechTaken);
}

void rtcw_flag_frame(RtcwGameRules& r) {
  if (r.flag.hooks)
    for (int32_t slot = 0; is_seat(r, slot); ++slot) hook_frame(r, slot);
  if (!r.flag.techs || rtcw_match_at_end(r)) return;
  std::erase_if(r.flag.lying, [&](const RtcwTechLying& t) {
    const bool gone = !tech_frame(r, t);
    if (gone) rtcw_give_back(r, t.entity);
    return gone;
  });
  TechSet set{r};
  gc::q2_techs_whole(set, seconds_in(r));
}

void rtcw_flag_resumed(RtcwGameRules& r) {
  if (!r.flag.hooks) return;
  const int32_t model = rtcw_file_number(r, kRtcwSpTextModels, gc::kQ2HookFiles.hook);
  for (int32_t n = kRtcwGameClients; n < r.entity_count; ++n) {
    const RtcwEnt& e = r.game.ents[size_t(n)];
    if (e.r.linked && e.s.type == kTypeGeneral && e.s.model == model) rtcw_give_back(r, n);
  }
}

bool rtcw_flag_typed(RtcwGameRules& r, int32_t slot, const std::vector<std::string_view>& words) {
  if (words.empty() || !is_seat(r, slot)) return false;
  if (g3::same_word(words[0], "hook")) {
    throw_hook(r, slot);
  } else if (g3::same_word(words[0], "unhook")) {
    end_hook(r, slot);
  } else if (words.size() == 2 && g3::same_word(words[0], "drop") &&
             g3::same_word(words[1], "tech")) {
    drop_tech(r, slot);
  } else {
    return false;
  }
  return true;
}

void rtcw_flag_leaves(RtcwGameRules& r, int32_t slot) {
  if (!is_seat(r, slot)) return;
  end_hook(r, slot);
  if (!in_his_own_body(r, slot) || state_of(r, slot).stats[gc::kRtcwStatTech] == 0) return;
  const auto fling = [&] {
    return float(ge::core::range(r.dice, -gc::kQ2TechFling, gc::kQ2TechFling));
  };
  const float x = fling(), y = fling();
  tech_leaves(r, slot, {x, y, gc::kQ2TechHop}, -1);
}

void rtcw_flag_moved(RtcwGameRules& r, int32_t slot) {
  if (!r.flag.techs || !plays(r, slot)) return;
  std::erase_if(r.flag.lying, [&](const RtcwTechLying& t) {
    return touches(r.game.ents[size_t(slot)], r.game.ents[size_t(t.entity)]) && takes(r, slot, t);
  });
  if (tech_of(r, slot) != Q2Tech::autodoc) return;
  int32_t* const stats = state_of(r, slot).stats;
  if (gc::q2_tech_dose(stats[gc::kRtcwStatHealth], stats[gc::kRtcwStatArmor],
                       about(r, slot).heals_s, seconds_in(r)))
    tech_heard(r, slot, gc::q2_tech_row(Q2Tech::autodoc).sound);
}

void rtcw_flag_fired(RtcwGameRules& r, int32_t slot) {
  const Q2Tech tech = tech_of(r, slot);
  if (tech == Q2Tech::amplifier || tech == Q2Tech::accel)
    tech_heard(r, slot, gc::q2_tech_row(tech).sound);
}

bool rtcw_hook_softens(const RtcwGameRules& r, int32_t slot) {
  if (!r.flag.hooks || !is_seat(r, slot)) return false;
  const RtcwFlagPlayer& p = r.flag.players[size_t(slot)];
  return p.bitten >= 0 || r.game.level_time <= p.soft_until;
}

int32_t rtcw_tech_does(const RtcwGameRules& r, int32_t by, int32_t damage) {
  return int32_t(gc::q2_tech_does(tech_of(r, by), float(damage)));
}

int32_t rtcw_tech_lets_through(RtcwGameRules& r, int32_t slot, int32_t take) {
  if (!gc::q2_tech_shields(tech_of(r, slot), float(take))) return take;
  tech_heard(r, slot, gc::q2_tech_row(Q2Tech::shield).sound);
  return (take + 1) / 2;
}

#else  // a build without Quake II has neither

void rtcw_flag_start(RtcwGameRules&) {}
void rtcw_flag_frame(RtcwGameRules&) {}
void rtcw_flag_resumed(RtcwGameRules&) {}
void rtcw_flag_moved(RtcwGameRules&, int32_t) {}
void rtcw_flag_fired(RtcwGameRules&, int32_t) {}
void rtcw_flag_leaves(RtcwGameRules&, int32_t) {}
bool rtcw_flag_typed(RtcwGameRules&, int32_t, const std::vector<std::string_view>&) {
  return false;
}
bool rtcw_hook_softens(const RtcwGameRules&, int32_t) { return false; }
int32_t rtcw_tech_does(const RtcwGameRules&, int32_t, int32_t damage) { return damage; }
int32_t rtcw_tech_lets_through(RtcwGameRules&, int32_t, int32_t take) { return take; }

#endif

}  // namespace shooters_edge::server
