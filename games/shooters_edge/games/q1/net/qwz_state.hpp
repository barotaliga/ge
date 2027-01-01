// WHAT A `.qwz` REMEMBERS from one packet to the next (qwz.hpp): most of what a packet says is
// how far it is from an earlier one, so the reader keeps the last 32 packets' players and
// entities, how long each of the last 64 commands was, the map's first entities, the players'
// names, and which of the server's models and sounds each coded number stands for.
//
// A player and an entity carry more than the game shows: the RATE each place, speed and angle
// last changed by (the next change is told as a change of the rate) and the MASKS of which fields
// changed (the next mask is told as its difference).
//
// Packets the recording keeps as they came teach the same memory: `learn` reads one.
//
// ge:summary The memory of a .qwz recording: players and entities by packet, names, list remaps
// ge:keywords qwz packet-history player-record entity-record baseline remap rate mask learn
// ge:skill shooter vfs
// ge:test tests/shooters_edge_q1_qwz_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "shooters_edge/games/q1/net/qizmo_files.hpp"

namespace shooters_edge::net::qwz {

inline constexpr int kSlots = 32;
using Place = std::array<uint16_t, 3>;  // eighths of a unit, as the wire has them

struct Player {
  uint8_t slot = 0, frame = 0, model = 0, skin = 0, effects = 0, weapon_frame = 0, msec = 0;
  Place at{}, speed{}, speed_rate{};
  // His last command, as others see it.
  uint16_t pitch = 0, yaw = 0, forward = 0, side = 0, up = 0, pitch_rate = 0, yaw_rate = 0;
  uint8_t buttons = 0, impulse = 0, command_msec = 0;
  uint8_t at_mask = 0, look_mask = 0, state_mask = 0, motion_mask = 0;
};

struct Entity {
  uint16_t number = 0, mask = 0;
  uint8_t model = 0, frame = 0, colormap = 0, skin = 0, effects = 0;
  std::array<uint8_t, 3> turn{}, turn_rate{};
  Place at{}, at_rate{};
};

// What was told under a packet's number; gone once the number 32 later is.
template <class T>
class History {
 public:
  const std::vector<T>* find(uint32_t sequence) const {
    const Packet& p = packets_[sequence % kPackets];
    return p.told && p.sequence == sequence ? &p.list : nullptr;
  }
  void keep(uint32_t sequence, std::vector<T> list) {
    packets_[sequence % kPackets] = {sequence, true, std::move(list)};
  }
  void forget() { packets_ = {}; }

 private:
  static constexpr uint32_t kPackets = 32;
  struct Packet {
    uint32_t sequence = 0;
    bool told = false;
    std::vector<T> list;
  };
  std::array<Packet, kPackets> packets_{};
};

// Which of the server's names (by its list's number) a coded number is.
using Remap = std::array<uint8_t, 256>;
Remap as_they_are();

class Memory {
 public:
  explicit Memory(const QizmoFiles& files) : files_(files) {}

  // --- the commands ---
  uint32_t command_sequence = 0;
  void command_sent(uint8_t msec) {
    command_sequence++;
    commands_[command_sequence % commands_.size()] = {command_sequence, msec};
  }
  // How long the command in `sequence`'s place was, and whether it is that very one.
  uint8_t command_msec(uint32_t sequence) const {
    return commands_[sequence % commands_.size()].second;
  }
  bool knows_command(uint32_t sequence) const {
    return commands_[sequence % commands_.size()].first == sequence;
  }

  // --- the packets ---
  History<Player> players;
  History<Entity> entities;  // each list in the order of the numbers
  std::map<uint16_t, Entity> first;
  Entity first_of(uint16_t number) const;

  // --- the map and who is on it ---
  uint8_t own_slot = 0, player_model = 0;
  std::array<std::string, kSlots> names;
  Player own_start() const;  // the recording player with nothing known of them
  Remap models = as_they_are(), sounds = as_they_are();
  void remap();

  // A packet kept as it came: its messages after the two words of its head. False with what in it
  // is none of the protocol's.
  bool learn(std::span<const uint8_t> packet, std::string& error);

 private:
  struct Lesson;  // a packet being learnt from (qwz_state.cpp)
  void new_models(uint8_t from, const std::vector<std::string>& names_of_them);
  bool keep_list(std::vector<std::vector<uint8_t>>& parts, std::span<const uint8_t> message);

  const QizmoFiles& files_;
  std::array<std::pair<uint32_t, uint8_t>, 64> commands_ = [] {
    std::array<std::pair<uint32_t, uint8_t>, 64> all{};
    for (auto& c : all) c.second = 1;
    return all;
  }();
  // Entities of the packets kept as they came, by the low byte of the packet's number.
  std::array<std::pair<bool, std::vector<Entity>>, 256> as_came_{};
  std::vector<std::vector<uint8_t>> model_lists_, sound_lists_;
  bool remapped_ = false;
};

}  // namespace shooters_edge::net::qwz
