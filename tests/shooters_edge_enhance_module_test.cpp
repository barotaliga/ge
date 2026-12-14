// Classic enhance built in or left out (SE_MODULES; `-DSE_MODULES=` leaves it out): with it, the
// window's picture registers its switches, r_enhance and their levels, and the menu has QUALITY on
// VIDEO (classic enhance has no page of its own); without it, none of those settings
// exist, r_enhance reads off so every switch is off, QUALITY is not built and the look's settings
// start at QUALITY 0's.
//
// ge:summary Tests classic enhance built in or left out: its settings and menu rows come and go
// ge:keywords test classicenhance module plugins-off se_classic_enhance r_enhance menu settings
// ge:keywords hold_level_zero quality-zero
// ge:skill classicenhance testing
#include <string>

#include "check.hpp"
#include "console/console.hpp"
#include "shooters_edge/app/look.hpp"
#include "shooters_edge/classic/enhance_switches.hpp"
#include "shooters_edge/menu/main_menu.hpp"
#include "shooters_edge/menu/quality.hpp"
#include "shooters_edge/view/hand.hpp"

namespace gc = ge::console;

TEST(classic_enhance_settings_are_there_only_when_it_is_built) {
  shooters_edge::look::Picture picture;
  gc::Console con;
  shooters_edge::look::add_picture_cvars(con, picture);
  const bool built = SE_CLASSIC_ENHANCE != 0;
  CHECK(con.cvars().find("vid_classic") != nullptr);  // the look's own, either way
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

TEST(classic_enhance_has_only_quality_in_the_menu) {
  const bool built = SE_CLASSIC_ENHANCE != 0;
  ge::ui::Menu m = shooters_edge::menu::build_menu();
  CHECK(m.page("enhanced") == nullptr);  // no page of its own, built or not
  ge::ui::Page* options = m.page("options");
  CHECK(options != nullptr);
  if (options != nullptr) CHECK(options->find("classic") == nullptr);
  ge::ui::Page* video = m.page("video");
  CHECK(video != nullptr);
  if (video != nullptr) CHECK((video->find("r_quality") != nullptr) == built);
}

// Without classic enhance the picture's settings start where QUALITY 0 puts them (the picture's
// size aside, which keeps the window's): the game looks as it first did.
TEST(without_classic_enhance_the_look_starts_at_quality_zero) {
  shooters_edge::look::Picture picture;
  gc::Console con;
  shooters_edge::look::add_picture_cvars(con, picture);
  shooters_edge::view::ViewSettings held;  // the weapon switch's time is a row too
  shooters_edge::view::add_view_cvars(con.cvars(), held);
#if SE_CLASSIC_ENHANCE
  shooters_edge::menu::add_quality(con);
  con.execute("r_quality 0");
  con.execute("r_scale 1");
#else
  shooters_edge::menu::hold_level_zero(con);
  CHECK(con.cvars().find("r_quality") == nullptr);
  CHECK(con.cvars().find("r_scale")->value == "1");
#endif
  for (const gc::PresetRow& r : shooters_edge::menu::quality_table().rows) {
    const gc::Cvar* c = con.cvars().find(r.cvar);
    if (c == nullptr || r.cvar.starts_with("r_scale")) continue;
    CHECK_MSG(c->value == gc::preset_value(r, 0), std::string(r.cvar) + " = " + c->value);
  }
  CHECK(con.cvars().find("vid_classic")->value == "1" && picture.classic);
}
