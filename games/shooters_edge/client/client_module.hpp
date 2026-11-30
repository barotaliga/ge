// THE CLIENT'S GAME MODULES: what each classic game built into Shooter's Edge answers for the
// shared client (the window, its effects and its pictures), so the shared client never names a
// game. One row per module SE_GAMES builds, `<id>/client/<id>_module.cpp` defining
// `<id>_client_module`; `client_modules.cpp` is written at configure time with a row for each.
// The server's rows are server/game_module.hpp, the network's net/net_module.hpp.
//
// - **A gun's flash** (`flash_ejection`): the spent cases a flash value throws, for the game whose
//   effects carry flash values (shells.hpp). A null entry: the game has none.
// - **Its recordings** (demo.hpp's open_demo and next_frame): a container of its own unwrapped to
//   the one view the reader plays, a recording of its format begun, its next frame, and the
//   player a multiview recording follows, and what its entities fly as by their effect bits.
// - **The listen server** (listen.cpp): its own events, its blasts' and hits' look, its world's
//   effects once a rules frame, its companions.
//
// Rows grow as the shared client's questions move onto the table (docs/goals/M60.md, slice (b)).
//
// ge:summary The client's game module table: each built game's answers for the shared client
// ge:keywords client-module module-table se_games modular-build client_modules flash-ejection
// ge:skill shooter
// ge:test tests/shooters_edge_game_module_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooter/vec.hpp"

namespace shooters_edge::server {
struct NetEvent;
struct RulesCommon;
}  // namespace shooters_edge::server

namespace shooters_edge::client {

struct Ejection;
struct Demo;
struct Missile;
struct Listen;
struct Effect;
enum class DemoRead : uint8_t;

struct ClientModule {
  const char* id;  // "q2": the game module's id (server/game_module.hpp)
  // The cases a gun's flash value throws (`monster`: a monster's flash), null for none.
  const Ejection* (*flash_ejection)(int value, bool monster) = nullptr;
  // A container of the game's own in `bytes` replaced by the one view the reader plays (the
  // container kept in `out.multiview_source`): 1 done, 0 not its container, -1 refused (`error`).
  int (*demo_unwrap)(std::vector<uint8_t>& bytes, Demo& out, std::string& error) = nullptr;
  // `out` begun as a recording of the game's format when `bytes` is one; false: it is not.
  bool (*demo_begin)(std::span<const uint8_t> bytes, Demo& out) = nullptr;
  // The next frame of a recording `demo_begin` began.
  DemoRead (*demo_next)(Demo& d, std::string& error) = nullptr;
  // A multiview recording's view moved to the player in `slot`; false with the reason.
  bool (*demo_follow)(Demo& d, int slot, std::string& error) = nullptr;
  // What an entity of a recording it began flies as, by its effect bits; false: no missile.
  bool (*effects_missile)(int effects, Missile& m) = nullptr;
  // A game library's entity's mark by its effect bits (its trail's mark, its spinning lights);
  // false: none.
  bool (*effects_mark)(int effects, Missile& m) = nullptr;
  // THE LISTEN SERVER'S EVENTS (listen.cpp's take_named): an event of its own (a gun's flash,
  // a burst, specks) taken whole into the listen's effects and sounds, or `e` marked (a flash's
  // cases) and left to the shared look (false). Asked of every module.
  bool (*listen_named)(Listen& l, const server::NetEvent& ev, Effect& e) = nullptr;
  // For the module whose look the hits take (listen_look): a blast's kind byte by its event's
  // name (empty: our rules' plain blast) on the explosion the shared code pushed, and its specks
  // on a classic hit.
  void (*listen_blast)(Listen& l, std::string_view name, const ge::shooter::Vec3f& at) = nullptr;
  void (*listen_puff)(const server::NetEvent& ev, Effect& hit) = nullptr;
  // A point effect of its own by its kind byte (its code on `e`, its sound); false: not its own.
  bool (*listen_point)(Listen& l, const server::NetEvent& ev, Effect& e) = nullptr;
  // Once a rules frame of its game: what its world throws (an item's glow, a pad's specks).
  void (*listen_frame_fx)(Listen& l, const server::RulesCommon& s) = nullptr;
  // Its rules seat companions of their own (`addbot` in a single-player or coop game).
  bool party = false;
};

// The rows SE_GAMES built (written at configure time from client_modules.cpp.in).
std::span<const ClientModule* const> client_modules();
// The row of the game `id`, or null when it is not in this build.
const ClientModule* client_module(std::string_view id);

}  // namespace shooters_edge::client
