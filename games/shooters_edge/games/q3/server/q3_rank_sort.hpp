// THE ORDER QUAKE III ARENA'S RANKS COME OUT IN. The rules order the players with a
// comparison that is not an order (a player the scoreboard never shows is "after" anyone,
// whichever side he is asked on) and that calls most players equal, so who comes first among
// equals is decided by the sort's own steps. Clients are told that order (the scoreboard, the
// two scores every screen shows, who leaves a tournament), so the steps are part of the rules:
//
// - **Fewer than 7**: each one in turn is walked toward the front past everyone the comparison
//   puts after him.
// - **7 or more**: a pivot goes to the front (the middle one; above 7 the median of the first,
//   the middle and the last; above 40 the median of three such medians, taken an eighth of the
//   count apart). One pass walks inward from both ends, swapping what is on the wrong side and
//   parking what equals the pivot at the ends it started from; a pass that swapped nothing ends
//   with the walk above over everything. The parked ones are then swapped into the middle, and
//   the part before them and the part after are ordered the same way, the first part first.
//
// The scheme for 7 or more is J. L. Bentley and M. D. McIlroy's ("Engineering a Sort
// Function", 1993), with the choices 4.4BSD's C library made for it:
//
//   Copyright (c) 1992, 1993 The Regents of the University of California. All rights reserved.
//
//   Redistribution and use in source and binary forms, with or without modification, are
//   permitted provided that the following conditions are met:
//   1. Redistributions of source code must retain the above copyright notice, this list of
//      conditions and the following disclaimer.
//   2. Redistributions in binary form must reproduce the above copyright notice, this list of
//      conditions and the following disclaimer in the documentation and/or other materials
//      provided with the distribution.
//   3. Neither the name of the University nor the names of its contributors may be used to
//      endorse or promote products derived from this software without specific prior written
//      permission.
//
//   THIS SOFTWARE IS PROVIDED BY THE REGENTS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR
//   IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
//   MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE
//   REGENTS OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY,
//   OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
//   SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON
//   ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
//   NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
//   ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
//
// ge:summary Quake III Arena's rank order: the sort whose steps decide who leads among equals
// ge:keywords q3 q3-rank-sort sorted-clients ranks ties insertion pivot median partition
// ge:keywords three-way scoreboard-order
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_game_test.cpp
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>

namespace shooters_edge::server {

// Orders `v` in place by `order(a, b)`: negative when `a` comes first, positive when `b` does,
// 0 when it does not say.
template <class Order>
void q3_rank_sort(std::span<int32_t> v, Order order) {
  constexpr size_t kWalkBelow = 7, kMediansAbove = 40;
  const size_t n = v.size();
  const auto walk_all = [&] {
    for (size_t placed = 1; placed < n; ++placed)
      for (size_t i = placed; i > 0 && order(v[i - 1], v[i]) > 0; --i) std::swap(v[i], v[i - 1]);
  };
  if (n < kWalkBelow) return walk_all();

  const auto median = [&](size_t a, size_t b, size_t c) {
    if (order(v[a], v[b]) < 0) return order(v[b], v[c]) < 0 ? b : order(v[a], v[c]) < 0 ? c : a;
    return order(v[b], v[c]) > 0 ? b : order(v[a], v[c]) < 0 ? a : c;
  };
  size_t pivot = n / 2;
  if (n > kWalkBelow) {
    size_t first = 0, last = n - 1;
    if (n > kMediansAbove) {
      const size_t apart = n / 8;
      first = median(first, first + apart, first + 2 * apart);
      pivot = median(pivot - apart, pivot, pivot + apart);
      last = median(last - 2 * apart, last - apart, last);
    }
    pivot = median(first, pivot, last);
  }
  std::swap(v[0], v[pivot]);

  // [1, same_low) and (same_high, n) hold what equals the pivot; `up` and `down` close in.
  size_t same_low = 1, up = 1, down = n - 1, same_high = n - 1;
  bool swapped = false;
  for (;;) {
    for (int side; up <= down && (side = order(v[up], v[0])) <= 0; ++up)
      if (side == 0) {
        swapped = true;
        std::swap(v[same_low++], v[up]);
      }
    for (int side; up <= down && (side = order(v[down], v[0])) >= 0; --down)
      if (side == 0) {
        swapped = true;
        std::swap(v[down], v[same_high--]);
      }
    if (up > down) break;
    std::swap(v[up++], v[down--]);
    swapped = true;
  }
  if (!swapped) return walk_all();

  // The equals from both ends into the middle.
  const size_t before = up - same_low, after = same_high - down;
  const size_t from_front = std::min(same_low, before);
  std::swap_ranges(v.begin(), v.begin() + from_front, v.begin() + (up - from_front));
  const size_t from_back = std::min(after, n - same_high - 1);
  std::swap_ranges(v.begin() + up, v.begin() + (up + from_back), v.end() - from_back);
  if (before > 1) q3_rank_sort(v.first(before), order);
  if (after > 1) q3_rank_sort(v.last(after), order);
}

}  // namespace shooters_edge::server
