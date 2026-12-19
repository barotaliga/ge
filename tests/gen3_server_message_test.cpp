// The kit's server messages (gen3/server_message.hpp) over a game's records, here a toy pair (an
// entity of one number, a player of one number): server commands with their repeats dropped, a
// config string's change taken from a command whole and in pieces, a game state and snapshots as
// deltas (carried over, changed, new off a baseline, removed) read back and written again to the
// same bytes, a download block handed over, and damage refused with words.
//
// ge:summary Test: server messages over toy records: commands, cs pieces, snapshots, downloads
// ge:keywords test server-message server-command bcs0 snapshot delta baseline download damage
// ge:keywords records rewrite_server_message
// ge:skill gen3 net testing
#include <algorithm>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "check.hpp"
#include "gen3/delta.hpp"
#include "gen3/server_message_impl.hpp"

namespace gn = ge::gen3;

namespace {

// A game's records: an entity of one number (and its own), a player of one number.
struct Toy {
  struct Entity {
    int number = 0;
    int32_t value = 0;
  };
  struct Player {
    int32_t health = 0;
  };
  static constexpr int kEntityBits = 6;
  static void write_entity(gn::BitWriter& w, const Entity& from, const Entity* to, bool force) {
    if (!to) {
      w.write_bits(from.number, kEntityBits);
      w.write_bits(1, 1);
      return;
    }
    const bool changed = to->value != from.value;
    if (!changed && !force) return;
    w.write_bits(to->number, kEntityBits);
    w.write_bits(0, 1);
    w.write_bits(changed ? 1 : 0, 1);
    if (changed) w.write_long(to->value);
  }
  static bool read_entity(gn::BitReader& r, const Entity& from, Entity& to, int number) {
    if (r.read_bits(1)) {
      to = {gn::kEntityNoneOf<Toy>, 0};
      return false;
    }
    to = from;
    to.number = number;
    if (r.read_bits(1)) to.value = r.read_long();
    return true;
  }
  static void write_player(gn::BitWriter& w, const Player* from, const Player& to) {
    gn::write_time(w, from ? from->health : 0, to.health);
  }
  static void read_player(gn::BitReader& r, const Player* from, Player& to) {
    to.health = gn::read_time(r, from ? from->health : 0);
  }
};
using Stream = gn::ServerStream<Toy>;

// A message being written: the acknowledged command, then what the test adds, then the end.
struct Message {
  std::vector<uint8_t> buffer = std::vector<uint8_t>(gn::kMaxMessage);
  gn::BitWriter w{buffer};
  explicit Message(int32_t acknowledged = 0) { w.write_long(acknowledged); }
  std::span<const uint8_t> done() {
    w.write_byte(gn::kSvcEnd);
    return {buffer.data(), w.size()};
  }
};

// The message read into `s`, then written again from what `s` holds: the same bytes.
bool reads_and_rewrites(Stream& s, int32_t sequence, std::span<const uint8_t> message,
                        gn::MessageNews& news) {
  std::string error;
  if (!gn::read_server_message(s, sequence, message, news, error)) {
    CHECK_MSG(false, error.c_str());
    return false;
  }
  std::vector<uint8_t> again(gn::kMaxMessage);
  gn::BitWriter w{again};
  if (!gn::rewrite_server_message(s, news, w)) return false;
  return w.size() == message.size() && std::equal(message.begin(), message.end(), again.begin());
}

std::vector<int32_t> values(const Stream& s) {
  std::vector<int32_t> out;
  for (int i = 0; i < s.newest.entity_count; i++) {
    out.push_back(s.entity(s.newest, i).number);
    out.push_back(s.entity(s.newest, i).value);
  }
  return out;
}

}  // namespace

TEST(a_game_state_and_snapshots_read_back_and_write_again) {
  gn::GameState<Toy> game;
  game.command_sequence = 4;
  game.strings[gn::kCsServerInfo] = "\\mapname\\arena";
  game.baselines[9] = {9, 900};
  game.client = 2;
  game.checksum_feed = 77;
  Stream s;
  gn::MessageNews news;
  {
    Message m(5);
    gn::write_game_state(m.w, game);
    CHECK(reads_and_rewrites(s, 1, m.done(), news));
    CHECK(news.game_state && s.has_game && s.command_acknowledged == 5);
    CHECK(s.game.strings[gn::kCsServerInfo] == game.strings[gn::kCsServerInfo]);
    CHECK(s.game.baselines[9].value == 900 && s.game.client == 2 && s.game.checksum_feed == 77);
  }
  const uint8_t areas[2] = {1, 3};
  const Toy::Player p1{100}, p2{125};  // a time codec: it only counts up
  const std::vector<Toy::Entity> first = {{3, 30}, {5, 50}};
  // 3 carried over, 5 removed, 7 new off an empty baseline, 9 new off its own baseline.
  const std::vector<Toy::Entity> second = {{3, 30}, {7, 70}, {9, 901}};
  const gn::SnapshotOut<Toy> a{1000, 0, areas, &p1, first};
  const gn::SnapshotOut<Toy> b{1050, gn::kSnapServerCount, areas, &p2, second};
  {
    Message m;
    gn::write_snapshot<Toy>(m.w, a, nullptr, 0, s.game.baselines);
    CHECK(reads_and_rewrites(s, 2, m.done(), news));
    CHECK(news.snapshot_valid && s.newest.server_time == 1000 && s.newest.player.health == 100);
    CHECK(values(s) == std::vector<int32_t>({3, 30, 5, 50}));
  }
  {
    Message m;
    gn::write_snapshot<Toy>(m.w, b, &a, 1, s.game.baselines);
    CHECK(reads_and_rewrites(s, 3, m.done(), news));
    CHECK(news.snapshot_valid && s.newest.delta_message == 2 && s.newest.player.health == 125);
    CHECK(values(s) == std::vector<int32_t>({3, 30, 7, 70, 9, 901}));
    CHECK(s.newest.area_bytes == 2 && s.newest.areas[1] == 3);
  }
  {  // a delta from a message the client never got is read and thrown away
    Message m;
    gn::write_snapshot<Toy>(m.w, a, &b, 2, s.game.baselines);
    std::string error;
    CHECK(gn::read_server_message(s, 6, m.done(), news, error));
    CHECK(news.snapshot && !news.snapshot_valid && !news.thrown_why.empty());
    CHECK(s.newest.message == 3);
  }
}

TEST(a_config_string_change_is_taken_whole_and_in_pieces) {
  std::vector<std::string> strings(gn::kConfigStrings);
  std::string pieces;
  std::string text = "cs 20 \"a short one\"";
  CHECK(gn::take_string_command(strings, pieces, text) == 20);
  CHECK(strings[20] == "a short one");
  text = "bcs0 21 \"the start, \"";
  CHECK(gn::take_string_command(strings, pieces, text) == -1);
  text = "bcs1 21 \"the middle, \"";
  CHECK(gn::take_string_command(strings, pieces, text) == -1);
  text = "bcs2 21 \"the end\"";
  CHECK(gn::take_string_command(strings, pieces, text) == 21);
  CHECK(strings[21] == "the start, the middle, the end");
  CHECK(text == "cs 21 \"the start, the middle, the end\"" && pieces.empty());
  text = "print \"not a config string\"";
  CHECK(gn::take_string_command(strings, pieces, text) == -1);
  text = "cs 5000 \"past the table\"";
  CHECK(gn::take_string_command(strings, pieces, text) == -1);
}

TEST(server_commands_come_once) {
  Stream s;
  gn::MessageNews news;
  std::string error;
  Message a;
  gn::write_server_command(a.w, 1, "print \"one\"");
  gn::write_server_command(a.w, 2, "cs 3 \"two\"");
  CHECK(gn::read_server_message(s, 1, a.done(), news, error));
  CHECK(news.first_command == 1 && news.last_command == 2);
  CHECK(s.command(1) == "print \"one\"" && s.command(2) == "cs 3 \"two\"");
  // The server repeats what was not acknowledged yet, with one more.
  Message b;
  gn::write_server_command(b.w, 2, "cs 3 \"two\"");
  gn::write_server_command(b.w, 3, "print \"three\"");
  CHECK(gn::read_server_message(s, 2, b.done(), news, error));
  CHECK(news.first_command == 3 && news.last_command == 3 && s.command_sequence == 3);
  Message c;
  gn::write_server_command(c.w, 3, "print \"three\"");
  CHECK(gn::read_server_message(s, 3, c.done(), news, error));
  CHECK(news.last_command < news.first_command);  // nothing new
}

TEST(a_download_block_is_handed_over) {
  Message m;
  m.w.write_byte(gn::kSvcDownload);
  m.w.write_short(0);
  m.w.write_long(5000);
  m.w.write_short(4);
  const uint8_t bytes[4] = {9, 8, 7, 6};
  m.w.write_data(bytes);
  m.w.write_byte(gn::kSvcDownload);
  m.w.write_short(0);
  m.w.write_long(-1);
  m.w.write_string("no such file");
  Stream s;
  gn::MessageNews news;
  std::string error;
  CHECK(gn::read_server_message(s, 1, m.done(), news, error));
  CHECK(news.downloads.size() == 2);
  if (news.downloads.size() == 2) {
    CHECK(news.downloads[0].file_size == 5000 && news.downloads[0].bytes.size() == 4);
    CHECK(news.downloads[0].bytes[3] == 6);
    CHECK(news.downloads[1].file_size == -1 && news.downloads[1].refusal == "no such file");
  }
}

TEST(damage_is_refused_with_words) {
  Stream s;
  gn::MessageNews news;
  std::string error;
  {  // an operation the wire does not have
    Message m;
    m.w.write_byte(42);
    CHECK(!gn::read_server_message(s, 1, m.done(), news, error));
    CHECK(error.find("operation 42") != std::string::npos);
  }
  {  // no end
    Message m;
    m.w.write_byte(gn::kSvcNop);
    CHECK(!gn::read_server_message(s, 1, {m.buffer.data(), m.w.size()}, news, error));
    CHECK(error.find("cut short") != std::string::npos);
  }
  {  // a config string past the table
    Message m;
    m.w.write_byte(gn::kSvcGameState);
    m.w.write_long(0);
    m.w.write_byte(gn::kSvcConfigString);
    m.w.write_short(2000);
    m.w.write_string("x");
    CHECK(!gn::read_server_message(s, 1, m.done(), news, error));
    CHECK(error.find("index 2000") != std::string::npos);
  }
  {  // an area list longer than there are areas
    Message m;
    m.w.write_byte(gn::kSvcSnapshot);
    m.w.write_long(1);
    m.w.write_byte(0);
    m.w.write_byte(0);
    m.w.write_byte(33);
    CHECK(!gn::read_server_message(s, 1, m.done(), news, error));
    CHECK(error.find("area list") != std::string::npos);
  }
}
