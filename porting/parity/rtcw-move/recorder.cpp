// THE MOVE'S RECORDER (porting/parity/rtcw-move/README.md): loads the reference's own move, built
// natively as a library (build.sh, harness.c), steps the scenarios of
// games/shooters_edge/games/rtcw/defs/rtcw_move_scenarios through it, and writes the release's
// golden table. `hands` steps the weapon's scenarios (rtcw_hands_scenarios) through the single
// player library's weapon step alone and writes tests/golden/rtcw_hands_sp.txt; `hands-mp` the
// multiplayer scenarios through the multiplayer library (rtcw_hands_mp.txt). The library asks this
// host for every trace and point's contents (the course our own move runs over), every sine,
// cosine, arc tangent and square root (our libm, in double), and every random number (the
// scenario's dice).
// `--check` compares with the kept table instead of writing it.
//
//   rtcw_move_recorder <sp|mp|hands|hands-mp> <harness.so> <golden.txt> [--every=N] [--check]
#include <dlfcn.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <type_traits>
#include <vector>

#include "core/libm/libm.hpp"
#include "harness_io.h"
#include "shooters_edge/games/rtcw/defs/rtcw_hands_scenarios.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move_scenarios.hpp"

namespace {

namespace gc = ge::classic;

struct Host {
  const gc::RtcwWorld* world = nullptr;
  gc::RtcwDice dice{};
  std::string printed;
  bool failed = false;
  RtcwOracleMoveFn move = nullptr;
  RtcwOracleWeaponFn weapon = nullptr;
  RtcwOracleInitFn init = nullptr;
  RtcwOracleHost host{};
};
Host g_host;

void v3(gc::Vec3f& out, const float* in) { out = {in[0], in[1], in[2]}; }
void put3(float* out, gc::Vec3f v) {
  out[0] = v.x;
  out[1] = v.y;
  out[2] = v.z;
}

void host_trace(void*, RtcwOracleTrace* out, const float start[3], const float mins[3],
                const float maxs[3], const float end[3], int pass, int mask) {
  gc::Vec3f s, lo, hi, e;
  v3(s, start);
  v3(lo, mins);
  v3(hi, maxs);
  v3(e, end);
  const gc::RtcwTrace t = g_host.world->trace(g_host.world->ctx, s, lo, hi, e, pass, mask);
  out->all_solid = t.all_solid;
  out->start_solid = t.start_solid;
  out->fraction = t.fraction;
  put3(out->end, t.end);
  put3(out->normal, t.normal);
  out->surface_flags = t.surface_flags;
  out->contents = t.contents;
  out->entity = t.entity;
}

int host_contents(void*, const float point[3], int pass) {
  gc::Vec3f p;
  v3(p, point);
  return g_host.world->contents(g_host.world->ctx, p, pass);
}

double host_sin(double x) { return ge::core::libm::sin(x); }
double host_cos(double x) { return ge::core::libm::cos(x); }
double host_atan2(double y, double x) { return ge::core::libm::atan2(y, x); }
double host_sqrt(double x) { return std::sqrt(x); }
int host_rand(void*) { return g_host.dice.roll ? g_host.dice.roll(g_host.dice.ctx) : 0; }

void host_print(void*, const char* text, int error) {
  g_host.printed += text;
  if (error) {
    std::fprintf(stderr, "recorder: the reference's move called its error: %s\n", text);
    g_host.failed = true;
  }
}

RtcwOracleCommand command_out(const gc::RtcwCommand& c) {
  RtcwOracleCommand o{};
  o.server_time = c.server_time;
  for (int i = 0; i < 3; ++i) o.angles[i] = c.angles[i];
  o.buttons = c.buttons;
  o.weapon_buttons = c.weapon_buttons;
  o.weapon = c.weapon;
  o.holdable = c.holdable;
  o.forward_move = c.forward_move;
  o.right_move = c.right_move;
  o.up_move = c.up_move;
  o.kick = c.kick;
  o.client_damage = c.client_damage;
  o.class_setup = c.class_setup;
  o.identify_client = c.identify_client;
  return o;
}

// Our two records and the reference's one, field by field. TO is true into the reference's.
template <bool To>
void map_state(gc::RtcwPlayerState& p, gc::RtcwMoveKeep& k, RtcwOracleState& o) {
  const auto f = [](auto& ours, auto& theirs) {
    if constexpr (To)
      theirs = static_cast<std::remove_reference_t<decltype(theirs)>>(ours);
    else
      ours = static_cast<std::remove_reference_t<decltype(ours)>>(theirs);
  };
  const auto n = [&](auto* ours, auto* theirs, int count) {
    for (int i = 0; i < count; ++i) f(ours[i], theirs[i]);
  };
  f(p.command_time, o.command_time);
  f(p.move_type, o.move_type);
  f(p.bob_cycle, o.bob_cycle);
  f(p.move_flags, o.move_flags);
  f(p.move_time, o.move_time);
  n(p.origin, o.origin, 3);
  n(p.velocity, o.velocity, 3);
  f(p.weapon_time, o.weapon_time);
  f(p.weapon_delay, o.weapon_delay);
  f(p.grenade_time_left, o.grenade_time_left);
  f(p.gravity, o.gravity);
  f(p.lean, o.lean);
  f(p.speed, o.speed);
  n(p.delta_angles, o.delta_angles, 3);
  f(p.ground_entity, o.ground_entity);
  f(p.legs_timer, o.legs_timer);
  f(p.legs_anim, o.legs_anim);
  f(p.torso_timer, o.torso_timer);
  f(p.torso_anim, o.torso_anim);
  f(p.movement_dir, o.movement_dir);
  f(p.entity_flags, o.entity_flags);
  f(p.event_sequence, o.event_sequence);
  n(p.events, o.events, gc::kRtcwMaxEvents);
  n(p.event_parms, o.event_parms, gc::kRtcwMaxEvents);
  f(k.old_event_sequence, o.old_event_sequence);
  f(k.external_event, o.external_event);
  f(k.external_event_parm, o.external_event_parm);
  f(k.external_event_time, o.external_event_time);
  f(p.client, o.client);
  f(p.weapon, o.weapon);
  f(p.weapon_state, o.weapon_state);
  f(k.item, o.item);
  n(p.view_angles, o.view_angles, 3);
  f(p.view_height, o.view_height);
  f(p.damage_event, o.damage_event);
  f(p.damage_yaw, o.damage_yaw);
  f(p.damage_pitch, o.damage_pitch);
  f(p.damage_count, o.damage_count);
  n(p.stats, o.stats, gc::kRtcwListEntries);
  n(p.persistant, o.persistant, gc::kRtcwListEntries);
  n(p.powerups, o.powerups, gc::kRtcwListEntries);
  n(p.ammo, o.ammo, gc::kRtcwMaxWeapons);
  n(p.ammo_clip, o.ammo_clip, gc::kRtcwMaxWeapons);
  n(p.holdable, o.holdable, gc::kRtcwListEntries);
  f(k.holding, o.holding);
  n(p.weapons, o.weapons, 2);
  n(p.mins, o.mins, 3);
  n(p.maxs, o.maxs, 3);
  f(p.crouch_max_z, o.crouch_max_z);
  f(p.crouch_view_height, o.crouch_view_height);
  f(p.stand_view_height, o.stand_view_height);
  f(p.dead_view_height, o.dead_view_height);
  f(p.run_speed_scale, o.run_speed_scale);
  f(p.sprint_speed_scale, o.sprint_speed_scale);
  f(p.crouch_speed_scale, o.crouch_speed_scale);
  f(p.view_locked, o.view_locked);
  f(p.view_locked_entity, o.view_locked_entity);
  f(p.friction, o.friction);
  f(p.ai_character, o.ai_character);
  f(p.team, o.team);
  f(p.gun_fx, o.gun_fx);
  f(p.fire_start, o.fire_start);
  f(p.cursor_hint, o.cursor_hint);
  f(p.cursor_hint_value, o.cursor_hint_value);
  f(k.ping, o.ping);
  f(k.move_frame_count, o.move_frame_count);
  f(k.entity_event_sequence, o.entity_event_sequence);
  f(p.sprint_time, o.sprint_time);
  f(k.sprint_exert_time, o.sprint_exert_time);
  f(p.class_weapon_time, o.class_weapon_time);
  f(k.jump_time, o.jump_time);
  f(k.weapon_anim_timer, o.weapon_anim_timer);
  f(p.weapon_anim, o.weapon_anim);
  f(k.released_fire, o.released_fire);
  f(k.aim_spread_float, o.aim_spread_float);
  f(p.aim_spread, o.aim_spread);
  f(k.last_fire_time, o.last_fire_time);
  f(k.quick_grenade_time, o.quick_grenade_time);
  f(k.lean_stop_time, o.lean_stop_time);
  n(k.weapon_heats, o.weapon_heats, gc::kRtcwMaxWeapons);
  f(p.weapon_heat, o.weapon_heat);
  f(k.venom_time, o.venom_time);
  f(k.accuracy_show, o.accuracy_show);
  f(k.accuracy_hide, o.accuracy_hide);
  f(p.ai_state, o.ai_state);
  f(p.footstep_count, o.footstep_count);
  f(k.identify_client, o.identify_client);
}

void oracle_step(void*, gc::RtcwPlayerState& ps, gc::RtcwMoveKeep& keep, gc::RtcwMove& m,
                 const gc::RtcwWorld& world, const gc::RtcwMoveRules&) {
  g_host.world = &world;
  g_host.dice = m.dice;
  RtcwOracleState o{};
  map_state<true>(ps, keep, o);
  RtcwOracleMove io{};
  io.cmd = command_out(m.cmd);
  io.old_cmd = command_out(m.old_cmd);
  io.trace_mask = m.trace_mask;
  io.no_footsteps = m.no_footsteps;
  io.no_weapon_clips = m.no_weapon_clips;
  io.gauntlet_hit = m.gauntlet_hit;
  io.fixed = m.fixed_msec > 0;
  io.fixed_msec = m.fixed_msec;
  io.auto_reload = m.auto_reload;
  io.block_center_view_time = keep.block_center_view_time;
  g_host.move(&o, &io);
  map_state<false>(ps, keep, o);
  keep.block_center_view_time = io.block_center_view_time;
  m.touch_count = io.touch_count;
  for (int i = 0; i < gc::kRtcwMaxTouch; ++i) m.touch[i] = io.touch[i];
  v3(m.mins, io.mins);
  v3(m.maxs, io.maxs);
  m.water_type = io.water_type;
  m.water_level = io.water_level;
  m.xy_speed = io.xy_speed;
}

// The weapon alone: the rules the library was set up with follow the scenario's.
void oracle_hands(gc::RtcwPlayerState& ps, gc::RtcwMoveKeep& keep, const gc::RtcwMove& m,
                  const gc::RtcwMoveRules& rules, int32_t msec, int32_t water_level, int part) {
  RtcwOracleHost& h = g_host.host;
  if (rules.game_type != h.gametype || int(rules.reloading) != h.reloading ||
      rules.soldier_charge_ms != h.soldier_charge_ms ||
      rules.engineer_charge_ms != h.engineer_charge_ms ||
      rules.medic_charge_ms != h.medic_charge_ms ||
      rules.lieutenant_charge_ms != h.lieutenant_charge_ms) {
    h.gametype = rules.game_type;
    h.reloading = rules.reloading;
    h.soldier_charge_ms = rules.soldier_charge_ms;
    h.engineer_charge_ms = rules.engineer_charge_ms;
    h.medic_charge_ms = rules.medic_charge_ms;
    h.lieutenant_charge_ms = rules.lieutenant_charge_ms;
    g_host.init(&g_host.host, sizeof(RtcwOracleState), sizeof(RtcwOracleMove));
  }
  g_host.dice = m.dice;
  RtcwOracleState o{};
  map_state<true>(ps, keep, o);
  RtcwOracleMove io{};
  io.cmd = command_out(m.cmd);
  io.old_cmd = command_out(m.old_cmd);
  io.no_weapon_clips = m.no_weapon_clips;
  io.gauntlet_hit = m.gauntlet_hit;
  io.fixed_msec = msec;
  io.water_level = water_level;
  io.auto_reload = m.auto_reload;
  io.block_center_view_time = keep.block_center_view_time;
  g_host.weapon(&o, &io, part);
  map_state<false>(ps, keep, o);
  keep.block_center_view_time = io.block_center_view_time;
}

void oracle_hands_step(void*, gc::RtcwPlayerState& ps, gc::RtcwMoveKeep& keep,
                       const gc::RtcwMove& m, const gc::RtcwMoveRules& rules, int32_t msec,
                       int32_t water_level) {
  oracle_hands(ps, keep, m, rules, msec, water_level, 0);
}

void oracle_hands_spread(void*, gc::RtcwPlayerState& ps, gc::RtcwMoveKeep& keep,
                         const gc::RtcwMove& m, const gc::RtcwMoveRules& rules) {
  const int32_t msec = std::clamp(m.cmd.server_time - ps.command_time, 1, 200);
  oracle_hands(ps, keep, m, rules, msec, 0, 1);
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 4) {
    std::fprintf(
        stderr,
        "usage: rtcw_move_recorder <sp|mp|hands|hands-mp> <harness.so> <golden.txt> [--every=N] "
        "[--check]\n");
    return 2;
  }
  const bool hands_mp = std::strcmp(argv[1], "hands-mp") == 0;
  const bool multi = std::strcmp(argv[1], "mp") == 0 || hands_mp;
  const bool hands = std::strcmp(argv[1], "hands") == 0 || hands_mp;
  const gc::RtcwRelease release = multi ? gc::RtcwRelease::kMulti : gc::RtcwRelease::kSingle;
  int every = hands ? 4 : 8;
  bool check = false;
  for (int i = 4; i < argc; ++i) {
    if (std::strncmp(argv[i], "--every=", 8) == 0) every = std::atoi(argv[i] + 8);
    if (std::strcmp(argv[i], "--check") == 0) check = true;
  }

  void* lib = dlopen(argv[2], RTLD_NOW | RTLD_LOCAL);
  if (!lib) {
    std::fprintf(stderr,
                 "recorder: %s could not be loaded: %s\n  next: porting/parity/rtcw-move/"
                 "build.sh %s\n",
                 argv[2], dlerror(), argv[1]);
    return 2;
  }
  auto init = reinterpret_cast<RtcwOracleInitFn>(dlsym(lib, "rtcw_oracle_init"));
  g_host.move = reinterpret_cast<RtcwOracleMoveFn>(dlsym(lib, "rtcw_oracle_move"));
  g_host.weapon = reinterpret_cast<RtcwOracleWeaponFn>(dlsym(lib, "rtcw_oracle_weapon"));
  g_host.init = init;
  if (!init || !g_host.move || !g_host.weapon) {
    std::fprintf(stderr, "recorder: %s lacks the harness's entry points\n", argv[2]);
    return 2;
  }
  const gc::RtcwMoveRules rules = gc::rtcw_move_rules(release);
  RtcwOracleHost host{};
  host.trace = host_trace;
  host.contents = host_contents;
  host.sin = host_sin;
  host.cos = host_cos;
  host.atan2 = host_atan2;
  host.sqrt = host_sqrt;
  host.rand = host_rand;
  host.print = host_print;
  host.gametype = rules.game_type;
  host.reloading = rules.reloading;
  host.soldier_charge_ms = rules.soldier_charge_ms;
  host.engineer_charge_ms = rules.engineer_charge_ms;
  host.medic_charge_ms = rules.medic_charge_ms;
  host.lieutenant_charge_ms = rules.lieutenant_charge_ms;
  if (init(&host, sizeof(RtcwOracleState), sizeof(RtcwOracleMove)) < 0) {
    std::fprintf(stderr, "recorder: the harness was built with other records (harness_io.h)\n");
    return 2;
  }
  g_host.host = host;

  std::vector<std::string> theirs;
  if (hands) {
    const gc::RtcwHandsStepper stepper{nullptr, oracle_hands_step, oracle_hands_spread};
    theirs = hands_mp ? gc::rtcw_hands_recording_mp(stepper, every)
                      : gc::rtcw_hands_recording(stepper, every);
  } else {
    std::string error;
    auto course = gc::rtcw_move_course(&error);
    if (!course) {
      std::fprintf(stderr, "recorder: the course could not be built: %s\n", error.c_str());
      return 2;
    }
    const gc::RtcwWorld world = course->world(release);
    theirs = gc::rtcw_move_recording(world, release, {nullptr, oracle_step, nullptr}, every);
  }
  if (g_host.failed) return 2;
  std::printf("recorder: %zu lines\n", theirs.size());

  if (check) {
    std::ifstream in(argv[3]);
    std::vector<std::string> kept;
    for (std::string l; std::getline(in, l);)
      if (!l.empty() && l[0] != '#') kept.push_back(l);
    size_t differ = 0;
    for (size_t i = 0; i < theirs.size(); ++i)
      if (i >= kept.size() || kept[i] != theirs[i]) {
        if (!differ) std::printf("differs first at line %zu:\n  now  %s\n", i, theirs[i].c_str());
        ++differ;
      }
    std::printf("recorder: %zu lines differ from %s\n",
                differ + (kept.size() > theirs.size() ? kept.size() - theirs.size() : 0), argv[3]);
    return differ || kept.size() != theirs.size() ? 1 : 0;
  }
  std::ofstream out(argv[3]);
  if (hands) {
    out << "# Return to Castle Wolfenstein's " << (multi ? "multiplayer" : "single player")
        << " weapon step and aim spread over the\n"
           "# recorded scenarios (games/shooters_edge/games/rtcw/defs/rtcw_hands_scenarios): "
           "scenario,\n"
           "# command, the hash of every state so far, weapon, its state, time, delay, fuse, "
           "clip,\n"
           "# reserve, heat, spread, hands' animation, events, entity flags, spin-up, raw "
           "spread.\n";
    for (const std::string& l : theirs) out << l << '\n';
    std::printf("recorder: wrote %s\n", argv[3]);
    return 0;
  }
  out << "# Return to Castle Wolfenstein's " << (multi ? "multiplayer" : "single player")
      << " move over the recorded scenarios\n"
         "# (games/shooters_edge/games/rtcw/defs/rtcw_move_scenarios): scenario, command, the hash "
         "of\n"
         "# every state so far, origin, velocity, lean, move flags and time, ground, events, view\n"
         "# height, stamina, weapon, its state, time, clip, heat and spread, touches, water, xy "
         "speed.\n";
  for (const std::string& l : theirs) out << l << '\n';
  std::printf("recorder: wrote %s\n", argv[3]);
  return 0;
}
