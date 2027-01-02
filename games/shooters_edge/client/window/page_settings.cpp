// The player's settings on a hub's page (page_settings.hpp).
//
// ge:summary The page's console defined: its cvars, the config run on it, the faders
// ge:keywords web page settings config volume fov hud_style bus_gain
// ge:skill console net shooter
// ge:test tests/shooters_edge_page_settings_test.cpp
#include "shooters_edge/client/window/page_settings.hpp"

#include <cstdint>
#include <span>
#include <utility>

#include "audio/faders.hpp"
#include "hud/crosshair_code.hpp"
#include "shooters_edge/client/demos/demo_sound.hpp"
#include "shooters_edge/menu/quality.hpp"

namespace shooters_edge::client {

PageSettings::PageSettings(hud::Hud& hud) {
  console.set_sink([](std::string_view) {});  // the page has no console to read it on
  console.set_unknown([](const ge::console::Args&) { return true; });
  add_cvars(console, controls);
  add_view_camera_cvars(console.cvars(), camera_);
  hud.crosshair.style = 1;  // a dot, the same in every game on the hub
  hud.crosshair.colour = "255 255 255";
  hud::add_cvars(console, hud);
  // A number of the game's palette in a code is read as a grey: the page has no palette by here.
  ge::hud::add_crosshair_code_command(console, hud.crosshair,
                                      [] { return std::span<const uint8_t>(); }, {});
  {  // the status bar until the visitor picks another look, as the game opens
    ge::console::CvarLayer game(console.cvars(), "Quake");
    hud::add_game_look(console.cvars(), "Quake");
  }
  console.cvars().bind({.name = "volume",
                        .fallback = "0.7",
                        .flags = ge::console::kArchive,
                        .help = "The game's sound.",
                        .kind = ge::console::CvarKind::number,
                        .min = 0,
                        .max = 1,
                        .values = "0: silent; 0..1: that loudness (0.7 the default)"},
                       &volume_);
  console.cvars().bind({.name = "r_quality",
                        .fallback = std::to_string(menu::kQualityShipped),
                        .flags = ge::console::kArchive,
                        .help = "The picture's quality.",
                        .kind = ge::console::CvarKind::integer,
                        .min = 0,
                        .max = menu::kQualityLevels - 1,
                        .values = "0: the game as it first looked; 1..10: each more than the last "
                                  "(9 the default)",
                        .related = "vid_classic"},
                       &quality_);
  console.cvars().bind({.name = "cl_deadbodyfilter",
                        .flags = ge::console::kArchive,
                        .help = "Whether the dead are hidden once they have fallen.",
                        .kind = ge::console::CvarKind::boolean,
                        .values = "0: they lie where they fell (the default); 1: they are gone",
                        .related = "cl_gibfilter"},
                       &bodies_hidden_);
  console.cvars().bind({.name = "cl_gibfilter",
                        .flags = ge::console::kArchive,
                        .help = "Whether the pieces a body bursts into are hidden.",
                        .kind = ge::console::CvarKind::boolean,
                        .values = "0: they fly and lie about (the default); 1: none is drawn",
                        .related = "cl_deadbodyfilter"},
                       &gibs_hidden_);
  console.cvars().bind({.name = "r_blood",
                        .fallback = "1",
                        .flags = ge::console::kArchive,
                        .help = "Blood that sprays, splashes the walls and lies in pools.",
                        .kind = ge::console::CvarKind::boolean,
                        .values = "0: the game's own red specks of a hit alone; 1: it sprays and "
                                  "stays (the default)",
                        .related = "cl_gibfilter"},
                       &blood_);
  menu::add_classic(console);  // last: it holds what is registered above
  const auto moved = [this](const ge::console::Cvar&) {
    const ge::console::Cvar* c = console.cvars().find("vid_classic");
    classic_ = c != nullptr && c->on();
    menu::hold_classic(console.cvars(), classic());
  };
  console.cvars().on_change("vid_classic", moved);
  console.cvars().on_change("r_quality", moved);
}

void PageSettings::run(std::string_view text) {
  if (!text.empty()) console.execute(text);
}

void PageSettings::words(std::initializer_list<std::string_view> names,
                         const std::function<void(const std::string& line)>& line) {
  for (const std::string_view name : names)
    console.add_command(name, std::string(name) + ": Asks it of the match.",
                        [line](ge::console::Console&, const ge::console::Args& a) {
                          std::string said;
                          for (const std::string& word : a.words) {
                            if (!said.empty()) said += ' ';
                            said += word;
                          }
                          line(said);
                        });
}

double PageSettings::fov_y() const {
  ViewState v;
  apply_view_cvars(camera_, v);
  return v.row.fov_y;
}

void PageSettings::faders(ge::audio::Synth& synth) const {
  namespace au = ge::audio;
  // The hearings play at kDemoVolume, so `volume`'s default is their level.
  const float master = static_cast<float>(volume_) / kDemoVolume;
  for (const int bus : {au::kBusEffects, au::kBusVoices, au::kBusMusic, au::kBusAmbience})
    synth.bus_gain(bus, master);
}

}  // namespace shooters_edge::client
