// The hub's Settings page for this game (settings.hpp).
//
// ge:summary Shooter's Edge's Settings rows made, their defaults off the page's own console
// ge:keywords hub settings page_settings defaults addbot ready break
// ge:skill net console
// ge:test tests/shooters_edge_page_settings_test.cpp
#include "shooters_edge/hub/settings.hpp"

#include <cstdint>
#include <string>
#include <utility>

#include "hud/crosshair.hpp"
#include "shooters_edge/client/window/page_settings.hpp"
#include "shooters_edge/hud/layout.hpp"
#include "shooters_edge/menu/quality.hpp"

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
  // The few a visitor changes: everything else comes with his own config, uploaded below them.
  Row row;
  row.name = "hud_style", row.label = "HUD", row.kind = Row::Kind::choice;
  row.about = "In Quake. Quake II and Quake III Arena show their own.";
  row.choices = {{"classic", "Classic status bar"},
                 {"modern", "Modern"},
                 {"compact", "Compact"},
                 {"arena", "Arena"},
                 {"tactical", "Tactical"},
                 {"minimal", "Minimal"}};
  add(row);

  row = {};
  row.name = "r_crosshair", row.label = "Crosshair", row.kind = Row::Kind::choice;
  for (const int32_t i : {1, 2, 3, 5})
    row.choices.emplace_back(std::to_string(i), ge::hud::crosshair_style_name(i));
  add(row);

  row = {};
  row.name = "r_quality", row.label = "Picture quality";
  row.min = 0, row.max = menu::kQualityLevels - 1, row.step = 1;
  row.about = "Lower it if the game runs slowly.";
  row.along = {{.when = "0", .name = "vid_classic", .value = "1", .was = ""},
               {.when = "0", .other = true, .name = "vid_classic", .value = "0", .was = ""}};
  add(row);

  row = {};
  row.name = "vid_classic", row.label = "Classic look", row.kind = Row::Kind::toggle;
  row.about = "Each game as it first looked: its own crosshair, nothing upscaled.";
  row.along = {{.when = "1", .name = "r_quality", .value = "0", .was = ""},
               {.when = "0",
                .name = "r_quality",
                .value = std::to_string(menu::kQualityShipped),
                .was = "0"}};
  add(row);

  row = {};
  row.name = "sensitivity", row.label = "Mouse sensitivity";
  row.min = 0.5, row.max = 12, row.step = 0.1;
  row.about = "The same number as in the game.";
  add(row);

  s.page_add_bot = "addbot";
  s.page_ready = "ready";
  s.page_break = "break";
}

}  // namespace shooters_edge::hub
