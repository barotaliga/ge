// THE PLAYER'S SETTINGS ON A HUB'S PAGE (docs/hub.md § Playing in a browser): the page keeps his
// config as the game's own cfg text, the same names the window's config has, and hands it to the
// game as it starts. A console with the settings a page heeds, bound to what draws and steers:
//
//   PageSettings set(watched.hud());        // or the play mode's own Hud
//   set.run(ge::web::page_config());        // before the first frame
//   for (line : page_commands()) set.run(line);              // a setting changed, a button
//   in.mouse.dx *= kPageCounts; turn_view(in, moves, set.controls, dt, view);
//   view = demo_view(s, set.fov_y(), t);  set.faders(synth);
//
// WHAT IT HEEDS: the shooter's controls (`sensitivity`, `m_invert`, `m_yaw`, `cl_run`), the camera
// (`fov`, `v_bob`), the HUD (`hud_style`, `viewsize`, `hud_`), the crosshair (`r_crosshair`, a dot
// until he picks another; `crosshair_`, and `crosshair_code` for a shared one), classic mode
// (`vid_classic`) and the picture's quality (`r_quality`; what both draw is page_look.hpp's), and
// `volume`, and whether the dead and their pieces lie about (`cl_deadbodyfilter`, `cl_gibfilter`),
// and the modern blood (`r_blood`).
// A whole config is welcome: a name the page has no use for, a bind or an exec is passed
// over in silence. The words a page's buttons send (`addbot`, `ready`) are the mode's: `words`
// gives them.
//
// A page's mouse moves in the browser's pixels, about 1.8 of the raw counts `sensitivity` is told
// in: `kPageCounts` a pixel, so a player's own number turns him in the browser as in the game.
//
// ge:summary A hub page's settings: the player's config text run on a console bound to the page
// ge:keywords web page settings config page_config sensitivity invert fov hud_style volume
// ge:keywords page-settings play-in-browser buttons addbot ready r_crosshair crosshair_code
// ge:keywords vid_classic r_quality cl_deadbodyfilter cl_gibfilter
// ge:skill console net shooter
// ge:test tests/shooters_edge_page_settings_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <initializer_list>
#include <string>
#include <string_view>

#include "audio/synth.hpp"
#include "camera/cvars.hpp"
#include "console/console.hpp"
#include "shooters_edge/client/view/present.hpp"
#include "shooters_edge/client/window/controls.hpp"
#include "shooters_edge/hud/layout.hpp"

namespace shooters_edge::client {

inline constexpr float kPageCounts = 1.8f;  // raw counts a browser pixel

class PageSettings {
 public:
  explicit PageSettings(hud::Hud& hud);  // `hud` outlives this
  PageSettings(const PageSettings&) = delete;
  PageSettings& operator=(const PageSettings&) = delete;

  // Lines of a config or a button's command, run now.
  void run(std::string_view text);
  // The commands `names` go to `line`, whole (`addbot expert`).
  void words(std::initializer_list<std::string_view> names,
             const std::function<void(const std::string& line)>& line);

  // The player's lens, rad, vertical.
  double fov_y() const;
  // Whether he wants each game as it first looked: `vid_classic 1`, or the picture's quality at 0,
  // in whichever order his config says them.
  bool classic() const { return classic_ || quality_ == 0; }
  // The picture's quality, 0 to 10 (menu/quality.hpp): the game's `r_quality`, here a setting.
  int quality() const { return quality_; }
  // The dead, and the pieces they burst into, left out of the picture.
  bool bodies_hidden() const { return bodies_hidden_; }
  bool gibs_hidden() const { return gibs_hidden_; }
  // r_blood: off, a hit shows the game's own specks alone.
  bool blood() const { return blood_; }
  // The camera's settings on a view played here.
  void apply(ViewState& view) const { apply_view_cvars(camera_, view); }
  // `volume` on the synth's faders.
  void faders(ge::audio::Synth& synth) const;

  ControlSettings controls;
  ge::console::Console console;

 private:
  ge::camera::CameraCvars camera_;
  double volume_ = 0;
  bool classic_ = false;
  bool bodies_hidden_ = false, gibs_hidden_ = false, blood_ = true;
  int32_t quality_ = 0;
};

}  // namespace shooters_edge::client
