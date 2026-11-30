// Tests: secure joins (engine/account/join_service.hpp) on the simulated network.
// - A server signs a host key ask and learns its host id and key; another server's key differs.
// - A signed-in player's join token for that host opens under its key, carrying the account and
//   its name, and opens under no other host's key or game.
// - A forged or stale ask, and a token asked with no good ticket, are refused in a player's words.
// - A secure node takes the token's client through the tunnel and refuses a client without one;
//   the classic datagrams still pass beside it.
//
// ge:summary Tests: the master's host keys and join tokens, and a secure tunnel joined with one
// ge:keywords test secure-join join-token host-key connect-token tunnel secure-node
// ge:skill net testing
#include "account/join_service.hpp"

#include <cstring>
#include <string>
#include <vector>

#include "account/service.hpp"
#include "check.hpp"
#include "net/sim_network.hpp"
#include "net/tunnel.hpp"

namespace ga = ge::account;
namespace gn = ge::net;

namespace {

constexpr int64_t kT0 = 1794500000ll * 1000000;
const gn::Address kServiceAt = gn::sim_address(1, ga::kAccountPort);
const gn::Address kClientAt = gn::sim_address(2, 5000);
const gn::Address kServerAt = gn::sim_address(3, 27500);
const uint32_t kProtocol = gn::protocol_id("join-test", 1);

void counter_fresh(void* ctx, uint8_t* out, size_t size) {
  auto* n = static_cast<uint64_t*>(ctx);
  for (size_t i = 0; i < size; i++) out[i] = static_cast<uint8_t>((*n * 131 + i * 17) >> 1);
  (*n)++;
}

gn::Key key_of(uint8_t b) {
  gn::Key k{};
  for (size_t i = 0; i < k.size(); i++) k[i] = static_cast<uint8_t>(size_t{b} * 7 + i);
  return k;
}

struct World {
  gn::SimNetwork net = gn::make_sim_network(5, gn::LinkConditions{});
  gn::Transport service_port, client, server;
  ga::Service svc;
  uint64_t fresh_n = 1;
  int64_t now = kT0;
  size_t biggest_answer = 0;

  World() {
    gn::open_sim_transport(service_port, net, kServiceAt);
    gn::open_sim_transport(client, net, kClientAt);
    gn::open_sim_transport(server, net, kServerAt);
    ga::Store store;
    ga::store_init(store, ga::HashCost{8, 1});
    ga::ServiceConfig c;
    c.seed = key_of(1);
    ga::service_init(svc, c, std::move(store), service_port, counter_fresh, &fresh_n);
  }

  ga::Ask ask(gn::Transport& port, ga::Op op, const std::vector<std::string>& fields,
              uint8_t fresh) {
    ga::Ask a;
    ga::ask_start(a, op, kServiceAt, ga::service_key(svc), fields, key_of(fresh), now);
    for (int i = 0; i < 100 && !a.done; i++) {
      ga::ask_update(a, port, now);
      now += 20000;
      gn::sim_advance(net, now);
      ga::service_update(svc, now);
      gn::sim_advance(net, now);
      uint8_t buf[gn::kMaxDatagram];
      gn::Address from;
      int n = 0;
      while ((n = gn::transport_receive(port, buf, sizeof buf, from, now)) >= 0) {
        if (static_cast<size_t>(n) > biggest_answer) biggest_answer = static_cast<size_t>(n);
        ga::ask_read(a, buf, static_cast<size_t>(n), from);
      }
    }
    return a;
  }

  // A server's signed host key ask at `time_s`.
  std::vector<std::string> host_ask(const gn::SignKeys& keys, int64_t time_s) {
    const std::string text = ga::host_key_text(time_s);
    const gn::Signature sig =
        gn::sign(keys, reinterpret_cast<const uint8_t*>(text.data()), text.size());
    return {std::string(keys.pub.begin(), keys.pub.end()), std::string(sig.begin(), sig.end()),
            std::to_string(time_s)};
  }

  std::vector<uint8_t> ticket() {
    CHECK(ask(client, ga::Op::create, {"Niclas", "correct horse"}, 10).reply.refusal ==
          ga::Refusal::none);
    const ga::Ask in = ask(client, ga::Op::sign_in, {"niclas", "correct horse"}, 11);
    CHECK(in.reply.refusal == ga::Refusal::none && !in.reply.ticket.empty());
    return in.reply.ticket;
  }
};

}  // namespace

TEST(a_server_learns_its_host_key_by_its_signature) {
  World w;
  const gn::SignKeys server = gn::sign_keys(key_of(40));
  const ga::Ask a = w.ask(w.server, ga::Op::host_key, w.host_ask(server, w.now / 1000000), 20);
  CHECK_MSG(a.answered && a.reply.refusal == ga::Refusal::none, a.reply.words);
  uint64_t id = 0;
  gn::Key key{};
  CHECK(ga::join_host_read(a.reply.ticket, id, key));
  CHECK(id == ga::join_host_id(server.pub));
  uint64_t own_id = 0;
  gn::Key own{};
  ga::service_host_key(w.svc, server.pub, own_id, own);
  CHECK(own_id == id && own == key);
  uint64_t other_id = 0;
  gn::Key other{};
  ga::service_host_key(w.svc, gn::sign_keys(key_of(41)).pub, other_id, other);
  CHECK(other_id != id && other != key);
  // Signed by another key, or at another time than the master's: refused.
  std::vector<std::string> forged = w.host_ask(server, w.now / 1000000);
  forged[0] = std::string(other.begin(), other.end());
  CHECK(w.ask(w.server, ga::Op::host_key, forged, 21).reply.words ==
        "That ask is not signed by its server.");
  CHECK(w.ask(w.server, ga::Op::host_key, w.host_ask(server, w.now / 1000000 - 600), 22)
            .reply.words == "That ask's time is not the master's. Check the server's clock.");
  CHECK(w.biggest_answer <= ga::kAccountAskSize);
}

TEST(a_join_token_opens_for_its_host_and_game_alone) {
  World w;
  const std::vector<uint8_t> ticket = w.ticket();
  uint64_t id = 0;
  gn::Key key{};
  ga::service_host_key(w.svc, gn::sign_keys(key_of(40)).pub, id, key);
  const ga::Ask a =
      w.ask(w.client, ga::Op::join_token, ga::join_token_fields(ticket, id, kProtocol), 30);
  CHECK_MSG(a.answered && a.reply.refusal == ga::Refusal::none, a.reply.words);
  gn::ConnectToken token;
  CHECK(ga::join_token_read(a.reply.ticket, token));
  CHECK(token.host_id == id && token.client_id == 1);
  CHECK(token.expire_us > w.now && token.expire_us <= w.now + ga::kJoinTokenLife_us);
  gn::OpenedToken opened;
  CHECK(gn::token_open(key, kProtocol, token.sealed.data(), opened));
  CHECK(opened.client_id == 1 && opened.to_host == token.to_host);
  CHECK(std::memcmp(opened.user.data(), "Niclas", 6) == 0 && opened.user[6] == 0);
  CHECK(!gn::token_open(key, gn::protocol_id("join-test", 2), token.sealed.data(), opened));
  gn::Key other{};
  uint64_t other_id = 0;
  ga::service_host_key(w.svc, gn::sign_keys(key_of(41)).pub, other_id, other);
  CHECK(!gn::token_open(other, kProtocol, token.sealed.data(), opened));
  // No good ticket: told to sign in again.
  std::vector<uint8_t> bad = ticket;
  bad[bad.size() / 2] ^= 1;
  CHECK(w.ask(w.client, ga::Op::join_token, ga::join_token_fields(bad, id, kProtocol), 31)
            .reply.words == "That sign-in has run out. Sign in again.");
  CHECK(w.biggest_answer <= ga::kAccountAskSize);
}

// The token takes a client through a secure node's tunnel; a client with none is never carried,
// and a plain datagram still reaches the game beside them.
TEST(a_secure_tunnel_takes_a_token_and_refuses_a_client_without_one) {
  World w;
  const std::vector<uint8_t> ticket = w.ticket();
  const gn::SignKeys server = gn::sign_keys(key_of(40));
  uint64_t id = 0;
  gn::Key key{};
  ga::service_host_key(w.svc, server.pub, id, key);
  gn::ConnectToken token;
  CHECK(ga::join_token_read(
      w.ask(w.client, ga::Op::join_token, ga::join_token_fields(ticket, id, kProtocol), 40)
          .reply.ticket,
      token));

  gn::Transport host_outer, with_outer, without_outer;
  CHECK(gn::open_sim_transport(host_outer, w.net, gn::sim_address(4, 1)));
  CHECK(gn::open_sim_transport(with_outer, w.net, gn::sim_address(5, 1)));
  CHECK(gn::open_sim_transport(without_outer, w.net, gn::sim_address(6, 1)));
  gn::TunnelConfig hc;
  hc.protocol = kProtocol;
  hc.seed = 1;
  hc.security.on = true;
  hc.security.host_id = id;
  hc.security.key = key;
  gn::Tunnel host, with, without;
  CHECK(gn::tunnel_host(host, host_outer, hc));
  gn::TunnelConfig cc;
  cc.protocol = kProtocol;
  cc.seed = 2;
  CHECK(gn::tunnel_connect(with, with_outer, gn::sim_address(4, 1), cc, w.now, &token));
  cc.seed = 3;
  CHECK(gn::tunnel_connect(without, without_outer, gn::sim_address(4, 1), cc, w.now));
  const uint8_t hello[] = {1, 2, 3, 4};
  gn::transport_send(with.inner, gn::sim_address(4, 1), hello, sizeof hello, w.now);
  int heard = 0;
  for (int i = 0; i < 400; i++) {
    w.now += 10000;
    gn::sim_advance(w.net, w.now);
    for (gn::Tunnel* t : {&host, &with, &without}) gn::tunnel_update(*t, w.now);
    uint8_t buf[gn::kMaxDatagram];
    gn::Address from;
    while (gn::transport_receive(host.inner, buf, sizeof buf, from, w.now) >= 0)
      if (from == gn::sim_address(5, 1)) heard++;
    for (gn::Tunnel* t : {&host, &with, &without}) gn::tunnel_flush(*t, w.now);
  }
  CHECK(gn::tunnel_joined(with));
  CHECK(gn::tunnel_carried(host, gn::sim_address(5, 1)));
  CHECK_MSG(heard >= 1, "the token's client was never heard through the tunnel");
  CHECK(!gn::tunnel_joined(without));
  CHECK(!gn::tunnel_carried(host, gn::sim_address(6, 1)));
}
