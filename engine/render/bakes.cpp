// The renderer's CPU tables begun on threads at start (render/bakes.hpp).
//
// ge:summary start_bakes and wait_bakes: the threads making the render tables, once a process
// ge:keywords render bakes prewarm start_bakes wait_bakes std-thread
// ge:skill render perf
// ge:test tests/render_bakes_test.cpp
#include "render/bakes.hpp"

#include <array>
#include <atomic>
#include <mutex>
#include <thread>

#include "render/blackbody.hpp"
#include "render/clouds.hpp"
#include "render/marks.hpp"
#include "render/moon.hpp"
#include "render/moon_maps.hpp"
#include "render/sky_maps.hpp"
#include "render/stars.hpp"

namespace ge::render {

namespace {

// The bake threads; joined at exit by the holder's destructor, so no static a thread is still
// filling is destroyed under it.
struct BakeThreads {
  std::mutex lock;
  std::array<std::thread, 3> threads;
  void join() {
    for (std::thread& t : threads)
      if (t.joinable()) t.join();
  }
  ~BakeThreads() { join(); }
};

std::atomic<bool> noise_baked{false};
std::atomic<bool> atlas_baked{false};

BakeThreads& bake_threads() {
  static BakeThreads holder;
  return holder;
}

}  // namespace

void start_bakes() {
  BakeThreads& b = bake_threads();
  const std::lock_guard<std::mutex> hold(b.lock);
  static bool started = false;
  if (started) return;
  started = true;
  // A map's load waits for the sky's faces and for nothing else here (the noise and the atlas are
  // filled in once made), so they never stand in line behind the rest.
  b.threads[0] = std::thread([] { prepare_moon_maps(); });
  b.threads[1] = std::thread([] {
    prepare_moon_face();
    (void)galaxy_prepared();
    (void)star_field();
  });
  b.threads[2] = std::thread([] {
    (void)blackbody_rows();
    (void)cloud_noise();
    (void)cloud_detail();
    noise_baked.store(true, std::memory_order_release);
    (void)mark_atlas();
    atlas_baked.store(true, std::memory_order_release);
  });
}

void wait_bakes() {
  BakeThreads& b = bake_threads();
  const std::lock_guard<std::mutex> hold(b.lock);
  b.join();
}

bool cloud_noise_baked() { return noise_baked.load(std::memory_order_acquire); }
bool mark_atlas_baked() { return atlas_baked.load(std::memory_order_acquire); }

}  // namespace ge::render
