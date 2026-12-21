// The renderer's CPU tables begun on a thread at start (render/bakes.hpp).
//
// ge:summary start_bakes and wait_bakes: one thread a process making the render tables
// ge:keywords render bakes prewarm start_bakes wait_bakes std-thread
// ge:skill render perf
// ge:test tests/render_bakes_test.cpp
#include "render/bakes.hpp"

#include <atomic>
#include <mutex>
#include <thread>

#include "render/blackbody.hpp"
#include "render/clouds.hpp"
#include "render/marks.hpp"
#include "render/moon_maps.hpp"
#include "render/stars.hpp"

namespace ge::render {

namespace {

// The one bake thread; joined at exit by the holder's destructor, so no static the thread is
// still filling is destroyed under it.
struct BakeThread {
  std::mutex lock;
  std::thread thread;
  ~BakeThread() {
    if (thread.joinable()) thread.join();
  }
};

std::atomic<bool> noise_baked{false};
std::atomic<bool> atlas_baked{false};

BakeThread& bake_thread() {
  static BakeThread holder;
  return holder;
}

}  // namespace

void start_bakes() {
  BakeThread& b = bake_thread();
  const std::lock_guard<std::mutex> hold(b.lock);
  static bool started = false;
  if (started) return;
  started = true;
  b.thread = std::thread([] {
    (void)blackbody_rows();
    (void)cloud_noise();
    (void)cloud_detail();
    noise_baked.store(true, std::memory_order_release);
    (void)mark_atlas();
    atlas_baked.store(true, std::memory_order_release);
    (void)star_texture_bytes();
    prepare_moon_maps();
  });
}

void wait_bakes() {
  BakeThread& b = bake_thread();
  const std::lock_guard<std::mutex> hold(b.lock);
  if (b.thread.joinable()) b.thread.join();
}

bool cloud_noise_baked() { return noise_baked.load(std::memory_order_acquire); }
bool mark_atlas_baked() { return atlas_baked.load(std::memory_order_acquire); }

}  // namespace ge::render
