// RETURN TO CASTLE WOLFENSTEIN'S SCREEN: what its own client draws over the world of a frame read
// by rtcw_demo_play.hpp, a recording's or a joined server's. The HUD, its crosshair and scopes, the
// messages and the fades; and in a scripted scene the camera's lens between two black bands.
//
// - The packs' HUD file, fonts, texts and sound scripts are read once for the game's files, and
//   again when they change; the texts and scripts are handed to every playback (`rtcw_play_files`).
// - The crosshair's size, place and colour come from the shared crosshair settings: a size of 1 is
//   the game's own 24 units.
// - Over a level that is played, not watched, its pages open (rtcw_window_pages.hpp), and the word
//   `notebook` opens the player's; a recording's level begins with nobody asked.
// - Between two snapshots the HUD's clock runs on with the window's, never back.
//
// ge:summary Return to Castle Wolfenstein's own screen: HUD, messages, fades, a scene's black bands
// ge:keywords rtcw game-screen rtcwgamescreen make_rtcw_screen letterbox cutscene-lens hud-window
// ge:skill ui shooter
// ge:test tests/rtcw_game_screen_test.cpp
#pragma once

#include <filesystem>
#include <memory>
#include <string_view>

#include "shooters_edge/client/game_screen.hpp"
#include "shooters_edge/rtcw/client/rtcw_hud_draw.hpp"
#include "shooters_edge/rtcw/client/rtcw_window_pages.hpp"

namespace shooters_edge::client {

struct RtcwDemoView;

class RtcwGameScreen final : public GameScreen {
 public:
  RtcwGameScreen(const ClientModule& m, const ScreenSetup& setup);

  void set_aside() override;
  void pictures(const ClassicPictures& pics) override;
  bool demo_fov_y(const DemoState& ds, double own, bool recording, int width, int height,
                  double& out) const override;
  bool draw_recorded(ge::ui::DrawList& dl, const DemoState& ds, const ge::hud::NetHistory* lag,
                     int unanswered, double t, int width, int height, std::string_view centre,
                     const ge::hud::CrosshairSettings* crosshair) override;
  bool draw_loading(ge::ui::DrawList& dl, std::string_view game, std::string_view map, int width,
                    int height) override;

  PageAsk page() const override { return pages.ask(); }
  bool page_input(const PageInput& in) override { return pages.input(in); }
  void draw_page(ge::ui::DrawList& dl, double t, int width, int height) override {
    pages.draw(dl, t, width, height);
  }

  hud::RtcwHudSwitches on;  // what the player turned on
  RtcwHudArt art;
  hud::RtcwHudOps ops;  // the list drawn last
  RtcwWindowPages pages;

 private:
  void open_files();
  int32_t clock(const RtcwDemoView& view, double t);

  const SearchPath* files_ = nullptr;
  const Screen2D* shared_2d_ = nullptr;
  std::filesystem::path cache_;
  bool opened_ = false;
  int32_t told_ms_ = 0;  // the newest snapshot's time, and the window's clock when it came
  double told_at_ = 0;
  ScreenGraph graph_;
};

std::unique_ptr<GameScreen> make_rtcw_screen(const ScreenSetup& setup);

}  // namespace shooters_edge::client
