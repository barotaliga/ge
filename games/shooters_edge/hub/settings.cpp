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
#include "net/packet.hpp"
#include "shooters_edge/client/window/page_settings.hpp"
#include "shooters_edge/hub/installs.hpp"
#include "shooters_edge/hub/plays.hpp"
#include "shooters_edge/hud/layout.hpp"
#include "shooters_edge/menu/quality.hpp"
#include "shooters_edge/net/shared_masters.hpp"

namespace shooters_edge::hub {

ge::hub::HubSpec plain_spec() {
  ge::hub::HubSpec s;
  s.game = "Shooter's Edge";
  s.id = "shooters_edge";
  s.protocol = ge::net::protocol_id("shooters_edge", 1);
  s.http_port = 28080;
  // Every game built in: its servers in its own protocol, the masters its install names, its files
  // and maps (hub/plays.hpp).
  s.plays = hub_plays();
  for (const ge::hub::HubGame& g : s.plays) s.games.push_back(g.id);
  // The masters every program shares: the player's servers folder and those each game ships, as
  // the window's JOIN A GAME asks them.
  s.data_folder = [] { return hub_data_folders().root; };
  s.shipped = net::shipped_masters();
  // This machine: a hosted match's and a dedicated server's ports (QuakeWorld's six, Quake II's,
  // Quake III Arena's).
  s.local_servers = "127.0.0.1:27500-27505 127.0.0.1:27910 127.0.0.1:27960";
  return s;
}

const ge::hub::HubSpec& settings_spec() {
  static const ge::hub::HubSpec spec = plain_spec();
  return spec;
}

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
  row.about = "In Quake. The other games show their own.";
  row.pictures = true;
  row.games = {"q1"};
  row.choices = {{"classic", "Classic status bar"},
                 {"modern", "Modern"},
                 {"compact", "Compact"},
                 {"arena", "Arena"},
                 {"tactical", "Tactical"},
                 {"minimal", "Minimal"}};
  add(row);

  row = {};
  row.name = "r_crosshair", row.label = "Crosshair", row.kind = Row::Kind::choice;
  row.pictures = true;
  row.off_by = "vid_classic";
  for (const int32_t i : {1, 2, 3, 5})
    row.choices.emplace_back(std::to_string(i), ge::hud::crosshair_style_name(i));
  add(row);

  row = {};
  row.name = "r_quality", row.label = "Picture quality";
  row.min = 1, row.max = menu::kQualityLevels - 1, row.step = 1;
  row.about = "Lower it if the game runs slowly.";
  row.off_by = "vid_classic";
  add(row);

  row = {};
  row.name = "vid_classic", row.label = "Classic look", row.kind = Row::Kind::toggle;
  row.about = "Each game as it first looked: its own crosshair, nothing upscaled.";
  // A config that says quality 0 is classic too: turned off here, it gets a picture to look at.
  row.along = {{.when = "0",
                .name = "r_quality",
                .value = std::to_string(menu::kQualityShipped),
                .was = "0"}};
  add(row);

  // One row for both settings, on while the dead are drawn.
  row = {};
  row.name = "cl_deadbodyfilter", row.label = "Dead bodies and gibs", row.kind = Row::Kind::toggle;
  row.off = "1", row.on = "0";
  row.along = {{.when = "0", .name = "cl_gibfilter", .value = "0", .was = ""},
               {.when = "1", .name = "cl_gibfilter", .value = "1", .was = ""}};
  add(row);

  // The modern blood; the game's own specks always show that a shot hit.
  row = {};
  row.name = "r_blood", row.label = "Modern blood", row.kind = Row::Kind::toggle;
  row.about = "Off, you still see the game's own blood when you hit.";
  row.off_by = "vid_classic";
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
