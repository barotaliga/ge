// THE UPSCALED GRAPHICS OF A GAME ON A HUB'S PAGE (docs/hub.md § Finer files): the pictures the hub
// made of the packs' own, fetched while the match is drawn from those (web/finer.hpp), laid out as
// a cache of classic enhance's own in the page's memory (classic/enhance/sent.hpp), and the world
// and the bar made again from them, as the game in its window is made.
//
//   FinerLook finer(args, kept);
//   finer.first();                       // before the first picture: all of it, when kept here
//   finer.map(kept.pack);                // the pack of another map was fetched
//   if (finer.step(now_s)) world.reset() // once a frame: make the world and the pictures again
//
// A visitor's switch (Finer pictures beside Theatre) turns them off and on as the game runs: the
// world is made again from the packs' own files, or from what has come. Classic graphics
// (client/window/page_look.hpp) leave them out too, and nothing is downloaded for them.
//
// MAKING A WORLD AGAIN HOLDS THE PICTURE for a moment, so it is done at the first whole pack and
// then no oftener than `kAgainS`, however often the hub has finished some more.
//
// ge:summary A page's game drawn with the hub's upscaled graphics once they have come
// ge:keywords web viewer finer upscaled swap remake world switch page_finer sent cache memory
// ge:skill net enhance
#pragma once

#include <string>
#include <string_view>

#include "shooters_edge/app/look.hpp"
#include "web/fetch_files.hpp"
#include "web/finer.hpp"
#include "web/viewer_args.hpp"

namespace shooters_edge::web {

inline constexpr double kAgainS = 90;

// A PAGE'S LOOK: the game's own, kept to what a page has memory for. A map's walls take this many
// texels at most, upscaled (4 bytes each, and up to three times that while the map loads), and
// a model's picture is this wide at most: past either it is drawn at half its upscaled size, so a
// match goes on whatever the hub has made. WHAT IS DRAWN AT
// ONCE has the room below (classic/enhance/room.hpp): a map's walls first, then the figures and
// things in the match, and the flat pictures theirs. What finds none stays the pack's own. So a
// page stays well below its limit (cmake/Web.cmake).
inline constexpr uint64_t kPageWallTexels = uint64_t{32} << 20;
inline constexpr uint32_t kPagePictureSide = 512;
inline constexpr uint64_t kPageWorldBytes = uint64_t{288} << 20;
inline constexpr uint64_t kPageFlatBytes = uint64_t{96} << 20;
look::Picture page_look();

class FinerLook {
 public:
  FinerLook(const ge::web::ViewerArgs& args, ge::web::FileStore& kept);
  void first();
  void map(std::string_view pack_sha);
  // Classic graphics: the packs' own pictures, and none of the finer ones fetched, whatever the
  // visitor's switch says. Asked before `first` and whenever it may have changed.
  void plain(bool on) { plain_ = on; }
  // True when what is drawn is to be made again.
  bool step(double now_s);

 private:
  bool lay_out(const std::vector<uint8_t>& pak);
  void point(bool on);
  void say_left();

  ge::web::FileStore& kept_;
  ge::web::Finer fetch_;
  std::string pack_;    // the plain pack drawn
  bool plain_ = false;  // classic graphics
  bool on_ = false;     // drawn finer, when there is anything to
  bool have_ = false;   // something came
  bool owed_ = false;   // something came that is not drawn yet
  uint64_t left_ = 0;   // pictures said to have found no room
  double last_s_ = -kAgainS;
};

}  // namespace shooters_edge::web
