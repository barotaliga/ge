// THE FLAMES IN THE WIND OF WHAT GOES BY: a player, a monster, a rocket or a grenade passing a
// torch shoves the air before it and drags a wake behind (engine/wind/passing.hpp), a blast throws
// it outward, and the flame leans, swings back and stands. How much is worked out from the size,
// the speed and the way past: a person running by at arm's length bends it plainly, across a
// corridor not at all.
//
//   const auto near = [](const void* s, const double at[3]) { return by_fire(*scene, at); };
//   figure_boxes(..., near, ..., figures);                    the drawn things, boxed
//   pass_flames(state, *scene, look, figures, strikes, t_s);  once a frame
//   look.bends = state.bends;                                 bsp_fires, and the shadows' sway
//
// A thing on the far side of a wall moves nothing (the line to the flame is asked of the map), and
// a bolt of energy or a picture of smoke has no body. No game hands anything in: the boxes are of
// whatever it draws. The caller leaves it out where a flame may not tell of somebody unseen
// (r_mirrors 2, every competition ruleset's).
//
// ge:summary Map fires bent by passing players, monsters, shots and blasts: tracks, bodies, bends
// ge:keywords passing_flames pass_flames by_fire torch flame bend lean wake rocket grenade blast
// ge:keywords player-wind
// ge:skill shooter render water
// ge:test tests/shooters_edge_passing_flames_test.cpp
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "bsp/app/bsp_flames.hpp"
#include "shooters_edge/client/figures/figure_box.hpp"
#include "shooters_edge/client/world/acid_things.hpp"
#include "wind/passing.hpp"

namespace shooters_edge::client {

// How near a fire a thing is followed, m: its wake is felt a metre or two off, and a rocket needs
// a few frames' way to be one.
inline constexpr double kByFireM = 3.5;
// A blast's wind, m/s a metre from its heart (it falls as the square of the way), and how far off
// it is still asked for.
inline constexpr double kBlastWind = 12, kBlastWindM = 12;
// The most a flame is blown at, m/s: past this it would be torn off its fuel, which none is.
inline constexpr double kMostFlameWind = 2.5;
// A person as these games stand him: a big man in armour with a gun before him, 0.8 m broad and
// 1.4 m tall (the map's scale makes him short), which is broader to the air than a bare runner
// (wind::kRunner).
inline constexpr ge::wind::Body kPerson{0.4, 0.3, 0.9};

struct PassingFlames {
  struct Track {
    uint32_t id = 0;
    double place[3] = {0, 0, 0}, v[3] = {0, 0, 0};
    double up = 0;  // from its place to its middle, m
    ge::wind::Body body;
    bool runs = false;  // `v` is known
    bool seen = false;  // this frame
  };
  struct Burst {
    uint64_t key = 0;
    double at[3] = {0, 0, 0};
    double t = 0;
  };
  double t = -1e300;
  std::vector<Track> tracks;
  std::vector<Burst> bursts;
  ge::wind::PassingAir air;
  std::vector<ge::render::FlameBend> bends;  // by the scene's lights; empty: every fire stands
};

// Whether `at` (world m) is within kByFireM of one of `scene`'s fires.
bool by_fire(const ge::bsp::app::Scene& scene, const double at[3]);

// What `figure` is to the air: a person, a monster by its size, a small thing as a ball; none for
// what has no body.
std::optional<ge::wind::Body> air_body(const FigureBox& figure);

// One frame at `t_s` (the effects' clock): `figures` (those by a fire; others are left out) and the
// blasts among `strikes`, into `s.bends`. The same `t_s` again (a paused game) changes nothing; a
// clock set back starts over.
void pass_flames(PassingFlames& s, const ge::bsp::app::Scene& scene,
                 const ge::bsp::app::FireLook& look, std::span<const FigureBox> figures,
                 std::span<const LiquidStrike> strikes, double t_s);

}  // namespace shooters_edge::client
