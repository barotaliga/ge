// The hub's map tiles; the rules are in map_tiles.hpp.
//
// ge:summary The map tiles' HTML: the still or the hue, the name in the game's letters
// ge:keywords hub map-tiles play maps picture
// ge:skill net
// ge:test tests/hub_skin_test.cpp
#include "hub/map_tiles.hpp"

#include "hub/page_parts.hpp"
#include "hub/pages.hpp"
#include "hub/skin.hpp"
#include "hub/stills.hpp"

namespace ge::hub {

std::string map_tiles(const Stills* stills, const std::vector<MapTile>& maps, int& waiting) {
  std::string h = "<ul class=\"maps\">\n";
  for (const MapTile& m : maps) {
    const GameSkin* skin = stills ? stills->skin(m.game) : nullptr;
    const StillState still = stills ? stills->ask(m.game, m.map, true) : StillState::lacking;
    if (still == StillState::waiting) waiting++;
    h += "<li" + (skin ? " class=\"" + skin_class(m.game) + "\"" : std::string()) + " data-map=\"" +
         html_escape(m.map) + "\"><a style=\"--h:" + std::to_string(map_hue(m.map)) + "\" href=\"" +
         html_escape(m.href) + "\">";
    if (still == StillState::ready)
      h += "<img src=\"/still/" + m.game + "/" + m.map +
           ".jpg\" width=\"960\" height=\"540\" loading=\"lazy\" alt=\"\">";
    h += "<span class=\"mapname\">" + letters_html(skin, m.map, true) + "</span></a></li>\n";
  }
  return h + "</ul>";
}

}  // namespace ge::hub
