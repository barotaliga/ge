// RETURN TO CASTLE WOLFENSTEIN'S SCREEN: what its own client draws over the world of a frame read
// by rtcw_demo_play.hpp, a recording's or a joined server's. The HUD, its crosshair and scopes, the
// messages and the fades; and in a scripted scene the camera's lens between two black bands.
//
// - The packs' HUD file, fonts, texts and sound scripts are read once for the game's files, and
//   again when they change; the texts and scripts are handed to every playback (`rtcw_play_files`).
// - The crosshair's size, place and colour come from the shared crosshair settings: a size of 1 is
//   the game's own 24 units. Another game's marks (`cr_crosshair`) stand in for the game's ten, the
//   one its own setting (`cg_drawCrosshair`) numbers, for as long as the window hands them over.
// - Over a level that is played, not watched, its pages open (rtcw_window_pages.hpp), and the word
//   `notebook` opens the player's; a recording's level begins with nobody asked.
// - The music is what the server directs (rtcw_music.hpp), its fades those of every sound.
// - A view smaller than the screen (`viewsize`) has the packs' tile round it.
// - Between two snapshots the HUD's clock runs on with the window's, never back.
//
// ge:summary Return to Castle Wolfenstein's own screen: HUD, messages, fades, a scene's black bands
// ge:keywords rtcw game-screen rtcwgamescreen make_rtcw_screen letterbox cutscene-lens hud-window
// ge:skill ui shooter
// ge:test tests/rtcw_game_screen_test.cpp
#pragma once

#include <array>
#include <filesystem>
#include <memory>
#include <string_view>

#include "gen3/lag_graph.hpp"
#include "shooters_edge/client/classic_pictures.hpp"
#include "shooters_edge/client/game_screen.hpp"
#include "shooters_edge/rtcw/client/rtcw_hud_draw.hpp"
#include "shooters_edge/rtcw/client/rtcw_match_screen.hpp"
#include "shooters_edge/rtcw/client/rtcw_match_window.hpp"
#include "shooters_edge/rtcw/client/rtcw_music.hpp"
#include "shooters_edge/rtcw/client/rtcw_window_pages.hpp"

namespace shooters_edge::client {

struct RtcwDemoView;

class RtcwGameScreen final : public GameScreen {
 public:
  RtcwGameScreen(const ClientModule& m, const ScreenSetup& setup);

  void set_aside() override;
  void pictures(const ClassicPictures& pics) override;
  // The other games' packs: what their weapons are heard and pictured with (`sv_wear`).
  void remix_reset(const RemixFiles& remix) override;
  bool demo_fov_y(const DemoState& ds, double own, bool recording, int width, int height,
                  double& out) const override;
  bool draw_recorded(ge::ui::DrawList& dl, const DemoState& ds, const ge::hud::NetHistory* lag,
                     int unanswered, double t, int width, int height, std::string_view centre,
                     const ge::hud::CrosshairSettings* crosshair) override;
  bool draw_loading(ge::ui::DrawList& dl, std::string_view game, std::string_view map, int width,
                    int height) override;

  bool draw_joining(ge::ui::DrawList& dl, const JoinShown& shown, double t, int width,
                    int height) override;

  void scores_key(bool held) override { match.scores_key = held; }
  PageAsk page() const override { return match_pages.ask().up ? match_pages.ask() : pages.ask(); }
  bool page_input(const PageInput& in) override {
    return match_pages.ask().up ? match_pages.input(in) : pages.input(in);
  }
  void draw_page(ge::ui::DrawList& dl, double t, int width, int height) override {
    match_pages.draw(dl, t, width, height);
    pages.draw(dl, t, width, height);
  }

  // The whole screen once a level is over.
  int view_size() const override { return level_over_ ? 100 : view_share; }
  ViewRect view_box(int width, int height) const override {
    return match_pages.view_box(width, height);
  }
  bool direct_music(const MusicHear& hear, MusicAsk& ask) override;

  hud::RtcwHudSwitches on;  // what the player turned on
  int view_share = 100;     // the view's share of the screen, a border round the rest
  RtcwHudArt art;
  hud::RtcwHudOps ops;  // the list drawn last
  RtcwWindowPages pages;
  RtcwMatchScreen match;  // a multiplayer match's share of the HUD
  RtcwMatchWindow match_pages;

 private:
  void open_files();
  void tell_language_files() const;
  // The lent mark that crosshair setting `n` picks, its picture put among the HUD's; null: none.
  const hud::RtcwLentMark* lent_mark(int32_t n);
  int32_t clock(const RtcwDemoView& view, double t);
  int32_t frames_a_second(double t);
  // A joined match's connection, watched each frame and drawn when asked for or when it is silent.
  void draw_connection(const RtcwDemoView& view, const ge::hud::NetHistory& net, int unanswered,
                       double t, int width, int height);

  const SearchPath* files_ = nullptr;
  const Screen2D* shared_2d_ = nullptr;
  const std::map<std::string, std::string>* binds_ = nullptr;
  ge::console::Console* console_ = nullptr;
  std::shared_ptr<const SearchPath> worn_files_;  // null: no other game's are open
  std::filesystem::path cache_;
  bool own_things_ = false;    // the bar shows ours (rtcw_own_pictures.hpp)
  CrosshairMarks lent_marks_;  // another game's crosshairs; empty: the game's own
  hud::RtcwLentMark lent_;     // the one of them drawn
  bool opened_ = false, level_over_ = false;
  int32_t told_ms_ = 0;  // the newest snapshot's time, and the window's clock when it came
  double told_at_ = 0;
  RtcwMusicPlayer music_;
  std::array<double, 4> drawn_at_{};  // the last frames', on the window's clock
  size_t frames_ = 0;
  ScreenGraph graph_;
  ge::gen3::LagFeed line_;                  // the connection's last packets and frames
  int32_t line_ms_ = 0, line_client_ = -1;  // the newest snapshot it saw, and whose
};

std::unique_ptr<GameScreen> make_rtcw_screen(const ScreenSetup& setup);

}  // namespace shooters_edge::client
