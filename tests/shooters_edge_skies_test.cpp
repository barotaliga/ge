// games/shooters_edge/games/<id>/client/<id>_skies.hpp: each classic game's table of the skies its
// maps stand under in the modern look (ClientModule::sky_rows): every row a map or a map's own sky
// once, in lower case, under a sky that exists, and no game's maps all under one sky.
//
// ge:summary Tests every classic game's table of map skies: its moods exist, no map twice
// ge:keywords test sky-row sky_rows mood per-map q1-skies q2-skies q3-skies
// ge:skill bsp testing
#include <algorithm>
#include <cctype>
#include <set>
#include <string>

#include "bsp/app/sky_moods.hpp"
#include "check.hpp"
#include "shooters_edge/client/module/client_module.hpp"

TEST(every_row_puts_a_map_once_under_a_sky_that_exists) {
  for (const shooters_edge::client::ClientModule* m : shooters_edge::client::client_modules()) {
    if (m->sky_rows == nullptr) continue;
    std::set<std::string> maps, moods;
    for (const ge::bsp::SkyRow& r : m->sky_rows()) {
      CHECK(r.map.empty() != r.sky.empty());
      const std::string key = r.map.empty() ? "sky " + std::string(r.sky) : std::string(r.map);
      CHECK(maps.insert(key).second);
      CHECK(std::ranges::none_of(key, [](unsigned char c) { return std::isupper(c) != 0; }));
      CHECK(ge::bsp::app::mood_named(r.mood) != nullptr);
      moods.insert(std::string(r.mood));
    }
    CHECK(maps.size() >= 10);
    CHECK(moods.size() >= 3);
  }
}
