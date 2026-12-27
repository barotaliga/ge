// WHAT THE GAME IS DOING IN THE BACKGROUND, for whoever plays to see. A job that takes seconds
// says so for as long as it runs, from the thread it runs on: what it does in a player's words, and
// how far it is. The console lists them at its top right while it is down (ui/console.hpp), so a
// job needs no drawing and no wiring of its own.
//
//   core::Busy busy("Upscaling textures");   // listed from here to the end of the scope
//   for (size_t i = 0; i < n; i++) {
//     busy.share(double(i) / n);             // without it: a bar that only moves
//     if (hud_begins(i)) busy.say("Upscaling HUD");
//   }
//
// THE WORDS are two or three, with a capital and no full stop: "Reading demos", "Mapping q3dm17".
// They are kept short by who writes them, never a file's path.
//
// ONLY WORK NOBODY WAITS FOR belongs here. What a loading screen already shows, or what is done in
// a blink, does not: `busy_rows` leaves out what began less than `at_least_s` ago.
//
// The list is the process's, kept in busy.cpp under a lock; any thread may call anything here.
// Nothing a simulation computes reads it. With no job, `anyone_busy` is one relaxed read.
//
// ge:summary Background jobs that say what they do and how far they are, listed for the player
// ge:keywords busy background job progress share bar what-is-running upscaling download indexing
// ge:keywords busy_rows anyone_busy work-list long-running status
// ge:skill perf ui
// ge:test tests/core_busy_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace ge::core {

struct BusyRow {
  std::string words;
  double share = -1;  // 0 to 1; below 0: it cannot say
};

class Busy {
 public:
  explicit Busy(std::string_view words, double share = -1);
  ~Busy();
  Busy(const Busy&) = delete;
  Busy& operator=(const Busy&) = delete;
  void say(std::string_view words);
  void share(double done);  // held to 0..1; below 0: it cannot say
  // Standing still for something else (a match being played): not listed until it goes on. Calls
  // pair up: with several threads at rest it is listed again when the last one goes on.
  void rest(bool resting);

 private:
  friend std::vector<BusyRow> busy_rows(double at_least_s);
  BusyRow row_;
  double began_s_ = 0;
  int resting_ = 0;
};

bool anyone_busy();
// The jobs that have run for `at_least_s` seconds, the one that began first first.
std::vector<BusyRow> busy_rows(double at_least_s = 0);

}  // namespace ge::core
