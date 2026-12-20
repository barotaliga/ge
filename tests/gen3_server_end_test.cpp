// The kit's server end (gen3/server_end.hpp) over a toy game: where an address is (this machine,
// the server's own network), a challenge handed and a connect taken with it, a connect refused in
// words (another protocol, no challenge, no seat), a server of the game's single-player type
// hidden from everyone but this machine, a server command written into the next message, and a
// remote console's long answer cut into packets.
//
// ge:summary Test: the server end over a toy game: addresses, handshake, refusals, single player
// ge:keywords test server-end handshake challenge connect refusal single-player rcon this_machine
// ge:keywords on_own_network toy-game wire-limits connect-plain
// ge:skill gen3 net testing
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "gen3/oob.hpp"
#include "gen3/server_end_impl.hpp"
#include "gen3/server_message_impl.hpp"
#include "net/address.hpp"

namespace gn = ge::gen3;

namespace {

// A game's records: an entity of one number, a player of one number (nothing is delta coded:
// the handshake never sends a snapshot of them).
struct ToyRecords {
  struct Entity {
    int number = 0;
  };
  struct Player {
    int32_t health = 0;
  };
  static constexpr int kEntityBits = 6;
  static void write_entity(gn::BitWriter& w, const Entity& from, const Entity* to, bool force) {
    if (!to || force) w.write_bits(from.number, kEntityBits);
  }
  static bool read_entity(gn::BitReader&, const Entity&, Entity& to, int number) {
    to.number = number;
    return true;
  }
  static void write_player(gn::BitWriter& w, const Player*, const Player& to) {
    w.write_long(to.health);
  }
  static void read_player(gn::BitReader& r, const Player*, Player& to) {
    to.health = r.read_long();
  }
};

// The game the end serves: protocol 7, four seats, single player as game type 2, "base0" its own.
struct ToyGame {
  using Records = ToyRecords;
  struct Command {
    int32_t server_time = 0;
  };
  static constexpr int kProtocol = 7;
  static constexpr int kMaxClients = 4;
  static constexpr int kSinglePlayerGame = 2;
  static bool stock_pack(std::string_view bare) { return bare == "base/base0"; }
  static void read_command_keyed(gn::BitReader& r, uint32_t key, const Command&, Command& to) {
    to.server_time = int32_t(uint32_t(r.read_long()) ^ key);
  }
};

// A game with more of everything (`kLimits`): more config strings, more commands held, longer
// messages; the same records and handshake otherwise.
struct WideRecords : ToyRecords {
  static constexpr gn::WireLimits kLimits{2048, 256, 32768};
};
struct WideGame : ToyGame {
  using Records = WideRecords;
};
// A game whose connect comes as plain text.
struct PlainGame : ToyGame {
  static constexpr bool kConnectPacked = false;
};

}  // namespace

template void gn::server_start<ToyGame>(gn::ServerEnd<ToyGame>&, const gn::ServerConfig&, gn::Send);
template void gn::server_receive<ToyGame>(gn::ServerEnd<ToyGame>&, const ge::net::Address&,
                                          std::span<const uint8_t>, int32_t);
template void gn::server_command<ToyGame>(gn::ServerEnd<ToyGame>&, int, std::string_view);
template void gn::server_frame<ToyGame>(gn::ServerEnd<ToyGame>&, int32_t);
template void gn::server_rcon_answer<ToyGame>(gn::ServerEnd<ToyGame>&, const ge::net::Address&,
                                              std::string_view);

namespace {

// A server end and every datagram it sent, by whom it was for.
struct Desk {
  gn::ServerEnd<ToyGame> end;
  std::vector<std::pair<ge::net::Address, std::vector<uint8_t>>> out;
  explicit Desk(int seats = 2) {
    gn::ServerConfig config;
    config.max_clients = seats;
    config.rcon_password = "pass";
    gn::server_start(end, config, [this](const ge::net::Address& to, std::span<const uint8_t> d) {
      out.push_back({to, {d.begin(), d.end()}});
    });
    end.game.strings[gn::kCsServerInfo] = "\\mapname\\toy\\g_gametype\\0";
  }
  // The text of the last packet out, or nothing when it was not connectionless.
  std::string last_line() const {
    gn::OobPacket packet;
    if (out.empty() || !gn::read_oob(out.back().second, packet, false)) return {};
    return packet.line;
  }
  void ask(const ge::net::Address& from, std::string_view text, int32_t now = 0) {
    gn::server_receive(end, from, gn::oob_text(text), now);
  }
  // A challenge asked for and the connect sent with it; the connect's answer line.
  std::string join(const ge::net::Address& from, int protocol = ToyGame::kProtocol,
                   int32_t now = 0) {
    ask(from, "getchallenge", now);
    gn::OobPacket answer;
    if (out.empty() || !gn::read_oob(out.back().second, answer, false)) return {};
    const std::string info = "\\protocol\\" + std::to_string(protocol) + "\\challenge\\" +
                             std::string(answer.word(1)) + "\\qport\\" +
                             std::to_string(100 + from.bytes[0]) + "\\name\\toy";
    gn::server_receive(end, from, gn::oob_connect(info), now);
    return last_line();
  }
};

}  // namespace

TEST(this_machine_is_loopback_and_own_network_the_private_blocks) {
  struct Where {
    ge::net::Address address;
    bool here, own;
  };
  const Where table[] = {
      {ge::net::loopback_v4(9), true, true},
      {ge::net::ipv4(127, 3, 2, 1, 9), true, true},
      {ge::net::ipv4(10, 200, 7, 7, 9), false, true},
      {ge::net::ipv4(169, 254, 3, 3, 9), false, true},
      {ge::net::ipv4(172, 31, 255, 1, 9), false, true},
      {ge::net::ipv4(172, 15, 0, 9, 9), false, false},
      {ge::net::ipv4(193, 168, 0, 2, 9), false, false},
  };
  for (const Where& w : table) {
    CHECK(gn::this_machine(w.address) == w.here);
    CHECK(gn::on_own_network(w.address) == w.own);
  }
  CHECK(std::string(gn::slot_state_name(gn::SlotState::zombie)) == "zombie");
}

TEST(a_connect_with_its_challenge_takes_a_seat_and_tells_the_game) {
  Desk desk;
  CHECK(desk.join(ge::net::ipv4(1, 2, 3, 4, 27960)) == "connectResponse");
  CHECK(desk.end.slots[0].state == gn::SlotState::connected);
  CHECK(desk.end.slots[0].name == "toy");
  CHECK(desk.end.events.size() == 1 && desk.end.events[0].kind == gn::EventKind::connected);
  CHECK(desk.end.connects == 1);
}

TEST(a_connect_is_refused_in_words) {
  Desk desk(1);
  CHECK(desk.join(ge::net::ipv4(1, 2, 3, 4, 27960), 6) == "print");
  CHECK(desk.end.refused == 1);
  gn::server_receive(desk.end, ge::net::ipv4(5, 6, 7, 8, 27960),
                     gn::oob_connect("\\protocol\\7\\challenge\\99\\qport\\5"), 0);
  CHECK(desk.last_line() == "print");
  CHECK(desk.join(ge::net::ipv4(9, 9, 9, 9, 27960)) == "connectResponse");
  CHECK(desk.join(ge::net::ipv4(2, 2, 2, 2, 27960)) == "print");  // the one seat is taken
  CHECK(desk.end.refused == 3);
}

TEST(a_single_player_server_answers_this_machine_alone) {
  Desk desk;
  desk.end.game.strings[gn::kCsServerInfo] = "\\mapname\\toy\\g_gametype\\2";
  desk.ask(ge::net::ipv4(1, 2, 3, 4, 27960), "getchallenge");
  CHECK(desk.out.empty());
  desk.ask(ge::net::loopback_v4(27960), "getchallenge");
  CHECK(desk.last_line().rfind("challengeResponse ", 0) == 0);
}

TEST(a_remote_console_answer_goes_in_packets_of_whole_lines) {
  Desk desk;
  const ge::net::Address from = ge::net::ipv4(1, 2, 3, 4, 27960);
  desk.ask(from, "rcon pass status");
  CHECK(desk.end.rcon_asked.size() == 1 && desk.end.rcon_asked[0].line == "status");
  desk.ask(from, "rcon wrong status", 1000);
  CHECK(desk.end.rcon_refused == 1);
  desk.out.clear();
  std::string text;
  for (int i = 0; i < 30; i++) text += std::string(60, char('a' + i % 26)) + "\n";
  gn::server_rcon_answer(desk.end, from, text);
  CHECK(desk.out.size() == 2);
  desk.out.clear();
  gn::server_rcon_answer(desk.end, from, "");
  CHECK(desk.out.size() == 1);
}

TEST(a_server_command_waits_for_a_seated_client) {
  Desk desk;
  const ge::net::Address from = ge::net::ipv4(1, 2, 3, 4, 27960);
  CHECK(desk.join(from) == "connectResponse");
  gn::server_command(desk.end, 0, "print \"hello\"\n");
  CHECK(desk.end.slots[0].command_sequence == 1);
  gn::server_command(desk.end, 1, "print \"nobody\"\n");  // a free seat: nothing
  CHECK(desk.end.slots[1].command_sequence == 0);
  const size_t before = desk.out.size();
  gn::server_frame(desk.end, 0);  // the connected client's first empty snapshot carries it
  CHECK(desk.out.size() == before + 1);
  CHECK(desk.end.slots[0].command_sends == 1);
}

TEST(a_game_s_limits_size_its_slots_and_strings) {
  gn::ServerEnd<WideGame> end;
  gn::ServerConfig config;
  config.max_clients = 2;
  gn::server_start(end, config, [](const ge::net::Address&, std::span<const uint8_t>) {});
  CHECK(end.game.strings.size() == 2048);
  CHECK(end.slots[0].commands.size() == 256 && end.slots[0].channel.longest == 32768);
  gn::server_set_string(end, 1500, "past the default", ~uint64_t{0});
  CHECK(end.game.strings[1500] == "past the default");
  gn::server_set_string(end, 2048, "past the game's own", ~uint64_t{0});
  // The default game keeps the default limits.
  gn::ServerEnd<ToyGame> toy;
  CHECK(toy.game.strings.size() == size_t(gn::kConfigStrings));
  CHECK(toy.slots.empty() || toy.slots[0].channel.longest == gn::kMaxMessage);
}

TEST(a_game_with_a_plain_connect_reads_it_unpacked_and_no_other) {
  gn::ServerEnd<PlainGame> end;
  gn::ServerConfig config;
  config.max_clients = 2;
  std::vector<std::vector<uint8_t>> out;
  gn::server_start(end, config, [&](const ge::net::Address&, std::span<const uint8_t> d) {
    out.emplace_back(d.begin(), d.end());
  });
  const auto last = [&] {
    gn::OobPacket p;
    return out.empty() || !gn::read_oob(out.back(), p, false) ? std::string() : p.line;
  };
  const auto info = [&](const ge::net::Address& from) {
    gn::server_receive(end, from, gn::oob_text("getchallenge"), 0);
    gn::OobPacket answer;
    gn::read_oob(out.back(), answer, false);
    return "\\protocol\\7\\challenge\\" + std::string(answer.word(1)) + "\\qport\\5\\name\\toy";
  };
  const ge::net::Address a = ge::net::ipv4(1, 2, 3, 4, 27960), b = ge::net::ipv4(1, 2, 3, 5, 27960);
  gn::server_receive(end, a, gn::oob_connect_plain(info(a)), 0);
  CHECK(last() == "connectResponse" && end.slots[0].state == gn::SlotState::connected);
  // A packed connect is read as it is: its info is not there, so no seat.
  gn::server_receive(end, b, gn::oob_connect(info(b)), 0);
  CHECK(last() != "connectResponse" && end.slots[1].state == gn::SlotState::free);
}
