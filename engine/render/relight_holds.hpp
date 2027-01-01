// WHICH LAMPS A FIGURE STANDS BEFORE, held from frame to frame. A figure casts from the few lamps
// that light it most, and on the move those change places: picked anew each frame its shadows would
// come and go at a stroke. So a pair, once made, is held. A lamp must give the figure clearly more
// than one it casts from to take its place, and then the old shadow fades out as the new one fades
// in. What is really sudden stays so: a figure that just came and a lamp that was just lit cast at
// full strength at once, and a lamp that is gone takes its shadow with it.
//
// LAMPS THAT MOVE may have places of their own (`moving`), so a rocket that goes by throws its
// shadow however many torches hang there, and takes none of theirs. It is past in a fifth of a
// second, so its shadow comes four times as soon.
//
// A figure is known again by its place and size, so the caller numbers nothing.
//
// ge:summary The lamps each figure casts from, held and faded from frame to frame
// ge:keywords relight figure shadow pair hold fade flicker pop hysteresis pick_relight_pairs
// ge:skill render
// ge:test tests/render_relight_holds_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

namespace ge::render {

inline constexpr uint32_t kRelightHeld = 10;  // lamps a figure casts from at once, fading ones too
// The guests' places beside a figure's three or more for the lamps (RelightSettings).
inline constexpr uint32_t kRelightMoving = 2;

// A figure and the lamps it cast from in the last frame.
struct RelightHold {
  float centre[3] = {0, 0, 0};
  float radius = 0;
  uint32_t count = 0;
  struct Lamp {
    uint32_t lamp = 0;
    float share = 0;  // of its full strength, 0..1
    bool moving = false;
  } lamps[kRelightHeld];
};

// A lamp that lights a figure. `lamp` names the same lamp from frame to frame.
struct RelightWish {
  uint32_t figure = 0, lamp = 0;
  double worth = 0;     // what it gives the figure: the most is served first
  bool sudden = false;  // it was lit this frame
  bool moving = false;  // it moves or lasts a moment: a rocket, a blast, a flash
};

struct RelightPick {
  uint32_t figure = 0, lamp = 0;
  float share = 0;
};

struct RelightRound {
  float centre[3];
  float radius;
};

// This frame's pairs, at most `most` of them and `each` a figure (its fading ones beside), the
// figures' as given. `moving`: as many more for the lamps that move, which then take none of the
// others' places (0: all stand in one row). `step` is the share a pair gains or, at half the pace,
// loses this frame; 1 or more: nothing fades. `holds` is what the last call left, the caller's to
// keep and to clear for a new world. `wishes` in any order; a lamp not among a figure's wishes
// lights it no more, and one for which `here` is 0 (by its name) was not there in the last frame,
// or is gone. With an `eye`, when more than `most` are wanted those nearest it come first, by worth
// over distance.
std::vector<RelightPick> pick_relight_pairs(std::vector<RelightHold>& holds,
                                            std::span<const RelightRound> figures,
                                            std::vector<RelightWish> wishes,
                                            std::span<const uint8_t> here, uint32_t each,
                                            uint32_t most, float step, const float* eye = nullptr,
                                            uint32_t moving = 0);

}  // namespace ge::render
