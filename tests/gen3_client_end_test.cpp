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
