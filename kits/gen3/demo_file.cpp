// The client recording's block walk and its fixture writer (demo_file.hpp).
//
// ge:summary The client recording format: the block walk, the opening check, the fixture writer
// ge:keywords demo dm_68 block-walk is_demo fixture-writer
// ge:skill gen3 replay net
// ge:test tests/gen3_demo_file_test.cpp
#include "gen3/demo_file.hpp"

#include <algorithm>
#include <cstdlib>
#include <string>

#include "gen3/demo_file_impl.hpp"

namespace ge::gen3 {

namespace demo_file_detail {

int32_t read_i32(std::span<const uint8_t> b, size_t at) {
  return int32_t(uint32_t(b[at]) | uint32_t(b[at + 1]) << 8 | uint32_t(b[at + 2]) << 16 |
                 uint32_t(b[at + 3]) << 24);
}

Block next_block(std::span<const uint8_t> file, size_t& at, int32_t& sequence,
                 std::span<const uint8_t>& message, int32_t& length, size_t most) {
  if (at == file.size()) return Block::end;
  if (file.size() - at < 8) return Block::cut;
  sequence = read_i32(file, at);
  length = read_i32(file, at + 4);
  if (length == -1) return Block::mark;
  if (length < 0 || size_t(length) > most) return Block::bad;
  if (file.size() - at - 8 < size_t(length)) return Block::cut;
  message = file.subspan(at + 8, size_t(length));
  at += 8 + size_t(length);
  return Block::message;
}

namespace {

void put_i32(std::vector<uint8_t>& out, int32_t v) {
  for (int i = 0; i < 4; i++) out.push_back(uint8_t(uint32_t(v) >> (8 * i)));
}

// `r` at the first message's game state, past its operation. False when `bytes` is no recording.
bool find_game_state(std::span<const uint8_t> bytes, BitReader& r) {
  if (bytes.size() < 8) return false;
  const int32_t length = read_i32(bytes, 4);
  if (length < 5 || size_t(length) > kLongestBlock) return false;
  // The message's start: the acknowledged command, then server commands, if any, up to the game
  // state. Its end need not have come yet.
  r = BitReader{bytes.subspan(8, std::min(size_t(length), bytes.size() - 8))};
  r.read_long();
  for (;;) {
    const int op = r.read_byte();
    if (r.damaged) return false;
    if (op == kSvcGameState) return true;
    if (op != kSvcServerCommand) return false;
    r.read_long();
    r.read_string();
    if (r.run_out()) return false;
  }
}

}  // namespace

}  // namespace demo_file_detail

bool is_demo(std::span<const uint8_t> bytes) {
  BitReader r{bytes};
  return demo_file_detail::find_game_state(bytes, r);
}

int demo_protocol(std::span<const uint8_t> bytes) {
  BitReader r{bytes};
  if (!demo_file_detail::find_game_state(bytes, r)) return 0;
  r.read_long();                               // the commands' place
  while (r.read_byte() == kSvcConfigString) {  // the strings come first, in their order
    const int index = r.read_short();
    const std::string text = r.read_big_string();
    if (r.damaged || r.run_out()) return 0;
    if (index == kCsServerInfo) return std::atoi(packet_info_value(text, "protocol").c_str());
  }
  return 0;
}

void demo_append(std::vector<uint8_t>& file, int32_t sequence, std::span<const uint8_t> message) {
  demo_file_detail::put_i32(file, sequence);
  demo_file_detail::put_i32(file, int32_t(message.size()));
  file.insert(file.end(), message.begin(), message.end());
}

void demo_end(std::vector<uint8_t>& file) {
  demo_file_detail::put_i32(file, -1);
  demo_file_detail::put_i32(file, -1);
}

}  // namespace ge::gen3
