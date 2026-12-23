// A STAGE'S ITEMS MADE SEVERAL AT ONCE, on threads of their own and never the bakes' pool: a game
// goes on drawing while its packs are enhanced, and its own bakes need the pool. One core is left
// to the game.
//
// ge:summary Runs a stage's items over every core but one, stopping at the first that fails
// ge:keywords workers threads parallel items stage over_workers cores
// ge:skill classicenhance
// ge:test tests/shooters_edge_classicenhance_texture_set_test.cpp
#pragma once

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <functional>
#include <thread>
#include <vector>

namespace ge::classicenhance {

inline size_t item_workers() {
  return std::max<size_t>(std::thread::hardware_concurrency(), 2) - 1;
}

// `make(i)` for each i under `count`, on `workers` threads (the caller's among them), taken in
// order; once one is false no further one is begun, and the result is false.
inline bool over_workers(size_t count, size_t workers, const std::function<bool(size_t)>& make) {
  std::atomic<size_t> next{0};
  std::atomic<bool> stopped{false};
  const auto work = [&] {
    while (!stopped.load()) {
      const size_t i = next.fetch_add(1);
      if (i >= count) return;
      if (!make(i)) stopped.store(true);
    }
  };
  std::vector<std::thread> others;
  for (size_t k = 1; k < std::min(workers, count); k++) others.emplace_back(work);
  work();
  for (std::thread& t : others) t.join();
  return !stopped.load();
}

}  // namespace ge::classicenhance
