// THE EYE OF A LIVE BROADCAST for a game on kits/gen3: the kit's reader of a growing stream
// (gen3/tv_demo.hpp's `TvEye`) as the window's `LiveEye` (client_module.hpp).
//
// ge:summary The window's live eye over the kit's: one player of a broadcast as it comes
// ge:keywords gen3 live-eye gen3_live_eye tv-live tv-eye growing-stream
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
#include "shooters_edge/client/client_module.hpp"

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

}  // namespace shooters_edge::client
