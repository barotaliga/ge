// A recording as Quake II's TV (q2_tv_demo.hpp).
//
// ge:summary A recording of Quake II played into Quake II face at the game's pace, defined
// ge:keywords q2-tv demo dm2 playback loop
// ge:skill net shooter
// ge:test tests/shooters_edge_q2_tv_face_test.cpp
#include "shooters_edge/games/q2/net/q2_tv_demo.hpp"

#include <span>
#include <utility>

#include "shooters_edge/client/demos/demo_convert.hpp"
#include "shooters_edge/games/q2/client/q2_demo_dm2.hpp"

namespace shooters_edge::net {

namespace {

constexpr uint8_t kSvcFrame = 20;
constexpr int64_t kFrameUs = 100000;  // Quake II's server frame
constexpr uint32_t kProtocol = 34;    // what the face serves

uint32_t u32_at(std::span<const uint8_t> b, size_t at) {
  return uint32_t(b[at]) | uint32_t(b[at + 1]) << 8 | uint32_t(b[at + 2]) << 16 |
         uint32_t(b[at + 3]) << 24;
}

// The block at `at` (its messages), or empty at the end.
std::span<const uint8_t> block_at(const std::vector<uint8_t>& b, size_t at) {
  if (at + 4 > b.size()) return {};
  const uint32_t len = u32_at(b, at);
  if (len == 0xffffffffu || len == 0 || at + 4 + len > b.size()) return {};
  return {b.data() + at + 4, len};
}

}  // namespace

bool q2_tv_demo_open(Q2TvDemo& d, std::vector<uint8_t> bytes, bool loop, std::string& error) {
  d = Q2TvDemo{};
  d.bytes = std::move(bytes);
  d.loop = loop;
  std::span<const uint8_t> first = block_at(d.bytes, 0);
  // An older protocol (or a packed file) converted first: every stock client takes 34.
  const auto protocol_of = [](std::span<const uint8_t> block) {  // 0: no server data in it
    const size_t at = client::q2_server_data_at(block);
    return at == client::kNoServerData || at + 10 > block.size() ? 0u : u32_at(block, at + 1);
  };
  if (protocol_of(first) != kProtocol) {
    client::ConvertOptions options;
    options.no_end = true;
    client::ConvertNotes notes;
    std::vector<uint8_t> out;
    std::string why;
    if (client::convert_demo(d.bytes, client::DemoFormat::q2, options, out, notes, why)) {
      d.from_protocol = static_cast<int>(protocol_of(first));
      d.bytes = std::move(out);
      first = block_at(d.bytes, 0);
    }
  }
  if (protocol_of(first) == 0) {
    error = "the file is not a recording of Quake II: its first block is not the server data";
    return false;
  }
  return true;
}

void q2_tv_demo_update(Q2TvDemo& d, Q2TvFace& face, int64_t now_us) {
  if (d.due_us < 0) d.due_us = now_us;
  for (int n = 0; n < 4096 && !d.ended && now_us >= d.due_us; n++) {
    std::span<const uint8_t> block = block_at(d.bytes, d.at);
    if (block.empty()) {
      if (!d.loop || d.at == 0) {
        d.ended = true;
        return;
      }
      d.at = 0;
      d.rounds++;
      continue;
    }
    std::vector<uint8_t> raised;
    if (d.at == 0 && d.rounds > 0) {  // the count raised, so each viewer loads the level again
      raised.assign(block.begin(), block.end());
      const uint32_t count = uint32_t(raised[5]) | uint32_t(raised[6]) << 8 |
                             uint32_t(raised[7]) << 16 | uint32_t(raised[8]) << 24;
      const uint32_t next = count + static_cast<uint32_t>(d.rounds);
      for (size_t i = 0; i < 4; i++) raised[5 + i] = static_cast<uint8_t>(next >> (8 * i));
      block = raised;
    }
    d.at += 4 + block.size();
    const int64_t read = face.blocks;
    q2_tv_block(face, block);
    if (face.blocks == read) {  // it did not read: the face's log says why
      d.ended = true;
      return;
    }
    for (const client::DemoSpan& s : face.spans)
      if (s.id == kSvcFrame) {
        d.frames++;
        d.due_us += kFrameUs;
        break;
      }
  }
}

}  // namespace shooters_edge::net
