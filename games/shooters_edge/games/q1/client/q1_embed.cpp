// The description put into Quake's and QuakeWorld's own demos (client/demos/demo_embed.hpp). `.dem`
// takes the block bare after the message that disconnects. `.qwd` takes it in one more record of a
// received message after its own closing one, since players measure such a demo by walking its
// records; a record's room is the network message's. `.mvd` has no place for it yet.
//
// ge:summary A .dem's and a .qwd's messages walked and closed, the metadata block put after them
// ge:keywords quake quakeworld demo-metadata embed dem qwd metadata-block end-of-demo disconnect
// ge:skill replay shooter
// ge:test tests/shooters_edge_demo_embed_test.cpp
#include <algorithm>
#include <array>
#include <string_view>

#include "replay/demo_name.hpp"
#include "replay/metadata_block.hpp"
#include "shooters_edge/client/demos/demo_embed.hpp"
#include "shooters_edge/client/demos/demo_metadata.hpp"
#include "shooters_edge/games/q1/client/q1_metadata.hpp"
#include "shooters_edge/games/q1/client/qw_metadata.hpp"

namespace shooters_edge::client {

namespace {

using Bytes = std::vector<uint8_t>;
using View = std::span<const uint8_t>;

constexpr uint8_t kDisconnect = 2;
constexpr size_t kMostTrack = 12;       // the first line: the music's number
constexpr size_t kMostMessage = 65536;  // no message is larger
constexpr size_t kMostInRecord = 8000;  // of a block: what the oldest players' buffer holds
constexpr std::string_view kBrokenOff =
    "it breaks off inside a message, so nothing can be put after it";

// `.dem`: a line of text, then messages, each its size, the view's three angles and the bytes.
bool close_single(Bytes& demo, std::string& error) {
  const auto line = std::find(demo.begin(), demo.end(), '\n');
  size_t at = static_cast<size_t>(line - demo.begin()) + 1;
  if (at > kMostTrack || at >= demo.size()) {
    error = "it does not begin as a Quake demo does";
    return false;
  }
  std::array<uint8_t, 12> angles{};
  bool closed = false;
  while (at < demo.size()) {
    const size_t left = demo.size() - at;
    const size_t n = left < 16 ? kMostMessage + 1 : demo_u32(demo, at);
    if (n > kMostMessage || n > left - 16) {
      error = kBrokenOff;
      return false;
    }
    std::copy_n(demo.begin() + static_cast<std::ptrdiff_t>(at + 4), angles.size(), angles.begin());
    closed = n == 1 && demo[at + 16] == kDisconnect;
    at += 16 + n;
  }
  if (closed) return true;
  put_demo_u32(demo, 1);
  demo.insert(demo.end(), angles.begin(), angles.end());
  demo.push_back(kDisconnect);
  return true;
}

// `.qwd`: records of a time, a kind and what the kind holds: a command (24 or 28 bytes, by the
// client, and the view's angles), a message (its size and bytes), the sequences (8 bytes).
struct ClientWalk {
  bool whole = false, closed = false;
  size_t last = 0;  // where the last record begins
};

ClientWalk walk_client(View b, size_t command) {
  ClientWalk w;
  size_t at = 0;
  while (at + 5 <= b.size()) {
    w.last = at;
    w.closed = false;
    const uint8_t kind = b[at + 4];
    const size_t left = b.size() - at - 5;
    size_t n = kind == 0 ? command + 12 : 8;
    if (kind > 2) return w;
    if (kind == 1) {
      const size_t size = left < 4 ? kMostMessage + 1 : demo_u32(b, at + 5);
      if (size > kMostMessage) return w;
      n = 4 + size;
      // Out of band after four bytes, or in the server's own order after eight.
      if (n <= left && size > 4) {
        const View m = b.subspan(at + 9, size);
        const size_t head = demo_u32(m, 0) == 0xFFFFFFFFu ? 4 : 8;
        w.closed = m.size() > head && m[head] == kDisconnect;
      }
    }
    if (n > left) return w;
    at += 5 + n;
  }
  w.whole = at == b.size() && at > 0;
  return w;
}

bool close_client(Bytes& demo, std::string& error) {
  ClientWalk w = walk_client(demo, 24);
  if (!w.whole) w = walk_client(demo, 28);
  if (!w.whole) {
    error = kBrokenOff;
    return false;
  }
  if (w.closed) return true;
  const uint32_t time = demo_u32(demo, w.last);
  constexpr std::string_view kWord{"EndOfDemo\0", 10};
  put_demo_u32(demo, time);
  demo.push_back(1);
  put_demo_u32(demo, static_cast<uint32_t>(5 + kWord.size()));
  put_demo_u32(demo, 0xFFFFFFFFu);
  demo.push_back(kDisconnect);
  demo.insert(demo.end(), kWord.begin(), kWord.end());
  return true;
}

bool embed_client(Bytes& file, const md::Demo& demo, std::string& error) {
  Bytes own;
  if (!close_own_bytes(file, &close_client, own, error)) return false;
  Bytes block;
  if (!md::write_block(block, demo, error)) return false;
  if (block.size() >= kMostInRecord) {
    error = "its description takes " + std::to_string(block.size()) +
            " bytes, and a .qwd has room for fewer than " + std::to_string(kMostInRecord);
    return false;
  }
  block[block.size() - 10] = 1;  // the block's own word that it lies inside a record
  ClientWalk w = walk_client(own, 24);
  if (!w.whole) w = walk_client(own, 28);
  const uint32_t time = demo_u32(own, w.last);
  put_demo_u32(own, time);
  own.push_back(1);
  put_demo_u32(own, static_cast<uint32_t>(block.size()));
  own.insert(own.end(), block.begin(), block.end());
  file = std::move(own);
  return true;
}

}  // namespace

bool q1_metadata_embed(Bytes& file, std::string_view, const md::Demo& demo, std::string& error) {
  return embed_bare(file, demo, &close_single, error);
}

bool qw_metadata_embed(Bytes& file, std::string_view name, const md::Demo& demo,
                       std::string& error) {
  static constexpr std::string_view kClient[] = {".qwd"};
  if (demo_ending(name, kClient)) return embed_client(file, demo, error);
  error = "only a .qwd has a place for it among QuakeWorld's demos";
  return false;
}

}  // namespace shooters_edge::client
