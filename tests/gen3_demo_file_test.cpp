// The kit's client recording (gen3/demo_file.hpp) over toy records (an entity of one number, a
// player of one number): a recording built block by block opens as one, reads back message by
// message to its end mark, gives its facts, plays up to a cut, and refuses a block of a length no
// message has, saying where; a game's own wider limits (more config strings, more commands held,
// longer blocks) read what the narrow ones refuse.
//
// ge:summary Test: the client recording over toy records: opening, reading, facts, cuts, damage
// ge:keywords test demo dm_68 recording is_demo demo_next demo_facts cut end-mark records
// ge:keywords wire-limits limits_of dm_49 dm_60
// ge:skill gen3 replay testing
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "check.hpp"
#include "gen3/delta.hpp"
#include "gen3/demo_file_impl.hpp"
#include "gen3/server_message_impl.hpp"

namespace gn = ge::gen3;

namespace {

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

// The same records on a wire with a later game's limits.
struct WideToy : Toy {
  static constexpr gn::WireLimits kLimits{2048, 256, 32768};
};

struct Message {
  std::vector<uint8_t> buffer = std::vector<uint8_t>(40000);
  gn::BitWriter w{buffer};
  Message() { w.write_long(0); }
  std::span<const uint8_t> done() {
    w.write_byte(gn::kSvcEnd);
    return {buffer.data(), w.size()};
  }
};

// A game state on map "arena" for client 2, a server command, then two snapshots.
std::vector<uint8_t> recording(bool marked) {
  std::vector<uint8_t> file;
  gn::GameState<Toy> game;
  game.strings[gn::kCsServerInfo] = "\\mapname\\arena";
  game.client = 2;
  {
    Message m;
    gn::write_game_state(m.w, game);
    gn::demo_append(file, 1, m.done());
  }
  const uint8_t areas[1] = {1};
  const Toy::Player p1{100}, p2{110};
  const std::vector<Toy::Entity> first = {{3, 30}, {5, 50}};
  const std::vector<Toy::Entity> second = {{3, 31}};
  const gn::SnapshotOut<Toy> a{1000, 0, areas, &p1, first};
  const gn::SnapshotOut<Toy> b{1050, 0, areas, &p2, second};
  {
    Message m;
    gn::write_server_command(m.w, 1, "print \"hello\"");
    gn::write_snapshot<Toy>(m.w, a, nullptr, 0, game.baselines);
    gn::demo_append(file, 2, m.done());
  }
  {
    Message m;
    gn::write_snapshot<Toy>(m.w, b, &a, 1, game.baselines);
    gn::demo_append(file, 3, m.done());
  }
  if (marked) gn::demo_end(file);
  return file;
}

}  // namespace

TEST(a_recording_opens_reads_to_its_end_mark_and_gives_its_facts) {
  const std::vector<uint8_t> file = recording(true);
  CHECK(gn::is_demo(file));
  gn::DemoReader<Toy> d;
  d.file = file;
  std::string error;
  int messages = 0;
  while (gn::demo_next(d, error) == gn::DemoRead::message) messages++;
  CHECK(error.empty() && messages == 3 && d.marked && !d.cut);
  CHECK(d.stream.newest.server_time == 1050 && d.stream.newest.player.health == 110);
  gn::DemoFacts facts;
  CHECK(gn::demo_facts<Toy>(file, facts, error));
  CHECK(facts.map == "arena" && facts.client == 2 && facts.messages == 3);
  CHECK(facts.game_states == 1 && facts.snapshots == 2 && facts.commands == 1);
  CHECK(facts.first_time == 1000 && facts.last_time == 1050 && facts.most_entities == 2);
  CHECK(facts.entities == 3 && !facts.cut && facts.digest != 0);
  gn::DemoFacts unmarked;
  CHECK(gn::demo_facts<Toy>(recording(false), unmarked, error));
  CHECK(unmarked.digest == facts.digest);  // the end mark is not part of what was played
}

TEST(a_cut_recording_plays_up_to_the_cut) {
  std::vector<uint8_t> file = recording(false);
  file.resize(file.size() - 3);
  gn::DemoFacts facts;
  std::string error;
  CHECK(gn::demo_facts<Toy>(file, facts, error));
  CHECK(facts.cut && facts.messages == 2 && facts.snapshots == 1);
}

TEST(a_block_no_message_could_be_is_refused_with_where) {
  std::vector<uint8_t> file = recording(false);
  file.insert(file.end(), {4, 0, 0, 0, 0xff, 0xff, 0xff, 0x7f});
  CHECK(!gn::is_demo(std::span<const uint8_t>(file).subspan(file.size() - 8)));
  gn::DemoFacts facts;
  std::string error;
  CHECK(!gn::demo_facts<Toy>(file, facts, error));
  CHECK(error.find("block 3 at byte") != std::string::npos);
}

TEST(a_game_s_own_limits_hold_more_strings_commands_and_longer_blocks) {
  static_assert(gn::limits_of<Toy>().config_strings == gn::kConfigStrings);
  static_assert(gn::kReliableCommandsOf<WideToy> == 256);
  std::vector<uint8_t> file;
  {
    gn::GameState<WideToy> game;
    CHECK(game.strings.size() == 2048);
    game.strings[gn::kCsServerInfo] = "\\mapname\\castle";
    game.strings[1500] = "past the first thousand";
    Message m;
    gn::write_game_state(m.w, game);
    gn::demo_append(file, 1, m.done());
  }
  {
    Message m;  // longer than the third generation's longest message
    gn::write_server_command(m.w, 1, "print \"one\"");
    std::string noise(1000, ' ');
    uint32_t seed = 1;
    for (int c = 2; c < 30; c++) {
      for (char& ch : noise) ch = char('!' + (seed = seed * 1664525u + 1013904223u) % 90);
      gn::write_server_command(m.w, c, noise);
    }
    gn::write_server_command(m.w, 100, "print \"hundred\"");
    const std::span<const uint8_t> long_one = m.done();
    CHECK(long_one.size() > gn::kMaxMessage);
    gn::demo_append(file, 2, long_one);
  }
  gn::DemoReader<WideToy> wide;
  wide.file = file;
  std::string error;
  CHECK_MSG(gn::demo_next(wide, error) == gn::DemoRead::message, error);
  CHECK(wide.stream.game.strings[1500] == "past the first thousand");
  CHECK_MSG(gn::demo_next(wide, error) == gn::DemoRead::message, error);
  CHECK(wide.stream.command(1) == "print \"one\"");  // 99 back: still held among 256
  CHECK(wide.stream.command(100) == "print \"hundred\"");
  // The third generation's own limits refuse both: the string's index, and the long block.
  gn::DemoReader<Toy> narrow;
  narrow.file = file;
  CHECK(gn::demo_next(narrow, error) == gn::DemoRead::error);
  CHECK(error.find("index 1500") != std::string::npos);
}
