// THE PICTURE OF A SAVE'S MOMENT, taken by the window (docs/saves.md § Pictures of a save). A save
// is written the moment it is asked for, usually from under the menu or the console; the next frame
// drawn of its map leaves both out (one frame, as a debug picture does), is copied back with no
// stall and put into the save a frame or two later (classic/content/save_picture.hpp). Every game
// that saves through the shell's `save` or keeps an autosave can have it: `on` says whether the
// game loaded does (menu/save_pictures.hpp's `save_pictures_on`). A save made on a map that has
// gone since keeps none.
//
//   if (save_shot.wants(on, ready, dt)) <leave the menu and the console out of this frame>;
//   save_copy.frame(device, shown, save_shot, console);  // a render::ScreenshotCopy
//
// It is the copy's writer (`due`, `retry`, `write`, `poll`: render/screenshot_copy.hpp), with no
// GPU of its own.
//
// ge:summary The picture of a save's moment: which frame to take, and the save it goes into
// ge:keywords save-shot save-picture saves_due window frame readback writer menu-hidden autosave
// ge:skill shooter save
// ge:test tests/shooters_edge_save_shot_test.cpp
#pragma once

#include <cstdint>
#include <deque>
#include <span>
#include <string>
#include <vector>

#include "shooters_edge/client/files.hpp"
#include "shooters_edge/client/listen.hpp"

namespace shooters_edge::client {

class SaveShot {
 public:
  // Both outlive it.
  SaveShot(Listen& listen, const SearchPath& files) : listen_(&listen), files_(&files) {}

  // Before the menu is drawn: whether this frame is taken for a save waiting. `ready`: the frame
  // shows the level played, with no film or loading picture over it. `on`: the game has pictures;
  // with none the saves waiting are let go. `dt_s`: since the last frame,
  // which a save that waits (`SaveDue::wait_s`) counts down while ready
  // (0.1 s a frame at most, so a level's first long frame does not use it up).
  bool wants(bool on, bool ready, double dt_s = 0);

  bool due();    // the copy asks once a frame: the frame just drawn is to be copied
  void retry();  // the copy could not be made: the next frame is asked for again
  void write(int width, int height, std::span<const uint8_t> rgba);  // the oldest copy came back
  std::vector<std::string> poll();  // lines for the console: a save that could not be written

 private:
  struct Taken {
    std::string folder;  // the player's own, as the saves were made
    std::vector<Listen::SaveDue> saves;
  };
  Listen* listen_;
  const SearchPath* files_;
  bool take_ = false;
  std::deque<Taken> flying_;  // the copies on their way back, oldest first
  std::vector<std::string> said_;
};

}  // namespace shooters_edge::client
