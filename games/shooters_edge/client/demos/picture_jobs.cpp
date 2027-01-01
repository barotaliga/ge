// Ended recordings given their pictures by the game's program beside the window (picture_jobs.hpp).
//
// ge:summary PictureJobs: the program started for the next recording when the last is done
// ge:keywords picture-jobs demo_pictures spawn_detached queue
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_own_pictures_test.cpp
#include "shooters_edge/client/demos/picture_jobs.hpp"

#include <algorithm>
#include <filesystem>
#include <system_error>

#include "core/output.hpp"
#include "server/process.hpp"

namespace shooters_edge::client {

namespace fs = std::filesystem;
namespace gs = ge::server;

void PictureJobs::add(const std::string& file) {
  const std::string ending = fs::path(file).extension().string();
  if (ending != ".ged" && ending != ".geds") return;
  if (std::ranges::find(files_, file) == files_.end()) files_.push_back(file);
}

std::vector<std::string> picture_job(const std::string& file) {
  return {"-demopictures", file, "-embed"};
}

void PictureJobs::frame(double now, const VideoPlace& place) {
  if (now < look_ || (pid_ == 0 && files_.empty())) return;
  look_ = now + 1;
  if (pid_ != 0) {
    if (gs::process_alive(pid_)) return;
    pid_ = 0;
  }
  if (files_.empty()) return;
  const std::string file = std::move(files_.front());
  files_.pop_front();
  std::error_code ec;
  const fs::path log =
      fs::temp_directory_path(ec) / ("demo-pictures-" + std::to_string(this_process()) + ".log");
  std::string why;
  if (gs::spawn_detached(program_args(place, picture_job(file), this_process()), "", log.string(),
                         pid_, why))
    return;
  pid_ = 0;
  ge::core::output::error("shooters_edge: no pictures for " + file + ": " + why +
                          "; next: secli demos pictures <file> --embed");
}

}  // namespace shooters_edge::client
