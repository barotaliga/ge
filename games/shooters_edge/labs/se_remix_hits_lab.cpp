// LAB `se-remix-hits`: ONE BLAST ON ONE PLAYER UNDER EACH GAME'S HIT SET. A hit set
// (genres/shooter/hit_rules.hpp) is what a weapon brings of its game's rules for landing a blast
// on a body: the reach, the points that arrive, the lines that must be clear, the push. Classic
// remix's `cr_items` puts one game's weapons in another's match, and they hit by their own set.
//
// THE BLAST: 100 points over a radius of 120 (a rocket's, near enough, in all three games), going
// off level with a standing player's place at every distance from 0 to 200 units. Quake's blast
// names no radius: its is the damage and 40 more.
//
// What it shows: the points that arrive by the distance under each set, the speed the blow throws
// the player at, and the tables: the three sets' rules side by side, and the numbers at a few
// distances. No walls here: which lines must be clear is in the table. Deterministic: the digest
// holds the numbers.
//
// ge:summary Lab: one blast on one player under Quake's, Quake II's and Quake III Arena's hit sets
// ge:keywords lab se-remix-hits hit-rules hit-set blast points push knockback reach falloff
// ge:keywords cr_items classic-remix q1 q2 q3 rocket radius-damage
// ge:skill shooter labs
// ge:test tests/shooter_hit_rules_test.cpp
#include <string>
#include <string_view>
#include <vector>

#include "core/num_text.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "shooter/hit_rules.hpp"

namespace {

namespace gl = ge::lab;
namespace sh = ge::shooter;

constexpr float kDamage = 100, kRadius = 120;

struct Game {
  const sh::HitRules* set;
  std::string_view name;
};
constexpr Game kGames[] = {
    {&sh::kQ1Hits, "Quake"}, {&sh::kQ2Hits, "Quake II"}, {&sh::kQ3Hits, "Quake III Arena"}};

std::string fixed(double v, int digits) { return ge::core::num::to_fixed(v, digits); }

// A standing player `away` units along x from a blast at the world's middle: a box 32 wide, its
// feet 24 under its place and its head 32 over.
sh::HitBody player(float away) {
  const sh::Vec3f place{away, 0, 0};
  return sh::hit_body(place, place + sh::Vec3f{-16, -16, -24}, place + sh::Vec3f{16, 16, 32});
}

// The points a set lands at `away` (0: none) and the speed it throws the player at.
struct Landed {
  float points = 0, speed = 0, rise = 0;
};
Landed land(const sh::HitRules& set, float away) {
  const sh::HitBody body = player(away);
  const float points = sh::blast_points(set, {}, kDamage, set.radius_over < 0 ? kRadius : 0, body);
  if (points < 0) return {};
  sh::Vec3f way = sh::blast_push_way(set, {}, body);
  sh::normalize(way);
  const float speed = sh::blow_push(set, float(int(points)), false);
  return {float(int(points)), speed, way.z * speed};
}

void run(gl::Lab& lab) {
  gl::LabTable sets{"THE THREE HIT SETS",
                    {"set", "reached when", "points", "seen along", "pushed from",
                     "speed a point (u/s)", "on oneself"},
                    {}};
  for (const Game& g : kGames) {
    const sh::HitRules& s = *g.set;
    sets.rows.push_back(
        {std::string(g.name),
         s.reach_to_middle ? "the box's middle within the damage + " + fixed(s.radius_over, 0)
         : s.rim_misses    ? "the box's nearest point short of the radius"
                           : "the box's nearest point within the radius",
         s.per_unit > 0 ? "damage less " + fixed(s.per_unit, 1) + " a unit to the middle"
                        : "damage less its share of the way to the rim",
         s.sight_to_middle ? "the box's middle and 15 round it" : "the place and 15 round it",
         s.push_lift > 0 ? fixed(s.push_lift, 0) + " under the blast" : "the blast",
         fixed(s.push_a_point, 1) +
             (s.push_most > 0 ? ", of " + fixed(s.push_most, 0) + " points at most" : ""),
         fixed(s.push_own, 1)});
  }
  lab.table(sets);

  gl::LabTable at{"A BLAST OF 100 OVER 120, BY THE DISTANCE TO THE PLAYER'S PLACE",
                  {"distance (u)", "Quake: points", "push (u/s)", "Quake II: points", "push (u/s)",
                   "Quake III Arena: points", "push (u/s)", "of it upward (u/s)"},
                  {}};
  for (const float away : {0.0f, 40.0f, 80.0f, 120.0f, 135.0f, 160.0f, 200.0f}) {
    std::vector<std::string> row{fixed(away, 0)};
    for (const Game& g : kGames) {
      const Landed l = land(*g.set, away);
      const std::string key = std::string(g.set->id) + ".at" + fixed(away, 0);
      lab.metric(key + ".points", l.points, "points");
      lab.metric(key + ".push", l.speed, "u/s");
      row.push_back(fixed(l.points, 0));
      row.push_back(fixed(l.speed, 0));
      if (g.set == &sh::kQ3Hits) row.push_back(fixed(l.rise, 0));
    }
    at.rows.push_back(row);
  }
  lab.table(at);

  for (const bool push : {false, true}) {
    const std::string id = push ? "push" : "points";
    if (!lab.wants(id)) continue;
    gl::LineChart c;
    c.spikes = false;
    c.frame = {push ? "THE PUSH A BLAST GIVES, SET BY SET" : "THE POINTS A BLAST LANDS, SET BY SET",
               "100 points over 120 units, level with a standing player's place",
               "distance from the blast to the player's place (units)",
               push ? "speed added (u/s)" : "points",
               960,
               420};
    for (const Game& g : kGames) {
      gl::Trace trace{std::string(g.name) + "'s set", {}, {}};
      for (int step = 0; step <= 100; ++step) {
        const float away = float(step * 2);
        const Landed l = land(*g.set, away);
        trace.x.push_back(away);
        trace.y.push_back(push ? l.speed : l.points);
      }
      c.traces.push_back(trace);
    }
    const gl::Chart ch = gl::line_chart(c);
    lab.shot({id,
              ch.title,
              push ? "The speed the same blast throws the player at under each game's hit set: "
                     "the points that arrive times the set's speed a point. Quake's is 8, Quake "
                     "III Arena's 5 and Quake II's 2.5 (8 on the one who fired)."
                   : "The points one blast lands on a standing player by the distance to the "
                     "player's place. Quake's and Quake II's take half the distance to the box's "
                     "middle off; Quake III Arena's counts from the box's nearest point and "
                     "falls to nothing at the radius.",
              push ? "a rocket beside a player throws hardest by Quake's set and least by Quake "
                     "II's, which is why each game's rocket jump is its own"
                   : "near the blast Quake III Arena's set lands the most (the box is 16 nearer "
                     "than its middle); 120 units from the box it lands nothing, where the "
                     "other two still land a third",
              {{"damage", "100"}, {"radius", "120"}}},
             gl::to_picture(ch.plot));
  }
}

const gl::LabSpec kSpec{
    "se-remix-hits",
    gl::LabKind::sim,
    "game:shooters_edge",
    "genres/shooter/hit_rules.hpp: the three games' hit sets, which classic remix's cr_items "
    "brings with a game's weapons",
    "shooter",
    "What does the same blast do to the same player under each game's rules for reach, points "
    "and push?",
    {},
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
