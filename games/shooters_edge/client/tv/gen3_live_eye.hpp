// THE TWO EYES A GAME'S NETWORK CODE HANDS THE DEMO READER (gen3_demo_eyes.hpp's `hand_over`), for
// a game on kits/gen3: the kit's reader of a growing stream (gen3/tv_demo.hpp's `TvEye`) as the
// window's `LiveEye` (client_module.hpp), and one player's eye of a whole replay file. Used in the
// one file that instantiates gen3/tv_demo_impl.hpp for the game.
//
// ge:summary The eyes of a broadcast a gen3 game hands the window: one live, one of a whole file
// ge:keywords gen3 live-eye gen3_live_eye gen3_replay_eye tv-live tv-eye growing-stream replay-file
// ge:skill gen3 replay
// ge:test tests/shooters_edge_q3_demo_convert_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "gen3/tv_demo.hpp"
#include "replay/stream.hpp"
#include "shooters_edge/client/module/client_module.hpp"

namespace shooters_edge::client {

template <class C>
struct Gen3LiveEye final : LiveEye {
  ge::gen3::TvEye<C> eye;
  bool more(std::span<const uint8_t> stream, std::vector<uint8_t>& out,
            std::string& error) override {
    return eye.more(stream, out, error);
  }
  int64_t blocks() const override { return eye.blocks(); }
  void follow(int slot) override { eye.follow(slot); }
  int following() const override { return eye.following(); }
  int64_t ahead_ms(int64_t stream_ms) const override {
    return ge::gen3::tv_clock_ahead(eye.clock(), stream_ms);
  }
};

// An eye on `stream`, whose header names the game `variant` our server recorded it for; null for
// any other stream. `C` as gen3/tv_demo.hpp takes it.
template <class C>
std::unique_ptr<LiveEye> gen3_live_eye(std::span<const uint8_t> stream, std::string_view variant) {
  ge::replay::StreamReader reader;
  std::string error;
  if (!ge::replay::read_stream_header(stream, reader, error)) return nullptr;
  for (const auto& [key, value] : reader.header.meta)
    if (key == "variant" && value == variant) return std::make_unique<Gen3LiveEye<C>>();
  return nullptr;
}

// `player`'s eye of the match in `replay` (-1: the lowest slot in it), as gen3_demo_eyes.hpp's
// `Gen3ReplayEye` answers. A refusal names the players there are.
template <class C>
int gen3_replay_eye(std::span<const uint8_t> replay, int player, std::vector<uint8_t>& out,
                    std::vector<ge::gen3::TvClockStep>& clock, std::string& error) {
  std::vector<int> players;
  std::string why;
  if (!ge::gen3::tv_demo_players<C>(replay, players, why)) return 0;
  ge::gen3::TvDemoNotes notes;
  if (players.empty()) {
    // An empty level: seen as it is, unless a player was asked for.
    if (player < 0 && ge::gen3::tv_to_demo<C>(replay, ge::gen3::kNobody, out, notes, error))
      return 1;
    error = "no one plays in the match the replay file holds";
    return -1;
  }
  if (ge::gen3::tv_to_demo<C>(replay, player, out, notes, error)) {
    clock = std::move(notes.clock);
    return 1;
  }
  error += "; the match holds players";
  for (const int p : players) error += " " + std::to_string(p);
  return -1;
}

template <class C>
int gen3_replay_eye(std::span<const uint8_t> replay, int player, std::vector<uint8_t>& out,
                    std::string& error) {
  std::vector<ge::gen3::TvClockStep> clock;
  return gen3_replay_eye<C>(replay, player, out, clock, error);
}

}  // namespace shooters_edge::client
