// The allocation counts and the resident set (memory.hpp). The hook that feeds the counts is
// alloc_hook.cpp.
//
// ge:summary Allocation counters the hook feeds, and the peak resident set per platform
// ge:keywords prof memory allocations counters rss peak-rss getrusage
// ge:skill perf
// ge:test tests/prof_zones_test.cpp
#include "prof/memory.hpp"

#include <atomic>

#if defined(_WIN32)
#define NOMINMAX
#include <windows.h>
// windows.h first: psapi.h needs its types.
#include <psapi.h>
#else
#include <sys/resource.h>
#endif

namespace ge::prof {

namespace {

// The counts kept in shards, a thread to a shard and each shard on its own cache line: threads
// that allocate at once (a load's pipeline compiles on every core) would otherwise fight over one
// line on every allocation. `allocations` sums the shards.
constexpr int kShards = 16;
struct alignas(64) Shard {
  std::atomic<int64_t> count{0};
  std::atomic<int64_t> bytes{0};
  std::atomic<int64_t> frees{0};
  // The rest of the line, spelled out (a compiler warns when the alignment pads in silence).
  char pad[64 - 3 * sizeof(std::atomic<int64_t>)] = {};
};
static_assert(sizeof(Shard) == 64);
Shard g_shards[kShards];
std::atomic<int> g_next_shard{0};
thread_local int t_shard = -1;

Shard& shard() {
  if (t_shard < 0) t_shard = g_next_shard.fetch_add(1, std::memory_order_relaxed) % kShards;
  return g_shards[t_shard];
}

}  // namespace

namespace detail {

std::atomic<bool> g_counting{false};

void note_alloc(uint64_t bytes) {
  Shard& s = shard();
  s.count.fetch_add(1, std::memory_order_relaxed);
  s.bytes.fetch_add(static_cast<int64_t>(bytes), std::memory_order_relaxed);
}

void note_free() { shard().frees.fetch_add(1, std::memory_order_relaxed); }

}  // namespace detail

Allocations allocations() {
  Allocations a;
  a.counting = detail::g_counting.load(std::memory_order_relaxed);
  for (const Shard& s : g_shards) {
    a.count += s.count.load(std::memory_order_relaxed);
    a.bytes += s.bytes.load(std::memory_order_relaxed);
    a.frees += s.frees.load(std::memory_order_relaxed);
  }
  return a;
}

int64_t peak_rss_bytes() {
#if defined(_WIN32)
  PROCESS_MEMORY_COUNTERS pmc{};
  if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof pmc) == 0) return 0;
  return static_cast<int64_t>(pmc.PeakWorkingSetSize);
#else
  rusage u{};
  if (getrusage(RUSAGE_SELF, &u) != 0) return 0;
#if defined(__APPLE__)
  return static_cast<int64_t>(u.ru_maxrss);  // bytes on macOS
#else
  return static_cast<int64_t>(u.ru_maxrss) * 1024;  // kilobytes elsewhere
#endif
#endif
}

}  // namespace ge::prof
