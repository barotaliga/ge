// Classic enhance built in or left out (GE_PLUGINS_OFF=classicenhance): with it, the window's
// picture registers its switches, r_enhance and their levels, and the menu has CLASSIC ENHANCED and
// QUALITY; without it, none of those settings exist, r_enhance reads off so every switch is off,
// and neither page nor row is built.
//
// ge:summary Tests classic enhance built in or left out: its settings and menu rows come and go
// ge:keywords test classicenhance module plugins-off se_classic_enhance r_enhance menu settings
// ge:skill classicenhance testing
#include <string>

#include "check.hpp"
#include "classic/enhance_switches.hpp"
#include "console/console.hpp"
#include "shooters_edge/app/look.hpp"
#include "shooters_edge/menu/main_menu.hpp"

namespace gc = ge::console;

TEST(classic_enhance_settings_are_there_only_when_it_is_built) {
  shooters_edge::look::Picture picture;
  gc::Console con;
  shooters_edge::look::add_picture_cvars(con, picture);
  const bool built = SE_CLASSIC_ENHANCE != 0;
  CHECK(con.cvars().find("r_look") != nullptr);  // the look's own, either way
  CHECK((con.cvars().find("r_enhance") != nullptr) == built);
  CHECK((con.cvars().find("r_water_quality") != nullptr) == built);
  for (const ge::classic::SwitchSpec& s : ge::classic::switches())
    CHECK_MSG((con.cvars().find(s.id) != nullptr) == built, std::string(s.id));
  ge::classic::look::apply_enhance(picture, con.cvars());
  if (!built) {
    CHECK(!picture.enhance);
    for (const ge::classic::SwitchSpec& s : ge::classic::switches())
      CHECK_MSG(!(picture.ce.*s.field), std::string(s.id) + " reads on with no classic enhance");
  }
}

TEST(classic_enhance_pages_are_built_only_when_it_is_built) {
  const bool built = SE_CLASSIC_ENHANCE != 0;
  ge::ui::Menu m = shooters_edge::menu::build_menu();
  CHECK((m.page("enhanced") != nullptr) == built);
  ge::ui::Page* options = m.page("options");
  CHECK(options != nullptr);
  if (options != nullptr) CHECK((options->find("classic") != nullptr) == built);
  ge::ui::Page* video = m.page("video");
  if (video != nullptr) CHECK((video->find("r_quality") != nullptr) == built);
}
