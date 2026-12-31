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
// world is made again from the packs' own files, or from what has come.
//
// MAKING A WORLD AGAIN HOLDS THE PICTURE for a moment, so it is done at the first whole pack and
// then no oftener than `kAgainS`, however often the hub has finished some more.
//
// ge:summary A page's game drawn with the hub's upscaled graphics once they have come
// ge:keywords web viewer finer upscaled swap remake world switch page_finer sent cache memory
// ge:skill net classicenhance
#pragma once

#include <string>
#include <string_view>

#include "web/fetch_files.hpp"
#include "web/finer.hpp"
#include "web/viewer_args.hpp"

namespace shooters_edge::web {

inline constexpr double kAgainS = 90;

class FinerLook {
 public:
  FinerLook(const ge::web::ViewerArgs& args, ge::web::FileStore& kept);
  void first();
  void map(std::string_view pack_sha);
  // True when what is drawn is to be made again.
  bool step(double now_s);

 private:
  bool lay_out(const std::vector<uint8_t>& pak);
  void point(bool on);

  ge::web::FileStore& kept_;
  ge::web::Finer fetch_;
  std::string pack_;   // the plain pack drawn
  bool on_ = false;    // drawn finer, when there is anything to
  bool have_ = false;  // something came
  bool owed_ = false;  // something came that is not drawn yet
  double last_s_ = -kAgainS;
};

}  // namespace shooters_edge::web
