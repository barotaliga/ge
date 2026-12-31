// ANOTHER GAME'S OWN DRAWER AT WORK IN THIS ONE (`cr_items q3`): a game whose client lends its
// things (`FxModule::lend_things`: Quake III Arena's) draws here what is worn of it, as it draws
// its own: an item's bob, turn, sphere and ring, the weapon in the hand with its hands' frames and
// its barrel, a missile's spin, and what a shot leaves where it strikes.
//
//   lender.read(r, r.models...)                       // last of the read: the scene's names shift
//   lender.begin(scene);                              // a frame: what is worn, and is it lent?
//   lender.take(model), .hold(hand, look), .line(..), .strike(scene, hit, shared)
//                                                     // true: the lender draws it, not this game
//   const ThingsDrawn& d = lender.draw(f, time_ms);   // its meshes, lights and casters
//
// - **By name.** The drawer knows a thing by its model's place in a list: this one holds the
//   items, weapons and missiles of the lending game that can be worn here, and nothing else.
// - **The lending game's pictures.** Some of its pictures and scripts have the names of this
//   game's own, whose packs lie over its: they are read from under them (`rtcw_guest_pictures`),
//   and no material or picture this game read stands in for one of the same name.
// - **What the shared effects show** (the modern look) stays theirs: a blast's fire, a round's
//   hole, blood and the trails, the fire at a muzzle, spent cases, the lightning and the rail. The
//   rest, which they are not told of, is the drawer's own.
//
// ge:summary Quake III Arena's own drawer hosted for its items, weapons, missiles and hits here
// ge:keywords rtcw classic-remix cr_items lend_things lent-hand lent-hits rtcwlender guest-pictures
// ge:skill render classic
// ge:test tests/rtcw_lender_test.cpp
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "bsp/material.hpp"
#include "shooters_edge/classic/app/look.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/world/world_things.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_scene.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_trails.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_worn_lines.hpp"

namespace shooters_edge::client {

// Every model of the game `id` that may be worn here, by its file's name, from 1 on; [0] is "".
std::vector<std::string> rtcw_lent_names(std::string_view id);

// Pictures as another game's packs under this one's hold them, `own`'s where they hold none.
ge::bsp::app::PictureSource rtcw_guest_pictures(const SearchPath& files,
                                                const ge::bsp::app::PictureSource& own);

// What the lending game shows of a hit of its weapon `look`: `hit` with its weapon, once as each of
// the first `count` of `kinds`; `shared`: nothing, the shared effects draw it.
struct RtcwLentEnd {
  LentHit hit;
  std::array<LentHit::Kind, 2> kinds{};
  size_t count = 0;
  bool shared = false;
};
RtcwLentEnd rtcw_lent_end(const RtcwSceneHit& hit, const RtcwWornLook& look,
                          const RtcwShared& shared);

class RtcwLender {
 public:
  // After everything else of the read.
  void read(const ThingsRead& r);
  ge::bsp::app::MeshRoom room() const;

  void begin(const RtcwScene& scene);
  bool on() const { return on_; }
  // An item that lies there or a missile in the air; false: not one it draws.
  bool take(const RtcwSceneModel& told);
  // The weapon in the viewer's hands.
  bool hold(const RtcwHeldTold& hand, const RtcwWornLook& look, int32_t now_ms);
  // A beam or a rail that ends at `end`, on a face turned `off` (zero: on none).
  bool line(const RtcwWornLineAsk& ask, bool own, const std::array<float, 3>& end,
            const std::array<float, 3>& off, int32_t now_ms);
  // What a shot left; taken as often as it is told, listed once.
  bool strike(const RtcwScene& scene, const RtcwSceneHit& hit, const RtcwShared& shared);
  // Good until the next.
  const ThingsDrawn& draw(const ThingsFrame& f, int32_t time_ms);
  // Where the weapon in the viewer's hands ended in its last frame.
  ThingsMuzzle muzzle() const { return on_ ? things_->own_muzzle() : ThingsMuzzle{}; }
  // The seconds from the clock its last frame was drawn by to that frame's own: added to where a
  // mesh of it says its materials' clock starts.
  float behind() const { return behind_; }

 private:
  int32_t number(std::string_view model) const;

  std::unique_ptr<WorldThings> things_;
  std::string id_;  // the lending game, as `rtcw_worn_id` has it
  std::vector<std::string> names_;
  std::unordered_map<std::string_view, int32_t> numbers_;
  bool on_ = false;
  const ge::classic::RtcwWorn* wears_ = nullptr;
  FxFrame fx_;
  ge::classic::look::Picture picture_;
  ThingsDrawn drawn_;
  float behind_ = 0;
  std::unordered_map<int32_t, int32_t> heard_, hears_;  // by entity: the telling last taken
  std::unordered_map<int32_t, int32_t> struck_ms_;      // by holder: when a bolt last struck
  std::unordered_map<int32_t, int32_t> railed_ms_;      // by holder: the shot last laid
};

}  // namespace shooters_edge::client
