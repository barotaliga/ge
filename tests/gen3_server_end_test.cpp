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
#include "gen3_toy_server.hpp"
#include "net/address.hpp"

namespace gn = ge::gen3;
using toy::ToyGame, toy::ToyRecords;
using Desk = toy::ToyServer;

namespace {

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

TEST(a_connect_handed_on_by_a_front_is_masked_with_the_number_the_client_was_given) {
  for (const int32_t given : {-20931, 771}) {
    Desk desk;
    const ge::net::Address from = ge::net::ipv4(1, 2, 3, 4, 27960);
    desk.ask(from, "getchallenge");
    gn::OobPacket answer;
    CHECK(gn::read_oob(desk.out.back().second, answer, false));
    const std::string theirs(answer.word(1)), ours = std::to_string(given);
    const std::vector<uint8_t> sent =
        gn::oob_connect("\\protocol\\7\\challenge\\" + ours + "\\qport\\5\\name\\toy");
    std::string plain, packed;
    CHECK(gn::oob_connect_recode(false, {sent.begin(), sent.end()}, plain));
    plain.replace(plain.find(ours), ours.size(), theirs);  // as the front puts the server's in
    CHECK(gn::oob_connect_recode(true, plain, packed));
    gn::server_receive(desk.end, from,
                       {reinterpret_cast<const uint8_t*>(packed.data()), packed.size()}, 0);
    CHECK(desk.last_line() == "connectResponse");
    CHECK(desk.end.slots[0].mask == given);
    CHECK(std::to_string(desk.end.slots[0].challenge) == theirs);
    CHECK(desk.end.slots[0].info.find(gn::kFrontKey) == std::string::npos);
  }
  std::string none;
  CHECK(!gn::oob_connect_recode(false,
                                "\xff\xff\xff\xff"
                                "getinfo xxx",
                                none));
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

// A client in slot 0 of a server that checks packs, told the level and moving at `now`: the
// message it would send, already read off its channel (a move alone, or `command` before it).
void say(Desk& desk, int32_t now, std::string_view command = {}, bool moves = true) {
  gn::ServerSlot<toy::ToyGame>& slot = desk.end.slots[0];
  uint8_t buffer[512];
  gn::BitWriter w{buffer};
  gn::write_client_head(w, {.server_id = desk.end.server_id, .message_acknowledged = 1});
  if (!command.empty()) gn::write_client_command(w, slot.client_command + 1, command);
  const toy::ToyGame::Command move[] = {{now}};
  const uint32_t key = gn::move_key(desk.end.game.checksum_feed, 1, slot.commands[0]);
  if (moves)
    gn::write_client_moves<toy::ToyGame::Command>(
        w, false, key, move,
        [](gn::BitWriter& out, uint32_t with, const toy::ToyGame::Command&,
           const toy::ToyGame::Command& to) {
          out.write_long(int32_t(uint32_t(to.server_time) ^ with));
        });
  gn::write_client_end(w);
  gn::server_end_detail::take_message(desk.end, 0, {buffer, w.size()}, now);
}

std::string dropped_with(const Desk& desk) {
  for (const auto& e : desk.end.events)
    if (e.kind == gn::EventKind::dropped) return e.text;
  return {};
}

TEST(a_client_that_moves_without_its_packs_proof_is_let_go_in_words) {
  Desk desk;
  desk.end.packs.pure = true;
  CHECK(desk.join(ge::net::ipv4(1, 2, 3, 4, 27960)) == "connectResponse");
  gn::server_end_detail::send_game_state(desk.end, 0, 0);
  say(desk, 1000);
  say(desk, 10000);  // held out, not let go: its proof may still be on its way
  CHECK(desk.end.slots[0].state == gn::SlotState::primed && dropped_with(desk).empty());
  gn::server_end_detail::send_game_state(desk.end, 0, 10500);  // told again: it starts over
  say(desk, 11000);
  say(desk, 20900);
  CHECK(desk.end.slots[0].state == gn::SlotState::primed);
  say(desk, 21000);
  CHECK(desk.end.slots[0].state == gn::SlotState::zombie);
  CHECK_MSG(dropped_with(desk).find("checks game files") != std::string::npos, dropped_with(desk));
}

TEST(a_file_asked_for_before_the_level_was_told_lets_the_client_go) {
  Desk desk;
  CHECK(desk.join(ge::net::ipv4(1, 2, 3, 4, 27960)) == "connectResponse");
  say(desk, 10, "download base/more.pk3");
  CHECK(desk.end.slots[0].state == gn::SlotState::zombie);
  CHECK_MSG(dropped_with(desk).find("asked for a file") != std::string::npos, dropped_with(desk));
  Desk told;  // once told the level it is answered, here that nothing is sent
  CHECK(told.join(ge::net::ipv4(1, 2, 3, 4, 27960)) == "connectResponse");
  gn::server_end_detail::send_game_state(told.end, 0, 0);
  say(told, 10, "download base/more.pk3");
  CHECK(told.end.slots[0].state == gn::SlotState::active && dropped_with(told).empty());
  CHECK(!told.end.slots[0].sending.refusal.empty());
}

TEST(a_message_that_does_not_read_is_noted_while_losses_are_watched) {
  Desk desk;
  CHECK(desk.join(ge::net::ipv4(1, 2, 3, 4, 27960)) == "connectResponse");
  uint8_t buffer[64];
  gn::BitWriter w{buffer};
  gn::write_client_head(w, {.server_id = desk.end.server_id, .message_acknowledged = -5});
  for (const bool watched : {false, true}) {
    desk.end.config.show_drop = watched;
    gn::server_end_detail::take_message(desk.end, 0, {buffer, w.size()}, 5);
    CHECK(desk.end.channel_notes.size() == (watched ? 1U : 0U));
  }
  CHECK(desk.end.damaged == 2 && desk.end.slots[0].state == gn::SlotState::connected);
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
