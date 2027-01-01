// THE LOOK OF A HUB'S PAGE: the modern picture a page has memory for, or each game as it first
// looked, by the quality (`r_quality`) and the classic graphics (`vid_classic`) of the visitor's
// settings (page_settings.hpp), changed while he watches or plays:
//
//   PageLook look(page_look());              // stays where it is: a world keeps its picture
//   look.step(set, hud, held);               // after his config ran, before the files are read
//   ...each frame, after his commands ran:
//   if (look.step(set, hud, held)) {...}     // make the world and the pictures again (a change
//                                            // the next frame is simply drawn with says false)
//
// Both are the window's (menu/quality.hpp): its table's level, its classic mode's holds, run on a
// console of the look's own. So a config copied from the game changes the page's picture by these
// two alone and never past what a page has room for.
//
// ge:summary A hub page's picture: the modern one, or classic graphics switched as it runs
// ge:keywords web page look picture vid_classic classic-graphics classic-mode switch hub viewer
// ge:keywords page_look PageLook r_quality quality-slider
// ge:skill net render
// ge:test tests/shooters_edge_page_look_test.cpp
#pragma once

#include "shooters_edge/app/look.hpp"
#include "shooters_edge/client/window/page_settings.hpp"
#include "shooters_edge/hud/layout.hpp"
#include "shooters_edge/menu/quality.hpp"
#include "shooters_edge/view/hand.hpp"

namespace shooters_edge::client {

// `shipped` (a picture at the shipped quality) at `quality`, 0 to 10, or in classic mode: every
// later picture setting at the value that draws the original. The held weapon's settings in `held`.
look::Picture page_picture(const look::Picture& shipped, int quality, bool classic,
                           view::ViewSettings& held);

class PageLook {
 public:
  explicit PageLook(const look::Picture& shipped) : picture(shipped), shipped_(shipped) {}
  PageLook(const PageLook&) = delete;
  PageLook& operator=(const PageLook&) = delete;

  // Takes over what `set` asks for, in `picture`, `hud` and `held`. True when the world and the
  // pictures read for the last one are to be made again.
  bool step(const PageSettings& set, hud::Hud& hud, view::ViewSettings& held);
  bool classic() const { return picture.classic; }

  look::Picture picture;

 private:
  look::Picture shipped_;
  int quality_ = menu::kQualityShipped;
};

}  // namespace shooters_edge::client
