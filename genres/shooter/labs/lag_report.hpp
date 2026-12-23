// What every `antilag-<game>` lab writes: a player on a slow line fires a gun with no spread at a
// player who strafes, aiming right at him where his own screen shows him, over the simulated
// network, with the server's lag compensation (shooter/antilag.hpp) off and on. The share of his
// shots that hit is told at each ping: off, it falls away as the ping grows, since the one he aims
// at has moved on; on, it stays. A game's lab is its server, its two clients and one call to
// `lag_report`; a game whose rules live under another licence writes that lab in its own folder and
// includes this. Header-only, beside the labs (a lab's helper never goes into a library: the labs
// skill).
//
// ge:summary The lag compensation labs' report: the share of shots that hit, by ping, off and on
// ge:keywords lab antilag lag-compensation report lag_report ping hit-share strafing course
// ge:skill shooter net labs
// ge:test tests/shooter_antilag_test.cpp
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "core/libm/libm.hpp"
#include "core/num_text.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "shooter/gun_range.hpp"
#include "shooter/vec.hpp"

namespace ge::shooter::labs {

// THE COURSE: a flat floor; the shooter stands at one end and the other strafes `kLagFar` ahead,
// turning each time he is `kLagReach` off the line between them (a push from a hit cannot carry him
// away; the game's lab holds him at `kLagFar`).
inline constexpr RangeBox kLagBoxes[] = {{{-256, -1024, -32}, {1024, 1024, 0}}};
inline constexpr float kLagFar = 400;
inline constexpr Vec3f kLagShooter = {0, 0, 24.125f}, kLagTarget = {kLagFar, 0, 24.125f};
inline constexpr Vec3f kLagStarts[] = {kLagShooter, kLagTarget};
inline constexpr float kLagReach = 100;

// Which way the target strafes, asked at each of his moves with how far he is off the line.
struct LagStrafe {
  int side = 1;  // 1 or -1, to his right or his left
  bool turned = false;
  int operator()(float off) {
    const bool out = off > kLagReach || off < -kLagReach;
    if (out && !turned) side = -side;
    turned = out;
    return side;
  }
};

// The angles (pitch down, yaw; degrees) from an eye to a point.
inline Vec3f lag_aim(Vec3f eye, Vec3f at) {
  constexpr double kDegrees = 57.29577951308232;
  const Vec3f d = at - eye;
  const double flat = std::sqrt(static_cast<double>(d.x * d.x + d.y * d.y));
  return {static_cast<float>(-core::libm::atan2(static_cast<double>(d.z), flat) * kDegrees),
          static_cast<float>(core::libm::atan2(static_cast<double>(d.y), static_cast<double>(d.x)) *
                             kDegrees),
          0};
}

// One run: the shots the server ran and how many hurt the one aimed at.
struct LagRun {
  int shots = 0, hits = 0;
  std::string error;
};
// Plays the course for `seconds` with the shooter's and the target's line `ping_ms` there and
// back, lag compensation `on` or off.
using LagHost = std::function<LagRun(int ping_ms, bool on, double seconds)>;

inline std::vector<lab::LabFlag> lag_flags() {
  return {{"pings", "0,100,200", "the pings played, ms there and back, joined by commas"},
          {"seconds", "20", "how long the shooter fires at each"}};
}

// `game` names the game in capitals, `gun` the gun fired; `next` is where a fault is looked for.
inline void lag_report(lab::Lab& lab, const std::string& game, const std::string& gun,
                       const LagHost& host, const std::string& next) {
  // What the course must show: on, most of the shots hit whatever the ping; off, past
  // `kLagLongPing` most miss, or the course shows nothing.
  constexpr double kMostHit = 0.8, kMostMiss = 0.5;
  constexpr int kLagLongPing = 100;
  using core::num::to_fixed;
  std::vector<int> pings;
  const std::string list = lab.arg("pings");
  for (size_t at = 0; at < list.size();) {
    const size_t comma = std::min(list.find(',', at), list.size());
    pings.push_back(std::atoi(list.substr(at, comma - at).c_str()));
    at = comma + 1;
  }
  lab::LabTable t{"shots that hit a strafing player, aimed where the shooter's screen shows him",
                  {"ping", "sv_antilag", "shots", "hits", "share"},
                  {}};
  lab::LineChart c;
  c.frame = {game + ": SHOTS THAT HIT A STRAFING PLAYER",
             gun + ", aimed right at him as the shooter sees him", "ping, ms there and back",
             "shots that hit, %"};
  c.spikes = false;
  c.traces = {{"off", {}, {}}, {"on", {}, {}}};
  for (const int ping : pings)
    for (const bool on : {false, true}) {
      const LagRun r = host(ping, on, lab.arg_num("seconds"));
      if (!r.error.empty() || r.shots == 0) {
        lab.fail("the course at " + std::to_string(ping) +
                     " ms was not played: " + (r.error.empty() ? "no shot was fired" : r.error),
                 "next: " + next);
        return;
      }
      const double share = static_cast<double>(r.hits) / r.shots;
      const std::string way = on ? "on" : "off";
      t.rows.push_back({std::to_string(ping), way, std::to_string(r.shots), std::to_string(r.hits),
                        to_fixed(share * 100, 0) + "%"});
      lab.metric(way + "-" + std::to_string(ping), share * 100, "%");
      lab::Trace& line = c.traces[on ? 1 : 0];
      line.x.push_back(ping);
      line.y.push_back(share * 100);
      if (on && share < kMostHit)
        lab.fail("with lag compensation on, only " + to_fixed(share * 100, 0) +
                     "% of the shots hit at " + std::to_string(ping) + " ms",
                 "next: " + next);
      if (!on && ping >= kLagLongPing && share > kMostMiss)
        lab.fail("with lag compensation off, " + to_fixed(share * 100, 0) +
                     "% of the shots still hit at " + std::to_string(ping) +
                     " ms: the course tells the two apart no longer",
                 "next: " + next);
    }
  lab.table(std::move(t));
  const lab::Chart drawn = lab::line_chart(c);
  const std::string svg = lab::to_svg(drawn.plot);
  lab.attach("hits.svg", std::vector<uint8_t>(svg.begin(), svg.end()));
  lab.shot({"hits",
            drawn.title,
            "The share of a player's shots that hit another who strafes " +
                to_fixed(static_cast<double>(kLagFar), 0) +
                " units away, by the ping of both, with the server's lag compensation off and on.",
            "the line of \"on\" flat near the top and the line of \"off\" falling away with the "
            "ping: \"on\" falling too is a shot traced at the wrong moment",
            {{"pings", list}, {"seconds", lab.arg("seconds")}}},
           lab::to_picture(drawn.plot));
}

}  // namespace ge::shooter::labs
