// The raw mouse feed (engine/platform/raw_mouse.hpp): its gate (wanted, the window relative, a
// first delivery), its drain, and that the counts it hands on are linear: the same distance moved
// in few large steps or many small ones, from several threads, sums to the same motion.
//
// ge:summary Tests for the raw mouse feed: the gate, the drain, linear counts across threads
// ge:keywords test raw-mouse mouse-acceleration gcmouse relative-mouse linear-counts
// ge:skill input platform testing
#include <thread>
#include <vector>

#include "check.hpp"
#include "platform/raw_mouse.hpp"

namespace pl = ge::platform;

TEST(the_feed_stays_out_until_it_has_delivered_once) {
  pl::RawMouseFeed f;
  f.want(true);
  CHECK(!f.begin(true));  // nothing delivered yet: the window's motion stays, never a dead mouse
  float dx = 1, dy = 1;
  CHECK(!f.end(dx, dy));
  CHECK(dx == 0 && dy == 0);
  f.add(3, -2);
  CHECK(f.begin(true));
  CHECK(f.end(dx, dy));
  CHECK(dx == 3 && dy == -2);
}

TEST(the_feed_needs_raw_wanted_and_the_window_relative) {
  pl::RawMouseFeed f;
  f.add(1, 1);
  CHECK(!f.begin(true));  // not wanted (m_raw 0, or not relative mode)
  f.want(true);
  CHECK(!f.begin(false));  // the window not relative (a menu, the focus elsewhere)
  CHECK(f.begin(true));
  f.want(false);
  CHECK(!f.begin(true));
}

TEST(counts_gathered_while_not_in_use_are_dropped) {
  pl::RawMouseFeed f;
  f.want(true);
  f.add(50, 50);
  CHECK(!f.begin(false));
  float dx = 0, dy = 0;
  CHECK(!f.end(dx, dy));  // drained and dropped: the menu's moves never turn the view
  CHECK(f.begin(true));
  f.add(2, 0);
  CHECK(f.end(dx, dy));
  CHECK(dx == 2 && dy == 0);
  CHECK(!f.end(dx, dy));  // drained: a pump with no motion pushes none
}

TEST(the_counts_are_linear_whatever_the_pace_and_the_thread) {
  // One distance moved fast (few large counts) and slow (many small ones): the same motion.
  pl::RawMouseFeed fast, slow;
  fast.want(true);
  slow.want(true);
  for (int i = 0; i < 4; i++) fast.add(64, -16);
  std::vector<std::thread> threads;
  threads.reserve(4);
  for (int t = 0; t < 4; t++) {
    threads.emplace_back([&slow] {
      for (int i = 0; i < 256; i++) slow.add(0.25f, -0.0625f);
    });
  }
  for (std::thread& t : threads) t.join();
  float fx = 0, fy = 0, sx = 0, sy = 0;
  CHECK(fast.begin(true) && slow.begin(true));
  CHECK(fast.end(fx, fy) && slow.end(sx, sy));
  CHECK(fx == 256 && fy == -64);
  CHECK(sx == fx && sy == fy);
}
