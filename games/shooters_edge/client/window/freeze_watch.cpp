// A long frame's line (freeze_watch.hpp).
//
// ge:summary Defines FreezeWatch: the frame's waits, the passes new to it, the line it leaves
// ge:keywords freeze stall long-frame freeze-watch
// ge:skill debug perf
#include "shooters_edge/client/window/freeze_watch.hpp"

#include <algorithm>

#include "core/num_text.hpp"

namespace shooters_edge::client {

namespace {

constexpr int64_t kNewFrames = 3;  // a frame may wait for what the one or two before it drew
constexpr double kFireS = 3;       // a press longer ago than this has nothing to do with it
constexpr double kMovedS = 0.1;    // the mouse counts as moving this long after its last motion
constexpr double kWorthSayingMs = 20;

std::string seconds(double s) { return ge::core::num::to_fixed(s, 2) + " s"; }

}  // namespace

void FreezeWatch::pass(std::string_view name) {
  if (seen_.contains(name)) return;
  seen_.emplace(name);
  new_.emplace_back(name, frame_);
}

void FreezeWatch::acquired(double ms, bool got) {
  now_.acquire_ms += ms;
  now_.refused = now_.refused || !got;
}

std::string FreezeWatch::frame(const FreezeFacts& facts) {
  const Spent spent = std::exchange(now_, Spent{});
  const bool judged =
      facts.in_level && !facts.screen_changing && settled_ >= kSettled && lines_ < kMostLines;
  const bool focus_moved = facts.focused != focused_, mouse_moved = facts.mouse_held != mouse_held_;
  settled_ = facts.in_level ? std::min(settled_ + 1, kSettled) : 0;
  focused_ = facts.focused, mouse_held_ = facts.mouse_held;
  clock_s_ += facts.frame_s;
  std::string line;
  if (judged && facts.frame_s >= kFrozenS) {
    ++lines_;
    line = "The picture froze for " + seconds(facts.frame_s) + ".";
    const auto part = [&](double ms, std::string_view what) {
      if (ms >= kWorthSayingMs) line += " " + seconds(ms / 1000) + " " + std::string(what) + ".";
    };
    part(spent.acquire_ms, "waiting for the screen to take the next picture");
    if (spent.refused) line += " The screen gave none.";
    part(spent.wait_ms, "waiting for the graphics card");
    part(spent.present_ms, "handing the picture over");
    part(spent.read_ms, "reading the mouse and the keys");
    part(1000 * facts.frame_s - spent.acquire_ms - spent.wait_ms - spent.present_ms - spent.read_ms,
         "in the game itself");
    if (fire_frame_ >= 0 && clock_s_ - fire_s_ < facts.frame_s + kFireS)
      line += frame_ - fire_frame_ <= 1
                  ? std::string(" Fire was pressed just before.")
                  : " Fire was pressed " + std::to_string(frame_ - fire_frame_) + " frames before.";
    else if (facts.fire && !fire_)
      line += " Fire was pressed while it stood still.";
    // Motion that came in before it froze: what waited through it says nothing of what began it.
    line += moved_s_ >= 0 && clock_s_ - moved_s_ < facts.frame_s + kMovedS
                ? " The mouse was moving."
                : " The mouse was still.";
    std::string first;
    for (const auto& [name, at] : new_)
      if (frame_ - at < kNewFrames) first += (first.empty() ? "" : ", ") + name;
    if (!first.empty()) line += " Drawn for the first time: " + first + ".";
    if (focus_moved) line += facts.focused ? " The window got the focus." : " The focus was lost.";
    if (mouse_moved)
      line += facts.mouse_held ? " The window took the mouse." : " The window let the mouse go.";
    line += " Input that waited: " + std::to_string(facts.events) + ".";
  }
  ++frame_;
  if (facts.fire && !fire_) fire_frame_ = frame_, fire_s_ = clock_s_;
  fire_ = facts.fire;
  if (facts.mouse_moved) moved_s_ = clock_s_;
  std::erase_if(new_, [&](const auto& n) { return frame_ - n.second >= kNewFrames; });
  return line;
}

}  // namespace shooters_edge::client
