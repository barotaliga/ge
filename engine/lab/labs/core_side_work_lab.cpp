// LAB `side-work`: what seconds of work cost a game that runs meanwhile (core/side_work.hpp). A
// game is stood in for by a frame sixty times a second: some work on its own thread, then some on
// the shared pool, as a renderer's frame has. Beside it a job of small pieces runs in one of four
// ways: every thread or half of them, at the usual priority or at a lower one. For each, how long
// the frames took and how much of the job got done. All times are MEASURED (never in the digest);
// the job's output is hashed and must not depend on the way. Run it on the release preset.
//
// ge:summary Lab: a game's frame times beside long work, by thread count and priority (measured)
// ge:keywords lab bench side-work long work beside-a-game frame-time priority threads late-frames
// ge:skill perf labs
// ge:test tests/core_side_work_test.cpp
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>

#include "core/num_text.hpp"
#include "core/parallel.hpp"
#include "core/side_work.hpp"
#include "lab/lab.hpp"

namespace {

using Clock = std::chrono::steady_clock;
using ge::lab::Det;

double ms_since(Clock::time_point t0) {
  return std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
}

// A run of `rounds` integer steps nothing can fold away.
uint64_t grind(uint64_t seed, uint64_t rounds) {
  uint64_t h = seed + 0x9e3779b97f4a7c15ull;
  for (uint64_t i = 0; i < rounds; i++) h = (h ^ (h >> 29)) * 0xbf58476d1ce4e5b9ull + i;
  return h;
}

// The same over a table of 8 MB a thread, so the job and the frame meet at the memory as well.
uint64_t wade(uint64_t seed, uint64_t rounds) {
  thread_local std::vector<uint64_t> table(size_t{1} << 20, 1);
  uint64_t h = seed;
  for (uint64_t i = 0; i < rounds; i++) {
    uint64_t& cell = table[(h >> 40) & (table.size() - 1)];
    h = (h ^ (h >> 29)) * 0xbf58476d1ce4e5b9ull + cell;
    cell = h;
  }
  return h;
}

using Work = uint64_t (*)(uint64_t, uint64_t);

uint64_t rounds_a_ms(Work work) {
  constexpr uint64_t kTry = 2000000;
  double best = 1e9;
  for (int k = 0; k < 5; k++) {
    const auto t0 = Clock::now();
    if (work(uint64_t(k), kTry) == 0) return 1;
    best = std::min(best, ms_since(t0));
  }
  return static_cast<uint64_t>(static_cast<double>(kTry) / best);
}

struct Way {
  const char* name;
  bool work, half, gives_way;
};
constexpr Way kWays[] = {{"alone", false, false, false},
                         {"all-threads", true, false, false},
                         {"half", true, true, false},
                         {"all-giving-way", true, false, true},
                         {"half-giving-way", true, true, true}};

void run(ge::lab::Lab& lab) {
  const int frames = std::max(1, static_cast<int>(lab.arg_num("frames")));
  const double serial_ms = lab.arg_num("serial"), pool_ms = lab.arg_num("pool");
  const Work work = lab.arg_bool("memory") ? wade : grind;
  const uint64_t a_ms = rounds_a_ms(work);
  const auto scaled = [&](double ms) { return static_cast<uint64_t>(ms * double(a_ms)); };
  const size_t all = ge::core::side_threads({});
  constexpr size_t kPieces = 4096;
  constexpr double kFrameMs = 1000.0 / 60;

  ge::lab::LabTable table{
      "a frame's work, ms", {"beside it", "threads", "median", "95th", "99th", "late", "job"}, {}};
  double job_alone = 0;
  for (const Way& way : kWays) {
    ge::core::SideJob job;
    std::atomic<uint64_t> sum{0};
    std::atomic<uint64_t> pieces{0};
    // The library lowers a crew's priority exactly when the work is beside a game, so the number of
    // threads is set apart from it to try the four pairs.
    const size_t threads = way.half ? std::max<size_t>(all / 2, 1) : all;
    std::thread worker;
    if (way.work) {
      worker = std::thread([&] {
        while (ge::core::run_pieces(kPieces, {way.gives_way, threads}, job.leg(), [&](size_t i) {
                 sum += work(i, a_ms);
                 pieces++;
               }) == ge::core::Ended::done) {
        }
      });
    }
    std::vector<double> took;
    const auto start = Clock::now();
    auto next = start;
    for (int f = 0; f < frames; f++) {
      const auto t0 = Clock::now();
      uint64_t h = work(1, scaled(serial_ms));
      ge::core::parallel_bands(64, ge::core::default_workers(), [&](size_t lo, size_t hi) {
        for (size_t i = lo; i < hi; i++) sum += work(h + i, scaled(pool_ms / 64)) & 1;
      });
      took.push_back(ms_since(t0));
      next += std::chrono::microseconds(static_cast<int64_t>(kFrameMs * 1000));
      std::this_thread::sleep_until(next);
    }
    const double seconds = ms_since(start) / 1000;
    const double done = static_cast<double>(pieces.load()) / seconds / 1000;  // cores' worth
    job.give_up();
    const auto t1 = Clock::now();
    if (worker.joinable()) worker.join();
    const double stop_ms = ms_since(t1);

    std::sort(took.begin(), took.end());
    const auto at = [&](double q) { return took[static_cast<size_t>(q * double(frames - 1))]; };
    const auto late =
        std::count_if(took.begin(), took.end(), [](double t) { return t > kFrameMs; });
    if (way.work && job_alone == 0) job_alone = done;
    const std::string name = way.name;
    lab.metric(name + ".median", at(0.5), "ms", Det::measured);
    lab.metric(name + ".p99", at(0.99), "ms", Det::measured);
    lab.metric(name + ".late", 100.0 * double(late) / frames, "%", Det::measured);
    lab.metric(name + ".job", done, "cores", Det::measured);
    if (way.work) lab.metric(name + ".stop", stop_ms, "ms", Det::measured);
    const auto num = [](double v) { return ge::core::num::to_fixed(v, 1); };
    table.rows.push_back({name, way.work ? std::to_string(threads) : "-", num(at(0.5)),
                          num(at(0.95)), num(at(0.99)), num(100.0 * double(late) / frames) + "%",
                          way.work ? num(done) + " cores" : "-"});
  }
  lab.table(std::move(table), Det::measured);

  // The bytes: the same job whatever the way.
  uint64_t first = 0;
  for (const Way& way : kWays) {
    std::vector<uint64_t> out(256);
    ge::core::run_pieces(out.size(), {way.gives_way, way.half ? size_t{2} : size_t{0}}, {},
                         [&](size_t i) { out[i] = grind(i, 1000); });
    uint64_t h = 0;
    for (const uint64_t v : out) h = grind(h ^ v, 1);
    if (first == 0) first = h;
    if (h != first) {
      lab.fail(std::string("the job's output differs when it runs ") + way.name,
               "next: a piece must write only what is its own; see engine/core/side_work.hpp");
    }
  }
  lab.metric("output", static_cast<double>(first >> 32), "hash");
}

const ge::lab::LabSpec kSpec{
    "side-work",
    ge::lab::LabKind::bench,
    "engine",
    "engine/core/side_work.hpp",
    "perf",
    "What do seconds of work beside a game cost its frames, by how many threads and what priority?",
    {{"frames", "600", "frames a way, sixty a second"},
     {"serial", "3", "ms of a frame's work on its own thread"},
     {"pool", "12", "ms of a frame's work on the shared pool, of one core"},
     {"memory", "false", "the work reads and writes 8 MB a thread, not only registers", true}},
    "--frames=3",
    run,
};
GE_LAB(kSpec);

}  // namespace
