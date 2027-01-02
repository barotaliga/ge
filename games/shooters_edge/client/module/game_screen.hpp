// A GAME'S OWN SCREEN: the 2D a game module draws itself over the world (Quake II's status bar
// from its rules' layout program, its help computer and inventory, and its bar over the classic
// status while the classic rules wear its things), with the settings it keeps for it. The window
// makes one for each game module built (`make_game_screens`, ClientModule::make_screen) and asks
// them in turn; a build with none draws the shared HUD alone. Every method's default is "none of
// its own": the shared HUD is drawn.
//
// The settings every game shares (the 2D switch and the graph, Screen2D; the rules' view,
// RulesView) are not a screen's: they are GameCvarValues', and a screen reads them.
//
// A PAGE OVER THE GAME (a level's briefing, a notebook, a paper read, a class picked): a screen
// whose `page` says it is up gets every key and the pointer (`page_input`) before anything else,
// is drawn over the HUD and under the main menu and the console (`draw_page`), and may ask that
// the level stand still. While it is up no bind runs and the player neither moves nor turns, F1 to
// F12 with them; the console's key still opens the console, and ESCAPE is the page's before it is
// the menu's. A page is up only over a level played or joined, never over a recording. A game
// whose screen has none is played as if this were not here.
//
// ge:summary A game's own screen: the 2D a game module draws itself, and the settings it keeps
// ge:keywords game-screen status-bar own-bar worn-bar layout help-computer inventory chat-font
// ge:keywords make_game_screens client-module page briefing notebook overlay page_input draw_page
// ge:skill ui shooter
// ge:test tests/shooters_edge_game_module_test.cpp
#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "console/console.hpp"
#include "input/state.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/hud/screen_2d.hpp"
#include "shooters_edge/client/join/join_shown.hpp"
#include "shooters_edge/client/view/rules_view.hpp"
#include "ui/draw.hpp"

namespace ge::classic {
struct Q2FxSwitches;
}  // namespace ge::classic

namespace ge::hud {
struct CrosshairSettings;
struct NetHistory;
}  // namespace ge::hud

namespace shooters_edge::hud {
struct HudArt;
struct Status;
}  // namespace shooters_edge::hud

namespace shooters_edge::server {
struct RulesRunner;
}  // namespace shooters_edge::server

namespace shooters_edge::client {

struct ClassicPictures;
struct ClientModule;
struct ControlSettings;
struct DemoState;
struct MusicAsk;
struct MusicHear;
struct RemixFiles;

// What a page asks of the window while it is up.
struct PageAsk {
  bool up = false;
  bool stands = false;       // the level stands still under it, for a player alone in it
  bool own_pointer = false;  // it draws a pointer of its own: the system's is hidden
};

// What a page reads this frame.
struct PageInput {
  const ge::input::Queue* queue = nullptr;      // the frame's events in order, keys and text
  const ge::input::InputState* held = nullptr;  // what is down, and this frame's edges
  bool pointer = false;                         // whether the pointer's place may be read
  float pointer_x = 0, pointer_y = 0;           // px
  int width = 0, height = 0;                    // the window's, px
  double t = 0;                                 // the window's clock, s
};

// What a screen reads from the window (each outlives it).
struct ScreenSetup {
  const SearchPath* files = nullptr;                          // the played game's files
  const std::map<std::string, std::string>* binds = nullptr;  // the game's binds
  const Screen2D* shared_2d = nullptr;                        // every game's 2D switch, graph
  const RulesView* rules_view = nullptr;                      // every game's rules' view
  const ge::classic::Q2FxSwitches* fx = nullptr;              // the effect switches
  const double* gamma = nullptr;                              // the picture's brightness
  ge::console::Console* console = nullptr;                    // its commands' console
};

// Another game's bar over a screen's own HUD: the rules played wear the things of the game `items`
// (its module's id) and the bar that shows them is that game's, over the player's `status`.
struct WornOver {
  std::string_view items;
  const hud::Status* status = nullptr;
  const hud::HudArt* art = nullptr;  // the classic bar's pictures, from the remix's files
  bool match = true;                 // more than one player: the frags are shown
};

class GameScreen {
 public:
  explicit GameScreen(const ClientModule& m) : module(&m) {}
  virtual ~GameScreen() = default;
  GameScreen(const GameScreen&) = delete;
  GameScreen& operator=(const GameScreen&) = delete;

  const ClientModule* module;  // whose
  // The system's pointer wears a picture `m_pointer` picked (menu/pointers.hpp), told each frame a
  // page is up: a page that draws a pointer of its own then draws none (`PageAsk::own_pointer`).
  bool pointer_worn = false;

  // Its own settings back to their defaults: another game is loaded.
  virtual void set_aside() {}
  // The pictures read again (the window's set: cr_menu's letters among them).
  virtual void pictures(const ClassicPictures& pics) { (void)pics; }
  // The remix's files open again: its worn bar's pictures read again from them.
  virtual void remix_reset(const RemixFiles& remix) { (void)remix; }
  // A screen of the rules is up (ESCAPE puts it away rather than opening the menu).
  virtual bool layout_up() const { return false; }
  // Its page over the game, as it stands now.
  virtual PageAsk page() const { return {}; }
  // The frame's keys and pointer while its page is up (once a frame; none while the console or the
  // main menu is over it). True: ESCAPE did something here, so it opens no menu.
  virtual bool page_input(const PageInput& in) {
    (void)in;
    return false;
  }
  // The page drawn over the whole window, over the HUD.
  virtual void draw_page(ge::ui::DrawList& dl, double t, int width, int height) {
    (void)dl, (void)t, (void)width, (void)height;
  }
  // THE MUSIC, directed by the game itself (directed_music.hpp): asked each frame a level, a
  // recording or a joined server is drawn; true with what plays now in `ask`. False: not its
  // game's, or the level's own track plays.
  virtual bool direct_music(const MusicHear& hear, MusicAsk& ask) {
    (void)hear, (void)ask;
    return false;
  }
  // F1 held this frame: 1 in a game, 2 in a recording played back, 0 not held.
  virtual void help_key(int f1) { (void)f1; }
  // The scores key (+showscores) held this frame, for a screen with a board of its own.
  virtual void scores_key(bool held) { (void)held; }
  // The 3D view's share of the screen, percent (its viewsize; 100 the whole of it).
  virtual int view_size() const { return 100; }
  // The part of a `width` x `height` window the 3D view is drawn in this frame, while its page
  // shows the game going on in a part of the screen: the view is drawn whole at that size, in its
  // proportions, and the page round it leaves the place see-through. `w` 0: none.
  virtual ViewRect view_box(int width, int height) const {
    (void)width, (void)height;
    return {};
  }
  // A recording's or a joined server's field of view (rad, vertical) on a `width` x `height`
  // window when the recording is of its format (`own` the player's fov); false: not its own.
  virtual bool demo_fov_y(const DemoState& ds, double own, bool recording, int width, int height,
                          double& out) const {
    (void)ds, (void)own, (void)recording, (void)width, (void)height, (void)out;
    return false;
  }
  // A recording's or a joined server's own bar (`lag` its packets, null: none joined; `unanswered`
  // the moves not answered), the centre print in its letters and the crosshair as set (null:
  // none), as on a map played here; false: drawn nothing.
  virtual bool draw_recorded(ge::ui::DrawList& dl, const DemoState& ds,
                             const ge::hud::NetHistory* lag, int unanswered, double t, int width,
                             int height, std::string_view centre,
                             const ge::hud::CrosshairSettings* crosshair = nullptr) {
    (void)dl, (void)ds, (void)lag, (void)unanswered, (void)t, (void)width, (void)height,
        (void)centre, (void)crosshair;
    return false;
  }
  // After `draw_recorded` drew this screen's HUD: it told whose eyes these are and how the match
  // stands in the game's own words, so the HUD's `watching` and `teamscores` lines stay empty.
  virtual bool says_watched() const { return false; }
  // After `draw_recorded` drew this screen's HUD: the bar of another game it left the room for;
  // null: its own is drawn whole.
  virtual const WornOver* worn_over() const { return nullptr; }
  // This game's own bar over another game's player who wears its things; false: `over` is not of
  // this game's, or its bar is the classic one every window draws.
  virtual bool draw_over(ge::ui::DrawList& dl, const WornOver& over, int width, int height) {
    (void)dl, (void)over, (void)width, (void)height;
    return false;
  }
  // Where on its screen a game's own crosshair stands, px; none: in the middle. An upright video
  // tells it (demo_upright.hpp): a field of 640 by 480 on a tall screen is held to its top and its
  // foot, so the field's middle is not the screen's.
  std::optional<ge::ui::Vec2> aim_at;
  // The places the player muted in the match played here, a bit each (`Listen::muted`): the window
  // sets it, and a game whose scoreboard is its own marks them (draw_listen).
  uint32_t muted = 0;
  // The listen server's own bar under `rules` (or its bar over the classic status `st` while the
  // rules wear its things), with the crosshair as set (null: none) and the centre print; false:
  // drawn nothing (the shared HUD is drawn).
  virtual bool draw_listen(ge::ui::DrawList& dl, const server::RulesRunner* rules,
                           const SearchPath& files, const RemixFiles& remix, const hud::Status& st,
                           bool match, const ge::hud::CrosshairSettings* crosshair,
                           std::string_view centre, double t, int width, int height) {
    (void)dl, (void)rules, (void)files, (void)remix, (void)st, (void)match, (void)crosshair,
        (void)centre, (void)t, (void)width, (void)height;
    return false;
  }
  // While the level `map` of the game `game` (its module's id) loads, the game's own loading
  // picture over the whole screen, under the window's spinner; false: drawn nothing.
  virtual bool draw_loading(ge::ui::DrawList& dl, std::string_view game, std::string_view map,
                            int width, int height) {
    (void)dl, (void)game, (void)map, (void)width, (void)height;
    return false;
  }
  // While a server of the game `shown.game` is joined and before its level loads, the game's own
  // connecting screen over the whole screen at `t` seconds; false: drawn nothing.
  virtual bool draw_joining(ge::ui::DrawList& dl, const JoinShown& shown, double t, int width,
                            int height) {
    (void)dl, (void)shown, (void)t, (void)width, (void)height;
    return false;
  }
  // The letters and the scale of the bar drawn last, which the chat lines under it are written
  // in; null: none.
  virtual const ge::ui::Image* chat_font() { return nullptr; }
  virtual int chat_scale(int width, int height) const { return screen_scale(width, height); }
  // The classic status bar's pictures while `rules` (its own) wear the classic things; null:
  // the game's own.
  virtual const hud::HudArt* worn_art(const server::RulesRunner* rules) const {
    (void)rules;
    return nullptr;
  }
};

using GameScreens = std::vector<std::unique_ptr<GameScreen>>;

// One screen for each game module built that has one.
GameScreens make_game_screens(const ScreenSetup& setup);

// The first screen whose page is up, or null.
GameScreen* page_screen(const GameScreens& screens);
// Whether the page up asks the level to stand still under it.
bool page_stands(const GameScreens& screens);
// Its page drawn, if one is up.
void draw_screens_page(const GameScreens& screens, ge::ui::DrawList& dl, double t, int width,
                       int height);
// The part of the window the first screen that asks for one draws the 3D view in (`view_box`);
// `w` 0: none asks, and the picture's `view_size` says it.
ViewRect screens_view_box(const GameScreens& screens, int width, int height);
// The keys no bind may press while a page is up: F1 to F12, added to `taken`.
void page_takes_keys(std::vector<uint16_t>& taken);

// THE WINDOW'S ASKS of every screen. Once a frame: F1 (`f1`) and the scores key handed to each
// (read off `keys` while the game has the keyboard, `keys_free`), whether one has a screen of the
// rules up (`layout_up`), the smallest view any asks for (`view_size`, 100 none).
// The first screen's loading picture that draws one (`draw_loading`); false: none did.
bool draw_screens_loading(const GameScreens& screens, ge::ui::DrawList& dl, std::string_view game,
                          std::string_view map, int width, int height);

// The first screen's connecting screen that draws one (`draw_joining`); false: none did, or
// nothing is on its way in (`shown` empty).
bool draw_screens_joining(const GameScreens& screens, ge::ui::DrawList& dl,
                          const std::optional<JoinShown>& shown, double t, int width, int height);

void screens_frame(const GameScreens& screens, int f1, bool& layout_up, int& view_size,
                   bool keys_free = false, const ControlSettings* keys = nullptr);
// A recording's field of view by the first screen whose format it is; `fallback` otherwise.
double screens_demo_fov_y(const GameScreens& screens, const DemoState& ds, double own,
                          bool recording, int width, int height, double fallback);
// The first screen that draws a recording's own bar (draw_recorded), or null.
GameScreen* draw_recorded_bar(const GameScreens& screens, ge::ui::DrawList& dl, const DemoState& ds,
                              const ge::hud::NetHistory* lag, int unanswered, double t, int width,
                              int height, std::string_view centre,
                              const ge::hud::CrosshairSettings* crosshair = nullptr);
// The first screen that draws the listen server's own bar (draw_listen), or null; `worn_art` the
// first screen's classic pictures for its own rules wearing the classic things (null: none).
GameScreen* draw_listen_bar(const GameScreens& screens, ge::ui::DrawList& dl,
                            const server::RulesRunner* rules, const SearchPath& files,
                            const RemixFiles& remix, const hud::Status& st, bool match,
                            const ge::hud::CrosshairSettings* crosshair, std::string_view centre,
                            double t, int width, int height, const hud::HudArt*& worn_art);

}  // namespace shooters_edge::client
