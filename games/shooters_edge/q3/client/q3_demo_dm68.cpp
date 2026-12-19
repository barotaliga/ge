// The recording's block walk and its reader over a client's server stream.
//
// ge:summary Quake III Arena's recording format: the block walk, the reader, the fixture writer
// ge:keywords q3 demo dm_68 block-walk reader fixture-writer
// ge:skill shooter replay net
// ge:test tests/shooters_edge_q3_demo_test.cpp
#include "shooters_edge/q3/client/q3_demo_dm68.hpp"

#include <algorithm>

#include "shooters_edge/classic/protocol/info.hpp"

namespace shooters_edge::client {

namespace {

int32_t read_i32(std::span<const uint8_t> b, size_t at) {
  return int32_t(uint32_t(b[at]) | uint32_t(b[at + 1]) << 8 | uint32_t(b[at + 2]) << 16 |
                 uint32_t(b[at + 3]) << 24);
}

void put_i32(std::vector<uint8_t>& out, int32_t v) {
  for (int i = 0; i < 4; i++) out.push_back(uint8_t(uint32_t(v) >> (8 * i)));
}

enum class Block : uint8_t { message, end, mark, cut, bad };

// The block at `at`: its sequence and message, `at` moved past it.
Block next_block(std::span<const uint8_t> file, size_t& at, int32_t& sequence,
                 std::span<const uint8_t>& message, int32_t& length) {
  if (at == file.size()) return Block::end;
  if (file.size() - at < 8) return Block::cut;
  sequence = read_i32(file, at);
  length = read_i32(file, at + 4);
  if (length == -1) return Block::mark;
  if (length < 0 || size_t(length) > ge::gen3::kMaxMessage) return Block::bad;
  if (file.size() - at - 8 < size_t(length)) return Block::cut;
  message = file.subspan(at + 8, size_t(length));
  at += 8 + size_t(length);
  return Block::message;
}

}  // namespace

bool is_q3_demo(std::span<const uint8_t> bytes) {
  if (bytes.size() < 8) return false;
  const int32_t length = read_i32(bytes, 4);
  if (length < 5 || size_t(length) > ge::gen3::kMaxMessage) return false;
  // The message's start: the acknowledged command, then server commands, if any, up to the game
  // state. Its end need not have come yet.
  ge::gen3::BitReader r{bytes.subspan(8, std::min(size_t(length), bytes.size() - 8))};
  r.read_long();
  for (;;) {
    const int op = r.read_byte();
    if (r.damaged) return false;
    if (op == ge::gen3::kSvcGameState) return true;
    if (op != ge::gen3::kSvcServerCommand) return false;
    r.read_long();
    r.read_string();
    if (r.run_out()) return false;
  }
}

Q3DemoRead q3_demo_next(Q3DemoReader& d, std::string& error) {
  const size_t start = d.at;
  std::span<const uint8_t> message;
  int32_t length = 0;
  switch (next_block(d.file, d.at, d.sequence, message, length)) {
    case Block::end:
      return Q3DemoRead::end;
    case Block::mark:
      d.marked = true;
      return Q3DemoRead::end;
    case Block::cut:
      d.cut = true;
      return Q3DemoRead::end;
    case Block::bad:
      error = "the recording's block " + std::to_string(d.blocks) + " at byte " +
              std::to_string(start) + " says it is " + std::to_string(length) +
              " bytes long, which no message is (at most " + std::to_string(ge::gen3::kMaxMessage) +
              "). The file is not a Quake III Arena recording, or is damaged from there";
      return Q3DemoRead::error;
    case Block::message:
      break;
  }
  d.message_bytes = message.size();
  std::string why;
  if (!net::q3_read_server_message(d.stream, d.sequence, message, d.news, why)) {
    error = "the recording's block " + std::to_string(d.blocks) + " at byte " +
            std::to_string(start) + " does not read: " + why +
            ". The file is damaged from there: play it up to that point, or record it again";
    return Q3DemoRead::error;
  }
  d.blocks++;
  return Q3DemoRead::message;
}

bool q3_demo_facts(std::span<const uint8_t> file, Q3DemoFacts& out, std::string& error) {
  out = {};
  uint64_t digest = 14695981039346656037ull;
  const auto mix = [&digest](const void* bytes, size_t n) {
    const uint8_t* b = static_cast<const uint8_t*>(bytes);
    for (size_t i = 0; i < n; i++) digest = (digest ^ b[i]) * 1099511628211ull;
  };
  Q3DemoReader d;
  d.file = file;
  for (;;) {
    const Q3DemoRead read = q3_demo_next(d, error);
    if (read == Q3DemoRead::error) return false;
    if (read == Q3DemoRead::end) break;
    out.messages++;
    if (d.news.game_state) {
      out.game_states++;
      out.client = d.stream.game.client;
      out.map =
          ge::classic::protocol::info_get(d.stream.game.strings[net::kQ3CsServerInfo], "mapname");
    }
    for (int32_t c = d.news.first_command; c <= d.news.last_command; c++) {
      const std::string& text = d.stream.command(c);
      mix(&c, sizeof(c));
      mix(text.data(), text.size());
      out.commands++;
    }
    if (d.news.snapshot && !d.news.snapshot_valid) out.unusable++;
    if (!d.news.snapshot_valid) continue;
    const net::Q3Snapshot& snap = d.stream.newest;
    if (out.snapshots++ == 0) out.first_time = snap.server_time;
    out.last_time = snap.server_time;
    out.most_entities = std::max(out.most_entities, snap.entity_count);
    out.entities += snap.entity_count;
    mix(&snap.server_time, sizeof(snap.server_time));
    mix(&snap.flags, 1);
    mix(snap.areas, snap.area_bytes);
    mix(&snap.player, sizeof(snap.player));
    for (int i = 0; i < snap.entity_count; i++)
      mix(&d.stream.entity(snap, i), sizeof(net::Q3EntityState));
  }
  out.cut = d.cut;
  out.digest = digest;
  return true;
}

void q3_demo_append(std::vector<uint8_t>& file, int32_t sequence,
                    std::span<const uint8_t> message) {
  put_i32(file, sequence);
  put_i32(file, int32_t(message.size()));
  file.insert(file.end(), message.begin(), message.end());
}

void q3_demo_end(std::vector<uint8_t>& file) {
  put_i32(file, -1);
  put_i32(file, -1);
}

}  // namespace shooters_edge::client
