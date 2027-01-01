// THE LOOK OF A HUB'S PAGE: the modern picture a page has memory for, or each game as it first
// looked when the visitor asks for classic graphics (`vid_classic` in his settings,
// page_settings.hpp), changed while he watches or plays:
//
//   PageLook look(page_look());              // stays where it is: a world keeps its picture
//   look.step(set, hud, held);               // after his config ran, before the files are read
//   ...each frame, after his commands ran:
//   if (look.step(set, hud, held)) {...}     // make the world and the pictures again
//
// Classic mode here is the window's (menu/quality.hpp's `add_classic`): the same settings held at
// the same values, on a console of the look's own, so a config copied from the game changes the
// page's picture by this one switch alone and never past what a page has room for.
//
// ge:summary A hub page's picture: the modern one, or classic graphics switched as it runs
// ge:keywords web page look picture vid_classic classic-graphics classic-mode switch hub viewer
// ge:keywords page_look PageLook
// ge:skill net render
// ge:test tests/shooters_edge_page_look_test.cpp
#pragma once

#include "shooters_edge/app/look.hpp"
#include "shooters_edge/client/window/page_settings.hpp"
#include "shooters_edge/hud/layout.hpp"
#include "shooters_edge/view/hand.hpp"

namespace shooters_edge::client {

// `modern` with classic mode on: every later picture setting at the value that draws the original,
// and in `held` (may be null) the held weapon's.
look::Picture classic_picture(const look::Picture& modern, view::ViewSettings* held);

class PageLook {
 public:
  explicit PageLook(const look::Picture& modern) : picture(modern), modern_(modern) {}
  PageLook(const PageLook&) = delete;
  PageLook& operator=(const PageLook&) = delete;

  // Takes over what `set` asks for, in `picture`, `hud` and `held`. True when it changed.
  bool step(const PageSettings& set, hud::Hud& hud, view::ViewSettings& held);
  bool classic() const { return picture.classic; }

  look::Picture picture;

 private:
  look::Picture modern_;
};

}  // namespace shooters_edge::client
