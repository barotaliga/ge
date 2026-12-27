// The process's list of background jobs (busy.hpp): each `Busy` puts itself on it and takes itself
// off, all under one lock.
//
// ge:summary The list of background jobs: its lock, its order, the count read without the lock
// ge:keywords busy background job list lock
// ge:skill perf ui
// ge:test tests/core_busy_test.cpp
#include "core/busy.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <mutex>

namespace ge::core {

namespace {

struct Jobs {
  std::mutex m;
  std::vector<Busy*> all;  // in the order they began
};

// Never destroyed: a job on a thread that outlives main may still take itself off.
Jobs& jobs() {
  static Jobs& kept = *new Jobs;
  return kept;
}

std::atomic<int> g_count{0};

double now_s() {
  return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

double held(double share) { return share < 0 ? -1 : std::min(share, 1.0); }

}  // namespace

Busy::Busy(std::string_view words, double share)
    : row_{std::string(words), held(share)}, began_s_(now_s()) {
  Jobs& j = jobs();
  const std::lock_guard<std::mutex> lock(j.m);
  j.all.push_back(this);
  g_count.fetch_add(1, std::memory_order_relaxed);
}

Busy::~Busy() {
  Jobs& j = jobs();
  const std::lock_guard<std::mutex> lock(j.m);
  std::erase(j.all, this);
  g_count.fetch_sub(1, std::memory_order_relaxed);
}

void Busy::say(std::string_view words) {
  const std::lock_guard<std::mutex> lock(jobs().m);
  row_.words = words;
}

void Busy::share(double done) {
  const std::lock_guard<std::mutex> lock(jobs().m);
  row_.share = held(done);
}

void Busy::rest(bool resting) {
  const std::lock_guard<std::mutex> lock(jobs().m);
  resting_ += resting ? 1 : -1;
}

bool anyone_busy() { return g_count.load(std::memory_order_relaxed) > 0; }

std::vector<BusyRow> busy_rows(double at_least_s) {
  std::vector<BusyRow> out;
  if (!anyone_busy()) return out;
  const double now = now_s();
  Jobs& j = jobs();
  const std::lock_guard<std::mutex> lock(j.m);
  for (const Busy* b : j.all)
    if (b->resting_ == 0 && now - b->began_s_ >= at_least_s) out.push_back(b->row_);
  return out;
}

}  // namespace ge::core
