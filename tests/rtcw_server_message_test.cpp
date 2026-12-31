// Tests: Return to Castle Wolfenstein's server messages (games/shooters_edge/games/rtcw/server/
// rtcw_server_message.hpp). In both releases a game state with config strings past the kit's
// default count reads back whole; snapshots carry the player's state and entities, whole and
// against the one before; the stream holds the game's 256 reliable commands; a message read is
// written again to the same bytes.
//
// ge:summary Tests of Return to Castle Wolfenstein's server messages: both releases' records
// ge:keywords rtcw server-message game-state snapshot wire-limits config-strings rewrite
// ge:skill net testing
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_server_message.hpp"

namespace {

namespace cn = shooters_edge::net;

// A message being written: the acknowledged command, then what the test adds, then the end.
struct Message {
  std::vector<uint8_t> buffer = std::vector<uint8_t>(cn::kRtcwWireLimits.message_bytes);
  ge::gen3::BitWriter w{buffer};
  explicit Message(int32_t acknowledged = 0) { w.write_long(acknowledged); }
  std::span<const uint8_t> done() {
    w.write_byte(ge::gen3::kSvcEnd);
    return {buffer.data(), w.size()};
  }
};

cn::RtcwEntityState crate(int number, float x) {
  cn::RtcwEntityState e;
  e.number = number;
  e.type = 3;
  e.pos.base[0] = x;
  e.model = number % 400 + 1;
  e.density = 5;
  return e;
}

template <class R>
cn::RtcwGameState<R> village() {
  cn::RtcwGameState<R> game;
  game.command_sequence = 3;
  game.strings[ge::gen3::kCsServerInfo] = "\\mapname\\village1";
  game.strings[1500] = "past the kit's default count";
  game.strings[2047] = "the last one";
  game.baselines[64] = crate(64, 32.0f);
  game.client = 0;
  game.checksum_feed = 77;
  return game;
}

template <class R>
void game_state_reads_back() {
  const cn::RtcwGameState<R> game = village<R>();
  Message m(5);
  cn::rtcw_write_game_state<R>(m.w, game);
  const std::span<const uint8_t> sent = m.done();
  cn::RtcwServerStream<R> s;
  ge::gen3::MessageNews news;
  std::string error;
  CHECK_MSG(cn::rtcw_read_server_message<R>(s, 1, sent, news, error), error.c_str());
  CHECK(news.game_state && s.game.strings.size() == 2048);
  CHECK(s.game.strings[1500] == game.strings[1500] && s.game.strings[2047] == "the last one");
  CHECK(ge::gen3::same_bits(s.game.baselines[64], game.baselines[64]));
  CHECK(s.game.checksum_feed == 77);
  CHECK(s.commands.size() == 256);

  // The kit writes what it read again, to the same bytes.
  std::vector<uint8_t> again(cn::kRtcwWireLimits.message_bytes);
  ge::gen3::BitWriter w{again};
  CHECK(ge::gen3::rewrite_server_message(s, news, w));
  CHECK(w.size() == sent.size() && std::memcmp(again.data(), sent.data(), sent.size()) == 0);
}

template <class R>
void snapshots_read_back() {
  cn::RtcwServerStream<R> s;
  s.game = village<R>();
  ge::gen3::MessageNews news;
  std::string error;
  const uint8_t areas[2] = {0xff, 0x01};
  cn::RtcwPlayerState player;
  player.command_time = 9000;
  player.origin[2] = 24.0f;
  player.ammo[50] = 12;
  player.ammo_clip[3] = 8;
  std::vector<cn::RtcwEntityState> first = {crate(64, 32.0f), crate(65, 1.5f), crate(800, -4.0f)};
  Message a;
  const cn::RtcwSnapshotOut<R> a_out = {9000, 0, areas, &player, first};
  cn::rtcw_write_snapshot<R>(a.w, a_out, nullptr, 0, s.game.baselines);
  CHECK_MSG(cn::rtcw_read_server_message<R>(s, 10, a.done(), news, error), error.c_str());
  CHECK(news.snapshot_valid && s.newest.entity_count == 3);
  CHECK(ge::gen3::same_bits(s.newest.player, player));
  for (int i = 0; i < 3; i++) CHECK(ge::gen3::same_bits(s.entity(s.newest, i), first[size_t(i)]));

  // The next frame against the first: a crate moves, one goes, the clip empties.
  cn::RtcwPlayerState next_player = player;
  next_player.command_time = 9050;
  next_player.ammo_clip[3] = 0;
  std::vector<cn::RtcwEntityState> second = {crate(64, 40.0f), crate(800, -4.0f)};
  Message b;
  const cn::RtcwSnapshotOut<R> b_out = {9050, 0, areas, &next_player, second};
  cn::rtcw_write_snapshot<R>(b.w, b_out, &a_out, 1, s.game.baselines);
  CHECK_MSG(cn::rtcw_read_server_message<R>(s, 11, b.done(), news, error), error.c_str());
  CHECK(news.snapshot_valid && s.newest.delta_message == 10 && s.newest.entity_count == 2);
  CHECK(ge::gen3::same_bits(s.newest.player, next_player));
  for (int i = 0; i < 2; i++) CHECK(ge::gen3::same_bits(s.entity(s.newest, i), second[size_t(i)]));
}

TEST(a_single_player_game_state_reads_back_with_its_wider_limits) {
  game_state_reads_back<cn::RtcwSpRecords>();
}
TEST(a_multiplayer_game_state_reads_back_with_its_wider_limits) {
  game_state_reads_back<cn::RtcwMpRecords>();
}
TEST(single_player_snapshots_read_back) { snapshots_read_back<cn::RtcwSpRecords>(); }
TEST(multiplayer_snapshots_read_back) { snapshots_read_back<cn::RtcwMpRecords>(); }

}  // namespace
