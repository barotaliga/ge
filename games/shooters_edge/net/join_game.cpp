// Which game a server plays (join_game.hpp).
//
// ge:summary The status questions of every built game put to a server, and the game that answers
// ge:keywords join-game game-switch status-query server-game join_game_ask join_game_step
// ge:skill net shooter
// ge:test tests/shooters_edge_join_game_test.cpp
#include "shooters_edge/net/join_game.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <string>

#include "net/server_list.hpp"
#include "shooters_edge/net/net_module.hpp"

namespace shooters_edge::net {

namespace gn = ge::net;

namespace {

int64_t us(double s) { return static_cast<int64_t>(s * 1e6); }

gn::Transport& link_of(JoinGame& j) { return j.link != nullptr ? *j.link : j.own; }

bool open_own(JoinGame& j, const gn::Address& to) {
  if (j.link != nullptr) return true;
  gn::Address any = gn::ipv4(0, 0, 0, 0, 0);
  if (to.family == gn::Family::ipv6) {
    any = {};
    any.family = gn::Family::ipv6;
  }
  return gn::open_udp_transport(j.own, any, nullptr);
}

void send_asks(JoinGame& j, double now_s) {
  for (const JoinGame::Ask& a : j.asks)
    gn::transport_send(link_of(j), a.to, a.packet.data(), a.packet.size(), us(now_s));
  ++j.tries;
  j.next_s = now_s + JoinGame::kAgainS;
}

// The game an answer is of: null when none of `games` reads it.
const NetModule* game_of(const std::vector<const NetModule*>& games, const NetModule* loaded,
                         const uint8_t* data, size_t size) {
  const NetModule* sure = nullptr;
  const NetModule* maybe = nullptr;
  const auto prefer = [loaded](const NetModule*& kept, const NetModule* m) {
    if (kept == nullptr || m == loaded) kept = m;
  };
  for (const NetModule* m : games) {
    gn::ServerInfo info;
    if (!m->asks.query().read_status(data, size, info)) continue;
    for (const auto& [key, value] : info.keys)
      if (key == "*game")
        if (const NetModule* named = net_module(value); named != nullptr) return named;
    const Plays plays = m->asks.plays != nullptr ? m->asks.plays(info) : Plays::maybe;
    if (plays == Plays::yes) prefer(sure, m);
    if (plays == Plays::maybe) prefer(maybe, m);
  }
  return sure != nullptr ? sure : maybe;
}

}  // namespace

void join_game_stop(JoinGame& j) {
  if (!j.asks.empty() && j.link == nullptr) gn::close_transport(j.own);
  j.asks.clear();
  j.other = nullptr;
  j.tries = 0;
}

void join_game_ask(JoinGame& j, std::span<const NetModule* const> games, const gn::Address& to,
                   bool port_named, double now_s) {
  join_game_stop(j);
  j.port_named = port_named;
  if (port_named)
    for (const NetModule* m : games)
      if (m->asks.silent_port != 0 && m->asks.silent_port == to.port) {
        // The port says it: answered at the next step, with nothing sent.
        j.asks.push_back({.to = to, .packet = {}, .games = {m}});
        j.other = m;
        j.next_s = now_s;
        return;
      }
  for (const NetModule* m : games) {
    if (m->asks.query == nullptr) continue;
    const gn::ServerQuery q = m->asks.query();
    if (q.status == nullptr || q.read_status == nullptr) continue;
    std::array<uint8_t, 256> packet{};
    const size_t size = q.status(packet.data(), packet.size());
    if (size == 0) continue;
    JoinGame::Ask ask{.to = to, .packet = {packet.begin(), packet.begin() + size}, .games = {m}};
    if (!port_named) ask.to.port = m->port;
    const auto same = std::ranges::find_if(j.asks, [&ask](const JoinGame::Ask& a) {
      return a.to == ask.to && a.packet == ask.packet;
    });
    if (same != j.asks.end())
      same->games.push_back(m);
    else
      j.asks.push_back(std::move(ask));
  }
  if (j.asks.empty()) return;
  if (!open_own(j, to)) {
    j.asks.clear();
    return;
  }
  send_asks(j, now_s);
}

const NetModule* join_game_step(JoinGame& j, const NetModule* loaded, double now_s) {
  if (j.asks.empty()) return nullptr;
  std::array<uint8_t, gn::kMaxDatagram> data;
  gn::Address from;
  for (int size; (size = gn::transport_receive(link_of(j), data.data(), data.size(), from,
                                               us(now_s))) >= 0;) {
    // Every question put to that address: a server answers each in its own game's form.
    std::vector<const NetModule*> games;
    for (const JoinGame::Ask& a : j.asks)
      if (a.to == from) games.insert(games.end(), a.games.begin(), a.games.end());
    const NetModule* m = game_of(games, loaded, data.data(), static_cast<size_t>(size));
    if (m == nullptr) continue;
    if (m == loaded) {
      join_game_stop(j);
      return nullptr;
    }
    if (j.other == nullptr) {
      j.other = m;
      j.next_s = j.port_named ? now_s : now_s + JoinGame::kOwnWaitS;
    }
  }
  if (now_s < j.next_s) return nullptr;
  if (j.other != nullptr || j.tries >= JoinGame::kTries) {
    const NetModule* found = j.other;
    join_game_stop(j);
    return found == loaded ? nullptr : found;
  }
  send_asks(j, now_s);
  return nullptr;
}

}  // namespace shooters_edge::net
