// What every `gun-range-<game>` lab writes: each gun fired on the range (shooter/gun_range.hpp),
// ours and the game's own numbers in one table, a metric a reading, a failure for each number that
// is off, and one chart of where the rounds of the guns that spread lie on the wall. A game's lab
// is its list of guns, its host and one call to `range_report`; a game whose rules live under
// another licence writes that lab in its own folder and includes this. Header-only, beside the labs
// (a lab's helper never goes into a library: the labs skill).
//
// ge:summary The gun range's report: ours beside the game's own, the faults, the rounds charted
// ge:keywords lab gun-range report range_report table spread chart compare-original
// ge:skill shooter labs
// ge:test tests/shooter_gun_range_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "core/num_text.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "shooter/gun_range.hpp"

namespace ge::shooter::labs {

// The two flags every range lab takes: the guns fired, and the rounds the spread is read over.
inline std::vector<lab::LabFlag> range_flags() {
  return {{"guns", "all", "the guns fired: all, or names from the table joined by commas"},
          {"marks", "400", "the rounds each gun's spread is read over"}};
}

inline bool range_asked(const std::string& list, const std::string& name) {
  return list == "all" || ("," + list + ",").find("," + name + ",") != std::string::npos;
}

inline std::string range_key(std::string name) {
  for (char& c : name) c = c == ' ' ? '-' : c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
  return name;
}

// Fires every gun asked for. `game` names the game in capitals; `next` is where a fault is looked
// for. `known` are guns whose faults have a roadmap row of their own: told, and not failed.
inline void range_report(lab::Lab& lab, const std::string& game, std::span<const RangeGun> guns,
                         RangeHost& host, const std::string& next, const std::string& known = "") {
  using core::num::to_fixed;
  const std::string asked = lab.arg("guns");
  const int marks = static_cast<int>(lab.arg_num("marks"));
  const auto two = [](float a, float b, int digits) {
    return to_fixed(static_cast<double>(a), digits) + " / " +
           to_fixed(static_cast<double>(b), digits);
  };
  lab::LabTable t{
      "each gun: ours, then the game's own (spread in thousandths: units off per 1000 forward)",
      {"gun", "", "rounds in 4.5 s", "a shot", "s between", "right / up of the aim (u)",
       "farthest right / up", "spread right / up", "damage", "read from"},
      {}};
  lab::LineChart c;
  c.frame = {game + ": WHERE EACH GUN'S ROUNDS LAND",
             "thousandths off the aim: units for each 1000 forward", "right", "up"};
  c.frame.width = 900;
  c.frame.height = 900;
  c.points = true;
  c.spikes = false;
  int off = 0, fired = 0;
  for (size_t i = 0; i < guns.size(); i++) {
    const RangeGun& g = guns[i];
    if (!range_asked(asked, g.name)) continue;
    fired++;
    const RangeRead r = range_fire(host, static_cast<int>(i), marks);
    for (const RangeNumbers* n : {&r.ours, &g.original}) {
      const bool ours = n == &r.ours;
      t.rows.push_back(
          {ours ? g.name : "", ours ? "ours" : "the game's", std::to_string(n->rounds),
           to_fixed(static_cast<double>(n->per_shot), 2), to_fixed(static_cast<double>(n->gap), 3),
           two(n->right, n->up, 1), two(n->wide_right, n->wide_up, 1),
           two(n->rms_right, n->rms_up, 1),
           g.original.damage_most > 0 ? two(n->damage_least, n->damage_most, 0) : "not held",
           ours ? "the range" : g.from});
    }
    const std::string key = range_key(g.name);
    lab.metric(key + "-rounds", r.ours.rounds, "count");
    lab.metric(key + "-gap", static_cast<double>(r.ours.gap), "s");
    lab.metric(key + "-spread-right", static_cast<double>(r.ours.rms_right), "1/1000");
    lab.metric(key + "-spread-up", static_cast<double>(r.ours.rms_up), "1/1000");
    for (const std::string& fault : range_faults(g, r, host)) {
      off++;
      if (known.empty())
        lab.fail(fault, next);
      else
        lab.note("known: " + fault + " (" + known + ")");
    }
    if (g.original.rms_right + g.original.rms_up <= 1) continue;
    lab::Trace trace{g.name, r.right, r.up};
    for (double& v : trace.x) v = v * 1000 / static_cast<double>(host.wall);
    for (double& v : trace.y) v = v * 1000 / static_cast<double>(host.wall);
    c.traces.push_back(std::move(trace));
  }
  if (fired == 0) {
    std::string names;
    for (const RangeGun& g : guns) names += (names.empty() ? "" : ", ") + g.name;
    lab.fail("no gun is named \"" + asked + "\"",
             "Run it with --guns=all or some of: " + names + "; skill: labs");
    return;
  }
  lab.table(std::move(t));
  lab.metric("faults", off, "count");
  if (c.traces.empty()) return;
  const lab::Chart drawn = lab::line_chart(c);
  const std::string svg = lab::to_svg(drawn.plot);
  lab.attach("wall.svg", std::vector<uint8_t>(svg.begin(), svg.end()));
  lab.shot({"wall",
            drawn.title,
            "Every round of each gun that spreads, on a wall " +
                to_fixed(static_cast<double>(host.wall), 0) +
                " units ahead of a player who stands still and holds the trigger, drawn as "
                "thousandths off his aim so that the wall's distance does not matter.",
            "each gun's cloud centred on the aim and as wide as the table's second row says: a "
            "cloud twice as wide or off to a side is a gun fired wrong",
            {{"guns", asked}, {"marks", lab.arg("marks")}}},
           lab::to_picture(drawn.plot));
}

}  // namespace ge::shooter::labs
