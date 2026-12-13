// The screenshot gallery drawn as a menu page in the engine's modern look, so any game's menu can
// open it over `Gallery` (gallery.hpp): a grid of thumbnails, one picture large, the delete
// question, an empty folder. Sizes follow the frame (a 720-px reference), words and colours the
// game's `ui::MenuStyle`. docs/replays.md § The gallery's page.
//
// ge:summary The screenshot gallery as a modern menu page: grid, viewer, delete question, empty
// ge:keywords gallery-page screenshots-page thumbnails viewer delete-question show-in-finder
// ge:keywords cut_right cut_left gallery_page menu-look reveal-button
// ge:skill replay ui
// ge:test tests/capture_gallery_page_test.cpp
#pragma once

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "capture/gallery.hpp"
#include "capture/reveal.hpp"
#include "ui/draw.hpp"
#include "ui/font.hpp"
#include "ui/menu_view.hpp"

namespace ge::capture {

// `text` kept whole when it fits `width`; else its head and "..." (cut_right), or "..." and its
// tail (cut_left); "..." alone when nothing else fits.
std::string cut_right(const ui::Font& font, float size, std::string_view text, float width);
std::string cut_left(const ui::Font& font, float size, std::string_view text, float width);

// Draw it once a frame with `draw`; ask `hit_entry` and `hit_reveal` about the pointer after.
class ScreenshotGallery {
 public:
  ScreenshotGallery();
  ~ScreenshotGallery();
  ScreenshotGallery(const ScreenshotGallery&) = delete;
  ScreenshotGallery& operator=(const ScreenshotGallery&) = delete;

  // A lab pins the file manager's name so its pictures match on every machine.
  std::optional<Desktop> desktop;

  // The whole frame `out` was begun with; the gallery is told the grid that fits it.
  void draw(ui::DrawList& out, Gallery& gallery, const ui::MenuStyle& style);
  // What the last frame put under a point: an entry of the grid (none off the grid or while the
  // grid is not up), or the reveal / open-folder words.
  std::optional<int> hit_entry(float x, float y) const;
  bool hit_reveal(float x, float y) const;
  // Layout faults found by the last draw.
  const std::vector<std::string>& problems() const;

  struct State;

 private:
  std::unique_ptr<State> state_;
};

}  // namespace ge::capture
