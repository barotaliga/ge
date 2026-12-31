// THE PICTURES OF THE RECORDINGS BEING LOOKED AT (pictures.hpp), decoded beside the game for a page
// that draws them: asked for by the file's path, answered with null while they are read, and kept
// for the last few files, so going back to a row shows them at once.
//
// One file is read at a time. A player running down a list asks for many; only the last asked is
// read next, so the row stopped at does not wait for the ones passed by. The file is read again
// when its size or time changed: pictures may be added while the list is up.
//
// ge:summary A .ged's pictures read and decoded beside the game, the last few files' kept
// ge:keywords picture-shelf pictures decode background cache demos-page result-picture moment
// ge:skill replay ui
// ge:test tests/replay_recordings_page_pictures_test.cpp
#pragma once

#include <cstdint>
#include <future>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "ui/image.hpp"

namespace ge::replay {

struct ShownPicture {
  int64_t time_ms = 0;
  std::string text;
  ui::Image image;
};
struct ShownPictures {
  std::optional<ShownPicture> result;  // the last match's closing scores
  std::vector<ShownPicture> moments;   // by their time
  bool empty() const { return !result && moments.empty(); }
};

// Read and decoded now. A packed recording is unpacked for them. Of a series: the result alone, of
// its last recording that has one, for its moments' times are each its own recording's.
ShownPictures read_shown_pictures(const std::string& path);

class PictureShelf {
 public:
  PictureShelf() = default;
  ~PictureShelf();  // waits for the file being read
  PictureShelf(const PictureShelf&) = delete;
  PictureShelf& operator=(const PictureShelf&) = delete;

  // Null while they are read. Good until six other files were asked for.
  const ShownPictures* of(const std::string& path);

 private:
  struct Kept {
    std::string path;
    uint64_t stamp = 0;
    std::shared_ptr<const ShownPictures> pictures;
  };
  void take();

  std::vector<Kept> kept_;  // the last asked for at the end
  std::future<Kept> at_work_;
};

}  // namespace ge::replay
