// THE SCORE THAT RISES OVER A KILL IN QUAKE III ARENA: the number a player just scored, drawn as
// small pictures of its digits that float up from where it was scored and sway from side to
// side, for the four seconds it lasts. No drawing here: `q3_plum` says where each digit's
// picture stands for an eye and in what colour, and the effects' drawer (q3_effect_meshes.hpp)
// puts a picture facing the eye at each.
//
// - **Its way up**: 10 units over the place when new, 110 when gone. Along the level line
//   square to the eye's line of sight it swings once over its life: it starts 10 units to one
//   side, goes out to 30 on that side, back and over to 10 on the other, and ends where it
//   started.
// - **Its digits**: the most significant first, a minus sign before them for a score below
//   nothing, each 8 units along the side from the one before, the row centred on its place.
// - **Its colour**: red below nothing, white for one, green from 2, yellow from 10, blue from
//   20, purple from 50; solid until its last quarter, over which it clears.
// - An eye within 20 units of it sees none.
//
// ge:summary Quake III's score plum laid out: its digits' places for an eye, its colour by score
// ge:keywords q3 plum score-plum q3-plum q3_plum digits rise sway colour
// ge:skill render shooter classic
// ge:test tests/shooters_edge_q3_plum_test.cpp
#pragma once

#include <array>
#include <cstdint>

#include "shooter/vec.hpp"

namespace shooters_edge::client {

inline constexpr int32_t kQ3PlumMs = 4000;       // how long one lasts
inline constexpr float kQ3PlumDigitHalf = 4;     // a digit's picture, half its side
inline constexpr uint32_t kQ3PlumPictures = 11;  // the ten digits and the minus sign
inline constexpr uint8_t kQ3PlumMinus = 10;
inline constexpr uint32_t kQ3PlumMost = 11;  // a minus sign and ten digits

// The material a digit (0 to 9) or the minus sign (`kQ3PlumMinus`) is drawn with.
const char* q3_plum_picture(uint8_t picture);

struct Q3Plum {
  uint32_t count = 0;  // the pictures to draw; 0: none
  struct Digit {
    ge::shooter::Vec3f at;
    uint8_t picture = 0;
  };
  std::array<Digit, kQ3PlumMost> digits{};
  std::array<uint8_t, 4> rgba{};
};
// `score` scored at `from`, `age` through its life (0 new to 1 gone), as `eye` sees it.
Q3Plum q3_plum(int32_t score, const ge::shooter::Vec3f& from, float age,
               const ge::shooter::Vec3f& eye);

}  // namespace shooters_edge::client
