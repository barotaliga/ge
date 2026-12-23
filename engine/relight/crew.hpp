// A CREW FOR SECONDS OF WORK. The process's worker pool (core/parallel.hpp) is one call's at a
// time: a solve that took it would leave every frame and load beside it on one thread, and a solve
// that found it taken would itself run on one. So the solve brings its own threads, one a core, for
// as long as it runs. The parts are small and taken as they come, since one tile may cost a hundred
// times its neighbour; the answer is the same bits for any count, as each part writes its own rows.
// A solve nobody waits for any more is told to stop: no further part is taken, and what is there is
// half done and thrown away by whoever told it.
//
// ge:summary Runs a solve's rows on threads of its own, in small parts taken as they come
// ge:keywords relight crew threads workers parallel solve parts dynamic-schedule stop cancel
// ge:skill perf render
// ge:test tests/relight_field_test.cpp
#pragma once

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <thread>
#include <vector>

namespace ge::relight {

// One a hardware thread.
inline size_t crew_size() { return std::clamp<size_t>(std::thread::hardware_concurrency(), 1, 64); }

// Whether a solve was told to stop (null: it never is). Whoever sets the flag leaves it set.
inline bool told(const std::atomic<bool>* stop) {
  return stop != nullptr && stop->load(std::memory_order_relaxed);
}

// body(from, to) over [0, count) in parts, on `workers` threads, this one among them;
// none is begun once `stop` is set. A body whose rows are dear looks at it too.
template <class Body>
void crew(size_t count, size_t workers, const std::atomic<bool>* stop, const Body& body) {
  const size_t parts = std::min(count, workers * 16);
  std::atomic<size_t> next{0};
  const auto work = [&] {
    for (size_t p = next++; p < parts && !told(stop); p = next++)
      body(count * p / parts, count * (p + 1) / parts);
  };
  std::vector<std::thread> others;
  others.reserve(workers);
  for (size_t w = 1; w < std::min(workers, parts); w++) others.emplace_back(work);
  work();
  for (std::thread& t : others) t.join();
}

}  // namespace ge::relight
