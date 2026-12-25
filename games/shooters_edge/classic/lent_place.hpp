// WHERE A BORROWED MONSTER STANDS (classic remix's `cr_monsters`): a map places its own game's
// monster, whose box ends at another height below its middle or is narrower than the one that
// takes its place. The nearest spot by the place where the borrowed one's box is clear of the
// map's brushes; the rules that run it drop a walker to the floor from there.
//
//   if (const auto p = nearest_clear(at, [&](Vec3f q) { return clear(q); })) origin = *p;
//
// - **Up first**, at most `kPlaceUp`: feet put under the floor (Quake's boxes reach 24 below the
//   middle, Quake II's tank's 16), which a drop would let fall through it.
// - **Then around**, 8 ways and at most `kPlaceOut`, at the height it was placed and raised.
// - **Nothing clear** (a niche a door opens, made for a smaller one): it takes a man's box
//   (`kManMins`, `kManMaxs`) where that is clear, so that it can walk out.
//
// ge:summary The nearest spot a borrowed monster's box fits by where the map put its partner
// ge:keywords nearest_clear lent-place cr_monsters stuck sunk floor box spawn-place fit
// ge:skill classic shooter
// ge:test tests/shooters_edge_remix_test.cpp
#pragma once

#include <optional>

namespace ge::classic {

inline constexpr float kPlaceStep = 8;
inline constexpr int kPlaceUp = 4, kPlaceOut = 6;  // the most steps up and out
inline constexpr float kManMins[3] = {-16, -16, -24}, kManMaxs[3] = {16, 16, 40};

// `Vec` has floats x, y and z (up); `clear(Vec)` says whether the box fits there. None when no
// spot does.
template <class Vec, class Clear>
std::optional<Vec> nearest_clear(const Vec& at, const Clear& clear) {
  const auto by = [&at](float x, float y, float up) {
    Vec p = at;
    p.x += x, p.y += y, p.z += up;
    return p;
  };
  for (int up = 0; up <= kPlaceUp; up++)
    if (const Vec p = by(0, 0, static_cast<float>(up) * kPlaceStep); clear(p)) return p;
  constexpr float kD = 0.70710678f;  // the diagonals' share of a step
  constexpr float kWays[8][2] = {{1, 0},  {kD, kD},   {0, 1},  {-kD, kD},
                                 {-1, 0}, {-kD, -kD}, {0, -1}, {kD, -kD}};
  for (int step = 1; step <= kPlaceOut; step++) {
    const float out = static_cast<float>(step) * kPlaceStep;
    for (const auto& w : kWays)
      for (const float up : {0.0f, kPlaceStep, 3 * kPlaceStep})
        if (const Vec p = by(w[0] * out, w[1] * out, up); clear(p)) return p;
  }
  return std::nullopt;
}

}  // namespace ge::classic
