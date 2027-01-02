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
#include <optional>
#include <string_view>

#include "gen3/lag_graph.hpp"
#include "shooters_edge/client/content/classic_pictures.hpp"
#include "shooters_edge/client/module/game_screen.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_hud_draw.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_lent_bar.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_match_screen.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_match_window.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_music.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_over_status.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_window_pages.hpp"
#include "shooters_edge/hud/art.hpp"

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
  // A match's "following" and the name, or SPECTATOR.
  bool says_watched() const override { return says_watched_; }
  // The bar of the game whose things are worn, which stands in for this game's own numbers.
  const WornOver* worn_over() const override { return over_.status != nullptr ? &over_ : nullptr; }
  // This game's bar over the played game's player who wears its things (rtcw_lent_bar.hpp).
  bool draw_listen(ge::ui::DrawList& dl, const server::RulesRunner* rules, const SearchPath& files,
                   const RemixFiles& remix, const hud::Status& st, bool match,
                   const ge::hud::CrosshairSettings* crosshair, std::string_view centre, double t,
                   int width, int height) override;
  // The same bar over a player told by another game's own screen.
  bool draw_over(ge::ui::DrawList& dl, const WornOver& over, int width, int height) override;
  bool draw_loading(ge::ui::DrawList& dl, std::string_view game, std::string_view map, int width,
                    int height) override;

  bool draw_joining(ge::ui::DrawList& dl, const JoinShown& shown, double t, int width,
                    int height) override;

  void scores_key(bool held) override { match.scores_key = held; }
  PageAsk page() const override {
    PageAsk ask = match_pages.ask().up ? match_pages.ask() : pages.ask();
    ask.own_pointer = !pointer_worn;
    return ask;
  }
  bool page_input(const PageInput& in) override {
    return match_pages.ask().up ? match_pages.input(in) : pages.input(in);
  }
  void draw_page(ge::ui::DrawList& dl, double t, int width, int height) override {
    match_pages.pointed = pages.pointed = !pointer_worn;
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
  // A match's recording watched from the campaign's window is drawn with the match's packs, and the
  // other way round.
  void follow_program(bool of_match);
  void tell_language_files() const;
  // The lent mark that crosshair setting `n` picks, its picture put among the HUD's; null: none.
  const hud::RtcwLentMark* lent_mark(RtcwHudArt& into, int32_t n);
  // The player's own crosshair picture, put among the HUD's likewise; null: none.
  const hud::RtcwLentMark* players_mark(const ge::hud::CrosshairSettings& set, RtcwHudArt& into);
  // The mark as the window's settings have it; `shown` null: none.
  void aim(const ge::hud::CrosshairSettings* shown, RtcwHudArt& into, hud::RtcwHudInput& in);
  int32_t clock(const RtcwDemoView& view, double t);
  int32_t frames_a_second(double t);
  // A joined match's connection, watched each frame and drawn when asked for or when it is silent.
  void draw_connection(const RtcwDemoView& view, const ge::hud::NetHistory& net, int unanswered,
                       double t, int width, int height);

  // What the player wears told to that game's bar; false: this game's own shows it.
  bool tell_over(const RtcwDemoView& view, double t);
  void read_over();

  ScreenSetup setup_;
  const SearchPath* files_ = nullptr;
  SearchPath other_;               // the packs of the program `files_` is not; none: `files_` it is
  std::optional<bool> other_for_;  // what `other_` was opened for: a match, or the campaign
  const Screen2D* shared_2d_ = nullptr;
  const std::map<std::string, std::string>* binds_ = nullptr;
  ge::console::Console* console_ = nullptr;
  std::shared_ptr<const RemixFiles> guests_;  // the other games' files alone; null: none are open
  RtcwOverStatus worn_status_;
  hud::HudArt worn_art_;
  bool says_watched_ = false;
  WornOver over_;           // for the bars every window can draw; `status` null: none this frame
  std::string over_items_;  // the game whose bar can be drawn; "": none
  std::unique_ptr<GameScreen> lent_;  // a game's own screen that draws its bar itself
  // This game's things lent to the one played: its HUD, read from its own packs, and the pictures
  // of the played game's own things beside it.
  struct LentShown {
    const hud::Status* status = nullptr;
    std::span<const std::string_view> held{};  // the played game's slots; empty: by `status`
    const ge::hud::CrosshairSettings* crosshair = nullptr;  // null: none
    std::string_view centre{};
    double t = 0;
    bool extras = true, frags = false;  // the played game's own things beside the bar
    float corner = 0;  // left free in the lower right for what that game's screen keeps there
  };
  void draw_lent(ge::ui::DrawList& dl, const LentShown& shown, int width, int height);
  void open_lent(const RemixFiles& remix);
  RtcwLentBar lent_bar_;
  RtcwHudArt lent_art_;
  hud::HudArt lent_pictures_;
  bool lent_read_ = false;
  const RemixFiles* remix_ = nullptr;  // the window's; null while no other game's are open
  std::filesystem::path cache_;
  bool own_things_ = false;     // the bar shows ours (rtcw_own_pictures.hpp)
  CrosshairMarks lent_marks_;   // another game's crosshairs; empty: the game's own
  hud::RtcwLentMark mark_;      // the one of them drawn
  hud::RtcwLentMark own_mark_;  // the player's own picture; no name: none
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

// Whether `files`, or those of the game whose weapons are worn, hold the sound `name` under any
// ending a sound may have.
bool rtcw_sound_there(const SearchPath& files, const SearchPath* worn, std::string_view name);

}  // namespace shooters_edge::client
