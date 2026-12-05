// THE KEYS SHOWN OVER A DEMO (`demo_keys 1`): a recording that holds its players' input (the
// commands track, engine/replay/commands.hpp; a client recording's own commands,
// demo_commands.hpp) draws the watched player's keys beside the view: the move keys lit by the way
// the command moved (forward, back, left, right, up, down), jump and fire and every other button
// the header names lit while held, and under them the pointer's path over the last half second
// (the raw counts where the recording kept them, else the turn of the view). For people who study
// a run or a fight, and for referees. The drawing reads the buttons by the header's names, so one
// drawing serves every game.
//
//   demo_keys_of(file, keys, why)      the keys a recording holds: its commands track, or a client
//                                      recording's own commands; false with why when none
//   keys_now(keys, player, time_s)     the player's last command at a time and the path before it
//   draw_demo_keys(dl, now, keys, x, y, size, style)     the keycaps and the path at (x, y)
//
// A recording without them shows nothing; the window says why once (demo_playback.cpp).
//
// ge:summary The keys shown over a demo: the watched player's held keys and the pointer's path
// ge:keywords demo_keys keys-overlay demo-inputs held-keys keycaps mouse-path commands-track
// ge:keywords input-display key-overlay referee
// ge:skill replay ui shooter
// ge:test tests/shooters_edge_demo_keys_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "hud/hud.hpp"
#include "replay/commands.hpp"
#include "ui/draw.hpp"

namespace shooters_edge::client {

// A recording's input: the header's layout and every command, in time order.
struct DemoKeys {
  ge::replay::CommandLayout layout;
  std::vector<ge::replay::TimedCommand> commands;
  bool ducks = false;  // some command moves down (a game whose players crouch): a DUCK cap
  uint32_t held = 0;   // the buttons some command holds: the only ones past jump and fire drawn
};

// The keys `file` holds: a replay file's commands track, else a client recording's own commands
// (the recording itself, or packed). False with `why` (a player's words) when it holds none.
bool demo_keys_of(std::span<const uint8_t> file, DemoKeys& keys, std::string& why);
// Its two halves: a replay file's commands track alone (what opening a demo reads, demo.cpp), and
// a client recording's own commands (it opens the recording again, so never from open_demo).
bool track_keys(std::span<const uint8_t> file, DemoKeys& keys);
bool recording_keys(std::span<const uint8_t> recording, DemoKeys& keys);

// One player's keys at a time: the last command at or before it, and the pointer's path before
// it (each point the sum of the moves since the path began; x right, y down).
struct KeysNow {
  bool any = false;  // the player has a command at or before the time
  uint32_t buttons = 0;
  float move[3] = {};  // forward, right, up
  int32_t select = 0;
  bool path_counts = false;  // the path is the pointer's raw counts (else the view's turn, degrees)
  std::vector<ge::ui::Vec2> path;
};

inline constexpr double kKeysTrailS = 0.5;  // the pointer's path covers this much time, s

KeysNow keys_now(const DemoKeys& keys, uint32_t player, double time_s,
                 double trail_s = kKeysTrailS);

// The keycaps and the path box with their top-left at (x, y), a cap `size` px tall. Returns the
// height drawn, px.
float draw_demo_keys(ge::ui::DrawList& dl, const KeysNow& now, const DemoKeys& keys, float x,
                     float y, float size, const ge::hud::Style& style);

}  // namespace shooters_edge::client
