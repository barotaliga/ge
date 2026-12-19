// A PICTURE FOR AN AGENT (`debugshot`, `gpudebug`): the frame as the player sees it, without the
// console, with everything an agent asked to look at it would want written below it, copied to the
// clipboard as one picture (and its words as the same copy's text).
//
// - THE COMMANDS: `debugshot [name]` (`add_debugshot_command`) is the one a player types standing
//   on the spot of a bug: the console hidden, the third frame after it taken, copied to the
//   clipboard AND saved in the game's folder for pictures (`folder`) as `<name>.png` (by default
//   `debugshot-<time>.png`) with its notes beside it as `<name>.txt`, so the file alone carries
//   them too. `gpudebug [frames]` (`add_gpudebug_command`) is the measuring one: `frames` frames
//   (30 by default) pass while the game measures them (`on_start`: its GPU watch), then the next
//   frame shown is taken and copied; nothing is saved.
// - THE FILE: the notes are also inside the PNG, as its `Comment` text (an iTXt chunk:
//   `png_with_comment`), for a tool that reads a picture's text.
// - THE TAKING is the screenshot's (render/screenshot_copy.hpp): this class is a writer as
//   capture::Screenshots is (`due`, `request`, `write`, `poll`), so the frame comes back with no
//   stall a frame or two later, and a second `ScreenshotCopy` drives it.
// - THE NOTES: a heading with the local time, the build (`build`, the game's
//   capture/build_info.hpp line) and the frame's size, then the game's own (`notes`, asked at the
//   moment the frame comes back: where the player stands and looks, the map, the look, the GPU's
//   numbers). A line starting "# " is a heading.
// - THE PICTURE is the game's `compose` (ui/debug_sheet.hpp: the frame with the notes in a band
//   below it), drawn on the game's thread; packed as PNG on a worker of its own; put on the
//   clipboard by `to_clipboard` (platform/devices.hpp's set_clipboard_png) on the game's thread in
//   `poll`, which also says what was copied, or why not, as a line for the console.
//
// ge:summary debugshot, gpudebug: the frame without the console, its notes below it, copied
// ge:summary to the clipboard and (debugshot) saved
// ge:keywords gpudebug debug-shot clipboard screenshot notes agent report paste build-info
// ge:keywords add_gpudebug_command debug_shot hiding compose to_clipboard debugshot bug-report
// ge:keywords add_debugshot_command png_with_comment itxt changed_settings_notes getpos
// ge:skill replay agent-interface
// ge:test tests/capture_debug_shot_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace ge::console {
class Console;
}  // namespace ge::console

namespace ge::capture {

// A picture as the game's `compose` hands it back: RGBA8, rows top to bottom.
struct SheetPixels {
  int width = 0, height = 0;
  std::vector<uint8_t> rgba;
};

class DebugShot {
 public:
  static constexpr int kDefaultFrames = 30;
  static constexpr int kQuickFrames = 3;  // debugshot's: the console gone, the spot as it stands

  // THE GAME'S PART, set once before the command runs.
  std::string build;                                // the build's line (build_info_line)
  std::function<void(int frames)> on_start;         // measuring the next `frames` frames begins
  std::function<std::vector<std::string>()> notes;  // its lines, when the frame is taken
  std::function<SheetPixels(int width, int height, std::span<const uint8_t> rgba,
                            std::span<const std::string> lines)>
      compose;  // the frame and the lines as one picture
  std::function<bool(std::span<const uint8_t> png, const std::string& text, std::string* why)>
      to_clipboard;
  // The folder debugshot saves in (the game's screenshots folder); null or "": copied only.
  std::function<std::string()> folder;

  DebugShot() = default;
  DebugShot(const DebugShot&) = delete;
  DebugShot& operator=(const DebugShot&) = delete;
  ~DebugShot();

  // `gpudebug [frames]`: the console hidden, `frames` frames measured, then the next one taken.
  // `save`: debugshot's: also written to `folder` as `name`.png and `name`.txt ("" names it by
  // the time). False, with the reason in `why`, while the last one is still being made.
  bool start(int frames, std::string* why, bool save = false, std::string name = {});
  // Whether the console is left out of the frames drawn now (from `start` until the frame is
  // taken).
  bool hiding() const { return hiding_; }

  // The screenshot writer's half (render/screenshot_copy.hpp's ScreenshotCopy).
  bool due();
  void request() { asked_ = true; }  // the copy could not be made this frame: the next one
  bool write(uint32_t width, uint32_t height, std::span<const uint8_t> rgba);
  std::vector<std::string> poll();
  // Block until the picture in the worker is packed (a test; the end of a session).
  void flush();

  // The text copied beside the picture: the lines, one a line ("# " headings kept).
  static std::string text_of(std::span<const std::string> lines);

 private:
  bool hiding_ = false;
  bool asked_ = false;
  bool save_ = false;  // debugshot: also to a file
  std::string name_;   // its name, "" by the time
  int left_ = 0;       // frames still to pass before the one taken
  bool busy_ = false;  // a picture in the worker or waiting for the clipboard

  std::mutex mutex_;
  std::thread worker_;
  bool packed_ = false;  // the worker is done (under mutex_)
  std::vector<uint8_t> png_;
  std::string text_, note_;
  std::string saved_, save_why_;  // the file written (its path), or why it was not
  int width_ = 0, height_ = 0;
};

// The console's `gpudebug` over `shot` (which must outlive the console).
void add_gpudebug_command(console::Console& console, DebugShot& shot);
// The console's `debugshot` over `shot` (which must outlive the console).
void add_debugshot_command(console::Console& console, DebugShot& shot);

// `png` with `text` added as its `Comment` (an uncompressed UTF-8 iTXt chunk before IEND); `png`
// unchanged when it is not a PNG.
std::vector<uint8_t> png_with_comment(std::span<const uint8_t> png, std::string_view text);

// The settings changed from their defaults, as notes (`# settings` and the names with their
// values, a line of a few each), for an agent to set the same; read-only ones left out.
std::vector<std::string> changed_settings_notes(const console::Console& console);

}  // namespace ge::capture
