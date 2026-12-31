// A game's settings pack laid under the player's own (Quake's nQuake preset, `cfg_nquake`:
// games/q1/client/nquake.hpp), behind its client row (`ClientModule::preset`, client_module.hpp).
// The window keeps the home game's (`HomePreset`: the first SE_GAMES row with one); a build whose
// home game has none keeps a switch that lays nothing.
//
//   HomePreset preset;                 // made with the window
//   bindings.nquake = preset.on();     // its switch, bound in the game's settings layer
//   install(..., preset.under(con));   // laid under the player's files at the start
//   preset.check(con);                 // after the start and once a frame: turned on, laid now
//
// ge:summary A game's settings pack under the player's own, the home game's kept by the window
// ge:keywords config-preset home-preset cfg_nquake nquake under-player client-module
// ge:skill console shooter
// ge:test tests/shooters_edge_nquake_test.cpp
#pragma once

#include <filesystem>
#include <functional>
#include <span>

#include "console/console.hpp"

namespace shooters_edge::client {

// A row's pack: its state made and freed, its switch, its run under the player's files, its check.
struct ConfigPreset {
  void* (*make)();
  void (*free)(void* state);
  bool* (*on)(void* state);
  std::function<void(std::span<const std::filesystem::path>)> (*under)(void* state,
                                                                       ge::console::Console& con);
  void (*check)(void* state, ge::console::Console& con);
  // Whether, as things stand, a map named with no rules set is a deathmatch by the pack.
  bool (*plays_match)(void* state, const ge::console::Console& con);
};

// The home game's pack, made with it and freed with it.
class HomePreset {
 public:
  HomePreset();
  ~HomePreset();
  HomePreset(const HomePreset&) = delete;
  HomePreset& operator=(const HomePreset&) = delete;

  bool* on();
  std::function<void(std::span<const std::filesystem::path>)> under(ge::console::Console& con);
  void check(ge::console::Console& con);
  bool plays_match(const ge::console::Console& con) const;

 private:
  const ConfigPreset* face_ = nullptr;
  void* state_ = nullptr;
  bool off_ = false;  // the switch of a home game with no pack
};

}  // namespace shooters_edge::client
