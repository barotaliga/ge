// games/shooters_edge/client/window/page_settings.hpp: a player's whole config run on a hub's page
// sets what the page heeds and passes over the rest, and a button's line reaches the match.
//
// ge:summary Test: a config run on a hub page's settings, and the buttons' words
// ge:keywords test web page settings config sensitivity m_invert fov hud_style addbot
// ge:skill console net testing
#include "shooters_edge/client/window/page_settings.hpp"

#include <string>
#include <vector>

#include "check.hpp"
#include "hub/spec.hpp"
#include "shooters_edge/hub/settings.hpp"

namespace cl = shooters_edge::client;
namespace hud = shooters_edge::hud;

TEST(a_whole_config_sets_what_a_page_heeds_and_no_more) {
  hud::Hud h = hud::make_hud();
  cl::PageSettings set(h);
  const double lens = set.fov_y();
  CHECK(set.controls.sensitivity == 3 && !set.controls.invert);
  CHECK(hud::look_from(h.look) == hud::Look::classic);
  set.run(
      "// my config\nbind w +forward\nsensitivity \"5.5\"\nm_invert 1\nexec autoexec.cfg\n"
      "vid_width 1920\nfov 125\nhud_style modern\nr_no_such_name 4\nvolume 0.2\n");
  CHECK(set.controls.sensitivity == 5.5 && set.controls.invert);
  CHECK(set.fov_y() > lens);
  CHECK(hud::look_from(h.look) == hud::Look::modern);
  set.run("sensitivity 2");  // a setting changed on another tab
  CHECK(set.controls.sensitivity == 2 && set.controls.invert);
  set.run("");
}

TEST(a_buttons_line_goes_whole_to_the_match) {
  hud::Hud h = hud::make_hud();
  cl::PageSettings set(h);
  std::vector<std::string> said;
  set.words({"addbot", "ready", "break"}, [&](const std::string& l) { said.push_back(l); });
  set.run("addbot expert");
  set.run("ready\nbreak\n");
  CHECK((said == std::vector<std::string>{"addbot expert", "ready", "break"}));
}

TEST(the_hubs_rows_are_settings_the_page_takes_at_its_own_defaults) {
  ge::hub::HubSpec spec;
  shooters_edge::hub::fill_page_settings(spec);
  CHECK(spec.page_settings.size() == 5);  // every row's name is known to the page
  hud::Hud h = hud::make_hud();
  cl::PageSettings set(h);
  for (const ge::hub::HubSetting& r : spec.page_settings) {
    CHECK(!r.value.empty());
    for (const auto& [value, label] : r.choices) {
      set.run(r.name + " " + value);
      CHECK_MSG(set.console.cvars().find(r.name)->value == value, r.name + " " + value);
    }
  }
  CHECK(spec.page_add_bot == "addbot" && spec.page_ready == "ready" && spec.page_break == "break");
}
