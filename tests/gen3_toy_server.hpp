// A TOY GAME FOR THE KIT'S SERVER END (gen3/server_end.hpp): records of one number, protocol 7,
// four seats, single player as game type 2; and a server of it with every datagram it sent.
//
// ge:summary Test support: a toy game on the kit's server end, and a server that keeps what it sent
// ge:keywords test-support toy-game server-end toy_server toy-server handshake join gen3
// ge:skill gen3 testing
// ge:test tests/gen3_server_end_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "gen3/oob.hpp"
#include "gen3/server_end_impl.hpp"
#include "gen3/server_message_impl.hpp"
#include "net/address.hpp"

namespace toy {

namespace gn = ge::gen3;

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

// A server end and every datagram it sent, by whom it was for.
struct ToyServer {
  gn::ServerEnd<ToyGame> end;
  std::vector<std::pair<ge::net::Address, std::vector<uint8_t>>> out;
  explicit ToyServer(int seats = 2) {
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
  std::string join(const ge::net::Address& from, int protocol = ToyGame::kProtocol, int32_t now = 0,
                   std::string_view name = "toy") {
    ask(from, "getchallenge", now);
    gn::OobPacket answer;
    if (out.empty() || !gn::read_oob(out.back().second, answer, false)) return {};
    const std::string info = "\\protocol\\" + std::to_string(protocol) + "\\challenge\\" +
                             std::string(answer.word(1)) + "\\qport\\" +
                             std::to_string(100 + from.bytes[0]) + "\\name\\" + std::string(name);
    gn::server_receive(end, from, gn::oob_connect(info), now);
    return last_line();
  }
};

}  // namespace toy
