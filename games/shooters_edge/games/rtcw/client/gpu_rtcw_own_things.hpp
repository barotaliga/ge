// OUR OWN THINGS READ FOR THIS WINDOW (`cr_items se`, rtcw_own_things.hpp): each made a model of
// one surface, as the drawer of the level's things takes any other, with a material written for it.
//
//   RtcwOwnThings own;
//   own.read(read, file)                      // each model the level names; most have none of ours
//   own.arm(read, file, held)                 // a gun in a figure's hands; false: left as it was
//   if (const RtcwWornModel* m = own.lies(number)) ...    // on the floor; null: the game's own
//   if (const RtcwWornModel* m = own.flies(number)) ...   // in the air
//
// - **Where it stands**: an item's origin here is on the floor under it, so ours stand at no height
//   at all. A gun lies on its side, its thinnest way up, its middle over the origin.
// - **The materials** are none of the game's scripts': the picture in the light of where it stands,
//   what glows of it over that, and in the modern look the relief, roughness and metal it was made
//   with (bsp/app/material_surface.hpp).
// - **Drawn small** it has fewer triangles, two steps of them, as the game's own have.
//
// ge:summary Our own weapons, boxes and items read as this game's things: floor, hands and air
// ge:keywords rtcw own-things rtcwownthings cr_items one-surface own-material glow-stage
// ge:keywords gun-on-its-side level-of-detail wear_surface tag_flash
// ge:skill classic render
// ge:test tests/rtcw_own_things_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"

#include <cstdint>
#include <map>
#include <string_view>

#include "shooters_edge/client/world/world_things.hpp"
#include "shooters_edge/games/rtcw/client/gpu_rtcw_worn_things.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_figure_load.hpp"

namespace shooters_edge::client {

// Our shot `name` as it flies, for a drawer of its own; false: ours are not worn, or have none.
bool rtcw_read_own_shot(const ThingsRead& r, std::string_view name, RtcwWornModel& out);

class RtcwOwnThings {
 public:
  // The level's model `number`, the game's file `file`: ours in its place where there is one.
  void read(const ThingsRead& r, int32_t number, std::string_view file);
  // The gun of file `file` in a figure's hands made ours, with a muzzle; its flash stays. Its
  // material is the scene's by name from here on.
  bool arm(const ThingsRead& r, std::string_view file, ge::classic::RtcwHeldWeapon& held);
  // Whether the figures' guns are ours, and so the window's own hand's (rtcw_own_gun.hpp).
  bool armed() const { return armed_; }
  const RtcwWornModel* lies(int32_t number) const { return find(lies_, number); }
  const RtcwWornModel* flies(int32_t number) const { return find(flies_, number); }
  const std::map<int32_t, RtcwWornModel>& lying() const { return lies_; }
  const std::map<int32_t, RtcwWornModel>& flying() const { return flies_; }

 private:
  static const RtcwWornModel* find(const std::map<int32_t, RtcwWornModel>& in, int32_t number) {
    const auto at = in.find(number);
    return at != in.end() ? &at->second : nullptr;
  }

  bool armed_ = false;
  std::map<int32_t, RtcwWornModel> lies_, flies_;  // by the level's number of the game's model
};

}  // namespace shooters_edge::client
