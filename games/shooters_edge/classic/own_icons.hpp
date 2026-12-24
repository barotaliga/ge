// OUR OWN THINGS AS THE HUD'S PICTURES (`cr_items se`): what a game's status bar, inventory and
// pickup lines name by a picture of its own (`w_railgun`, `icons/iconw_railgun`,
// `inv_rlaunch`) drawn from the model of ours that stands in for it, so the bar shows the weapon in
// the hand and the box on the floor. No picture is kept in the tree: each is drawn once from the
// set's own model (overview/mesh_picture.hpp), whole and clear round it.
//
// - WHICH (`own_icon_of`): a row a picture of a game's, by the game and the picture's name; empty
//   for what is not ours (a key, a power, a face), which stays the game's.
// - HOW (`own_icon`): a weapon from its right side, its muzzle to the picture's right (and
//   raised, in a square picture) and a little down on it; a box, a plate or a health from a quarter
//   round and above. `width` by `height` is the game's own size for that picture times the density
//   its HUD draws at; the thing fills it.
//
// ge:summary Our own weapons, boxes, armour and health drawn as the pictures a game's HUD names
// ge:keywords own-icons hud-icon weapon-icon ammo-icon status-bar inventory pickup own_icon
// ge:keywords own_icon_of cr_items-se w_railgun iconw inv_
// ge:skill classic ui original-assets
// ge:test tests/classic_own_icons_test.cpp
#pragma once

#include <span>
#include <string_view>

#include "overview/mesh_picture.hpp"
#include "ui/image.hpp"

namespace ge::classic {

// A picture of a game's and the thing of ours it shows: `game` as the content rows name it ("q1",
// "q2", "q3"), `picture` as the game does, without a folder it always lies in or a file's ending.
struct OwnIconRow {
  std::string_view game, picture, thing;
};
std::span<const OwnIconRow> own_icon_rows();
// The thing of ours `picture` of `game` shows; empty: none, the game's own is drawn.
std::string_view own_icon_of(std::string_view game, std::string_view picture);

// `thing` as a mesh with its picture, for a HUD that turns its things as models; `fine`: with the
// picture halved once, not twice. No triangles when the set does not read or has no such thing.
overview::Mesh own_icon_mesh(std::string_view thing, bool fine);

// The weapon, box, armour or health `thing` in a clear picture of `width` by `height` texels,
// filling it one way or the other; empty when the set does not read or has no such thing.
ui::Image own_icon(std::string_view thing, int width, int height);

}  // namespace ge::classic
