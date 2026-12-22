// WORK ON THREADS OF ITS OWN, for the parts of a map's read that run beside each other. The
// engine's shared workers (core/parallel.hpp) serve one call at a time, and a call made while
// they are taken runs on its caller alone: a map's textures, its rebaked light and its models are
// read at the same moment, so each part brings its own threads. Starting them costs some tens of
// microseconds, so this is for pieces of a millisecond or more; short rows go to the shared
// workers.
//
// ge:summary Independent pieces of a load on threads of their own, taken in order as each is free
// ge:keywords brush own-threads on_own_threads load parallel side-by-side async pieces pool-busy
// ge:skill brush perf
// ge:test tests/brush_own_threads_test.cpp
#pragma once

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <future>
#include <thread>
#include <vector>

namespace ge::brush {

inline constexpr size_t kMostOwnThreads = 16;

// `one(i)` once for every i below `count`, on this thread and up to kMostOwnThreads - 1 others (no
// more than the machine has, or than `most` when that is not 0). The pieces are taken in order, so
// the longest go first in the list. No two pieces may write the same thing, and `one` must not
// throw. Returns once all are done.
template <class One>
void on_own_threads(size_t count, const One& one, size_t most = 0) {
  std::atomic<size_t> next{0};
  const auto run = [&] {
    for (size_t i = next++; i < count; i = next++) one(i);
  };
  size_t cores = std::clamp<size_t>(std::thread::hardware_concurrency(), 1, kMostOwnThreads);
  if (most > 0) cores = std::min(cores, most);
  std::vector<std::future<void>> others;
  for (size_t t = 1; t < std::min(count, cores); ++t)
    others.push_back(std::async(std::launch::async, run));
  run();
  for (std::future<void>& o : others) o.get();
}

// The threads of a long piece of work done while a game is played: half the machine's, so that the
// frames keep the other half.
inline size_t threads_beside_a_game() {
  return std::max<size_t>(1, std::thread::hardware_concurrency() / 2);
}

}  // namespace ge::brush
