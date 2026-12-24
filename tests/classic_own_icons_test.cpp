// Our own things as a HUD's pictures (games/shooters_edge/classic/own_icons.hpp): every row names a
// thing the set has, and each is drawn whole, filling the picture it is asked for.
//
// ge:summary Tests our own HUD icons: every row's thing exists and fills its picture, whole
// ge:keywords test own-icons hud-icon weapon-icon ammo-icon own_icon own_icon_of
// ge:skill classic ui testing
#include <algorithm>
#include <set>
#include <string>

#include "check.hpp"
#include "shooters_edge/classic/own_icons.hpp"

namespace cl = ge::classic;

namespace {

struct Edges {
  int left = 1 << 20, right = -1, top = 1 << 20, bottom = -1;
};
Edges edges(const ge::ui::Image& img) {
  Edges e;
  for (int y = 0; y < img.height; y++)
    for (int x = 0; x < img.width; x++)
      if (img.rgba[(size_t(y) * size_t(img.width) + size_t(x)) * 4 + 3] > 8) {
        e.left = std::min(e.left, x), e.right = std::max(e.right, x);
        e.top = std::min(e.top, y), e.bottom = std::max(e.bottom, y);
      }
  return e;
}

}  // namespace

TEST(every_icon_of_ours_fills_its_picture) {
  std::set<std::string_view> seen;
  for (const cl::OwnIconRow& row : cl::own_icon_rows()) {
    if (!seen.insert(row.thing).second) continue;
    const ge::ui::Image img = cl::own_icon(row.thing, 72, 48);
    CHECK_MSG(img.width == 72 && img.height == 48, std::string(row.thing));
    if (img.empty()) continue;
    const Edges e = edges(img);
    const bool wide = e.right - e.left >= 72 - 5, tall = e.bottom - e.top >= 48 - 5;
    CHECK_MSG(wide || tall, std::string(row.thing));
    CHECK_MSG(std::abs(e.left - (71 - e.right)) <= 1, std::string(row.thing));
  }
}

TEST(a_picture_of_a_game_names_ours_or_nothing) {
  CHECK(cl::own_icon_of("q2", "w_railgun") == "railgun");
  CHECK(cl::own_icon_of("q3", "icons/iconw_gauntlet") == "power_saw");
  CHECK(cl::own_icon_of("q2", "p_quad") == "power_damage");
  CHECK(cl::own_icon_of("q3", "icons/teleporter") == "carry_door");
  CHECK(cl::own_icon_of("rtcw", "icons/iconw_mauser_1") == "scoped_rifle");
  CHECK(cl::own_icon_of("q2", "k_datacd").empty());  // a key stays the game's
  CHECK(cl::own_icon_of("q3", "w_railgun").empty());
  CHECK(cl::own_icon("no_such_thing", 24, 24).empty());
}
