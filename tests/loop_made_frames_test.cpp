// When made frames pay (engine/loop/made_frames.hpp), over a small model of a display and a GPU:
// alone, a frame is shown on the next refresh after it is drawn; with made frames, a drawn frame
// takes the scene and the maker, and no less than two refreshes.
//
// ge:summary Tests when frame generation pays: light games left alone, heavy ones helped
// ge:keywords test frame-generation made-frames vid_framegen shown-rate refresh hysteresis
// ge:skill render testing
#include "loop/made_frames.hpp"

#include <algorithm>
#include <string>

#include "check.hpp"

using namespace ge::loop;

namespace {

struct Model {
  double scene_s, maker_ms, hz;
  bool made = false;
  int alone_run = 0;  // drawn frames since the last made one
  int changes = 0;
  double shown = 0, seconds = 0;

  double interval() const {
    if (made)
      return hz > 0 ? std::max(scene_s + maker_ms / 1000, 2 / hz) : scene_s + maker_ms / 1000;
    // The queue filling after a change: the first frames alone run a third slower.
    const double s = alone_run < 15 ? scene_s * 1.33 : scene_s;
    return hz > 0 ? std::max(s, 1 / hz) : s;
  }
  void run(MadeFrames& m, double for_s) {
    shown = seconds = 0;
    changes = 0;
    while (seconds < for_s) {
      const double dt = interval();
      seconds += dt;
      shown += made ? 2 : 1;
      alone_run = made ? 0 : alone_run + 1;
      const bool next = m.next({dt, made, made ? maker_ms : 0, hz});
      changes += next != made;
      made = next;
    }
  }
  double rate() const { return shown / seconds; }
};

}  // namespace

TEST(the_display_bounds_what_a_made_frame_gives) {
  CHECK(shown_with_made(0.010, 1.3, 120) == 120);
  CHECK(!made_frames_pay(0.010, 1.3, 120));   // 100 alone, 120 at most: a fifth
  CHECK(made_frames_pay(0.0125, 1.3, 120));   // 80 alone
  CHECK(!made_frames_pay(0.0083, 1.3, 120));  // at the refresh already
  CHECK(!made_frames_pay(0.010, 10, 0));      // the maker as dear as the scene
  CHECK(made_frames_pay(0.033, 5, 0));        // no refresh to wait for: by the cost alone
  CHECK(!made_frames_pay(0, 5, 120));         // nothing learnt yet
}

TEST(a_game_near_the_refresh_is_left_alone) {
  MadeFrames m;
  Model game{0.010, 1.3, 120};  // 100 a second alone, slower for a moment after a change
  game.run(m, 120);
  CHECK(game.changes == 0);
  CHECK(!m.making());
  CHECK(m.alone_s() > 0.0099 && m.alone_s() < 0.0101);
}

TEST(a_heavy_game_gets_made_frames_and_keeps_them) {
  MadeFrames m;
  Model game{0.020, 1.3, 120};
  game.run(m, 8);
  CHECK(m.making());
  game.run(m, 300);
  CHECK(game.changes == 0);  // the GPU holds it back: the rate alone needs no look
  CHECK(game.rate() > 90);
  CHECK(m.alone_s() > 0.0199 && m.alone_s() < 0.0201);
}

TEST(a_scene_that_grows_light_goes_back_to_drawing_alone) {
  MadeFrames m;
  Model game{0.014, 1.3, 120};
  game.run(m, 10);
  CHECK(m.making());
  game.scene_s = 0.0085;  // the player looks at a wall: the display holds the pairs back now
  game.run(m, 60);
  CHECK(!m.making());
  CHECK(game.changes == 1);
  game.scene_s = 0.020;
  game.run(m, 10);
  CHECK(m.making());
}

TEST(a_steady_scene_at_the_refresh_is_looked_at_less_and_less) {
  MadeFrames m;
  Model game{0.014, 1.3, 120};
  game.run(m, 600);
  CHECK(m.making());
  CHECK(game.changes <= 1 + 2 * 7);
  CHECK(game.rate() > 118);
}

TEST(a_maker_dearer_than_it_said_is_dropped_and_tried_less_often) {
  MadeFrames m;
  bool made = false;
  double seconds = 0;
  int starts = 0;
  // Every pair takes twice the scene, and the maker's time is never known.
  while (seconds < 300) {
    const double dt = made ? 0.040 : 0.020;
    seconds += dt;
    const bool next = m.next({dt, made, 0, 120});
    starts += next && !made;
    made = next;
  }
  CHECK(starts >= 2 && starts <= 6);
}

// As measured on a Mac at 120 Hz: a map that draws at the refresh ran at 88 for a few seconds as
// the view began to turn.
TEST(a_slow_moment_does_not_start_it) {
  MadeFrames m;
  Model game{0.00833, 1.3, 120};
  for (int i = 0; i < 20; ++i) {
    game.scene_s = 0.0113;
    game.run(m, 4.5);
    CHECK(!m.making() && game.changes == 0);
    game.scene_s = 0.00833;
    game.run(m, 6);
    CHECK(!m.making() && game.changes == 0);
  }
}

TEST(a_load_starts_the_count_again) {
  MadeFrames m;
  Model game{0.0113, 1.3, 120};
  for (int i = 0; i < 10; ++i) {
    game.run(m, 4.5);  // the slow moments after a load
    CHECK(!m.making());
    m.next({3.0, false, 0, 120});
  }
}

TEST(a_start_on_a_longer_slow_stretch_is_taken_back_soon) {
  MadeFrames m;
  Model game{0.0113, 1.3, 120};
  game.run(m, 7);
  CHECK(m.making());
  game.scene_s = 0.00833;
  game.run(m, 8);
  CHECK(!m.making());
  game.run(m, 60);
  CHECK(game.changes == 0);
}

TEST(a_pause_and_a_hitch_change_nothing) {
  MadeFrames m;
  Model game{0.010, 1.3, 120};
  for (int i = 0; i < 40; ++i) {
    game.run(m, 1.7);
    m.next({3.0, false, 0, 120});  // a load
    game.run(m, 1.7);
    m.next({0.12, false, 0, 120});  // a hitch
  }
  CHECK(!m.making());
}

TEST(always_makes_them_and_the_line_says_what_is_shown) {
  MadeFrames m;
  m.always = true;
  Model game{0.0125, 1.3, 120};
  CHECK(m.next({0.0125, false, 0, 120}));
  CHECK(!m.take_line().empty());  // the answer changed
  game.made = true;
  game.run(m, 5);
  CHECK(m.take_line().empty());
  game.run(m, 6);
  const std::string line = m.take_line();
  CHECK(line ==
        std::string("framegen: making frames; 120.0 shown a second (60.0 drawn, 60.0 made), "
                    "the display 120.0 Hz"));
}
