// The kit's client end (gen3/client_end.hpp) against the kit's server end over a toy game: the way
// in step by step to a level's game state, a server command told once, a config string's change
// written into the game state held, a move carried to the server, none from before a new game state
// sent again, and leaving told to it.
//
// ge:summary Test: the client end against the server end over a toy game: way in, commands, moves
// ge:keywords test client-end server-end handshake gamestate server-command config-string usercmd
// ge:keywords disconnect toy-game connect-plain
// ge:skill gen3 net testing
#include <array>
#include <cstdint>
#include <deque>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "check.hpp"
#include "core/prng.hpp"
#include "gen3/client_end_impl.hpp"
#include "gen3/delta.hpp"
#include "gen3/server_end_impl.hpp"
#include "gen3/server_message_impl.hpp"
#include "net/address.hpp"

namespace gn = ge::gen3;

namespace {

// A game's records: an entity of one number (and its own), a player of one number.
struct ToyRecords {
  struct Entity {
    int number = 0;
    int32_t value = 0;
  };
  struct Player {
    int32_t health = 0;
    int32_t command_time = 0;  // not sent: the round trip is not measured here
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
      to = {gn::kEntityNoneOf<ToyRecords>, 0};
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

// The game both ends serve: protocol 7, four seats, a move of its time alone, keyed whole.
struct ToyGame {
  using Records = ToyRecords;
  struct Command {
    int32_t server_time = 0;
  };
  static constexpr int kProtocol = 7;
  static constexpr int kMaxClients = 4;
  static constexpr int kSinglePlayerGame = 2;
  static bool stock_pack(std::string_view) { return false; }
  static void write_command_keyed(gn::BitWriter& w, uint32_t key, const Command&,
                                  const Command& to) {
    w.write_long(int32_t(uint32_t(to.server_time) ^ key));
  }
  static void read_command_keyed(gn::BitReader& r, uint32_t key, const Command&, Command& to) {
    to.server_time = int32_t(uint32_t(r.read_long()) ^ key);
  }
};

// The same game sending its connect as plain text.
struct PlainGame : ToyGame {
  static constexpr bool kConnectPacked = false;
};

const ge::net::Address kServer = ge::net::ipv4(1, 2, 3, 4, 27960);
const ge::net::Address kClient = ge::net::ipv4(5, 6, 7, 8, 27960);

// A server end and a client end with the datagrams between them, stepped 50 ms at a time.
template <class G = ToyGame>
struct PairOf {
  gn::ServerEnd<G> server;
  gn::ClientEnd<G> client;
  std::deque<std::vector<uint8_t>> up, down;
  std::vector<std::vector<uint8_t>> sent;  // every datagram the client sent
  int32_t now = 0;

  PairOf() {
    gn::server_start(server, {}, [this](const ge::net::Address&, std::span<const uint8_t> d) {
      down.emplace_back(d.begin(), d.end());
    });
    server.game.strings[gn::kCsServerInfo] = "\\mapname\\toy\\g_gametype\\0";
    server.game.strings[gn::kCsSystemInfo] = "\\sv_serverid\\5";
    gn::server_level(server, 5);
    gn::ClientConfig config;
    config.qport = 77;
    config.info = "\\name\\toy\\rate\\25000\\snaps\\20";
    gn::client_start(client, config, [this](const ge::net::Address&, std::span<const uint8_t> d) {
      up.emplace_back(d.begin(), d.end());
      sent.emplace_back(d.begin(), d.end());
    });
    gn::client_connect(client, kServer, now);
  }
  void step(int times = 1) {
    for (int i = 0; i < times; i++) {
      now += 50;
      gn::client_frame(client, now);
      for (; !up.empty(); up.pop_front()) gn::server_receive(server, kClient, up.front(), now);
      gn::server_frame(server, now);
      for (; !down.empty(); down.pop_front())
        gn::client_receive(client, kServer, down.front(), now);
    }
  }
  bool heard(gn::ClientEvent::Kind kind) const {
    for (const gn::ClientEvent& e : client.events)
      if (e.kind == kind) return true;
    return false;
  }
};
using Pair = PairOf<>;

}  // namespace

TEST(the_way_in_reaches_the_levels_game_state) {
  Pair pair;
  CHECK(pair.client.stage == gn::ClientStage::asking);
  pair.step(6);
  CHECK(pair.server.slots[0].state == gn::SlotState::primed);
  CHECK(pair.client.stage == gn::ClientStage::primed);
  CHECK(pair.heard(gn::ClientEvent::Kind::game_state));
  CHECK(pair.client.server_id == 5);
  CHECK(pair.client.stream.game.strings[gn::kCsServerInfo] == "\\mapname\\toy\\g_gametype\\0");
  CHECK(std::string(gn::client_stage_name(pair.client.stage)) == "primed");
}

// A server that checks its packs and plays a mod's folder: the client learns the folder from the
// game state, mounts it, and the proof is of that folder's packs.
TEST(a_client_proves_the_packs_of_the_folder_the_server_plays) {
  gn::PackList mods;
  mods.packs = {{"toymod/pak0", {0x44, 0x55}, 0, true, true, true, true}};
  mods.packs[0].id = gn::pack_id(mods.packs[0].sums);
  mods.pure = true;
  for (const bool mounts : {true, false}) {
    Pair pair;
    std::string info = "\\sv_serverid\\5\\fs_game\\toymod";
    gn::packs_tell(mods, info);
    pair.server.game.strings[gn::kCsSystemInfo] = info;
    pair.server.packs = mods;
    std::string folder;
    if (mounts)
      pair.client.config.packs_for = [&](std::string_view system, gn::PackList& mine) {
        folder = gn::packet_info_value(system, "fs_game");
        mine = mods;
      };
    pair.step(6);
    for (int k = 0; k < 6; k++) {
      gn::client_move(pair.client, {pair.now + 10}, pair.now);
      pair.step();
    }
    CHECK(pair.heard(gn::ClientEvent::Kind::dropped) != mounts);
    CHECK(folder == (mounts ? "toymod" : ""));
  }
}

// A game state in pieces that come seconds apart (a low rate): a word in between that does not know
// the level yet makes some servers send it again, and all that follows then waits in their queue.
TEST(a_client_says_nothing_while_a_game_state_comes_in_pieces) {
  Pair pair;
  std::string noise;  // what the wire's code makes no shorter
  ge::core::Rng rng = ge::core::make_rng(7);
  for (int i = 0; i < 3800; i++) noise += char(ge::core::int_in(rng, '0', 'z'));
  for (int i = 0; i < 4; i++)
    pair.server.game.strings[size_t(30 + i)] = noise.substr(size_t(i) * 950, 950);
  // The pieces as the server cuts them, held back with all that follows them.
  std::deque<std::vector<uint8_t>> pieces;
  const auto frame = [&] {
    pair.now += 50;
    gn::client_frame(pair.client, pair.now);
    gn::client_idle(pair.client, pair.now);
    for (; !pair.up.empty(); pair.up.pop_front())
      gn::server_receive(pair.server, kClient, pair.up.front(), pair.now);
    gn::server_frame(pair.server, pair.now);
    for (; !pair.down.empty(); pair.down.pop_front())
      if (!pieces.empty() ||
          (pair.client.stage >= gn::ClientStage::connected && (pair.down.front()[3] & 0x80)))
        pieces.push_back(pair.down.front());
      else
        gn::client_receive(pair.client, kServer, pair.down.front(), pair.now);
  };
  for (int i = 0; i < 12; i++) frame();
  CHECK(pieces.size() >= 3 && pair.client.stage == gn::ClientStage::connected);
  std::vector<std::vector<uint8_t>> first;  // the game state's own
  for (const std::vector<uint8_t>& d : pieces)
    if (d[0] == pieces.front()[0]) first.push_back(d);
  const auto give = [&](size_t i) { gn::client_receive(pair.client, kServer, first[i], pair.now); };
  // The first piece in: nothing is said for as long as the next may take, a second and a half.
  give(0);
  size_t said = pair.sent.size();
  for (int i = 0; i < 30; i++) frame();
  CHECK(pair.sent.size() == said);
  give(1);
  for (int i = 0; i < 30; i++) frame();
  CHECK(pair.sent.size() == said);
  // A piece lost for good: the server hears from the client again.
  for (int i = 0; i < 30; i++) frame();
  CHECK(pair.sent.size() > said);
  for (size_t i = 2; i < first.size(); i++) give(i);
  CHECK(pair.client.stage == gn::ClientStage::primed && pair.client.game_states == 1);
  // The same of the level told again to a client that waits for it (its packs are in).
  said = pair.sent.size();
  frame();
  CHECK(pair.sent.size() > said);
  gn::Channel again = gn::channel_with(1 << 14);
  again.outgoing_sequence = pair.client.channel.incoming_sequence + 50;
  std::vector<uint8_t> piece(2000);
  const std::vector<uint8_t> big(4000, 1);
  piece.resize(gn::channel_transmit(again, big, piece.data()));
  gn::client_receive(pair.client, kServer, piece, pair.now);
  said = pair.sent.size();
  for (int i = 0; i < 20; i++) frame();
  CHECK(pair.sent.size() == said);
  // While a file comes down its blocks are answered whatever else is in pieces.
  gn::client_fetch(pair.client, "toy/pak1.pk3");
  frame();
  CHECK(pair.sent.size() > said);
}

TEST(a_server_command_is_told_once_and_a_config_string_change_kept) {
  Pair pair;
  pair.step(6);
  pair.client.events.clear();
  gn::server_command(pair.server, 0, "print \"hello\"\n");
  gn::server_set_string(pair.server, 20, "models/toy.md3");
  pair.step(30);
  int told = 0;
  for (const gn::ClientEvent& e : pair.client.events)
    told += e.kind == gn::ClientEvent::Kind::command && e.text == "print \"hello\"\n" ? 1 : 0;
  CHECK(told == 1);
  CHECK(pair.client.stream.game.strings[20] == "models/toy.md3");
}

TEST(a_move_puts_the_client_in_the_game_and_leaving_is_told) {
  Pair pair;
  pair.step(6);
  gn::client_move(pair.client, {pair.now + 10}, pair.now);
  pair.step();
  CHECK(pair.server.slots[0].state == gn::SlotState::active);
  bool began = false;
  for (const auto& e : pair.server.events) began |= e.kind == gn::EventKind::began;
  CHECK(began);
  gn::client_disconnect(pair.client, pair.now);
  CHECK(pair.client.stage == gn::ClientStage::idle);
  pair.step();
  CHECK(pair.server.slots[0].state == gn::SlotState::zombie);
}

// A level started again in place with its clock gone back (a save loaded): the moves made before
// the new game state are not sent again, and the first ones after it run at once.
TEST(a_new_game_state_starts_the_moves_afresh) {
  for (const bool old_client : {false, true}) {
    Pair pair;
    pair.step(6);
    for (int32_t time = 90000; time < 90300; time += 50) {
      gn::client_move(pair.client, {time}, pair.now);
      pair.step();
    }
    CHECK(pair.server.slots[0].last_move.server_time == 90250);
    const std::array<ToyGame::Command, gn::kMovesHeld> before = pair.client.moves;

    pair.server.game.strings[gn::kCsSystemInfo] = "\\sv_serverid\\6";
    gn::server_level(pair.server, 6);
    for (int i = 0; i < 30; i++) {  // the level learnt by its next messages
      gn::client_idle(pair.client, pair.now);
      pair.step();
    }
    CHECK(pair.client.server_id == 6 && pair.client.game_states == 2);
    if (old_client) {  // one that keeps its moves and sends the last again with the first new one
      pair.client.moves = before;
      pair.client.moves_before = 0;
      for (auto& sent : pair.client.sent) sent.move_number = pair.client.move_number - 1;
    }
    pair.server.events.clear();
    std::vector<int32_t> ran;
    for (int32_t time = 400; time < 600; time += 50) {
      gn::client_move(pair.client, {time}, pair.now);
      pair.step();
    }
    int began = 0;
    for (const auto& e : pair.server.events) {
      if (e.kind == gn::EventKind::began) began = e.move.server_time;
      if (e.kind == gn::EventKind::move) ran.push_back(e.move.server_time);
    }
    CHECK(began == 400);
    CHECK((ran == std::vector<int32_t>{450, 500, 550}));
    CHECK(pair.server.slots[0].last_move.server_time == 550);
  }
}

// A client beside the server on a line that delays each datagram by up to 40 ms, so that two sent
// close together may swap: the pieces of a long game state sent a pass (5 ms) apart are lost, and
// sent again they are spaced until they arrive.
TEST(a_long_game_state_gets_through_a_near_line_that_swaps_packets) {
  const ge::net::Address near = ge::net::ipv4(192, 168, 0, 9, 27960);
  for (const int32_t jitter : {0, 40}) {
    for (uint32_t seed = 1; seed <= 8; seed++) {
      ge::core::Rng rng = ge::core::make_rng(seed);
      struct Late {
        int32_t at;
        std::vector<uint8_t> bytes;
      };
      std::vector<Late> up, down;
      int32_t now = 0;
      const auto late = [&] { return now + int32_t(ge::core::next(rng) * (jitter + 1)); };
      gn::ServerEnd<ToyGame> server;
      gn::ClientEnd<ToyGame> client;
      gn::server_start(server, {}, [&](const ge::net::Address&, std::span<const uint8_t> d) {
        down.push_back({late(), {d.begin(), d.end()}});
      });
      server.game.strings[gn::kCsServerInfo] = "\\mapname\\toy\\g_gametype\\0";
      server.game.strings[gn::kCsSystemInfo] = "\\sv_serverid\\5";
      for (size_t i = 100; i < 200; i++)  // some ten pieces of it
        for (int c = 0; c < 120; c++)
          server.game.strings[i] += char('a' + int(ge::core::next(rng) * 26));
      gn::server_level(server, 5);
      gn::ClientConfig config;
      config.qport = 77;
      config.info = "\\name\\toy\\rate\\25000\\snaps\\20";
      gn::client_start(client, config, [&](const ge::net::Address&, std::span<const uint8_t> d) {
        up.push_back({late(), {d.begin(), d.end()}});
      });
      gn::client_connect(client, kServer, now);
      const auto arrive = [&](std::vector<Late>& line, const auto& take) {
        for (;;) {
          size_t first = line.size();
          for (size_t i = 0; i < line.size(); i++)
            if (line[i].at <= now && (first == line.size() || line[i].at < line[first].at))
              first = i;
          if (first == line.size()) return;
          const std::vector<uint8_t> bytes = std::move(line[first].bytes);
          line.erase(line.begin() + ptrdiff_t(first));
          take(bytes);
        }
      };
      while (now < 12000 && client.stage != gn::ClientStage::primed) {
        now += 5;
        gn::client_frame(client, now);
        if (now % 50 == 0 && client.stage == gn::ClientStage::connected)
          gn::client_idle(client, now);
        arrive(up, [&](const auto& d) { gn::server_receive(server, near, d, now); });
        gn::server_frame(server, now);
        arrive(down, [&](const auto& d) { gn::client_receive(client, kServer, d, now); });
      }
      CHECK_MSG(client.stage == gn::ClientStage::primed,
                "jitter " + std::to_string(jitter) + " seed " + std::to_string(seed) + ": " +
                    std::to_string(server.slots[0].game_states) + " game states sent");
      CHECK(server.slots[0].channel.pieces_out > 8);
      if (jitter == 0)  // a line that keeps their order: sent once, a piece a pass
        CHECK(server.slots[0].game_states == 1 && !server.slots[0].swaps_pieces && now < 1000);
      else
        CHECK(now < 6000);
    }
  }
}

// The words a game leaves out of the wait, and its own line for a client that leaves.
TEST(a_game_hands_in_its_words_pace_and_its_leaving_line) {
  Pair pair;
  pair.server.config.words = {.gap_ms = 400, .free = {"score"}, .free_starts_wait = false};
  pair.server.leave_line = [](std::string_view name, std::string_view reason) {
    return "<" + std::string(name) + "> gone: " + std::string(reason) + "\n";
  };
  pair.step(6);
  gn::client_move(pair.client, {pair.now + 10}, pair.now);
  pair.step();
  const auto said = [&](std::initializer_list<const char*> lines) {
    pair.server.events.clear();
    for (const char* l : lines) gn::client_command(pair.client, l);
    gn::client_idle(pair.client, pair.now);
    pair.step();
    std::string all;
    for (const auto& e : pair.server.events)
      if (e.kind == gn::EventKind::command) all += e.text + ";";
    return all;
  };
  CHECK(said({"SCORE", "say a", "score", "say b", "score"}) == "SCORE;say a;score;score;");
  pair.step(8);
  CHECK(said({"say c"}) == "say c;");  // the game's own wait, not a second
  pair.server.config.words.free_starts_wait = true;
  pair.step(8);
  CHECK(said({"score", "say d"}) == "score;");
  gn::server_drop(pair.server, 0, "kicked");
  const auto& slot = pair.server.slots[0];
  bool told = false;
  for (const std::string& c : slot.commands) told |= c == "print \"<toy> gone: kicked\n\"";
  CHECK(told);
}

TEST(a_game_that_sends_its_connect_plain_still_gets_in) {
  PairOf<PlainGame> pair;
  pair.step(6);
  CHECK(pair.client.stage == gn::ClientStage::primed);
  bool plain = false;
  for (const std::vector<uint8_t>& d : pair.sent) {
    const std::string text(d.begin(), d.end());
    plain = plain || (text.compare(4, 9, "connect \"") == 0 &&
                      text.find("\\name\\toy") != std::string::npos);
  }
  CHECK(plain);  // the info went as it is
}

// A client reads no command before a snapshot marked as in the game: one let go while it is still
// loading is sent one, the reason with it; one let go from the game is marked as out of it.
TEST(one_let_go_before_the_level_is_shown_it_so_it_reads_why) {
  for (const bool playing : {false, true}) {
    Pair pair;
    pair.step(6);
    CHECK(pair.client.stage == gn::ClientStage::primed);
    CHECK((pair.client.stream.newest.flags & gn::kSnapNotActive) != 0 ||
          !pair.client.stream.newest.valid);
    if (playing) {
      gn::client_move(pair.client, {pair.now + 10}, pair.now);
      pair.step();
      CHECK(pair.server.slots[0].state == gn::SlotState::active);
    }
    gn::server_drop(pair.server, 0, "your files differ");
    pair.step();
    CHECK(pair.client.stage == gn::ClientStage::idle);
    CHECK(pair.client.stream.newest.valid &&
          ((pair.client.stream.newest.flags & gn::kSnapNotActive) != 0) == playing);
    std::string why;
    for (const gn::ClientEvent& e : pair.client.events)
      if (e.kind == gn::ClientEvent::Kind::dropped) why = e.text;
    CHECK_MSG(why.find("your files differ") != std::string::npos, why);
  }
}
