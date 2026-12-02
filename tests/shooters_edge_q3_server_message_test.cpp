// Quake III Arena's server messages (q3/server/q3_server_message.hpp): a game state written and
// read back; server commands with their repeats dropped; snapshots as deltas (an entity carried
// over, changed, new off its baseline, removed); a snapshot whose base the client never got read
// and thrown away with the stream kept in step; and every kind of damage refused with words.
//
// ge:summary Test: Quake III Arena's game state, server commands and snapshots written and read
// ge:keywords test q3 server-message gamestate snapshot delta-base valid baseline server-command
// ge:keywords download damage
// ge:skill net shooter testing
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/q3/server/q3_server_message.hpp"

namespace {

namespace cn = shooters_edge::net;

template <class Record>
bool same(const Record& a, const Record& b) {
  return std::memcmp(&a, &b, sizeof(Record)) == 0;
}

// A message being written: the acknowledged command, then what the test adds, then the end.
struct Message {
  std::vector<uint8_t> buffer = std::vector<uint8_t>(cn::kQ3MaxMessage);
  cn::Q3BitWriter w{buffer};
  explicit Message(int32_t acknowledged = 0) { w.write_long(acknowledged); }
  std::span<const uint8_t> done() {
    w.write_byte(cn::kQ3SvcEnd);
    return {buffer.data(), w.size()};
  }
};

cn::Q3EntityState entity(int number, float x) {
  cn::Q3EntityState e = {};
  e.number = number;
  e.type = 2;
  e.pos.base[0] = x;
  e.model = number % 200 + 3;
  return e;
}

cn::Q3GameState small_game() {
  cn::Q3GameState game;
  game.command_sequence = 12;
  game.strings[cn::kQ3CsServerInfo] = "\\mapname\\q3dm6\\protocol\\68";
  game.strings[cn::kQ3CsSystemInfo] = "\\sv_serverid\\99";
  game.strings[700] = std::string(3000, 'x');  // longer than a plain string may be
  game.baselines[40] = entity(40, 128.0f);
  game.baselines[1000] = entity(1000, -64.5f);
  game.client = 5;
  game.checksum_feed = 0x1234ABCD;
  return game;
}

// A world of `entities` at `time` as a snapshot to write.
struct World {
  int32_t time = 0;
  cn::Q3PlayerState player = {};
  std::vector<cn::Q3EntityState> entities;
  uint8_t areas[3] = {1, 2, 3};
  cn::Q3SnapshotOut out() const { return {time, cn::kQ3SnapServerCount, areas, &player, entities}; }
};

// One snapshot message from `from` (null: whole) read into the stream.
bool send(cn::Q3ServerStream& s, const cn::Q3GameState& game, int32_t sequence, const World& to,
          const World* from, int back, cn::Q3MessageNews& news) {
  Message m;
  const cn::Q3SnapshotOut to_out = to.out();
  cn::Q3SnapshotOut from_out;
  if (from) from_out = from->out();
  cn::q3_write_snapshot(m.w, to_out, from ? &from_out : nullptr, back, game.baselines);
  std::string error;
  const bool ok = cn::q3_read_server_message(s, sequence, m.done(), news, error);
  CHECK_MSG(ok, error.c_str());
  return ok;
}

bool holds(const cn::Q3ServerStream& s, const World& w) {
  const cn::Q3Snapshot& snap = s.newest;
  if (snap.server_time != w.time || snap.entity_count != int(w.entities.size())) return false;
  if (!same(snap.player, w.player)) return false;
  if (snap.area_bytes != 3 || std::memcmp(snap.areas, w.areas, 3) != 0) return false;
  for (int i = 0; i < snap.entity_count; i++)
    if (!same(s.entity(snap, i), w.entities[size_t(i)])) return false;
  return true;
}

TEST(a_game_state_reads_back) {
  const cn::Q3GameState game = small_game();
  Message m(77);
  cn::q3_write_game_state(m.w, game);
  cn::Q3ServerStream s;
  cn::Q3MessageNews news;
  std::string error;
  CHECK(cn::q3_read_server_message(s, 3, m.done(), news, error));
  CHECK(news.game_state && !news.snapshot && s.has_game);
  CHECK(s.command_acknowledged == 77);
  CHECK(s.game.command_sequence == 12 && s.command_sequence == 12);
  CHECK(s.game.client == 5 && s.game.checksum_feed == 0x1234ABCD);
  for (int i = 0; i < cn::kQ3ConfigStrings; i++)
    CHECK(s.game.strings[size_t(i)] == game.strings[size_t(i)]);
  for (int i = 0; i < cn::kQ3MaxEntities; i++)
    CHECK(same(s.game.baselines[size_t(i)], game.baselines[size_t(i)]));
}

TEST(server_commands_come_once) {
  cn::Q3ServerStream s;
  cn::Q3MessageNews news;
  std::string error;
  Message a;
  cn::q3_write_server_command(a.w, 1, "print \"one\"");
  cn::q3_write_server_command(a.w, 2, "cs 3 \"two\"");
  CHECK(cn::q3_read_server_message(s, 1, a.done(), news, error));
  CHECK(news.first_command == 1 && news.last_command == 2);
  CHECK(s.command(1) == "print \"one\"" && s.command(2) == "cs 3 \"two\"");
  // The server repeats what was not acknowledged yet, with one more.
  Message b;
  cn::q3_write_server_command(b.w, 2, "cs 3 \"two\"");
  cn::q3_write_server_command(b.w, 3, "print \"three\"");
  CHECK(cn::q3_read_server_message(s, 2, b.done(), news, error));
  CHECK(news.first_command == 3 && news.last_command == 3 && s.command_sequence == 3);
  Message c;
  cn::q3_write_server_command(c.w, 3, "print \"three\"");
  CHECK(cn::q3_read_server_message(s, 3, c.done(), news, error));
  CHECK(news.last_command < news.first_command);  // nothing new
}

TEST(snapshots_delta_from_the_one_before) {
  cn::Q3ServerStream s;
  cn::Q3MessageNews news;
  s.game = small_game();
  World a;
  a.time = 5000;
  a.player.origin[0] = 10.5f;
  a.player.stats[0] = 100;
  a.entities = {entity(2, 1.0f), entity(40, 128.0f), entity(41, 7.0f), entity(900, 3.0f)};
  CHECK(send(s, s.game, 10, a, nullptr, 0, news));
  CHECK(news.snapshot && news.snapshot_valid && s.newest.delta_message == -1);
  CHECK(holds(s, a));
  CHECK(s.newest.flags == cn::kQ3SnapServerCount);

  // 2 carried over, 40 changed, 41 removed, 1000 new off its baseline, 900 carried over.
  World b = a;
  b.time = 5050;
  b.player.origin[0] = 12.25f;
  b.player.ammo[3] = 17;
  b.entities = {entity(2, 1.0f), entity(40, 130.0f), entity(900, 3.0f), entity(1000, -64.5f)};
  b.entities[3].event = 9;
  CHECK(send(s, s.game, 11, b, &a, 1, news));
  CHECK(news.snapshot_valid && s.newest.delta_message == 10 && s.newest.message == 11);
  CHECK(holds(s, b));

  // Nothing changed: still a snapshot of its own, from two back.
  World c = a;
  c.time = 5100;
  CHECK(send(s, s.game, 12, c, &a, 2, news));
  CHECK(news.snapshot_valid && holds(s, c));
}

TEST(a_snapshot_without_its_base_is_thrown_away) {
  cn::Q3ServerStream s;
  cn::Q3MessageNews news;
  s.game = small_game();
  World a;
  a.time = 100;
  a.entities = {entity(7, 1.0f)};
  CHECK(send(s, s.game, 20, a, nullptr, 0, news));
  // Message 21 never came; 22 is a delta from it.
  World lost = a;
  lost.time = 150;
  lost.entities.push_back(entity(8, 2.0f));
  World c = lost;
  c.time = 200;
  c.entities[0].pos.base[0] = 5.0f;
  CHECK(send(s, s.game, 22, c, &lost, 1, news));
  CHECK(news.snapshot && !news.snapshot_valid);
  CHECK(holds(s, a));  // the newest good one is still the first
  // A delta from the thrown one is thrown too; one from the first is good, and so is a whole one.
  World d = c;
  d.time = 250;
  CHECK(send(s, s.game, 23, d, &c, 1, news));
  CHECK(!news.snapshot_valid);
  CHECK(send(s, s.game, 24, d, &a, 4, news));
  CHECK(news.snapshot_valid && holds(s, d));
  World e = d;
  e.time = 300;
  CHECK(send(s, s.game, 25, e, nullptr, 0, news));
  CHECK(news.snapshot_valid && holds(s, e));
}

TEST(a_base_too_old_to_hold_is_no_base) {
  cn::Q3ServerStream s;
  cn::Q3MessageNews news;
  s.game = small_game();
  World a;
  a.time = 100;
  a.entities = {entity(7, 1.0f)};
  CHECK(send(s, s.game, 1, a, nullptr, 0, news));
  // The slot of message 1 is message 33's: a delta said to be from 32 back finds another's.
  World b = a;
  b.time = 200;
  CHECK(send(s, s.game, 33, b, nullptr, 0, news));
  CHECK(send(s, s.game, 65, b, &a, 64, news));
  CHECK(!news.snapshot_valid);
}

TEST(a_download_block_is_handed_over) {
  Message m;
  m.w.write_byte(cn::kQ3SvcDownload);
  m.w.write_short(0);
  m.w.write_long(5000);
  m.w.write_short(4);
  const uint8_t bytes[4] = {9, 8, 7, 6};
  m.w.write_data(bytes);
  m.w.write_byte(cn::kQ3SvcDownload);
  m.w.write_short(0);
  m.w.write_long(-1);
  m.w.write_string("no such file");
  cn::Q3ServerStream s;
  cn::Q3MessageNews news;
  std::string error;
  CHECK(cn::q3_read_server_message(s, 1, m.done(), news, error));
  CHECK(news.downloads.size() == 2);
  if (news.downloads.size() == 2) {
    CHECK(news.downloads[0].file_size == 5000 && news.downloads[0].bytes.size() == 4);
    CHECK(news.downloads[0].bytes[3] == 6);
    CHECK(news.downloads[1].file_size == -1 && news.downloads[1].refusal == "no such file");
  }
}

TEST(damage_is_refused_with_words) {
  cn::Q3ServerStream s;
  cn::Q3MessageNews news;
  std::string error;
  {  // an operation the protocol does not have
    Message m;
    m.w.write_byte(42);
    CHECK(!cn::q3_read_server_message(s, 1, m.done(), news, error));
    CHECK(error.find("operation 42") != std::string::npos);
  }
  {  // no end
    Message m;
    m.w.write_byte(cn::kQ3SvcNop);
    CHECK(!cn::q3_read_server_message(s, 1, {m.buffer.data(), m.w.size()}, news, error));
    CHECK(error.find("cut short") != std::string::npos);
  }
  {  // a config string past the table
    Message m;
    m.w.write_byte(cn::kQ3SvcGameState);
    m.w.write_long(0);
    m.w.write_byte(cn::kQ3SvcConfigString);
    m.w.write_short(2000);
    m.w.write_string("x");
    CHECK(!cn::q3_read_server_message(s, 1, m.done(), news, error));
    CHECK(error.find("index 2000") != std::string::npos);
  }
  {  // an area list longer than there are areas
    Message m;
    m.w.write_byte(cn::kQ3SvcSnapshot);
    m.w.write_long(1);
    m.w.write_byte(0);
    m.w.write_byte(0);
    m.w.write_byte(33);
    CHECK(!cn::q3_read_server_message(s, 1, m.done(), news, error));
    CHECK(error.find("area list") != std::string::npos);
  }
  {  // a snapshot cut inside its entities
    cn::Q3GameState game = small_game();
    Message m;
    World a;
    a.entities = {entity(7, 1.0f), entity(9, 2.0f)};
    const cn::Q3SnapshotOut out = a.out();
    cn::q3_write_snapshot(m.w, out, nullptr, 0, game.baselines);
    const std::span<const uint8_t> whole = m.done();
    CHECK(!cn::q3_read_server_message(s, 1, whole.first(whole.size() - 6), news, error));
    CHECK(!error.empty());
  }
}

}  // namespace
