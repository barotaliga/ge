// A RUN OF PICTURES (docs/rendering.md § A low stage): a list of pictures, each held so many ticks,
// that loops, stops on its last or goes on to another run. Which picture shows is a pure function
// of the run and the ticks since it began, in the game's own ticks, so a pause, a saved game and a
// recording played backwards all show the right one and nothing is stepped.
//
// Several places that hand in the same clock move in step (every torch of a hall); one that should
// not adds ticks of its own. A wall's picture, a floor's, a sprite's, a held weapon's and a 2D
// game's figure are all runs; what a picture sets off in the rules (a shot, a step heard) is the
// game's, which reads the same answer.
//
// ge:summary Runs of pictures: the picture at a tick, looping, stopping or going on to another run
// ge:keywords animation sequence picture_at picture run frames ticks loop flipbook sprite-animation
// ge:keywords texture-animation animated-wall wall floor held-weapon pure-function
// ge:skill render
// ge:test tests/loop_picture_run_test.cpp
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace ge::loop {

struct PictureStep {
  uint32_t picture = 0;
  uint32_t ticks = 1;  // 0: for ever
};
inline constexpr int32_t kRunStops = -1;
struct PictureRun {
  std::vector<PictureStep> steps;
  int32_t next = kRunStops;  // the run it goes on to, its own number to loop; else its last is held
};

struct PictureAt {
  uint32_t run = 0, step = 0;
  uint32_t picture = 0;
  uint64_t held = 0;  // ticks it has been up
  // How long until the next one; 0: never.
  uint32_t left = 0;
};

// A run's own length; 0 when one of its pictures is held for ever.
inline uint64_t run_ticks(const PictureRun& run) {
  uint64_t sum = 0;
  for (const PictureStep& s : run.steps) {
    if (s.ticks == 0) return 0;
    sum += s.ticks;
  }
  return sum;
}

// The picture `ticks` after run `run` began. A run that is not there or has no pictures answers
// picture 0.
inline PictureAt picture_at(std::span<const PictureRun> runs, uint32_t run, uint64_t ticks) {
  auto goes_on = [&](uint32_t r) {
    return run_ticks(runs[r]) != 0 && runs[r].next >= 0 &&
           static_cast<size_t>(runs[r].next) < runs.size() &&
           !runs[static_cast<size_t>(runs[r].next)].steps.empty();
  };
  PictureAt at;
  at.run = run;
  if (run >= runs.size() || runs[run].steps.empty()) return at;
  // Past as many runs as there are, it goes round: the whole rounds are dropped at once.
  size_t hops = 0;
  while (goes_on(at.run) && ticks >= run_ticks(runs[at.run])) {
    if (hops++ == runs.size()) {
      uint64_t round = 0;
      uint32_t r = at.run;
      do {
        round += run_ticks(runs[r]);
        r = static_cast<uint32_t>(runs[r].next);
      } while (r != at.run);
      ticks %= std::max(round, uint64_t{1});  // goes_on: no run of it is 0 long
      continue;
    }
    ticks -= run_ticks(runs[at.run]);
    at.run = static_cast<uint32_t>(runs[at.run].next);
  }
  const std::vector<PictureStep>& steps = runs[at.run].steps;
  while (at.step + 1 < steps.size() && steps[at.step].ticks != 0 && ticks >= steps[at.step].ticks) {
    ticks -= steps[at.step++].ticks;
  }
  const PictureStep& s = steps[at.step];
  at.picture = s.picture;
  at.held = ticks;
  const bool changes = s.ticks != 0 && (at.step + 1 < steps.size() || goes_on(at.run));
  at.left = changes ? static_cast<uint32_t>(s.ticks - ticks) : 0;
  return at;
}

}  // namespace ge::loop
