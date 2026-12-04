// A BODY BURST APART IN QUAKE III ARENA: the ten pieces thrown from where it stood, and each
// piece's fall through the map until it lies still and is gone. No drawing here: the effects'
// drawer (q3_effect_meshes.hpp) throws the pieces on the frame the scene lists the burst as
// fresh, steps each one every frame and draws it where `q3_gib_shown` says.
//
// - **Thrown** (`q3_gibs_thrown`): a skull or a brain by even chance, then an abdomen, an arm, a
//   chest, a fist, a foot, a forearm, an intestine and two legs, each sideways by up to 250
//   units a second either way on both axes and upwards by 0 to 500. A piece lives five to eight
//   seconds.
// - **Its fall** (`q3_gib_step`): a leg of free fall under 800 units a second squared from
//   where and when the leg began. A frame asks where the leg has brought it and draws a line
//   there from where it was last seen: clear, and it is seen there; a wall or a floor in the
//   way, and it stays where it was seen for that frame and a new leg starts from the place it
//   struck, at the frame's time, with the speed it had when it struck turned off the surface
//   and cut to six tenths. Striking a surface that faces up with less than 40 units a second
//   upwards left, it rests. Where the map lets nothing lie (a pit), it is lost.
// - **Blood**: the first surface a piece strikes takes a stain (`first`); in clear flight it
//   drips (`q3_gib_drips`: a moment every 150 ms of the clock, and where it was then).
// - **Shown** (`q3_gib_shown`): where it was last seen; a resting piece sinks 16 units into the
//   floor over its last second.
//
// ge:summary Quake III's gibs: ten pieces thrown from a burst body, each one's bouncing fall
// ge:keywords q3 gibs q3-gibs q3_gibs_thrown q3_gib_step q3_gib_shown q3_gib_drips bounce
// ge:keywords body-burst free-fall blood-drip rest sink
// ge:skill shooter render classic
// ge:test tests/shooters_edge_q3_gibs_test.cpp
#pragma once

#include <array>
#include <cstdint>

#include "brush/trace.hpp"
#include "shooter/vec.hpp"

namespace shooters_edge::client {

enum class Q3GibPart : uint8_t {
  skull,
  brain,
  abdomen,
  arm,
  chest,
  fist,
  foot,
  forearm,
  intestine,
  leg,
};
inline constexpr uint32_t kQ3GibParts = 10;   // the kinds of piece
inline constexpr uint32_t kQ3GibPieces = 10;  // the pieces of one body
inline constexpr int32_t kQ3GibDripMs = 150;
// The model's file of a part.
const char* q3_gib_model(Q3GibPart part);

struct Q3Gib {
  Q3GibPart part = Q3GibPart::skull;
  // The leg of its fall it is on: where and how fast (units a second) it set off, and when.
  ge::shooter::Vec3f from{}, speed{};
  int32_t since_ms = 0;
  // Where and when a frame last saw it.
  ge::shooter::Vec3f seen{};
  int32_t seen_ms = 0;
  int32_t ends_ms = 0;  // it is gone from here on
  bool resting = false;
  bool stained = false;  // it has left its stain
};

// The pieces of a body burst at `at` at `now_ms`; `seed` picks their ways.
std::array<Q3Gib, kQ3GibPieces> q3_gibs_thrown(const ge::shooter::Vec3f& at, int32_t now_ms,
                                               uint32_t seed);

// Where the leg `gib` is on has it at `at_ms`, and how fast it moves then.
ge::shooter::Vec3f q3_gib_on_leg(const Q3Gib& gib, int32_t at_ms);
ge::shooter::Vec3f q3_gib_speed(const Q3Gib& gib, int32_t at_ms);

// What a step met.
struct Q3GibStep {
  bool flew = false;    // clear flight the whole step: it may drip
  bool struck = false;  // it met a surface at `at`, which faces `facing`
  bool first = false;   // and it is the first it has met: its stain goes here
  bool lost = false;    // it fell where nothing lies: drop it
  ge::shooter::Vec3f at{}, facing{};
};
// `gib` brought from where it was last seen to `now_ms` (later than that) through `world`
// (null: nothing is in its way).
Q3GibStep q3_gib_step(Q3Gib& gib, ge::brush::BrushTracer* world, int32_t now_ms);

// The moments a piece in clear flight drips between `from_ms` (not counted) and `to_ms`
// (counted): `first` and every `kQ3GibDripMs` after it up to `to_ms`; none when `first` is
// later than `to_ms`.
struct Q3GibDrips {
  int32_t first = 0, to_ms = -1;
};
Q3GibDrips q3_gib_drips(int32_t from_ms, int32_t to_ms);

// Where `gib` is drawn at `now_ms`.
ge::shooter::Vec3f q3_gib_shown(const Q3Gib& gib, int32_t now_ms);

}  // namespace shooters_edge::client
