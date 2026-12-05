// Tests: the commands track (engine/replay/commands.hpp). Commands of several players written
// chunk by chunk read back bit for bit (negative zero and odd floats kept); a player who holds
// still costs two bytes a command; a block reads on its own after the state is started over; the
// one-shot fields (select, mouse) are never carried to the next command; damage is refused with
// the place; the layout goes through a header's meta; and a whole replay file gives its commands
// with their times, or says that it holds none.
//
// ge:summary Tests: the commands track written, read, reset a block, refused when damaged
// ge:keywords test commands track player-input chunk mask round-trip damage layout meta
// ge:skill replay testing
#include <bit>
#include <string>
#include <vector>

#include "check.hpp"
#include "core/prng.hpp"
#include "replay/commands.hpp"
#include "replay/stream.hpp"

namespace rp = ge::replay;

namespace {

// A seeded player's hands: a view that sweeps, buttons that come and go, a weapon picked now and
// then.
std::vector<rp::PlayerCommand> hands(uint32_t seed, int players, int count) {
  ge::core::Rng rng = ge::core::make_rng(seed);
  std::vector<rp::PlayerCommand> last(static_cast<size_t>(players));
  std::vector<rp::PlayerCommand> out;
  for (int i = 0; i < count; i++) {
    const auto p = static_cast<uint32_t>(ge::core::int_in(rng, 0, players - 1));
    rp::PlayerCommand c = last[p];
    c.player = p;
    c.msec = static_cast<uint32_t>(ge::core::int_in(rng, 12, 14));
    if (ge::core::int_in(rng, 0, 9) == 0) c.buttons ^= 1U << ge::core::int_in(rng, 0, 5);
    if (ge::core::int_in(rng, 0, 2) != 0) {
      c.view[0] += static_cast<float>(ge::core::int_in(rng, -20, 20)) * 0.022F;
      c.view[1] += static_cast<float>(ge::core::int_in(rng, -90, 90)) * 0.022F;
    }
    if (ge::core::int_in(rng, 0, 19) == 0) {
      c.move[0] = static_cast<float>(ge::core::int_in(rng, -1, 1)) * 320.0F;
      c.move[1] = static_cast<float>(ge::core::int_in(rng, -1, 1)) * 320.0F;
    }
    c.select = ge::core::int_in(rng, 0, 49) == 0 ? ge::core::int_in(rng, -3, 9) : 0;
    c.mouse[0] = ge::core::int_in(rng, 0, 3) == 0 ? ge::core::int_in(rng, -400, 400) : 0;
    c.mouse[1] = c.mouse[0] / 3;
    last[p] = c;
    out.push_back(c);
  }
  return out;
}

}  // namespace

TEST(commands_read_back_bit_for_bit_chunk_by_chunk) {
  const std::vector<rp::PlayerCommand> all = hands(11, 6, 4000);
  rp::CommandState ws, rs;
  std::vector<rp::PlayerCommand> got;
  std::string error;
  size_t bytes = 0;
  for (size_t at = 0; at < all.size(); at += 9) {
    const size_t n = std::min<size_t>(9, all.size() - at);
    std::vector<uint8_t> chunk;
    rp::commands_chunk(ws, std::span(all).subspan(at, n), chunk);
    bytes += chunk.size();
    CHECK_MSG(rp::read_commands(rs, chunk, got, error), error);
  }
  CHECK(got == all);
  // Far under a plain record a command (four numbers and six floats: 40 bytes).
  CHECK(bytes < all.size() * 12);
}

TEST(a_float_keeps_its_bits_and_a_still_player_costs_two_bytes) {
  rp::PlayerCommand c;
  c.player = 3;
  c.msec = 13;
  c.view[0] = -0.0F;
  c.view[1] = std::bit_cast<float>(0x7fc00123U);  // a NaN with a payload
  c.move[2] = 1e-30F;
  rp::CommandState ws, rs;
  std::vector<uint8_t> chunk;
  rp::commands_chunk(ws, std::span(&c, 1), chunk);
  const size_t first = chunk.size();
  rp::commands_chunk(ws, std::span(&c, 1), chunk);
  CHECK(chunk.size() - first == 3);  // the count, the player, an empty mask
  std::vector<rp::PlayerCommand> got;
  std::string error;
  CHECK(rp::read_commands(rs, std::span(chunk).first(first), got, error));
  CHECK(rp::read_commands(rs, std::span(chunk).subspan(first), got, error));
  CHECK(got.size() == 2);
  for (const rp::PlayerCommand& g : got) {
    CHECK(std::bit_cast<uint32_t>(g.view[0]) == 0x80000000U);
    CHECK(std::bit_cast<uint32_t>(g.view[1]) == 0x7fc00123U);
    CHECK_BITS(static_cast<double>(g.move[2]), static_cast<double>(1e-30F));
  }
}

TEST(select_and_mouse_are_never_carried_to_the_next_command) {
  rp::PlayerCommand a;
  a.select = 7;
  a.mouse[0] = -12;
  a.mouse[1] = 5;
  rp::PlayerCommand b;  // the same player, nothing chosen, the pointer still
  const rp::PlayerCommand two[] = {a, b};
  rp::CommandState ws, rs;
  std::vector<uint8_t> chunk;
  rp::commands_chunk(ws, two, chunk);
  std::vector<rp::PlayerCommand> got;
  std::string error;
  CHECK(rp::read_commands(rs, chunk, got, error));
  CHECK(got.size() == 2 && got[0] == a && got[1] == b);
}

TEST(a_block_reads_on_its_own_after_the_state_starts_over) {
  const std::vector<rp::PlayerCommand> all = hands(5, 4, 600);
  rp::CommandState ws;
  std::vector<uint8_t> first, second;
  rp::commands_chunk(ws, std::span(all).first(300), first);
  rp::commands_reset(ws);
  rp::commands_chunk(ws, std::span(all).subspan(300), second);
  rp::CommandState rs;  // a late reader: the second block alone
  std::vector<rp::PlayerCommand> got;
  std::string error;
  CHECK(rp::read_commands(rs, second, got, error));
  CHECK(got == std::vector<rp::PlayerCommand>(all.begin() + 300, all.end()));
}

TEST(damage_is_refused_with_the_place_and_nothing_half_read) {
  const std::vector<rp::PlayerCommand> all = hands(9, 3, 50);
  rp::CommandState ws;
  std::vector<uint8_t> chunk;
  rp::commands_chunk(ws, all, chunk);
  std::vector<rp::PlayerCommand> got(2);
  std::string error;
  for (size_t cut = 0; cut + 1 < chunk.size(); cut += 7) {
    rp::CommandState rs;
    error.clear();
    CHECK(!rp::read_commands(rs, std::span(chunk).first(cut), got, error));
    CHECK(!error.empty() && got.size() == 2);
  }
  // A slot no game has.
  const std::vector<uint8_t> wild = {1, 0xff, 0xff, 0x7f, 0};
  rp::CommandState rs;
  CHECK(!rp::read_commands(rs, wild, got, error));
  CHECK(error.find("player slot") != std::string::npos);
}

TEST(the_layout_goes_through_a_headers_meta_and_names_the_buttons) {
  rp::CommandLayout l;
  l.by = "client";
  l.buttons = "attack jump use";
  rp::Meta meta = {{"map", "ring"}};
  rp::commands_meta(l, meta);
  rp::CommandLayout back;
  CHECK(rp::commands_layout(meta, back));
  CHECK(back.by == "client" && back.buttons == l.buttons && back.view == l.view);
  CHECK(rp::button_name(back, 0) == "attack" && rp::button_name(back, 2) == "use");
  CHECK(rp::button_name(back, 3).empty());
  CHECK(!rp::commands_layout({{"map", "ring"}}, back));
}

TEST(a_replay_file_gives_its_commands_with_their_times_or_says_it_has_none) {
  const std::vector<rp::PlayerCommand> all = hands(21, 5, 900);
  rp::StreamHeader h;
  h.game = "sample";
  rp::CommandLayout layout;
  layout.buttons = "left right";
  rp::commands_meta(layout, h.meta);
  h.tracks = {{1, rp::TrackKind::state, rp::TrackCodec::zstd, "frames"},
              {4, rp::TrackKind::commands, rp::TrackCodec::zstd, "commands"}};
  rp::StreamWriter w;
  std::vector<uint8_t> file;
  rp::stream_begin(w, h, file);
  rp::CommandState ws;
  std::vector<uint8_t> chunk;
  for (size_t at = 0, frame = 0; at < all.size(); at += 5, frame++) {
    const auto ms = static_cast<int64_t>(frame) * 50;
    rp::stream_add(w, 1, ms, std::vector<uint8_t>{1, 2, 3});
    chunk.clear();
    rp::commands_chunk(ws, std::span(all).subspan(at, 5), chunk);
    rp::stream_add(w, 4, ms, chunk);
    if (frame % 20 == 19) {
      rp::stream_end_block(w, frame % 40 == 39);
      rp::commands_reset(ws);
    }
  }
  rp::stream_finish(w, {});
  std::vector<rp::TimedCommand> got;
  rp::CommandLayout back;
  std::string error;
  CHECK_MSG(rp::stream_commands(file, back, got, error), error);
  CHECK(back.buttons == "left right" && got.size() == all.size());
  bool same = got.size() == all.size();
  for (size_t i = 0; same && i < all.size(); i++)
    same = got[i].command == all[i] && got[i].time_ms == static_cast<int64_t>(i / 5) * 50;
  CHECK(same);

  // A file with no commands track says so, and how one is recorded.
  rp::StreamHeader plain;
  plain.game = "sample";
  plain.tracks = {{1, rp::TrackKind::state, rp::TrackCodec::zstd, "frames"}};
  rp::StreamWriter pw;
  std::vector<uint8_t> none;
  rp::stream_begin(pw, plain, none);
  rp::stream_finish(pw, {});
  got.clear();
  CHECK(!rp::stream_commands(none, back, got, error));
  CHECK(error.find("sv_demo_inputs") != std::string::npos && got.empty());
}
