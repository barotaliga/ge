// THE SKY'S DOME: the open sky as a lamp all round, cut into kDomePieces pieces of the whole round
// of directions, each with its own colour. One to look straight up, three rings of six between that
// and the horizon, one for all that lies under it: enough to tell a sunset's side from the night
// behind it, or the bright patch where the sun stands behind cloud, and few enough to change every
// frame (render/sky_lamp.hpp makes one of the sky a frame draws).
//
// A piece's colour is the SHOWN brightness of the sky there (bake/scene.hpp's units): a face under
// an open half sphere of colour s gets the irradiance s.
//
// ge:summary The open sky as pieces of the round, each its own colour: which piece a way is in
// ge:keywords bake sky dome sky-dome dome_piece dome_way skylight sky-light hemisphere piece
// ge:skill render
// ge:test tests/bake_dome_test.cpp
#pragma once

#include <array>
#include <cmath>
#include <cstddef>

namespace ge::bake {

inline constexpr int kDomeRings = 3;   // between the piece overhead and the horizon
inline constexpr int kDomeAround = 6;  // pieces a ring
inline constexpr int kDomePieces = 2 + kDomeRings * kDomeAround;
inline constexpr int kDomeUnder = kDomePieces - 1;  // all that lies under the horizon
// The sine of the height each ring begins at, from the horizon up; the last begins the piece
// overhead.
inline constexpr double kDomeSines[kDomeRings + 1] = {0.0, 0.2, 0.52, 0.86};

struct SkyDome {
  std::array<std::array<float, 3>, kDomePieces> light{};
};

// The piece that unit way `d` (y up) lies in.
inline int dome_piece(const double d[3]) {
  if (d[1] < kDomeSines[0]) return kDomeUnder;
  if (d[1] >= kDomeSines[kDomeRings]) return kDomeUnder - 1;
  int ring = 0;
  while (ring < kDomeRings - 1 && d[1] >= kDomeSines[ring + 1]) ring++;
  // The sixth of the round by the signs of its three axes: no angle is worked out.
  constexpr double kHalf = 0.5, kTall = 0.8660254037844386;
  const double x = d[0], z = d[2];
  const bool a = x >= 0, b = kHalf * x + kTall * z >= 0, c = -kHalf * x + kTall * z >= 0;
  const int around = a ? (c ? 1 : (b ? 0 : 5)) : (c ? (b ? 2 : 3) : 4);
  return ring * kDomeAround + around;
}
inline int dome_piece(const float d[3]) {
  const double way[3] = {d[0], d[1], d[2]};
  return dome_piece(way);
}

// The share of the whole round a piece fills, sr.
inline double dome_solid(int piece) {
  constexpr double kRound = 6.283185307179586;
  if (piece == kDomeUnder) return kRound;
  if (piece == kDomeUnder - 1) return kRound * (1 - kDomeSines[kDomeRings]);
  const int ring = piece / kDomeAround;
  return kRound * (kDomeSines[ring + 1] - kDomeSines[ring]) / kDomeAround;
}

// The share of a piece's colour a level face under an open sky is lit with: the upper pieces' sum
// to 1.
inline double dome_level_share(int piece) {
  if (piece == kDomeUnder) return 0;
  const int ring = piece == kDomeUnder - 1 ? kDomeRings : piece / kDomeAround;
  const double top = ring == kDomeRings ? 1.0 : kDomeSines[ring + 1], foot = kDomeSines[ring];
  return (top * top - foot * foot) / (ring == kDomeRings ? 1 : kDomeAround);
}

}  // namespace ge::bake
