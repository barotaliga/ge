// THE WATCHED PLAYER'S COMMANDS TO ONE WHO WATCHES (docs/servers.md § A watched player's commands):
// a spectator's own client asks the server for the commands of the player it follows, so what it
// records of him is what he did (input/controls_watch.hpp) and a keys overlay shows his keys live.
// A TV stream and a recording carry every player's already (replay/commands.hpp); this is for the
// spectator on the server itself.
//
// WHO GETS THEM (`may_watch_commands`): a spectator, never a player in the match; one whose client
// asked (`kAskCommands`, in the game's own way of telling the server a setting), so a stock client
// sees no byte of it; of the one player he follows; and none with `sv_demo_inputs 0`.
//
// A PACKET is the number of its first command (a varint, counted from when he began to follow) and
// a commands chunk that reads on its own. It carries again what the two packets before it did, so
// one lost packet, or two, loses nothing on a link that never resends. `turn`, its first byte,
// changes with the player followed. How a game wraps it in its messages is the game's.
//
//   server, each frame:  if (sender.follow(player)) ...;  sender.add(ran);  sender.packet(out)
//   client:              receiver.read(bytes, commands, lost, error)
//
// ge:summary The followed player's commands from a server to a spectator's client, loss-tolerant
// ge:keywords watched-commands spectator follow commands wire packet redundancy usercmd live
// ge:keywords may_watch_commands sv_demo_inputs keys-overlay ask
// ge:skill replay net
// ge:test tests/replay_watched_wire_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "replay/commands.hpp"

namespace ge::replay {

// The word a client asks with; its value is 1.
inline constexpr std::string_view kAskCommands = "watch_commands";

constexpr bool may_watch_commands(bool spectator, bool asked, bool demo_inputs) {
  return spectator && asked && demo_inputs;
}

// The most commands one packet holds: older ones are left out, and the reader counts them lost.
inline constexpr size_t kWatchedMost = 48;

// One spectator's, on the server.
class WatchedSender {
 public:
  // Whom he follows now; another than before starts over.
  void follow(uint32_t player);
  // The frame's commands of every player, as `ServerGame::tv_commands` gives them: his are kept.
  void add(std::span<const PlayerCommand> ran);
  // This frame's packet appended to `out`; nothing, and false, when it has none to tell.
  bool packet(std::vector<uint8_t>& out);

 private:
  bool following_ = false;
  uint32_t player_ = 0;
  uint8_t turn_ = 0;
  std::vector<PlayerCommand> kept_;  // the last ones, up to `next_`
  uint64_t next_ = 0;                // the number the next command gets
  std::array<uint64_t, 3> sent_{};   // `next_` as each of the last packets left, oldest first
};

// The client's.
class WatchedReceiver {
 public:
  // The commands of a packet not had before, appended to `out`; `lost`: how many between the last
  // one had and these never came. A packet that came late adds nothing. False with `error` when it
  // is damaged.
  bool read(std::span<const uint8_t> packet, std::vector<PlayerCommand>& out, int& lost,
            std::string& error);

 private:
  bool begun_ = false;
  uint8_t turn_ = 0;
  uint64_t next_ = 0;
};

}  // namespace ge::replay
