// THE PLAY PAGE'S MAPS IN ORDER, AND THE SEARCH OVER THEM (docs/hub.md § Playing in a browser). A
// hub may hold hundreds of maps, so a game says which are played most and which came with it
// (spec.hpp's `popular_maps`, `built_in_maps`, both in the order they are shown), and the rest
// follow by name, numbers in names counted ("dm2" before "dm10"). A map stands once, in the first
// group that has it; a name a game gives that the hub does not hold is passed over.
//
// THE SEARCH is the page's own: every map is in the page already, so what is typed hides the tiles
// without it, in every group and every game, with nothing asked of the hub. Several words must all
// be in the name. The address keeps what was typed (`?find=`), so a reload, the way back from a
// map and a copied link all show the same maps.
//
// While pictures are still being drawn the script asks for the page again and puts in those that
// have come: the page is never loaded anew under somebody who is typing or scrolling.
//
//   map_groups(held, popular, built_in)   the groups with a map in them, in order
//   map_search_field()                    the field; shown by the script, which it is nothing
//   without map_list_open(waiting), map_list_shut()   around the groups; the second brings the
//   script
//
// ge:summary The Play page's maps grouped (popular, built in, the rest) and searched as one types
// ge:keywords hub play-page map-order popular built-in natural-order map-search find filter
// ge:skill net
// ge:test tests/hub_map_groups_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace ge::hub {

struct MapGroup {
  std::string name;  // its heading; "" when the rest stands alone (the game named no maps)
  std::vector<std::string> maps;
};

// Seconds between two looks at the pictures still to be drawn.
constexpr int kMapPicturesS = 10;

std::vector<MapGroup> map_groups(const std::vector<std::string>& held,
                                 const std::vector<std::string>& popular,
                                 const std::vector<std::string>& built_in);
// Whether `a` comes before `b`: by letter, a run of digits by its number.
bool map_name_before(std::string_view a, std::string_view b);

std::string map_search_field();
std::string map_list_open(bool waiting);
std::string map_list_shut();

}  // namespace ge::hub
