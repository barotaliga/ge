// THE WORDS FOR A TV THAT HAS NOT STARTED (docs/tv.md § Before the first block): the line a viewer
// is shown while the first block is still held back, ready to draw. A game asks for it every frame
// and draws it in its own letters, in the middle of the picture; "" draws nothing.
//
// ge:summary The line shown before a TV broadcast's first block: "Starts in N seconds"
// ge:keywords tv starts-in countdown waiting words before-first-block
// ge:skill replay net
// ge:test tests/tv_starts_test.cpp
#pragma once

#include <cstdint>
#include <string>

#include "tv/node.hpp"

namespace ge::tv {

inline std::string starts_text(const StartWait& wait) {
  if (!wait.waiting) return "";
  if (wait.left_ms < 0) return "The match has not started yet";
  const int64_t s = (wait.left_ms + 999) / 1000;  // the second it is in: 0 only when it is due
  if (s == 0) return "Starting";
  if (s == 1) return "Starts in 1 second";
  if (s < 120) return "Starts in " + std::to_string(s) + " seconds";
  const std::string part = std::to_string(s % 60);
  return "Starts in " + std::to_string(s / 60) + (part.size() == 1 ? ":0" : ":") + part;
}

// The same from the viewer's watch: call it every frame with the viewer's own clock, ms.
inline std::string starts_text(Watch& w, int64_t now_ms) {
  return starts_text(watch_starts(w, now_ms));
}

}  // namespace ge::tv
