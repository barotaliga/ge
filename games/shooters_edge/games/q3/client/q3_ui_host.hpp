// A MOD'S OWN MENUS HOSTED: Quake III Arena's menu module (a mod folder's `vm/ui.qvm`) run on the
// compiled-module VM beside our client, as its client game is (q3_cgame_host.hpp). It is told the
// keys pressed, the mouse moved and the time, and answers each refresh with what it would draw
// and play: pictures cut from materials, the figures it turns (a banner, a player's model), the
// sounds it starts and the console lines it runs (a map started, a server joined, a setting
// written), which the host carries out.
//
// - **Starting** (`q3_ui_start`): the module reads its settings, the screen's size and its
//   pictures; `q3_ui_open` then opens one of its menus (the main one, the one over a game).
// - **Keys** (`q3_ui_key`, `q3_ui_char`, `q3_ui_mouse`): numbered as the game numbers them
//   (gen3/keys.hpp); a key's binding is the host's, read and written through it.
// - **A refresh** (`q3_ui_refresh`): one frame of the open menu at a wall-clock time.
// - **The client** it asks about: not connected unless the host lends the game state of a match
//   being played, whose texts it then reads.
// - **Films** it plays in a square (gen3/films.hpp): stepped by the wall clock of its refreshes.
// - **What it cannot have here**: no server is listed or pinged, no CD key is asked for; each
//   answers as the game does when it has none.
//
// ge:summary A mod's own Quake III Arena menus (ui.qvm) hosted: keys in, its pages drawn
// ge:keywords q3 ui ui-host menu-module hosted-module mod-menu q3_ui_start q3_ui_refresh q3_ui_key
// ge:keywords set-active-menu key-catcher client-state stretch-pic
// ge:skill quakec shooter ui
// ge:test tests/shooters_edge_q3_ui_host_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/games/q3/client/q3_screen_module.hpp"
#include "shooters_edge/games/q3/server/q3_module_core.hpp"

namespace shooters_edge::client {

// What the host lends the menus beyond a module's settings and files.
struct Q3UiHost {
  server::Q3ModHost core;
  int32_t width = 640, height = 480;  // the screen it draws on, pixels
  // Whether a model or a skin by this name is in the files; every name is when not set.
  std::function<bool(std::string_view path)> has;
  // A model's box (its first frame's least and greatest corner); every one unknown when not set.
  std::function<bool(std::string_view model, ge::shooter::Vec3f& lo, ge::shooter::Vec3f& hi)>
      bounds;
  // A key's binding (by the game's key number), and a new one written; none when not set.
  std::function<std::string(int32_t key)> binding;
  std::function<void(int32_t key, std::string_view command)> bind;
  // The match being played, while there is one: the texts its server tells every client.
  const std::vector<std::string>* told = nullptr;
  int32_t client = 0;
  std::string server;  // its address, as the player gave it
};

// The menus it can be asked to open, in the module's own order.
enum class Q3UiMenu : uint8_t { none, main, in_game, need_cd, bad_cd_key, team, after_game };

struct Q3UiVm;

struct Q3Ui {
  std::shared_ptr<Q3UiVm> vm;
  std::string fault;    // why the module stopped, empty while it runs
  std::string music;    // the background track it asked for
  int32_t catcher = 0;  // what it says takes the keys: 2 while a menu is open
  bool overstrike = false;
};

// Loads `file`; false with the reason when it is not a module the VM runs or not this game's
// menus (it answers another version).
bool q3_ui_load(Q3Ui& ui, std::span<const uint8_t> file, Q3UiHost host, std::string& error);
// The module's start at wall-clock `real_ms`; false (and `ui.fault`) when it stopped.
bool q3_ui_start(Q3Ui& ui, int32_t real_ms, Q3CgameFrame& out);
bool q3_ui_open(Q3Ui& ui, Q3UiMenu menu, Q3CgameFrame& out);
// The match being played from here on (Q3UiHost's `told` and `client`), null with none.
void q3_ui_match(Q3Ui& ui, const std::vector<std::string>* told, int32_t client);
// A key (the game's number) going down or up; a character typed; the mouse moved.
bool q3_ui_key(Q3Ui& ui, int32_t key, bool down, Q3CgameFrame& out);
bool q3_ui_char(Q3Ui& ui, int32_t character, Q3CgameFrame& out);
bool q3_ui_mouse(Q3Ui& ui, int32_t dx, int32_t dy, Q3CgameFrame& out);
// One frame of the open menu.
bool q3_ui_refresh(Q3Ui& ui, int32_t real_ms, Q3CgameFrame& out);
// Whether the open menu covers the whole screen (no game drawn under it).
bool q3_ui_fullscreen(Q3Ui& ui);
// A console line it may take: true when it did.
bool q3_ui_console(Q3Ui& ui, std::span<const std::string_view> words, Q3CgameFrame& out);
// The module's names and screen (what its frames are drawn by), null before it loads.
const Q3ScreenModule* q3_ui_module(const Q3Ui& ui);
Q3ScreenModule* q3_ui_module(Q3Ui& ui);  // the same, to count its time (vmprofile)
// The settings it has set since it loaded, each once, in the order first set.
std::span<const std::string> q3_ui_written(const Q3Ui& ui);

}  // namespace shooters_edge::client
