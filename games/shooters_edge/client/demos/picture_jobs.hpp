// PICTURES PUT INTO A RECORDING WHEN IT ENDS, beside the game (`demo_pictures`, off as shipped):
// the game's own program started again with no window, at the lowest priority
// (`-demopictures <file> -embed`, demo_own_pictures.hpp), one recording at a time. A match played
// meanwhile keeps its frames, and a window closed does not stop the one at work: it is short, and
// the recording is whole before, during and after.
//
// Only recordings of ours (`.ged`, `.geds`) have room for pictures.
//
// ge:summary Recordings that ended, given their pictures one after another beside the game
// ge:keywords demo_pictures picture-jobs recording-ended background embed spawn_detached
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_own_pictures_test.cpp
#pragma once

#include <deque>
#include <string>
#include <vector>

#include "shooters_edge/client/demos/video_save.hpp"

namespace shooters_edge::client {

class PictureJobs {
 public:
  // The recording at `file` has ended; left out when it has no room for pictures.
  void add(const std::string& file);
  // Each frame: the next begun when none is at work.
  void frame(double now, const VideoPlace& place);
  size_t waiting() const { return files_.size(); }

 private:
  std::deque<std::string> files_;
  long pid_ = 0;
  double look_ = 0;
};
// The flags the program is started with for `file`.
std::vector<std::string> picture_job(const std::string& file);

}  // namespace shooters_edge::client
