// Shots and thrown pieces as small bodies (rtcw_touches.hpp).
//
// ge:summary A shot, an item and a thrown piece as small bodies, each under a number of its own
// ge:keywords rtcw rtcw_thing_touches rtcw_piece_touches rtcw_touch_radius touches
// ge:skill classic shooter
// ge:test tests/rtcw_touches_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_touches.hpp"

#include <algorithm>
#include <cmath>

#include "bsp/map.hpp"

namespace shooters_edge::client {

namespace {

using ge::water::Matter;

constexpr double kPieceM = 0.12;   // a limb's radius, m, at its own size
constexpr int kPieces = -3000000;  // no entity's number: a piece each under it
constexpr int kMostPieces = 1000000;

}  // namespace

double rtcw_touch_radius(std::array<float, 3> size) {
  std::sort(size.begin(), size.end());
  return std::sqrt(std::max(static_cast<double>(size[0] * size[1]), 0.0)) / 2 * ge::bsp::kUnitM;
}

void rtcw_thing_touches(const RtcwSceneModel& told, bool energy, double radius,
                        std::vector<FigureBox>& out) {
  if ((!told.flies && !told.item) || radius <= 0) return;
  double at[3];
  ge::bsp::to_engine(told.origin, at);
  out.push_back(small_figure(told.entity + 1, at, radius, energy ? Matter::energy : Matter::metal));
}

void rtcw_piece_touches(const RtcwHits::Piece& piece, int32_t now_ms, std::vector<FigureBox>& out) {
  if (now_ms >= piece.until_ms) return;
  const bool flesh = piece.model < 0 && piece.piece != kRtcwHatPiece;
  double at[3];
  ge::bsp::to_engine(piece.at, at);
  out.push_back(small_figure(kPieces - piece.number % kMostPieces, at,
                             kPieceM * static_cast<double>(piece.size),
                             flesh ? Matter::flesh : Matter::metal));
}

}  // namespace shooters_edge::client
