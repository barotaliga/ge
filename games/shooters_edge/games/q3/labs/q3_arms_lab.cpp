// LAB `q3-arms`: what do Quake III Arena's weapons (games/shooters_edge/games/q3/defs/q3_arms.hpp)
// and its body (q3_body.hpp) do in numbers, and does every recorded case still answer as recorded?
// Four charts off the real steps and two tables: where the shotgun's pellets and the machinegun's
// bullets land on a wall; a grenade's flight and bounces by the aim's pitch; a blast's damage by
// distance for each missile; a rocket jump's height over time beside a plain jump, with and without
// the damage power; every weapon's row; and what each rocket jump costs. The whole recording is
// attached, so the digest holds the steps to the bit.
//
// ge:summary Lab: Quake III Arena's weapons charted: patterns, grenade flight, blasts, rocket jump
// ge:keywords lab q3 q3-arms q3-body shotgun-pattern machinegun-spread grenade bounce blast
// ge:keywords falloff rocket-jump knockback quad weapon-rows damage-per-second recording chart
// ge:skill classic shooter labs
// ge:test tests/classic_q3_arms_test.cpp
#include <cstdint>
#include <string>
#include <vector>

#include "core/num_text.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "shooters_edge/games/q3/defs/q3_arms.hpp"
#include "shooters_edge/games/q3/defs/q3_arms_cases.hpp"
#include "shooters_edge/games/q3/defs/q3_body.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_move.hpp"
#include "shooters_edge/games/q3/defs/q3_move_scenarios.hpp"
#include "shooters_edge/games/q3/defs/q3_trajectory.hpp"

namespace {

namespace gl = ge::lab;
namespace gc = ge::classic;
using ge::core::num::to_fixed;
using ge::shooter::Vec3f;

constexpr float kRest = 24.125f;  // where a standing player's origin rests over a floor at 0
constexpr double kWall = 512;     // the wall the patterns are drawn on, units from the muzzle

void shoot(gl::Lab& lab, const std::string& id, const gl::Chart& chart, const std::string& caption,
           const std::string& look_for) {
  const std::string svg = gl::to_svg(chart.plot);
  lab.attach(id + ".svg", std::vector<uint8_t>(svg.begin(), svg.end()));
  lab.shot({id, chart.title, caption, look_for, {{"seeds", lab.arg("seeds")}}},
           gl::to_picture(chart.plot));
  lab.note(gl::chart_text(chart, 0));
}

std::vector<int> int_list(const std::string& text) {
  std::vector<int> out;
  int v = 0;
  bool any = false;
  for (const char ch : text + ",") {
    if (ch >= '0' && ch <= '9') {
      v = v * 10 + (ch - '0');
      any = true;
    } else if (any) {
      out.push_back(v);
      v = 0;
      any = false;
    }
  }
  return out;
}

// 1. Where the lines land on a wall 512 units off, the aim straight along +x.
void pattern_chart(gl::Lab& lab, const std::vector<int>& seeds) {
  gl::LineChart c;
  c.frame = {"QUAKE III ARENA: WHERE THE SHOTS LAND",
             "on a wall 512 units from the muzzle, units from the aim", "right (u)", "up (u)"};
  c.frame.width = 720;
  c.frame.height = 720;
  c.points = true;
  c.spikes = false;
  const double scale = kWall / static_cast<double>(gc::kQ3LineReach);
  const ge::shooter::ViewAxes aim{{1, 0, 0}, {0, -1, 0}, {0, 0, 1}};
  gl::Trace bullets{"machinegun, 300 bullets", {}, {}};
  gc::Q3Rand rand{1};
  double widest = 0;
  for (int i = 0; i < 300; ++i) {
    const Vec3f end = gc::q3_bullet_end({0, 0, 0}, aim, gc::kQ3BulletSpread, rand);
    bullets.x.push_back(-end.y * scale);
    bullets.y.push_back(end.z * scale);
    const double off = static_cast<double>(ge::shooter::length(Vec3f{0, end.y, end.z})) * scale;
    widest = off > widest ? off : widest;
  }
  lab.metric("machinegun.widest", widest, "u at 512");
  c.traces.push_back(std::move(bullets));
  const Vec3f event_aim = gc::q3_shot_event_aim({1, 0, 0});
  for (const int seed : seeds) {
    gl::Trace t{"shotgun, seed " + std::to_string(seed), {}, {}};
    for (const Vec3f& end : gc::q3_pellet_ends({0, 0, 0}, event_aim, seed)) {
      t.x.push_back(end.y * scale);
      t.y.push_back(end.z * scale);
    }
    c.traces.push_back(std::move(t));
  }
  shoot(lab, "pattern", gl::line_chart(c),
        "Where the machinegun's bullets and the shotgun's pellets cross a wall 512 units from "
        "the muzzle, the aim at the middle. A bullet is thrown by the game's own random numbers "
        "at an angle round the aim and a distance out, so its cloud is a disc, densest in the "
        "middle. A shotgun's eleven pellets are thrown by a seed of 0 to 255 the shot's event "
        "carries, each a random distance right and up, so its cloud is a square, and a seed is "
        "one pattern: the server's and every client's.",
        "the bullets fill a disc of radius 12.5 (200 times 16 units at the line's end, 131072 "
        "off). Each seed's eleven pellets lie inside a square of 43.75 each way, and no two seeds "
        "share a pattern");
}

// A missile flown over a floor at z 0 by frames of 50 ms, as a server flies it.
struct Flight {
  std::vector<double> x, z;
  int bounces = 0;
  double rest_x = 0;
  int32_t rest_ms = 0;
};

Flight fly(int32_t weapon, float pitch_up, int32_t frame_ms) {
  Flight f;
  const gc::Q3Missile m = gc::q3_missile(weapon);
  const float angles[3] = {-pitch_up, 0, 0};
  const Vec3f forward = gc::q3_view_axes(angles).forward;
  const Vec3f muzzle = gc::q3_muzzle({0, 0, kRest}, gc::kQ3ViewStand, forward);
  gc::Q3Trajectory tr = gc::q3_launch(weapon, muzzle, forward, 0);
  Vec3f place = muzzle;
  f.x.push_back(place.x);
  f.z.push_back(place.z);
  for (int32_t now = frame_ms; now <= m.life_ms; now += frame_ms) {
    const Vec3f next = gc::q3_at(tr, now);
    if (tr.kind == gc::kQ3TrStationary) break;
    if (next.z <= 0 && place.z > 0) {
      const float fraction = place.z / (place.z - next.z);
      const Vec3f hit = place + (next - place) * fraction;
      if (!m.bounces) {
        f.x.push_back(hit.x);
        f.z.push_back(0);
        f.rest_x = hit.x;
        f.rest_ms = now;
        return f;
      }
      tr = gc::q3_bounce(tr, gc::q3_hit_ms(now - frame_ms, now, fraction), now, hit, {0, 0, 1},
                         true);
      ++f.bounces;
      place = gc::q3_vec(tr.base);
      if (tr.kind == gc::kQ3TrStationary) {
        f.rest_ms = now;
        --f.bounces;  // the last touch was the rest
      }
    } else {
      place = next;
    }
    f.x.push_back(place.x);
    f.z.push_back(place.z);
    f.rest_x = place.x;
    if (!f.rest_ms && now + frame_ms > m.life_ms) f.rest_ms = m.life_ms;
  }
  return f;
}

// 2. A grenade's flight by the aim's pitch.
void grenade_chart(gl::Lab& lab) {
  gl::LineChart c;
  c.frame = {"QUAKE III ARENA: A GRENADE'S FLIGHT",
             "height against distance over a level floor, units, one line an aim", "distance (u)",
             "height (u)"};
  c.spikes = false;
  for (const int pitch : {0, 20, 45}) {
    const Flight f = fly(gc::kQ3GrenadeLauncher, static_cast<float>(pitch), 50);
    const std::string key = "grenade." + std::to_string(pitch) + "deg";
    lab.metric(key + ".bounces", f.bounces, "count");
    lab.metric(key + ".end-distance", f.rest_x, "u");
    lab.metric(key + ".end-time", f.rest_ms * 0.001, "s");
    c.traces.push_back({"aimed " + std::to_string(pitch) + " degrees up", f.x, f.z});
  }
  shoot(lab, "grenade", gl::line_chart(c),
        "A grenade fired from a standing player over a level floor, at three aims, flown by "
        "server frames of 50 ms until it comes to rest or goes off 2.5 seconds after it was "
        "fired. It leaves at 700 units a second with its aim lifted a little, falls by 800 a "
        "second squared, and keeps 0.65 of its speed at every bounce. On a floor it rests once "
        "slower than 40.",
        "each line is a row of arches, every arch lower and shorter than the one before. The "
        "level aim bounces seven times and comes to rest near 813 units after 2.35 seconds. The "
        "aims of 20 and 45 degrees are still in the air when their 2.5 seconds run out, the "
        "20-degree one furthest off, near 1,083 units");
}

// 3. A blast's damage by distance.
void blast_chart(gl::Lab& lab) {
  gl::LineChart c;
  c.frame = {
      "QUAKE III ARENA: A BLAST'S DAMAGE BY DISTANCE",
      "points dealt, by the distance from the blast to the nearest point of the target's box",
      "distance (u)", "damage"};
  c.spikes = false;
  struct Row {
    int32_t weapon;
    const char* label;
  };
  for (const Row row : {Row{gc::kQ3RocketLauncher, "rocket and BFG: 100 over 120 units"},
                        Row{gc::kQ3GrenadeLauncher, "grenade: 100 over 150 units"},
                        Row{gc::kQ3PlasmaGun, "plasma: 15 over 20 units"}}) {
    const gc::Q3Missile m = gc::q3_missile(row.weapon);
    gl::Trace t{row.label, {}, {}};
    for (int d = 0; d <= 160; ++d) {
      const int32_t points = gc::q3_blast_points(
          static_cast<float>(m.blast), static_cast<float>(m.radius), static_cast<float>(d));
      if (points < 0) break;
      t.x.push_back(d);
      // A blast that reaches at all lands as a blow of at least 1.
      t.y.push_back(points < 1 ? 1 : points);
    }
    c.traces.push_back(std::move(t));
  }
  lab.metric("rocket.blast-at-60", gc::q3_blast_points(100, 120, 60), "points");
  lab.metric("grenade.blast-at-60", gc::q3_blast_points(100, 150, 60), "points");
  shoot(lab, "blast", gl::line_chart(c),
        "What a missile's blast deals to a target by its distance, measured from the blast's "
        "middle to the nearest point of the target's box (so a blast touching a player deals "
        "the full amount). It falls off in a straight line to nothing at the radius, and anything "
        "inside the radius takes at least 1. The one the missile hits takes the direct damage "
        "and none of the blast. One's own blast costs half.",
        "three straight falling lines in whole-number steps: the rocket's from 100 to its radius "
        "of 120, the grenade's a little shallower to 150, the plasma's a short stub from 15 to 20");
}

// One player on the endless floor, stepped by commands of 8 ms.
struct Jumper {
  gc::Q3World world = gc::q3_flat_world();
  gc::Q3PlayerState ps = gc::q3_spawn_state({0, 0, kRest});
  gc::Q3Move m{};
  int32_t health = 125;
  void step(int up) {
    gc::Q3Command c{};
    c.up_move = static_cast<int8_t>(up);
    c.weapon = gc::kQ3Machinegun;
    c.server_time = ps.command_time + 8;
    m = {};
    m.cmd = c;
    gc::q3_move(ps, m, world);
  }
  bool grounded() const { return ps.ground_entity != gc::kQ3EntityNone; }
};

struct JumpRow {
  std::string name;
  int32_t push = 0, cost = 0;
  double apex = 0, air_s = 0;
};

// A jump from rest, with a rocket of `factor` × its damage gone off at the feet as it leaves the
// floor (0: none), as the rules deal it: the blast's points by the distance to the box, its push
// from below, the blow halved for being one's own.
JumpRow jump(const std::string& name, int32_t factor, gl::Trace& trace) {
  JumpRow row;
  row.name = name;
  Jumper j;
  j.step(0);
  j.step(127);
  if (factor) {
    const gc::Q3Missile rocket = gc::q3_missile(gc::kQ3RocketLauncher);
    const Vec3f at = gc::q3_vec(j.ps.origin);
    const Vec3f origin{at.x, at.y, 1};  // the rocket went off on the floor under the player
    const float distance =
        gc::q3_blast_distance(origin, at + Vec3f{-15, -15, -24}, at + Vec3f{15, 15, 32});
    gc::Q3Blow blow;
    blow.damage = gc::q3_blast_points(static_cast<float>(rocket.blast * factor),
                                      static_cast<float>(rocket.radius), distance);
    blow.flags = gc::kQ3BlowBlast;
    blow.means = gc::kQ3MeansRocketSplash;
    blow.aimed = true;
    blow.dir = gc::q3_blast_dir(origin, at);
    blow.by_self = true;
    const gc::Q3Hurt hurt = gc::q3_hurt(j.ps, blow);
    row.push = hurt.push;
    row.cost = hurt.take;
    j.health -= hurt.take;
  }
  int steps = 0;
  for (; steps < 4000 && !j.grounded(); ++steps) {
    const double h = static_cast<double>(j.ps.origin[2]) - kRest;
    row.apex = h > row.apex ? h : row.apex;
    trace.x.push_back(steps * 0.008);
    trace.y.push_back(h);
    j.step(0);
  }
  row.air_s = steps * 0.008;
  return row;
}

// 4. A rocket jump beside a plain one.
void jump_chart(gl::Lab& lab) {
  gl::LineChart c;
  c.frame = {"QUAKE III ARENA: A ROCKET JUMP",
             "the origin's height over where it stood, units, against the time in the air", "t (s)",
             "height (u)"};
  c.spikes = false;
  gl::LabTable table{"what a jump costs and gives",
                     {"jump", "push counted", "health lost", "top u", "seconds in the air"},
                     {}};
  struct Kind {
    const char* name;
    int32_t factor;
    const char* key;
  };
  for (const Kind k :
       {Kind{"a jump", 0, "jump"}, Kind{"a rocket jump", 1, "rocket-jump"},
        Kind{"a rocket jump with the damage power", gc::kQ3QuadFactor, "quad-rocket-jump"}}) {
    gl::Trace t{k.name, {}, {}};
    const JumpRow row = jump(k.name, k.factor, t);
    c.traces.push_back(std::move(t));
    table.rows.push_back({row.name, std::to_string(row.push), std::to_string(row.cost),
                          to_fixed(row.apex, 1), to_fixed(row.air_s, 2)});
    lab.metric(std::string(k.key) + ".top", row.apex, "u");
    lab.metric(std::string(k.key) + ".health-lost", row.cost, "points");
  }
  lab.table(table);
  shoot(lab, "rocket-jump", gl::line_chart(c),
        "A jump from rest on a level floor, alone and with a rocket of one's own gone off at the "
        "feet as the jump leaves the floor, stepped by commands of 8 ms. A blow pushes by 5 units "
        "a second for each point of its damage (200 points counted at most) along its direction, "
        "and a blast pushes from 24 units below the target's place, so one at the feet pushes "
        "straight up. The blast is a unit under the box here and deals 98, so the push is 490 on "
        "top of the jump's 270. The push is counted before one's own blow is halved, so the jump "
        "gets the whole rocket and the health pays for half of it. With the damage power the "
        "rocket is three times as strong, the push counts its most, 200, and the 148 it costs is "
        "more than the 125 a player spawns with.",
        "three arches from the same start. The plain jump tops out at 48.5 units and lands after "
        "0.7 s. The rocket jump tops out near 381 units and takes 2 s. The one with the damage "
        "power tops out near 1,067 units and stays up 3.4 s");
}

const char* shot_name(gc::Q3Shot shot) {
  switch (shot) {
    case gc::Q3Shot::melee:
      return "a short line, held";
    case gc::Q3Shot::bullet:
      return "a thrown line";
    case gc::Q3Shot::pellets:
      return "11 seeded lines";
    case gc::Q3Shot::missile:
      return "a missile";
    case gc::Q3Shot::beam:
      return "a line, held";
    case gc::Q3Shot::rail:
      return "a line through bodies";
    case gc::Q3Shot::hook:
      return "a hook";
    default:
      return "";
  }
}

// 5. Every weapon's row.
void rows_table(gl::Lab& lab) {
  gl::LabTable table{"every weapon",
                     {"weapon", "shot", "clock ms", "with haste", "damage", "a second", "reach u",
                      "missile u/s", "blast", "radius", "life s"},
                     {}};
  for (int32_t w = gc::kQ3Gauntlet; w < gc::kQ3WeaponCount; ++w) {
    const gc::Q3Arm& arm = gc::q3_arm(w);
    const gc::Q3Missile m = gc::q3_missile(w);
    const int32_t per_shot =
        arm.damage * (arm.shot == gc::Q3Shot::pellets ? gc::kQ3PelletCount : 1);
    const double per_second = arm.refire_ms ? per_shot * 1000.0 / arm.refire_ms : 0;
    table.rows.push_back({std::string(arm.name), shot_name(arm.shot), std::to_string(arm.refire_ms),
                          std::to_string(gc::q3_refire_ms(w, true)),
                          arm.shot == gc::Q3Shot::pellets ? "11 of " + std::to_string(arm.damage)
                                                          : std::to_string(arm.damage),
                          to_fixed(per_second, 0), arm.reach > 0 ? to_fixed(arm.reach, 0) : "",
                          m.speed > 0 ? to_fixed(m.speed, 0) : "",
                          m.speed > 0 ? std::to_string(m.blast) : "",
                          m.speed > 0 ? std::to_string(m.radius) : "",
                          m.speed > 0 ? to_fixed(m.life_ms * 0.001, 1) : ""});
    if (per_second > 0) {
      std::string key(arm.name);
      for (char& ch : key) ch = ch == ' ' ? '-' : static_cast<char>(ch | 0x20);
      lab.metric(key + ".damage-a-second", per_second, "points");
    }
  }
  lab.table(table);
}

// 6. The recorded cases, answered now.
void recording(gl::Lab& lab) {
  const std::vector<std::string> lines = gc::q3_arms_recording();
  std::vector<uint8_t> text;
  for (const std::string& l : lines) {
    text.insert(text.end(), l.begin(), l.end());
    text.push_back('\n');
  }
  lab.attach("recording.txt", std::move(text));
  lab.metric("recording.lines", static_cast<double>(lines.size()), "count");
}

void run(gl::Lab& lab) {
  pattern_chart(lab, int_list(lab.arg("seeds")));
  grenade_chart(lab);
  blast_chart(lab);
  jump_chart(lab);
  rows_table(lab);
  recording(lab);
}

const gl::LabSpec kSpec{
    "q3-arms",
    gl::LabKind::sim,
    "plugin:classic",
    "games/shooters_edge/games/q3/defs/q3_arms.hpp, q3_body.hpp, q3_trajectory.hpp (Quake III "
    "Arena's "
    "weapons, body "
    "and trajectories), q3_arms_cases.hpp",
    "classic",
    "Where do Quake III Arena's shots land, how does a grenade fly, what does a blast deal by "
    "distance, how high is a rocket jump and what does it cost, and does every recorded case "
    "still answer as recorded?",
    {
        {"seeds", "0,1,2", "the shotgun seeds whose patterns are drawn (0..255)"},
    },
    "--seeds=0,1",
    run,
};
GE_LAB(kSpec);

}  // namespace
