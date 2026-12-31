// A MOD'S OWN CLIENT GAME HOSTED: Quake III Arena's client game (a mod folder's `vm/cgame.qvm`, or
// the packs' own) run on the compiled-module VM (quakec/qvm.hpp) beside our client, as the server
// runs a mod's rules (games/q3/server/q3_mod_host.hpp). It reads what the server sent (the stream a
// connection or a recording fills, gen3/server_message.hpp) and answers each frame with
// what it would draw and play: the 2D layer (pictures cut from materials, tinted), the 3D scenes
// it asks for (the view, the models, the polygons and lights in it), the sounds it starts, the
// console lines and client commands it sends.
//
// - **Starting** (`q3_cgame_start`): the module is told the message and command it starts from
//   and the player's number; it reads the game state (the stream's, kept as the module's own
//   copy that its `cs` commands change, as a client's is), registers its pictures, models and
//   sounds by name (each a handle from 1; a model or skin the host says is not there is 0, so the
//   module's own fallbacks run), the screen's size, and its settings.
// - **A frame** (`q3_cgame_frame`): the module is handed the server time to draw; it asks for the
//   newest snapshot the stream holds and every one before it it has not seen (a snapshot is there
//   while the stream still holds it and its entities), and the server commands up to the one each
//   snapshot names, word by word (a long text in pieces is joined first; a disconnect is noted and
//   not handed over).
// - **The world** it traces through is the host's map (`server::Q3Collide`): the world, its inline
//   models moved and turned, a box it made; with no map every trace is clear and every point empty.
// - **What it cannot have here**: keys are up, nothing catches them, no commands of the player are
//   kept (it is watching), no light is sampled at a point, no marks are cut, no script source is
//   read; each answers as the game does when it has none. Its films play (gen3/films.hpp).
//
// Everything it does is a function of its bytes, the stream, the settings, the host's answers and
// the times it is handed.
//
// ge:summary A mod's own Quake III Arena client game (cgame.qvm) hosted: its HUD, scenes and sounds
// ge:keywords q3 cgame cgame-host client-game hosted-module stretch-pic refdef refentity snapshot
// ge:keywords get-snapshot server-command game-state glconfig mod-hud q3_cgame_start q3_cgame_frame
// ge:skill quakec shooter ui
// ge:test tests/shooters_edge_q3_cgame_host_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/games/q3/client/q3_screen_module.hpp"
#include "shooters_edge/games/q3/net/q3_server_message.hpp"
#include "shooters_edge/games/q3/net/q3_space.hpp"
#include "shooters_edge/games/q3/server/q3_module_core.hpp"

namespace shooters_edge::client {

// What the host lends the client game beyond a module's settings and files.
struct Q3CgameHost {
  server::Q3ModHost core;
  int32_t width = 640, height = 480;       // the screen it draws on, pixels
  const server::Q3Collide* map = nullptr;  // the world it traces through; null: open space
  int32_t inline_models = 0;               // the map's brush models, the world's among them
  std::string entities;                    // the map's entity text
  // Whether a model or a skin by this name is in the files; every name is when not set.
  std::function<bool(std::string_view path)> has;
  // A model's box (its first frame's least and greatest corner); every one unknown when not set.
  std::function<bool(std::string_view model, ge::shooter::Vec3f& lo, ge::shooter::Vec3f& hi)>
      bounds;
};

struct Q3CgameVm;

struct Q3Cgame {
  std::shared_ptr<Q3CgameVm> vm;
  std::string fault;                  // why the module stopped, empty while it runs
  std::string disconnect;             // the reason a server command gave for ending the connection
  std::string music;                  // the background track it asked for
  std::vector<std::string> commands;  // the console commands it claims
  int32_t catcher = 0;                // what it says takes the keys
  int32_t weapon_choice = 0;          // the value it set to go with the player's commands
  float sensitivity = 1;
  std::string level;       // the map of the game state it started from
  int32_t newest_ms = -1;  // the newest snapshot's time at its last frame, -1 before one
};

// Loads `file`; false with the reason when it is not a module the VM runs.
bool q3_cgame_load(Q3Cgame& cg, std::span<const uint8_t> file, Q3CgameHost host,
                   std::string& error);
// The module's start, the stream's game state read; false (and `cg.fault`) when it stopped.
bool q3_cgame_start(Q3Cgame& cg, const net::Q3ServerStream& stream, int32_t server_message,
                    int32_t command_sequence, int32_t client, Q3CgameFrame& out);
// One frame drawn at `server_time` (ms), `real_ms` the wall clock it reads; `watching` a recording.
bool q3_cgame_frame(Q3Cgame& cg, const net::Q3ServerStream& stream, int32_t server_time,
                    int32_t real_ms, bool watching, Q3CgameFrame& out);
// Whether the server has begun another game since the module started (its next map, or the same one
// again with its clock run back): what the module holds is of the last, so it must start over.
bool q3_cgame_left_behind(const Q3Cgame& cg, const net::Q3ServerStream& stream);
// A console line it may claim (one of `cg.commands`): true when it took it.
bool q3_cgame_console(Q3Cgame& cg, std::span<const std::string_view> words, Q3CgameFrame& out);
// The name a handle stands for, "" for none.
std::string_view q3_cgame_name(const Q3Cgame& cg, Q3CgameName kind, int32_t handle);
// The module's names and screen (what its frames are drawn by), null before it loads.
const Q3ScreenModule* q3_cgame_module(const Q3Cgame& cg);
Q3ScreenModule* q3_cgame_module(Q3Cgame& cg);  // the same, to count its time (vmprofile)

}  // namespace shooters_edge::client
