// WHICH OF THE AXE'S TWO SWINGS a window shows: Quake's rules draw one at random and say which only
// in the frames they send, so a window ahead of them, and every other game the axe is lent to,
// takes it from the clock.
//
// ge:summary Which of Quake's two axe swings is shown, by the clock it was swung at
// ge:keywords axe swing q1_axe_swing view-model prediction remix one-path
// ge:skill classic shooter
// ge:test tests/shooters_edge_home_borrowed_arms_test.cpp
#pragma once

#include <cstdint>

namespace ge::classic {

// The axe's first swing (frames 1..4) or second (5..8), by its first frame: a fixed hash of the
// clock (s) it was swung at, so every window shows the same one.
constexpr int q1_axe_swing(float clock) {
  const auto whole = static_cast<int32_t>(clock * 931.75f);
  const auto shifted = static_cast<int32_t>(static_cast<uint32_t>(whole) << 11);
  const int32_t sum = static_cast<int32_t>(static_cast<uint32_t>(shifted) +
                                           static_cast<uint32_t>(static_cast<int32_t>(clock) >> 6));
  const int32_t part = sum % 1000;
  const float r = static_cast<float>(part < 0 ? -part : part) / 1000.0f;
  return r < 0.25f || (r >= 0.5f && r < 0.75f) ? 1 : 5;
}

}  // namespace ge::classic
