// A relative mouse's raw counts where the window's own motion carries the OS's pointer
// acceleration. On macOS the window's relative deltas are the pointer's (accelerated: a fast flick
// turns the view further than a slow move over the same distance, whatever `m_accel` says), so
// the counts come instead from the GameController framework's mice (macOS 11+), each mouse's moved
// handler adding to one feed on a private queue. Elsewhere the window's relative deltas are already
// raw and the feed never delivers, so nothing changes.
//
// The pump asks the feed at its start whether this pump's motion is the feed's: only while raw is
// wanted (`set_relative_mouse(on, raw=true)`), the window is relative, and the feed has delivered
// at least once (so a machine where it never does keeps the window's motion and the mouse never
// goes dead). Then the window's motion events are skipped and the pump ends with one motion of the
// counts the feed gathered. Otherwise the feed's counts are drained and dropped each pump.
//
// Internal to engine/platform: window.cpp's pump and devices.cpp's translation use it.
//
// ge:summary A relative mouse's raw counts on macOS (GameController's mice), fed to the pump
// ge:keywords raw-mouse mouse-acceleration gcmouse gamecontroller m_raw relative-mouse raw-counts
// ge:keywords pointer-acceleration macos mouse-feed
// ge:skill input platform
// ge:test tests/platform_raw_mouse_test.cpp
#pragma once

#include <atomic>
#include <mutex>

namespace ge::platform {

// The feed and its gate. `add` is called from any thread; the rest from the pump's.
class RawMouseFeed {
 public:
  // Raw counts, screen axes (x right, y down).
  void add(float dx, float dy) {
    std::lock_guard<std::mutex> lock(mutex_);
    dx_ += dx;
    dy_ += dy;
    delivered_ = true;
  }
  // Raw counts wanted (relative mode with `raw`); the window's being relative is asked per pump.
  void want(bool on) { wanted_.store(on, std::memory_order_relaxed); }
  bool wanted() const { return wanted_.load(std::memory_order_relaxed); }
  bool delivered() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return delivered_;
  }
  // The start of a pump: whether this pump's motion is the feed's.
  bool begin(bool window_relative) {
    active_ = window_relative && wanted() && delivered();
    return active_;
  }
  bool active() const { return active_; }
  // The end of a pump: the counts since the last end, true when this pump's motion is the feed's
  // and they are not both zero. Otherwise they are drained and dropped.
  bool end(float& dx, float& dy) {
    {
      std::lock_guard<std::mutex> lock(mutex_);
      dx = dx_;
      dy = dy_;
      dx_ = dy_ = 0;
    }
    const bool use = active_ && (dx != 0 || dy != 0);
    if (!use) dx = dy = 0;
    return use;
  }

 private:
  mutable std::mutex mutex_;
  float dx_ = 0, dy_ = 0;
  bool delivered_ = false;
  std::atomic<bool> wanted_{false};
  bool active_ = false;
};

// The process's one feed (a game has one window and one pooled mouse).
RawMouseFeed& raw_mouse_feed();
// On Apple: the moved handler put on every mouse that has none yet, so a mouse plugged later is
// fed from the next call (the pump calls it about once a second). Elsewhere it does nothing.
void raw_mouse_attach();

}  // namespace ge::platform
