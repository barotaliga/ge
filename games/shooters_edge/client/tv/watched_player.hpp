// THE PLAYER BEHIND THE VIEW on a hub's pages: the weapon he holds and the status bar he reads, in
// the game's own look, so a page shows what the window shows. The one a Watch or a Demo page
// follows (another one from the frame the watcher picks him), or the page's own player on a server
// it joined.
//
//   WatchedPlayer p;  p.open(files, game);          // a recording's game is known
//   create_world_draw(..., p.weapons(), ...);       // the held models go into the world
//   p.level(recording);                             // each new level; false: a joined server
//   hand = p.hand(state, view, t, dt);              // before the world is drawn; null: none
//   p.scores = tab_held;
//   bottom = p.bar(overlay, read, state, t, w, h);  // px the bar takes up from the bottom
//   view.shift_y = p.view_rise();                   // after it: the view stands over the bar
//
// A game whose files lack its weapons draws none; one whose recordings are drawn with a bar of its
// own (GameScreen::draw_recorded) draws that one.
//
// ge:summary A hub page's held weapon and status bar: the followed player's, or the joined one's
// ge:keywords web watch viewer held-weapon status-bar hud demo_status step_demo_held watched-player
// ge:keywords join play-here switch-player scoreboard tab dead crosshair view_rise
// ge:skill net shooter ui
// ge:test tests/shooters_edge_watched_player_test.cpp
#pragma once

#include <optional>
#include <span>
#include <string>
#include <vector>

#include "render/view.hpp"
#include "shooters_edge/client/content/classic_pictures.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/held/held.hpp"
#include "shooters_edge/client/hud/screen_2d.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/module/game_screen.hpp"
#include "shooters_edge/hud/layout.hpp"
#include "shooters_edge/menu/classic_art.hpp"
#include "shooters_edge/menu/scoreboard.hpp"
#include "ui/draw.hpp"

namespace shooters_edge::client {

class WatchedPlayer {
 public:
  // The weapons and pictures of `game` in `files` (outliving this), read once a game.
  void open(const SearchPath& files, const GameAdapter& game);
  void forget() { game_.clear(); }  // the next `open` reads them again
  void level(bool recording = true);
  std::span<const ge::viewmodel::HeldModel> weapons() const { return weapons_; }
  // His weapon at `view`; null while he holds none, is dead or the level has ended.
  const view::HandFrame* hand(const DemoState& s, const ge::render::FrameView& view, double t,
                              double dt);
  // The scores key held (TAB), for the frames drawn from here on.
  bool scores = false;
  // His bar into `overlay`: `read` the last frame read, `s` the one drawn, then the game's own
  // scoreboard while the scores key is held, he is dead or the match has ended
  // (scores.hpp's `watched_scores_screen`), and its own screen at a level's end. His crosshair with
  // them, as the page's settings have it (`hud().crosshair`), on the point his shots fly to. How
  // far the bar reaches up from the bottom, px (0 in an intermission, which has no bar).
  float bar(ge::ui::DrawList& overlay, const DemoState& read, const DemoState& s, double t,
            int width, int height);
  // How far the view stands up over the bar just drawn (FrameView::shift_y): 0 under a game's own
  // bar, which covers the view, and where no bar is.
  double view_rise() const { return rise_; }
  hud::Hud& hud() { return hud_; }                  // the shared bars' settings (page_settings.hpp)
  view::ViewSettings& held() { return settings_; }  // how his weapon moves (page_look.hpp)

 private:
  std::string game_;  // the profile's id the rest is of
  std::vector<ge::viewmodel::HeldModel> weapons_;
  bool at_eye_ = false;
  HeldState held_;
  view::ViewSettings settings_;
  view::HandFrame hand_;
  hud::Hud hud_ = hud::make_hud();
  double rise_ = 0;
  hud::HudArt art_;
  menu::ClassicArt menu_art_;  // the pictures its boards and its level screens are drawn in
  menu::BoardView board_;
  GameScreens screens_;
  Screen2D screen_2d_;
  ScreenGraph graph_;
};

}  // namespace shooters_edge::client
