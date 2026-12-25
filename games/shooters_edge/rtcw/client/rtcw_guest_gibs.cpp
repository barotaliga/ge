// A guest monster in pieces (rtcw_guest_gibs.hpp).
//
// ge:summary Quake's and Quake II's shared gib rules asked for a guest monster's pieces
// ge:keywords rtcw classic-remix cr_monsters guest gibs q1_gibs q2_gibs
// ge:skill classic shooter
// ge:test tests/rtcw_guest_scene_test.cpp
#include "shooters_edge/rtcw/client/rtcw_guest_gibs.hpp"

#include <algorithm>

#include "shooters_edge/q1/defs/q1_built.hpp"
#include "shooters_edge/q2/defs/q2_built.hpp"
#include "shooters_edge/rtcw/defs/rtcw_worn_casts.hpp"

#if SE_BUILT_Q1
#include "shooters_edge/q1/defs/q1_monster_deaths.hpp"
#endif
#if SE_BUILT_Q2
#include "shooters_edge/q2/defs/q2_gib_rules.hpp"
#endif

namespace shooters_edge::client {

namespace gc = ge::classic;
using ge::shooter::Vec3f;

namespace {

constexpr float kFeet = -24;  // of the character's box

#if SE_BUILT_Q1
void quakes(const gc::RtcwGuest& row, Vec3f middle, float health, ge::core::Rng& dice,
            std::vector<RtcwGuestGib>& out) {
  const auto roll = [&dice] { return static_cast<float>(ge::core::next(dice)); };
  const int32_t head = static_cast<int32_t>(row.pieces.size()) - 1;
  const float told = std::max(health, gc::q1_gibs::kLeastHealth);
  for (int32_t n = 0; n <= head; ++n) {
    RtcwGuestGib& g = out.emplace_back();
    g.piece = n;
    g.at = middle - Vec3f{0, 0, n == head ? gc::q1_gibs::kHeadDrop : 0};
    g.way = gc::q1_gibs::speed_of(told, roll);
    g.spin = n == head ? gc::q1_gibs::head_spin(roll) : gc::q1_gibs::spin_of(roll);
    g.lasts_s = 10 + 10 * roll();
  }
}
#endif

#if SE_BUILT_Q2
void quake2s(const gc::RtcwGuest& row, Vec3f middle, int32_t blow, ge::core::Rng& dice,
             std::vector<RtcwGuestGib>& out) {
  constexpr float kHalf = 16, kTop = 32;
  gc::q2_gibs::Body b;
  b.lo = middle + Vec3f{-kHalf, -kHalf, row.floor};
  b.hi = middle + Vec3f{kHalf, kHalf, kTop};
  b.damage = blow;
  gc::q2_gibs::apart(
      gc::q2_gibs::set_of(row.name), b,
      [&dice](float lo, float hi) { return static_cast<float>(ge::core::range(dice, lo, hi)); },
      [&](gc::q2_gibs::Piece piece, const gc::q2_gibs::Line&, const gc::q2_gibs::Thrown& t) {
        const auto at = std::ranges::find(row.pieces, gc::q2_gibs::kPieceModels[piece]);
        if (at == row.pieces.end()) return;
        out.push_back({.piece = static_cast<int32_t>(at - row.pieces.begin()),
                       .at = t.origin,
                       .way = t.velocity,
                       .spin = t.spin,
                       .lasts_s = t.lasts});
      });
}
#endif

}  // namespace

std::vector<RtcwGuestGib> rtcw_guest_gibs(int32_t guest, [[maybe_unused]] Vec3f origin,
                                          [[maybe_unused]] int32_t hard,
                                          [[maybe_unused]] ge::core::Rng& dice) {
  std::vector<RtcwGuestGib> out;
  const gc::RtcwGuest& row = gc::rtcw_guest(guest);
  if (row.pieces.empty()) return out;
  [[maybe_unused]] const Vec3f middle = origin + Vec3f{0, 0, kFeet - row.floor};
#if SE_BUILT_Q1
  if (row.game == "q1") quakes(row, middle, static_cast<float>(-hard), dice, out);
#endif
#if SE_BUILT_Q2
  if (row.game == "q2") quake2s(row, middle, hard, dice, out);
#endif
  return out;
}

}  // namespace shooters_edge::client
