// games/shooters_edge/<id>/client/<id>_skies.hpp: each classic game's table of the skies its maps
// stand under in the modern look (ClientModule::sky_rows): every row a map or a map's
// own sky once, in lower case, under a sky and a far land that exist, and no game's maps all under
// one sky.
//
// ge:summary Tests every classic game's table of map skies: its moods and lands exist, no map twice
// ge:keywords test sky-row sky_rows mood per-map q1-skies q2-skies q3-skies
// ge:skill brush testing
#include <algorithm>
#include <cctype>
#include <set>
#include <string>

#include "brush/app/sky_moods.hpp"
#include "check.hpp"
#include "render/far_land.hpp"
#include "shooters_edge/client/client_module.hpp"

TEST(every_row_puts_a_map_once_under_a_sky_that_exists) {
  for (const shooters_edge::client::ClientModule* m : shooters_edge::client::client_modules()) {
    if (m->sky_rows == nullptr) continue;
    std::set<std::string> maps, moods;
    for (const ge::brush::SkyRow& r : m->sky_rows()) {
      CHECK(r.map.empty() != r.sky.empty());
      const std::string key = r.map.empty() ? "sky " + std::string(r.sky) : std::string(r.map);
      CHECK(maps.insert(key).second);
      CHECK(std::ranges::none_of(key, [](unsigned char c) { return std::isupper(c) != 0; }));
      CHECK(ge::brush::app::mood_named(r.mood) != nullptr);
      CHECK(r.land.empty() || r.land == "off" || ge::render::find_far_land(r.land) != nullptr);
      moods.insert(std::string(r.mood));
    }
    CHECK(maps.size() >= 10);
    CHECK(moods.size() >= 3);
  }
}
