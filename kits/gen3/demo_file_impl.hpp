// The client recording's reader and facts over a game's records (demo_file.hpp says what they
// do). A game includes this in ONE file and instantiates the templates for its records, beside
// server_message_impl.hpp's.
//
// ge:summary The client recording's reader and facts over a game's records, for one file to
// ge:summary instantiate
// ge:keywords demo dm_68 reader facts digest instantiate records
// ge:skill gen3 replay net
// ge:test tests/gen3_demo_file_test.cpp
#pragma once

#include <algorithm>
#include <string>

#include "gen3/demo_file.hpp"
#include "gen3/oob.hpp"

namespace ge::gen3 {

namespace demo_file_detail {

enum class Block : uint8_t { message, end, mark, cut, bad };

int32_t read_i32(std::span<const uint8_t> b, size_t at);
// A block longer than `most` bytes is bad.
Block next_block(std::span<const uint8_t> file, size_t& at, int32_t& sequence,
                 std::span<const uint8_t>& message, int32_t& length, size_t most);

}  // namespace demo_file_detail

template <class Records>
DemoRead demo_next(DemoReader<Records>& d, std::string& error) {
  using demo_file_detail::Block;
  const size_t start = d.at;
  std::span<const uint8_t> message;
  int32_t length = 0;
  constexpr size_t kMost = limits_of<Records>().message_bytes;
  switch (demo_file_detail::next_block(d.file, d.at, d.sequence, message, length, kMost)) {
    case Block::end:
      return DemoRead::end;
    case Block::mark:
      d.marked = true;
      return DemoRead::end;
    case Block::cut:
      d.cut = true;
      return DemoRead::end;
    case Block::bad:
      error = "the recording's block " + std::to_string(d.blocks) + " at byte " +
              std::to_string(start) + " says it is " + std::to_string(length) +
              " bytes long, which no message is (at most " + std::to_string(kMost) +
              "). The file is not a recording of this game, or is damaged from there";
      return DemoRead::error;
    case Block::message:
      break;
  }
  d.message_bytes = message.size();
  std::string why;
  if (!read_server_message(d.stream, d.sequence, message, d.news, why)) {
    error = "the recording's block " + std::to_string(d.blocks) + " at byte " +
            std::to_string(start) + " does not read: " + why +
            ". The file is damaged from there: play it up to that point, or record it again";
    return DemoRead::error;
  }
  d.blocks++;
  return DemoRead::message;
}

template <class Records>
bool demo_facts(std::span<const uint8_t> file, DemoFacts& out, std::string& error) {
  out = {};
  uint64_t digest = 14695981039346656037ull;
  const auto mix = [&digest](const void* bytes, size_t n) {
    const uint8_t* b = static_cast<const uint8_t*>(bytes);
    for (size_t i = 0; i < n; i++) digest = (digest ^ b[i]) * 1099511628211ull;
  };
  DemoReader<Records> d;
  d.file = file;
  for (;;) {
    const DemoRead read = demo_next(d, error);
    if (read == DemoRead::error) return false;
    if (read == DemoRead::end) break;
    out.messages++;
    if (d.news.game_state) {
      out.game_states++;
      out.client = d.stream.game.client;
      out.map = packet_info_value(d.stream.game.strings[kCsServerInfo], "mapname");
    }
    for (int32_t c = d.news.first_command; c <= d.news.last_command; c++) {
      const std::string& text = d.stream.command(c);
      mix(&c, sizeof(c));
      mix(text.data(), text.size());
      out.commands++;
    }
    if (d.news.snapshot && !d.news.snapshot_valid) out.unusable++;
    if (!d.news.snapshot_valid) continue;
    const Snapshot<Records>& snap = d.stream.newest;
    if (out.snapshots++ == 0) out.first_time = snap.server_time;
    out.last_time = snap.server_time;
    out.most_entities = std::max(out.most_entities, snap.entity_count);
    out.entities += snap.entity_count;
    mix(&snap.server_time, sizeof(snap.server_time));
    mix(&snap.flags, 1);
    mix(snap.areas, snap.area_bytes);
    mix(&snap.player, sizeof(snap.player));
    for (int i = 0; i < snap.entity_count; i++)
      mix(&d.stream.entity(snap, i), sizeof(typename Records::Entity));
  }
  out.cut = d.cut;
  out.digest = digest;
  return true;
}

}  // namespace ge::gen3
