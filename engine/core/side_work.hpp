// WORK THAT TAKES SECONDS, WHILE SOMEONE PLAYS. Building a bot map or a map's light keeps every
// core busy for ten seconds or more. `parallel_bands` (parallel.hpp) is the wrong tool for that:
// its pool serves one call at a time and a frame needs it. This header is the other tool: threads
// that live for one call, a rule for how many, and a handle to show how far the work is and to give
// it up.
//
//   core::SideJob job;                       // the menu keeps it: job.share(), job.give_up()
//   ... on a thread of the job's own ...
//   const core::Leg all = job.leg();
//   if (run_pieces(areas, {.beside_a_game = true}, all.part(0, 0.7), [&](size_t i) { ... })
//       == core::Ended::given_up) return {};
//   for (size_t i = 0; i < links; i++) {     // a loop on one thread
//     if (i % 32 == 0 && !all.part(0.7, 1).go_on(double(i) / links)) return {};
//
// THE PIECES are indices, begun in order, each once, on any thread. The outcome is the same bytes
// for any number of threads when each piece writes only what is its own and the caller joins the
// results afterwards, in order. Put the longest first. A piece should last a millisecond: starting
// the threads costs about a tenth of one.
//
// BESIDE A GAME (`beside_a_game`) the pieces run on every thread the machine has, each at the
// lowest priority, and the caller only waits: a frame that wants a core gets it at once. Measured
// (`labs side-work`, 4 cores, a frame's work beside a job): the lowest priority on all threads
// keeps the frames at least as smooth as half the threads at the usual one, and gets half as much
// again done. Where the system refuses the priority, half the threads work. A piece must hold no
// lock the game takes: a thread that gives way may be kept waiting while it holds it. Without it
// someone is waiting for the work: every thread, the caller's too, at the usual priority.
//
// THE SHARE never goes back and reads 1 only when the root leg says so. A leg is a stretch of the
// whole, and a leg's part a stretch of that, so a stage need not know what surrounds it.
//
// ONLY THE CALLER'S THREAD SAYS HOW FAR IT IS (`go_on`), so the shares come in order. A long piece
// looks at `given_up()`, which is one relaxed read from any thread. Once a job is given up it stays
// so, and `run_pieces` says it even when the last piece had just ended: who gave up gets no result.
//
// A CALL FROM INSIDE A PIECE runs its pieces there, one after another: the threads never multiply.
// A piece that throws stops the others from starting, and the caller gets the exception once all
// have ended. A thread that will not start is done without.
//
// ge:summary Seconds of work beside a game: pieces on their own threads, the share done, giving up
// ge:keywords long work background job progress share cancel give-up threads priority
// ge:keywords beside-a-game
// ge:keywords side_work side_job leg run_pieces side_threads give_way go_on given_up part pieces
// ge:skill perf determinism
// ge:test tests/core_side_work_test.cpp
#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace ge::core {

class SideJob;

// A stretch of a job, handed down by value. The default one belongs to no job: never given up.
class Leg {
 public:
  Leg() = default;
  // A stage of this leg: `part(0.7, 1)` is its last three tenths.
  Leg part(double begins, double ends) const;
  // This stretch is `done` of the way, 0 to 1. False: given up, return without a result.
  bool go_on(double done) const;
  bool given_up() const;

 private:
  friend class SideJob;
  SideJob* job_ = nullptr;
  double at_ = 0;
  double span_ = 1;
};

// One piece of long work, owned by whoever watches it and kept until the work has returned.
class SideJob {
 public:
  SideJob() = default;
  SideJob(const SideJob&) = delete;
  SideJob& operator=(const SideJob&) = delete;
  void give_up() { given_up_.store(true, std::memory_order_relaxed); }
  bool given_up() const { return given_up_.load(std::memory_order_relaxed); }
  double share() const { return share_.load(std::memory_order_relaxed); }
  Leg leg();

 private:
  friend class Leg;
  std::atomic<bool> given_up_{false};
  std::atomic<double> share_{0};
};

struct SideThreads {
  bool beside_a_game = false;
  size_t most = 0;  // at most this many; 0: as many as the rule gives (tests and labs set it)
};

// How many threads work at once: the machine's, 1 to 16.
size_t side_threads(const SideThreads& how);

// The calling thread runs only when nothing else wants its core, from here on: for a job's own
// thread when a game runs beside it (the crew's do it themselves). False: refused, as it was.
bool give_way();

enum class Ended : uint8_t { done, given_up };

namespace detail {
Ended run_side(size_t pieces, const SideThreads& how, const Leg& leg,
               void (*piece)(void* body, size_t index), void* body);
}  // namespace detail

// body(i) once for every i below `pieces`; returns when none runs any more.
template <class Body>
Ended run_pieces(size_t pieces, const SideThreads& how, const Leg& leg, Body&& body) {
  using B = std::remove_reference_t<Body>;
  return detail::run_side(
      pieces, how, leg, [](void* b, size_t i) { (*static_cast<B*>(b))(i); },
      const_cast<void*>(static_cast<const void*>(&body)));
}

}  // namespace ge::core
