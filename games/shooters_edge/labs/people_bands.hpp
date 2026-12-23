// WHAT A PERSON'S HAND DOES IN A MATCH, AS BANDS: every measure of hand_read.hpp with the range it
// takes over people's recordings, and whether a match of bots stays within it. Read off twelve
// public multiview recordings (duels, 2on2 and 4on4 on dm2, dm3, dm4, dm6 and e1m2, 2001 to 2024)
// by `se-people`, each recording one value a measure over all its players; the band is that range
// widened by a quarter each way, since one recording is a mean of two to eight hands. The bands of
// ai/human.hpp are a stick's and a trigger's and are stated; these are a mouse's and measured.
//
// ge:summary People's hand in a match as bands (sweeps, level, lifts), and what is outside them
// ge:keywords humanness bands people hand sweep level lift reversal out-of-band se-team se-people
// ge:keywords match recordings mouse human-like
// ge:skill bots labs
// ge:test tests/shooters_edge_team_people_test.cpp
#pragma once

#include <array>
#include <string>
#include <vector>

#include "shooters_edge/labs/hand_read.hpp"

namespace shooters_edge::labs {

struct PeopleBand {
  const char* metric;
  double (*value)(const HandRead&);
  double lo, hi;  // people's lowest and highest recording
  const char* because;
};

inline double hand_over(double a, double b) { return b > 0 ? a / b : 0; }

inline constexpr double kPeopleRoom = 0.25;  // the band's room past people's range, a share of it

inline constexpr std::array<PeopleBand, 7> kPeopleBands{{
    {"sweeps-per-min",
     [](const HandRead& h) { return hand_over(static_cast<double>(h.sweeps), h.secs / 60); }, 55.4,
     71.7, "a hand sweeps 30 degrees or more about once a second"},
    {"sweep-size",
     [](const HandRead& h) { return hand_over(h.size, static_cast<double>(h.sweeps)); }, 82.1, 93.8,
     "a sweep is a quarter turn: a corner, or the enemy found again"},
    {"sweep-peak",
     [](const HandRead& h) { return hand_over(h.peak, static_cast<double>(h.sweeps)); }, 1.69, 1.78,
     "a hand speeds up and slows down inside a sweep, a constant turn does not"},
    {"sweep-level",
     [](const HandRead& h) {
       return hand_over(static_cast<double>(h.level), static_cast<double>(h.sweeps));
     },
     0.022, 0.044, "an arm's arc always moves the pitch a little: a dead level sweep is rare"},
    {"lifts-per-min",
     [](const HandRead& h) { return hand_over(static_cast<double>(h.lifts), h.secs / 60); }, 5.1,
     9.7, "the pad ends: the mouse is lifted and set back on a long turn"},
    {"reversals-per-s",
     [](const HandRead& h) { return hand_over(static_cast<double>(h.reversals), h.secs); }, 0.13,
     0.38, "a fast turn is seldom flipped into a fast turn back"},
    {"flat-pitch",
     [](const HandRead& h) {
       return hand_over(static_cast<double>(h.flat), static_cast<double>(h.turning));
     },
     0.023, 0.123, "the pitch holds still for a tick of a turn now and then, not all through it"},
}};

struct PeopleMiss {
  const PeopleBand* band;
  double value;
};

// The measures of `h` outside people's band.
inline std::vector<PeopleMiss> out_of_people(const HandRead& h) {
  std::vector<PeopleMiss> out;
  for (const PeopleBand& b : kPeopleBands) {
    const double v = b.value(h);
    if (v < b.lo * (1 - kPeopleRoom) || v > b.hi * (1 + kPeopleRoom)) out.push_back({&b, v});
  }
  return out;
}

}  // namespace shooters_edge::labs
