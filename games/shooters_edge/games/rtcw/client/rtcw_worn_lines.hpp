// THE LINES ANOTHER GAME'S WEAPONS DRAW (rtcw_worn_looks.hpp's `line`): a lightning gun's beam as
// long as it fires, a railgun's streak once a shot. No GPU and no model: where each lies.
//
//   lines.asked.push_back({.entity = n, .muzzle = ..., .eye = ..., .angles = ..., .look = look,
//                          .firing = true});                       // each wearer with such a
//                          weapon
//   step_rtcw_worn_lines(lines, scene.bodies, now_ms, dice, sweep);
//   lines.ribbons, lines.pieces, lines.lights                      // the frame's
//
// - **Where it ends**: at the first wall or body along the eye's own line, so what is seen is what
//   the server struck; it is drawn from the muzzle to there.
// - **A beam** is laid in pieces of its game's model, each turned about the line anew every frame;
//   where the packs lack the model (`has_piece` false), or its game has none, it is one ribbon.
// - **A strand**, a guest monster's lightning or tongue, is laid in pieces too, the last one
//   ending where the line does.
// - **A streak** stays where it was shot, and thins out over 0.6 seconds.
//
// ge:summary A worn lightning gun's beam and a worn railgun's streak, ended at what they meet
// ge:keywords rtcw classic-remix worn-lines step_rtcw_worn_lines lightning-beam rail-streak
// ge:keywords beam-pieces
// ge:skill classic shooter
// ge:test tests/rtcw_worn_looks_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"

#include <array>
#include <cstdint>
#include <functional>
#include <span>
#include <unordered_map>
#include <vector>

#include "core/prng.hpp"
#include "gen3/figure.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_hits.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_trails.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_worn_looks.hpp"

namespace shooters_edge::client {

struct RtcwWornLineAsk {
  int32_t entity = 0;
  std::array<float, 3> muzzle{}, eye{};
  float angles[3] = {};
  const RtcwWornLook* look = nullptr;
  float reach = 0;
  bool has_piece = false;
  bool firing = false;
  int32_t shot_ms = -1;  // the last shot, -1 none
};

struct RtcwWornPiece {
  const RtcwWornLook* look = nullptr;
  int32_t strand = 0;  // instead: the guest whose lightning or tongue it is part of
  std::array<float, 3> at{};
  ge::gen3::FigureAxes axes{};
};

struct RtcwWornLines {
  struct Streak {
    std::array<float, 3> from{}, to{};
    int32_t made_ms = 0;
  };
  // A guest monster's lightning or tongue (rtcw_guest_scene.hpp), gone sooner than a streak.
  struct Strand {
    int32_t owner = 0, guest = 0, entity = 0;
    std::array<float, 3> from{}, to{};
    int32_t made_ms = 0;
  };
  std::vector<RtcwWornLineAsk> asked;  // the frame's; the step empties it
  std::vector<RtcwRibbon> ribbons;     // these three too
  std::vector<RtcwWornPiece> pieces;
  std::vector<RtcwTrailLight> lights;
  std::vector<Streak> streaks;
  std::vector<Strand> strands;
  std::unordered_map<int32_t, int32_t> shown;  // by entity: the shot whose streak was laid
  int32_t now_ms = 0;
};

// The share of the way from one point to the other that is free.
using RtcwWornSweep =
    std::function<float(const std::array<float, 3>&, const std::array<float, 3>&)>;

// Where a line looked along `ask` ends: at the reach, or the first wall or body on the way.
std::array<float, 3> rtcw_worn_line_end(const RtcwWornLineAsk& ask,
                                        std::span<const RtcwSceneBox> bodies,
                                        const RtcwWornSweep& sweep);

// `bodies` are those of `rtcw_scene`; the one the eye stands in stops nothing.
void step_rtcw_worn_lines(RtcwWornLines& lines, std::span<const RtcwSceneBox> bodies,
                          int32_t now_ms, ge::core::Rng& dice, const RtcwWornSweep& sweep);

}  // namespace shooters_edge::client
