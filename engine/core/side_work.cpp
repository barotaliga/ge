// The side work's crew: threads started for one call, a counter they take pieces off, and a caller
// that wakes now and then to say how far they are.
//
// ge:summary The side work's definitions: the crew, the lowered priority, the share
// ge:keywords side work crew threads priority nice qos wait share
// ge:skill perf determinism
// ge:test tests/core_side_work_test.cpp
#include "core/side_work.hpp"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <exception>
#include <mutex>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

#include "core/thread_name.hpp"

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(__APPLE__)
#include <pthread.h>
#include <pthread/qos.h>
#elif !defined(__EMSCRIPTEN__)
#include <sched.h>
#include <sys/resource.h>
#endif

namespace ge::core {

namespace {

constexpr size_t kMostThreads = 16;
// How often a waiting caller says how far the crew is.
constexpr auto kLook = std::chrono::milliseconds(25);

thread_local bool t_in_a_piece = false;

struct Crew {
  Crew(size_t n, const Leg& l, void (*p)(void*, size_t), void* b)
      : pieces(n), leg(l), piece(p), body(b) {}

  size_t pieces;
  Leg leg;
  void (*piece)(void*, size_t);
  void* body;

  std::atomic<size_t> next{0};
  std::atomic<size_t> ended{0};
  std::atomic<bool> halt{false};
  std::mutex m;
  std::condition_variable empty;
  size_t working = 0;         // threads, under m
  std::exception_ptr thrown;  // the first, under m

  double share() const {
    return static_cast<double>(ended.load(std::memory_order_relaxed)) / static_cast<double>(pieces);
  }

  // Takes pieces until none is left; `own` is the caller's thread, which also says how far it is.
  void work(bool own) {
    const bool outer = t_in_a_piece;
    t_in_a_piece = true;
    while (!halt.load(std::memory_order_relaxed) && !leg.given_up()) {
      const size_t i = next.fetch_add(1);
      if (i >= pieces) break;
      try {
        piece(body, i);
      } catch (...) {
        const std::lock_guard<std::mutex> lock(m);
        if (!thrown) thrown = std::current_exception();
        halt = true;
      }
      ended++;
      if (own) leg.go_on(share());
    }
    t_in_a_piece = outer;
  }
};

}  // namespace

bool give_way() {
#if defined(_WIN32)
  return SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST) != 0;
#elif defined(__APPLE__)
  return pthread_set_qos_class_self_np(QOS_CLASS_UTILITY, 0) == 0;
#elif defined(__EMSCRIPTEN__)
  return false;  // a browser's worker has no priority to give up, and no call to ask with
#else
  sched_param none{};
  constexpr int kNicest = 19;
  return sched_setscheduler(0, SCHED_IDLE, &none) == 0 ||  // 0: this thread
         setpriority(PRIO_PROCESS, static_cast<id_t>(this_thread_os_id()), kNicest) == 0;
#endif
}

Leg SideJob::leg() {
  Leg all;
  all.job_ = this;
  return all;
}

Leg Leg::part(double begins, double ends) const {
  Leg out = *this;
  out.at_ = at_ + span_ * begins;
  out.span_ = span_ * (ends - begins);
  return out;
}

bool Leg::given_up() const { return job_ != nullptr && job_->given_up(); }

bool Leg::go_on(double done) const {
  if (job_ == nullptr) return true;
  const double now = std::min(at_ + span_ * std::clamp(done, 0.0, 1.0), 1.0);
  double before = job_->share_.load(std::memory_order_relaxed);
  while (now > before && !job_->share_.compare_exchange_weak(before, now)) {
  }
  return !job_->given_up();
}

size_t side_threads(const SideThreads& how) {
  const size_t machine = std::max<size_t>(std::thread::hardware_concurrency(), 1);
  return std::clamp<size_t>(how.most ? how.most : machine, 1, kMostThreads);
}

Ended detail::run_side(size_t pieces, const SideThreads& how, const Leg& leg,
                       void (*piece)(void*, size_t), void* body) {
  if (pieces > 0) {
    Crew crew(pieces, leg, piece, body);
    // Beside a game the crew does it all, at its own priority; else the caller is one of them.
    const bool own = !how.beside_a_game;
    size_t helpers = std::min(side_threads(how), pieces) - (own ? 1 : 0);
    if (t_in_a_piece) helpers = 0;
    std::vector<std::thread> threads;
    threads.reserve(helpers);
    for (size_t t = 0; t < helpers; t++) {
      {
        const std::lock_guard<std::mutex> lock(crew.m);
        crew.working++;
      }
      try {
        threads.emplace_back([&crew, t, own, helpers] {
          name_this_thread("side " + std::to_string(t));
          // Refused the priority, only every other one works.
          if (own || give_way() || t < (helpers + 1) / 2) crew.work(false);
          const std::lock_guard<std::mutex> lock(crew.m);
          if (--crew.working == 0) crew.empty.notify_one();
        });
      } catch (const std::system_error&) {
        const std::lock_guard<std::mutex> lock(crew.m);
        crew.working--;
        break;  // with those there are
      }
    }
    if (own || threads.empty()) crew.work(true);
    {
      std::unique_lock<std::mutex> lock(crew.m);
      while (!crew.empty.wait_for(lock, kLook, [&] { return crew.working == 0; }))
        leg.go_on(crew.share());
    }
    for (std::thread& t : threads) t.join();
    if (crew.thrown) std::rethrow_exception(crew.thrown);
  }
  if (leg.given_up()) return Ended::given_up;
  leg.go_on(1);
  return Ended::done;
}

}  // namespace ge::core
