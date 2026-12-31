// The hub's Settings page for this game (settings.hpp).
//
// ge:summary Shooter's Edge's Settings rows made, their defaults off the page's own console
// ge:keywords hub settings page_settings defaults addbot ready break
// ge:skill net console
// ge:test tests/shooters_edge_page_settings_test.cpp
#include "shooters_edge/hub/settings.hpp"

#include <utility>

#include "shooters_edge/client/window/page_settings.hpp"
#include "shooters_edge/hud/layout.hpp"

namespace shooters_edge::hub {

void fill_page_settings(ge::hub::HubSpec& s) {
  using Row = ge::hub::HubSetting;
  hud::Hud hud = hud::make_hud();
  client::PageSettings page(hud);
  const auto add = [&](Row r) {
    if (const ge::console::Cvar* v = page.console.cvars().find(r.name)) {
      r.value = v->value;
      s.page_settings.push_back(std::move(r));
    }
  };
  Row row;
  row.name = "sensitivity", row.label = "Mouse sensitivity";
  row.min = 0.5, row.max = 12, row.step = 0.1;
  row.about = "The same number as in the game.";
  add(row);

  row = {};
  row.name = "m_invert", row.label = "Invert mouse", row.kind = Row::Kind::toggle;
  row.about = "Push the mouse forward to look down.";
  add(row);

  row = {};
  row.name = "fov", row.label = "Field of view";
  row.min = 70, row.max = 130, row.step = 1;
  add(row);

  row = {};
  row.name = "volume", row.label = "Volume", row.step = 0.05;
  add(row);

  row = {};
  row.name = "hud_style", row.label = "HUD", row.kind = Row::Kind::choice;
  row.about = "In Quake. Quake II and Quake III Arena show their own.";
  row.choices = {{"classic", "Classic status bar"},
                 {"modern", "Modern"},
                 {"compact", "Compact"},
                 {"arena", "Arena"},
                 {"tactical", "Tactical"},
                 {"minimal", "Minimal"}};
  add(row);

  s.page_add_bot = "addbot";
  s.page_ready = "ready";
  s.page_break = "break";
}

}  // namespace shooters_edge::hub
