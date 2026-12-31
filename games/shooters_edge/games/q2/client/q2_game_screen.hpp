// QUAKE II'S OWN SCREEN (client/module/game_screen.hpp): its status bar run from its rules' layout
// program (q2_bar.hpp), the same bar over the classic status while the classic rules wear its
// things (q2_worn_bar.hpp), and its own 2D settings (q2_view.hpp's Q2Screen), which its layer
// binds.
//
// ge:summary Quake II's own screen: its bar, its worn bar over the classic status, its 2D settings
// ge:keywords q2 game-screen q2-bar worn-bar q2_screen_of make_q2_screen
// ge:skill ui shooter
// ge:test tests/shooters_edge_game_module_test.cpp
#pragma once

#include <memory>
#include <span>

#include "shooters_edge/client/module/game_screen.hpp"
#include "shooters_edge/games/q2/client/q2_bar.hpp"
#include "shooters_edge/games/q2/client/q2_view.hpp"
#include "shooters_edge/games/q2/client/q2_worn_bar.hpp"

namespace shooters_edge::client {

class Q2GameScreen final : public GameScreen {
 public:
  Q2GameScreen(const ClientModule& m, const ScreenSetup& setup);

  Q2Screen screen;  // its 2D settings (q2_cvars.cpp binds them while it is loaded)
  Q2Bar bar;        // its own bar
  WornHud worn;     // its bar over the classic status, and the classic pictures over its player

  void set_aside() override;
  void pictures(const ClassicPictures& pics) override;
  void remix_reset(const RemixFiles& remix) override;
  bool layout_up() const override { return bar.layout_up; }
  void help_key(int f1) override { bar.f1 = f1; }
  int view_size() const override { return screen.viewsize; }
  bool demo_fov_y(const DemoState& ds, double own, bool recording, int width, int height,
                  double& out) const override;
  bool draw_over(ge::ui::DrawList& dl, const WornOver& over, int width, int height) override;
  bool draw_recorded(ge::ui::DrawList& dl, const DemoState& ds, const ge::hud::NetHistory* lag,
                     int unanswered, double t, int width, int height, std::string_view centre,
                     const ge::hud::CrosshairSettings* crosshair) override;
  bool draw_listen(ge::ui::DrawList& dl, const server::RulesRunner* rules, const SearchPath& files,
                   const RemixFiles& remix, const hud::Status& st, bool match,
                   const ge::hud::CrosshairSettings* crosshair, std::string_view centre, double t,
                   int width, int height) override;
  const ge::ui::Image* chat_font() override;
  int chat_scale(int width, int height) const override;
  const hud::HudArt* worn_art(const server::RulesRunner* rules) const override;

 private:
  const RulesView* view_;  // the shared rules' view (its cl_adjustfov)
  Q2Bar* last_ = nullptr;  // the bar drawn last: the chat lines are written in its letters
};

// Quake II's screen among `screens` (the window's), or null when it has none.
Q2GameScreen* q2_screen_of(std::span<const std::unique_ptr<GameScreen>> screens);

// Quake II's row's make_screen.
std::unique_ptr<GameScreen> make_q2_screen(const ScreenSetup& setup);

}  // namespace shooters_edge::client
