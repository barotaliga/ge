// ARMOUR, HEALTH AND POWERS OF OUR OWN IN THE CLASSIC GAMES' PLACES (`cr_items se`): one built file
// a set (content/models/<name>/<name>.glb, `ge asset`), a node an item, drawn wherever a game's
// file is named. What each item is and how big, and the wall it was made behind, is its set's
// SPEC.md; nothing of any game's own item is in it. What each gives is own_arsenal.hpp's.
//
// - **One of ours for each of theirs** (`kOwnItemRows`): a file's name and its skin picks the item,
//   so two pickups that lie side by side in one game never share a model.
// - **Where it stands** (`OwnItemRow::at`): an item is made standing on its origin; a row says
// where
//   that is from the origin the game places its own by: a corner of a box, the floor, or the middle
//   of a thing that floats.
// - **The sets**: the armour and health (`vitals`), what makes a player more than the rest for a
//   while or is carried for later (`powers`, `gear`), and what only a mission pack or a later game
//   has (`spoils`); the window reads them as one, `own_items("se")`, the last only when it plays
//   such a game.
// - **The picture**: one a group of items (the armour's, the health's), each with what glows marked
//   from the file's glow picture (own_picture.hpp).
//
// ge:summary Built armour, health and powers of our own, by the game's file each is drawn for
// ge:keywords own-items item-models cr_items vitals health armour shard stim mega pickup
// ge:keywords own_item_rows own_items megahealth medkit stand-in powers power-up quad
// ge:skill classic morph assets
// ge:test tests/classic_own_items_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "assets/model.hpp"
#include "morph/model.hpp"
#include "shooters_edge/classic/own_picture.hpp"

namespace ge::classic {

inline constexpr double kOwnItemUnitsAMetre = 40;  // a map unit is 2.5 cm (brush/map.hpp's kUnitM)

struct OwnItem {
  std::string name;            // the file's node: health_small, armour_heavy
  morph::Model body;           // one frame, map units, standing on its origin, its front along +x
  std::vector<float> normals;  // xyz a vertex, the file's own (its relief was baked over them)
  uint32_t picture = 0;        // `OwnItems::pictures`
  double texels_a_metre = 0;   // the picture's, over the item's skin
};

// What a picture's surface is made of, for a renderer that lights it as that: the file's normal
// (red along u, green up the picture) and its occlusion, roughness and metalness (red, green,
// blue). Empty: the file has none.
struct OwnSurface {
  assets::Image normal, surface;
};

struct OwnItems {
  std::string name;
  std::vector<OwnItem> items;
  std::vector<MarkedPicture> pictures;
  std::vector<OwnSurface> surfaces;  // one a picture
  const OwnItem* find(std::string_view item) const;
};

// A game's file, by its path and skin, and the item drawn in its place.
struct OwnItemRow {
  std::string_view path, item;
  int skin = 0;
  float at[3] = {0, 0, 0};  // where the item stands, map units from the game's own origin
  std::string_view set = "vitals";
  bool turns = false;  // it turns where it stands, in a game whose own file would say so
};
// Every row, a path's own side by side in its skins' order.
std::span<const OwnItemRow> own_item_rows();
// The rows of `path`; empty for a file no item of ours stands in for.
std::span<const OwnItemRow> own_item_rows(std::string_view path);

// `model` (read with its textures kept) made a set; false with what is wrong with it.
bool make_own_items(const assets::Model& model, std::string_view name, OwnItems* out,
                    std::string* error);
// The set `name` ("se": every one of them as one) read once and kept for the run; null for
// "classic" or "", and for one that does not read (`error` set, said again each time asked).
// `packs`: "se" with the mission packs' things too (once read, every "se" has them).
const OwnItems* own_items(std::string_view name, std::string* error, bool packs = false);

}  // namespace ge::classic
