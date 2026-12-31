// The player's settings on a hub's page (page_settings.hpp).
//
// ge:summary The page's console defined: its cvars, the config run on it, the faders
// ge:keywords web page settings config volume fov hud_style bus_gain
// ge:skill console net shooter
// ge:test tests/shooters_edge_page_settings_test.cpp
#include "shooters_edge/client/window/page_settings.hpp"

#include <utility>

#include "audio/faders.hpp"
#include "shooters_edge/client/demos/demo_sound.hpp"

namespace shooters_edge::client {

PageSettings::PageSettings(hud::Hud& hud) {
  console.set_sink([](std::string_view) {});  // the page has no console to read it on
  console.set_unknown([](const ge::console::Args&) { return true; });
  add_cvars(console, controls);
  add_view_camera_cvars(console.cvars(), camera_);
  hud::add_cvars(console, hud);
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
