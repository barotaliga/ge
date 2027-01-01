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
    } else if (page.console.commands().contains(r.name)) {
      s.page_settings.push_back(std::move(r));  // a line to run, with no value of its own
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

  row = {};
  row.name = "r_crosshair", row.label = "Crosshair", row.kind = Row::Kind::choice;
  row.about = "The same ten as in the game.";
  for (int32_t i = 1; i <= ge::hud::kCrosshairStyles; i++)
    row.choices.emplace_back(std::to_string(i), ge::hud::crosshair_style_name(i));
  row.choices.emplace_back("0", "The game's own");
  add(row);

  row = {};
  row.name = "crosshair_color", row.label = "Crosshair colour", row.kind = Row::Kind::choice;
  row.choices = {{"255 255 255", "White"}, {"0 255 0", "Green"}, {"0 255 255", "Cyan"},
                 {"255 255 0", "Yellow"},  {"255 64 64", "Red"}, {"255 0 255", "Magenta"}};
  add(row);

  row = {};
  row.name = "crosshair_size", row.label = "Crosshair size";
  row.min = 0.5, row.max = 3, row.step = 0.1;
  add(row);

  row = {};
  row.name = "crosshair_code", row.label = "Crosshair code", row.kind = Row::Kind::text;
  row.about = "A friend's crosshair: paste its code. Empty: the one picked above.";
  add(row);

  row = {};
  row.name = "r_quality", row.label = "Picture quality";
  row.min = 0, row.max = menu::kQualityLevels - 1, row.step = 1;
  row.about = "0 is the original picture. Lower it if the game runs slowly.";
  row.along = {{.when = "0", .name = "vid_classic", .value = "1"},
               {.when = "0", .other = true, .name = "vid_classic", .value = "0"}};
  add(row);

  row = {};
  row.name = "vid_classic", row.label = "Classic graphics", row.kind = Row::Kind::toggle;
  row.about = "Each game as it first looked, with its own crosshair: the same as quality 0.";
  row.along = {{.when = "1", .name = "r_quality", .value = "0"},
               {.when = "0",
                .name = "r_quality",
                .value = std::to_string(menu::kQualityShipped),
                .was = "0"}};
  add(row);

  s.page_add_bot = "addbot";
  s.page_ready = "ready";
  s.page_break = "break";
}

}  // namespace shooters_edge::hub
