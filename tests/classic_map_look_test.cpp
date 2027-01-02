// Each classic game's maps' row (classic/map_look.hpp): found by the map's own marks, whole, and
// saying of each game what it always looked like.
//
// ge:summary The map rows: one a game, found by family and version, each game's look held
// ge:keywords test map-look map_look map_looks living-light lamp-suits model-light sky-last
// ge:skill classic
#include "shooters_edge/classic/map_look.hpp"

#include <string>

#include "check.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/rtcw_map.hpp"

namespace cl = ge::classic;
using ge::bsp::Family;

TEST(a_map_finds_its_games_row_by_its_family_and_version) {
  CHECK(cl::map_look(Family::v29, 29).game == "q1" && cl::map_look(Family::bsp2, 29).game == "q1");
  CHECK(cl::map_look(Family::v38, 38).game == "q2");
  CHECK(cl::map_look(Family::v46, 46).game == "q3");
  CHECK(cl::map_look(Family::v46, cl::kRtcwMapVersion).game == "rtcw");
  // Asked of a family alone: the game that takes any version of it.
  CHECK(cl::map_look(Family::v38, 0).game == "q2" && cl::map_look(Family::v46, 0).game == "q3");
}

// The next game's row cannot be left half filled: every content row has a map row and no two are
// for the same maps.
TEST(every_games_content_has_a_map_row) {
  for (const cl::content::Profile& p : cl::content::kProfiles) {
    // A game whose maps are no files of the brush families has its row once they are turned into
    // one (docs/goals/M61h.md).
    if (!p.archives.empty()) continue;
    int rows = 0;
    for (const cl::MapLook& row : cl::map_looks()) rows += row.game == p.id;
    CHECK_MSG(rows == 1, std::string(p.id));
  }
  for (const cl::MapLook& row : cl::map_looks()) {
    CHECK_MSG(&cl::map_look(row.first, row.version) == &row, std::string(row.game));
    CHECK_MSG(row.lamps.set[0] != 0, std::string(row.game));
    CHECK_MSG((row.lamps.suit == cl::LampSuit::walls) == !row.lamps.stone.empty(),
              std::string(row.game));
  }
}

// What each game's maps look like, so that a change to one is a change someone meant.
TEST(each_games_maps_keep_their_look) {
  const cl::MapLook& q1 = cl::map_look(Family::v29, 29);
  const cl::MapLook& q2 = cl::map_look(Family::v38, 38);
  const cl::MapLook& q3 = cl::map_look(Family::v46, 46);
  const cl::MapLook& rtcw = cl::map_look(Family::v46, 47);
  // The two software-rendered games' light is their content rows'; the later two's, their
  // materials', whose fields glow and whose teleporters name their ends.
  CHECK(q1.light_by_row && q2.light_by_row && !q3.light_by_row && !rtcw.light_by_row);
  CHECK(q1.field_glow == 0 && q2.field_glow == 0 && q3.field_glow == 0.9 && rtcw.field_glow == 0.9);
  CHECK(!q1.teleports_by_target && !q2.teleports_by_target && q3.teleports_by_target);
  CHECK(!q1.sky_in_materials && !q2.sky_in_materials && q3.sky_in_materials);
  // Quake II's alone: the sky last, its box read, two pictures a second.
  CHECK(!q1.sky_last && q2.sky_last && !q3.sky_last && !rtcw.sky_last);
  CHECK(!q1.sky_by_box && q2.sky_by_box && !q3.sky_by_box);
  CHECK(q1.texture_rate == 0 && q2.texture_rate == 2 && q3.texture_rate == 0);
  // ... and its models' light: full from every side, and as much again down one fixed way.
  CHECK(q2.models.ambient == 1 && q2.models.shade == 1 && q2.models.fixed_way);
  CHECK(q2.models.back == 0.3f && q2.models.reach == 8192 && q2.models.way[0] == q2.models.way[1]);
  for (const cl::MapLook* m : {&q1, &q3, &rtcw})
    CHECK(m->models.ambient == 0.75f && m->models.shade == 0.6f && m->models.reach == 512 &&
          !m->models.fixed_way && m->models.back == 0 && m->models.fixed_shadow);
  // A torch in the game's own files is Quake's; a dark night's air is Wolfenstein's.
  CHECK(q1.lamps.own_torch && !q2.lamps.own_torch && !q3.lamps.own_torch && !rtcw.lamps.own_torch);
  CHECK(!q3.own_air && rtcw.own_air && rtcw.living.sky == 5 && q3.living.sky == 46);
  CHECK(q3.living.shadows == 1 && rtcw.living.shadows == 0);
}
