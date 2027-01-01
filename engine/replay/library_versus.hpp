// "A VS B": whether a recording is of these two against each other. Asked of the recording itself
// first (its teams, its duellists, the players on each side), then of what its file is called and
// the folders it lies in, which is all that is known of most old recordings:
//
//   1  whole names, one on each of two sides; a player may stand for his side
//   2  the file's name says it: 9vsdr, 9_vs_dr, dr-vs-9, 4on4_left_vs_9[dm3]
//   3  the same with more grown on to it: nikn9vsdr-1, x9vsdr8
//   4  only a folder it lies in says it, which may hold the two's other matches too
//   5  a part of a name on each side; a name of three letters or fewer has to be whole
//
// Both ways round. The two names merely somewhere in it is not it.
//
// ge:summary Whether a recording is of two named sides against each other, and how surely
// ge:keywords versus vs opponents two-sides clan-war match search recording file-name folder glued
// ge:skill replay
// ge:test tests/replay_library_versus_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "replay/library_rows.hpp"

namespace ge::replay {

class Versus {
 public:
  // In plain letters, as the recordings' words are.
  Versus(std::string a, std::string b);

  struct Said {
    uint8_t how = 0;      // 1 to 5 as above; 0: not these two
    uint16_t fields = 0;  // where it says so, a bit per RecordingField
  };
  Said said_by(const Recording& r) const;

  // A piece of each name that stands in any recording it can be found in.
  std::string_view rare_a() const { return a_.piece; }
  std::string_view rare_b() const { return b_.piece; }

 private:
  struct Name {
    std::string plain;
    std::string words;   // its letters and figures alone, one space between: "red alert"
    std::string joined;  // the same with no space
    std::string piece;
    bool is_short = false;
  };
  static Name read(std::string plain);
  static int called(const std::string& text, const Name& a, const Name& b);
  static int stands_as(const Name& n, std::string_view name);

  Name a_, b_;
};

}  // namespace ge::replay
