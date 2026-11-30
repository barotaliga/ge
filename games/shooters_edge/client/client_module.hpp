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

namespace shooters_edge::client {

struct Ejection;
struct Demo;
struct Missile;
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
};

// The rows SE_GAMES built (written at configure time from client_modules.cpp.in).
std::span<const ClientModule* const> client_modules();
// The row of the game `id`, or null when it is not in this build.
const ClientModule* client_module(std::string_view id);

}  // namespace shooters_edge::client
