// QUAKE III ARENA'S OWN SCREEN: its HUD over a recording played back or a server joined. Each
// frame the recording's own view (the player's state and the match's settings, q3_demo_play.hpp)
// is shown to the HUD's memory, laid out on the 640 by 480 field (games/q3/hud/q3_hud.hpp) and
// drawn from the game's files (q3_hud_draw.hpp). A frame of another format is not its own: it draws
// nothing and the shared HUD is drawn. A mod folder with its own client game (`vm/cgame.qvm`) has
// that module hosted (q3_cgame_host.hpp) and its own 2D layer drawn in place of ours while it runs.
//
// The memory starts over when the recording does (its clock runs back) and when the view moves to
// another player, so a seek never shows a moment that did not happen at that time.
//
// ge:summary Quake III Arena's own screen: its HUD over a recording or a joined server's frames
// ge:keywords q3 game-screen hud draw_recorded make_q3_screen q3_hud_input_of faces head-icon
// ge:keywords mod-hud hosted-cgame
// ge:skill ui shooter
// ge:test tests/shooters_edge_q3_game_screen_test.cpp
#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/classic/content/materials.hpp"
#include "shooters_edge/client/hud/screen_2d.hpp"
#include "shooters_edge/client/module/game_screen.hpp"
#include "shooters_edge/games/q3/client/q3_cgame_host.hpp"
#include "shooters_edge/games/q3/client/q3_connect.hpp"
#include "shooters_edge/games/q3/client/q3_demo_play.hpp"
#include "shooters_edge/games/q3/client/q3_hud_draw.hpp"
#include "shooters_edge/games/q3/client/q3_hud_figures.hpp"
#include "shooters_edge/games/q3/client/q3_loading.hpp"
#include "shooters_edge/games/q3/client/q3_over_status.hpp"
#include "shooters_edge/games/q3/client/q3_worn_bar.hpp"
#include "shooters_edge/games/q3/client/q3_worn_names.hpp"
#include "shooters_edge/games/q3/hud/q3_hud_feed.hpp"
#include "shooters_edge/games/q3/hud/q3_lagometer.hpp"
#include "shooters_edge/games/q3/hud/q3_roster.hpp"
#include "shooters_edge/games/q3/hud/q3_scoreboard.hpp"
#include "shooters_edge/games/q3/server/q3_map_level.hpp"

namespace shooters_edge::client {

// The scoreboard's input from a frame: the scores the server sent with each player's name, head
// and card, the player's place, the teams' scores. Who fragged the player, whether it is held up
// and since when are the screen's to say.
void q3_board_of(const DemoState& ds, const Q3DemoView& view, hud::Q3BoardInput& in);

// The match's half of the HUD's input from a frame: the game's kind and limits, the scores, the
// clock's zero, the warm-up, the flags, the vote, and every player's name, head and picture.
void q3_hud_match(const DemoState& ds, const Q3DemoView& view, hud::Q3HudInput& in);

// Who is in a joined match, for the in-game pages (games/q3/hud/q3_roster.hpp): every player with a
// name, by slot, side and bot skill, the window's own slot and the game type.
void q3_roster_of(const DemoState& ds, const Q3DemoView& view, hud::Q3Roster& roster);

// cg_viewsize under 100 (`share`): the border round the smaller view (screen_2d.hpp's view_rect)
// tiled with the game's gfx/2d/backtile, a tile 64 pixels square from the window's top left.
void draw_q3_view_border(ge::ui::DrawList& dl, Q3HudArt& art, int share, int width, int height);

class Q3GameScreen final : public GameScreen {
 public:
  Q3GameScreen(const ClientModule& m, const ScreenSetup& setup);

  bool draw_recorded(ge::ui::DrawList& dl, const DemoState& ds, const ge::hud::NetHistory* lag,
                     int unanswered, double t, int width, int height, std::string_view centre,
                     const ge::hud::CrosshairSettings* crosshair) override;
  // "following" and the name, or SPECTATOR, and the scores at the right.
  bool says_watched() const override { return says_watched_; }
  const WornOver* worn_over() const override { return over_up_ ? &over_ : nullptr; }
  // The HUD over another game's rules wearing Quake III Arena's things (q3_worn_bar.hpp).
  bool draw_listen(ge::ui::DrawList& dl, const server::RulesRunner* rules, const SearchPath& files,
                   const RemixFiles& remix, const hud::Status& st, bool match,
                   const ge::hud::CrosshairSettings* crosshair, std::string_view centre, double t,
                   int width, int height) override;
  void scores_key(bool held) override { key_down = held; }
  bool draw_loading(ge::ui::DrawList& dl, std::string_view game, std::string_view map, int width,
                    int height) override;
  bool draw_joining(ge::ui::DrawList& dl, const JoinShown& shown, double t, int width,
                    int height) override;
  int view_size() const override { return view_share; }
  // classic-enhance's cache under scr_upscale (`pics.cache`, ClassicPictures), else the packs'
  // own: the HUD's pictures and figures are read again from the one now named.
  void pictures(const ClassicPictures& pics) override;
  void remix_reset(const RemixFiles& remix) override;
  // The lens held at 90 degrees across where the game holds it: over the scores at a match's end,
  // and on a server whose rules fix it for everyone (its `dmflags` 16). Otherwise the player's.
  // With the eye in water, slime or lava the lens breathes slowly (q3_wet_lens).
  bool demo_fov_y(const DemoState& ds, double own, bool recording, int width, int height,
                  double& out) const override;

  bool key_down = false;          // the scores key is down (the window's, or a test's)
  Q3HudArt art;                   // pictures as they are first asked for
  Q3Loading loading;              // the loading screen's picture of the level
  Q3HudFigures figures;           // its figures turned as models, each drawn when it changes
  hud::Q3HudMemory memory;        // the moments remembered
  hud::Q3HudSwitches on;          // what the player turned on
  bool show_fps = false;          // the frame rate is among it, counted from the frames drawn
  bool show_lag = true;           // the lagometer, in a game joined
  ge::gen3::LagFeed lag_feed;     // what it has seen of the frames and the snapshots
  std::vector<hud::Q3HudOp> ops;  // the list drawn last
  int scores_asked = 0;           // times a joined server was asked for its scores
  int view_share = 100;           // cg_viewsize: the view's share of the screen, the rest tiled
  Q3WornBar worn_bar;             // the last frame's over another game's rules
  ScreenGraph graph;              // timegraph and debuggraph along the bottom (screen_2d.hpp)
  // The mod's own client game while it runs (for vminfo and vmprofile), else null.
  server::Q3ModuleCore* hosted_core();

 private:
  static constexpr int kScoresEveryMs = 2000;
  const Screen2D* shared_2d_ = nullptr;
  ge::console::Console* console_ = nullptr;  // where a word for the server joined is typed
  int asked_at_ = 0;                         // ms: the game's time the scores were last asked
  hud::Q3HudClock clock_;  // the smooth clock the HUD's turning models and eases run on
  // A mod folder's own client game (q3_cgame_host.hpp), drawn in our HUD's place while it runs.
  bool draw_hosted(ge::ui::DrawList& dl, const Q3DemoView& view, int width, int height);
  std::string hosted_from_;  // the pack it was read out of ("" none)
  std::vector<uint8_t> hosted_bytes_;
  std::unique_ptr<Q3Cgame> hosted_;
  ge::console::Cvars hosted_cvars_{false};  // its settings where no console lends them
  Q3CgameFrame hosted_frame_;
  Q3HudFigures hosted_figures_;  // its HUD's models turned, each drawn when it changes
  const net::Q3ServerStream* hosted_stream_ = nullptr;
  int hosted_time_ = 0, hosted_width_ = 0, hosted_height_ = 0;
  // The map the module traces through and the lens asks the eye's liquid of, read again when the
  // stream names another (`level_named`: one with no tracer when the packs hold no such map).
  mutable std::unique_ptr<server::Q3MapLevel> hosted_level_;
  const server::Q3MapLevel& level_named(const std::string& map) const;
  ge::classic::content::MaterialSet materials_;
  bool materials_read_ = false;
  const void* sun_of_ = nullptr;  // the map surfaces the figures' sun was read from
  int last_time_ = 0, last_client_ = -1;
  int orbit_next_ = 0;   // when the circling camera next steps (q3_orbit_step)
  int board_up_at_ = 0;  // ms: when the board's fade began (0: not since it went away)
  bool key_was_ = false;
  bool level_shot_taken_ = false;  // the server's ask for the level's picture already taken
  double fps_from_ = 0;            // s: the window's clock when the frames began to be counted
  int fps_frames_ = 0, fps_ = 0;
  // Another game's bar over this one's (q3_over_status.hpp), and Quake's pictures for it.
  Q3OverMemory over_kept_;
  WornOver over_;
  bool over_up_ = false;
  bool says_watched_ = false;
  hud::HudArt over_art_;
  // Over another game's rules: the pictures from the remix's files, and the played game's keys.
  bool draw_worn(ge::ui::DrawList& dl, const RemixFiles& remix, const SearchPath& files,
                 const Q3Worn& now, const hud::Status& st, bool match,
                 const ge::hud::CrosshairSettings* crosshair, std::string_view centre, double t,
                 int width, int height);
  Q3HudArt worn_art_;
  Q3HudFigures worn_figures_;
  ge::classic::content::MaterialSet worn_materials_;
  hud::HudArt worn_keys_;
  bool worn_read_ = false;
  Q3WornNames worn_names_;  // another game's things worn: their names and pictures
  int killed_at_ = 0;       // the death the board last named a killer for
  std::string fragged_by_;
  std::string last_centre_;
  int32_t team_said_ = 0;              // the view's count of team lines as last taken
  std::vector<hud::Q3HudMate> mates_;  // the view's team mates as the HUD reads them
  int32_t fights_ = 0;                 // the view's "FIGHT!" count as last drawn
  // The zoom's ease (games/q3/defs/q3_view.hpp): the player's lens it leaves and the one it heads
  // for (degrees across), and when on the recording's clock (s; below 0: no change seen yet).
  mutable double lens_from_ = 0, lens_to_ = 0, lens_at_ = -1;
};

// Quake III Arena's row's make_screen.
// While a game joined is recorded (`r`'s file not ""): the game's line naming the file and its
// size, `RECORDING <name>: <n>k`, in small letters centred at the top of its 640 x 480 screen.
void q3_recording_line(const JoinedRecord* r, std::vector<hud::Q3HudOp>& ops);

std::unique_ptr<GameScreen> make_q3_screen(const ScreenSetup& setup);

// The lines the figures' debug switches said (`cg_debugAnim`, `cg_debugPosition`) as the scene
// was drawn, taken into the console by the screen's next frame.
std::vector<std::string>& q3_things_said();

}  // namespace shooters_edge::client
