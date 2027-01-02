// Quake II's server on the native protocol (net/native.hpp): sv_protocol's three modes, a sealed
// node joined with a token, the entities as snapshots written back into each frame and the moves
// as the replication's inputs (games/q2/net/q2_native_ents.hpp), our client beside a classic one on
// the one port.
//
// ge:summary Test: Quake II's server on the native protocol: sv_protocol, sealed joins, entities
// ge:keywords test q2 sv_protocol native-protocol hybrid tunnel sealed-node native-entities
// ge:keywords snapshot splice native-moves prediction
// ge:skill net shooter testing
#include <algorithm>
#include <string>

#include "account/join_service.hpp"
#include "check.hpp"
#include "net/token.hpp"
#include "net/tunnel.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/games/q2/net/q2_client.hpp"
#include "shooters_edge/games/q2/net/q2_net_server.hpp"
#include "shooters_edge/games/q2/net/q2_remote.hpp"
#include "shooters_edge/net/native.hpp"
#include "shooters_edge/net/remote.hpp"
#include "shooters_edge_front_env.hpp"
#include "shooters_edge_q2_rig.hpp"

namespace {

namespace gn = ge::net;
namespace cn = shooters_edge::net;
namespace sh = ge::shooter;
using q2_rig::join;
using q2_rig::rig;
using q2_rig::run;

// The rig's hall with sixteen places to start and a hundred things lying in it, all in sight.
std::shared_ptr<const ge::bsp::Map> full_hall() {
  ge::bsp::BrushWorld w;
  w.models.resize(1);
  auto& m = w.models[0];
  m.push_back(q2_rig::box(-1024, -1024, -16, 1024, 1024, 0));
  m.push_back(q2_rig::box(-1040, -1024, -16, -1024, 1024, 256));
  m.push_back(q2_rig::box(1024, -1024, -16, 1040, 1024, 256));
  m.push_back(q2_rig::box(-1040, 1024, -16, 1040, 1040, 256));
  m.push_back(q2_rig::box(-1040, -1040, -16, 1040, -1024, 256));
  const auto put = [&](const char* name, int x, int y) {
    w.entities.push_back(q2_rig::entity(
        {{"classname", name}, {"origin", std::to_string(x) + " " + std::to_string(y) + " 24"}}));
  };
  for (int i = 0; i < 16; i++) put("info_player_deathmatch", -900 + 120 * i, -900);
  for (int i = 0; i < 100; i++)
    put("item_health_large", -900 + 180 * (i % 10), -600 + 150 * (i / 10));
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(ge::bsp::write_brush_world(w, &bytes, &error), error);
  auto map = std::make_shared<ge::bsp::Map>();
  CHECK_MSG(ge::bsp::read_bsp(bytes, map.get(), &error), error);
  return map;
}

}  // namespace

// sv_protocol on Quake II's server (net/native.hpp). Hybrid: our client joins through the node and
// a classic client beside it plainly, both on the one port, and both play. Native: ours joins and
// the classic one is refused in a game's words. Classic: ours asks and is not offered the node.
TEST(sv_protocol_serves_ours_through_the_node_and_classic_clients_as_it_says) {
  for (const char* mode : {"hybrid", "native", "classic"}) {
    cn::Q2NetConfig cfg;
    std::string error;
    CHECK_MSG(cn::protocol_mode(mode, cfg.native, cfg.native_only, error), error);
    auto r = rig(cfg);
    cn::Q2ClientConfig ours;
    ours.native = true;
    cn::Q2ClientEnd& window = join(*r, ours);
    cn::Q2ClientEnd& classic = join(*r, {});
    run(*r, 120);
    CHECK_MSG(window.stage == cn::ClientStage::active, std::string(mode) + ": " + window.refused);
    const bool linked = std::string(mode) != "classic";
    CHECK_MSG((window.tunnel != nullptr && gn::tunnel_joined(*window.tunnel)) == linked, mode);
    CHECK((r->server.tunnel != nullptr) == linked);
    if (linked) {
      CHECK(gn::tunnel_carried(*r->server.tunnel, gn::sim_address(1, 27901)));
      CHECK(!gn::tunnel_carried(*r->server.tunnel, gn::sim_address(2, 27902)));
      CHECK(window.tunnel->stats.plain_out == 0);
    }
    if (std::string(mode) == "native") {
      CHECK(classic.stage == cn::ClientStage::dropped);
      CHECK_MSG(classic.refused.find("Shooter's Edge") != std::string::npos, classic.refused);
    } else {
      CHECK_MSG(classic.stage == cn::ClientStage::active,
                std::string(mode) + ": " + classic.refused);
    }
  }
  bool native = false, only = false;
  std::string error;
  CHECK(!cn::protocol_mode("both", native, only, error));
  CHECK_MSG(error.find("sv_protocol") != std::string::npos, error);
}

// Through the node our client's entities come as snapshots (games/q2/net/q2_native_ents.hpp) and
// are written back into each frame it reads: once the world is still, it holds every entity a
// classic client beside it holds, each in the same place with the same model, and its frames
// carried none.
TEST(a_q2_client_through_the_node_reads_its_entities_off_the_snapshots) {
  for (const int protocol : {34, 36}) {
    cn::Q2NetConfig cfg;
    std::string error;
    CHECK_MSG(cn::protocol_mode("hybrid", cfg.native, cfg.native_only, error), error);
    auto r = rig(cfg);
    cn::Q2ClientConfig ours;
    ours.native = true;
    ours.protocol = protocol;
    cn::Q2ClientEnd& window = join(*r, ours);
    cn::Q2ClientConfig plain;
    plain.protocol = protocol;
    cn::Q2ClientEnd& classic = join(*r, plain);
    run(*r, 200);
    const std::string what = "protocol " + std::to_string(protocol);
    CHECK_MSG(window.stage == cn::ClientStage::active, what + ": " + window.refused);
    CHECK_MSG(classic.stage == cn::ClientStage::active, what + ": " + classic.refused);
    CHECK_MSG(r->server.native_ents.on && window.native_ents.on, what);
    CHECK_MSG(window.native_ents.spliced > 0, what);
    CHECK(!classic.native_ents.on);
    int cut = 0;  // the server's frames for the carried client list no entity
    for (const cn::Q2NetClient& c : r->server.clients)
      if (c.wire.entities_elsewhere) cut++;
    CHECK_MSG(cut == 1, what);
    const auto& a = window.demo.state.entities;
    const auto& b = classic.demo.state.entities;
    int shown = 0;
    for (size_t n = 1; n < std::max(a.size(), b.size()); n++) {
      const bool in_a = n < a.size() && a[n].present && a[n].model != 0;
      const bool in_b = n < b.size() && b[n].present && b[n].model != 0;
      CHECK_MSG(in_a == in_b, what + ": entity " + std::to_string(n));
      if (!in_a || !in_b) continue;
      shown++;
      CHECK_MSG(a[n].model == b[n].model && a[n].origin.x == b[n].origin.x &&
                    a[n].origin.y == b[n].origin.y && a[n].origin.z == b[n].origin.z,
                what + ": entity " + std::to_string(n));
    }
    CHECK_MSG(shown >= 2, what + ": " + std::to_string(shown) + " entities shown");
  }
}

// Sixteen players join at once in a hall full of things, ours through the node and classic ones
// beside them: far more comes into view in one frame than a protocol 34 client reads of a packet
// (1400 bytes), so what has no room waits its turn. Nobody is dropped, and once the hall is still
// each holds every thing the others hold.
TEST(q2_a_crowd_joining_at_once_is_kept_and_catches_up) {
  cn::Q2NetConfig cfg;
  std::string error;
  CHECK_MSG(cn::protocol_mode("hybrid", cfg.native, cfg.native_only, error), error);
  cfg.max_clients = 16;
  auto r = rig(cfg, "lan", full_hall());
  for (int i = 0; i < 16; i++) {
    cn::Q2ClientConfig c;
    c.native = i % 2 == 0;
    join(*r, c);
  }
  run(*r, 600);
  int64_t held = 0;
  for (const auto& c : r->clients) {
    CHECK_MSG(c->stage == cn::ClientStage::active, c->refused);
    held += c->native_ents.held;
  }
  CHECK_MSG(held > 0, "no frame was full: the hall is too empty to show anything");
  const auto things = [](const cn::Q2ClientEnd& c) {
    int n = 0;
    const auto& all = c.demo.state.entities;
    for (size_t e = size_t(sh::kMaxClients) + 1; e < all.size(); e++)
      n += all[e].present && all[e].model != 0;
    return n;
  };
  const int most = things(*r->clients[0]);
  CHECK_MSG(most >= 60, std::to_string(most) + " things shown");
  for (const auto& c : r->clients) CHECK(things(*c) == most);
}

// Through the node the window's moves are the replication's inputs: the server runs them (none
// from the classic packets, which go about 20 a second), tells which it ran with each frame, and
// the window's prediction from there is never corrected; no skipped classic sequence counts as a
// loss.
TEST(the_window_through_the_node_moves_by_its_inputs_and_predicts_them) {
  {
    cn::Q2NetConfig sc;
    std::string error;
    CHECK_MSG(cn::protocol_mode("hybrid", sc.native, sc.native_only, error), error);
    auto r = rig(sc, "broadband");
    gn::Transport t;
    gn::open_sim_transport(t, r->net, gn::sim_address(9, 27901));
    cn::Remote remote;
    remote.game = [] { return cn::net_module("q2"); };
    remote.read_file = [](const std::string&, const std::string&) {
      return std::vector<uint8_t>{1};
    };
    cn::JoinConfig cfg;
    cfg.name = "eve";
    cfg.native = true;
    cn::remote_start(remote, t, gn::sim_address(0, cn::kPortQ2), cfg);
    std::vector<std::string> said;
    float most_correction = 0;
    int predicted = 0;
    const auto steps = [&](int n) {
      for (int i = 0; i < n; i++) {
        r->now += 13000;
        gn::sim_advance(r->net, r->now);
        if (cn::remote_step(remote, 0.0131, said) == cn::RemoteStep::new_level)
          cn::remote_world(remote, nullptr, r->map.get());
        cn::q2_net_frame(r->server, r->now);
        const cn::Q2Predict& p = cn::q2_remote(remote).ahead;
        if (!p.predicted) continue;
        predicted++;
        most_correction = std::max(most_correction, sh::length(p.smooth.correction));
      }
    };
    steps(200);
    const std::string what = "the window through the node";
    const cn::Q2ClientEnd& end = *cn::q2_remote(remote).end;
    CHECK_MSG(end.stage == cn::ClientStage::active, what + ": " + end.refused);
    CHECK_MSG(end.native_ents.on, what);
    const sh::Vec3f start = cn::q2_remote(remote).ahead.origin;
    const cn::Q2NetClient* sv_eve = nullptr;
    for (const cn::Q2NetClient& c : r->server.clients)
      if (c.name == "eve") sv_eve = &c;
    CHECK_MSG(sv_eve != nullptr, what);
    if (sv_eve == nullptr) return;
    const uint64_t packets_before = sv_eve->ch.accepted;
    const int64_t moves_before = end.moves;
    remote.hands.forward = 300;
    steps(150);
    remote.hands = {};
    steps(100);
    CHECK_MSG(predicted > 0, what);
    CHECK_MSG(sv_eve->native_moves && sv_eve->moved != 0, what);
    CHECK_MSG(remote.demo.moved_told, what);
    CHECK_MSG(most_correction == 0, what + ": " + std::to_string(most_correction) + " corrected");
    const sh::Vec3f moved = cn::q2_remote(remote).ahead.origin - start;
    CHECK_MSG(sh::length(moved) > 100, what + ": walked " + std::to_string(sh::length(moved)));
    // The classic packets: a few a second for what they carry, not one a move.
    const uint64_t packets = sv_eve->ch.accepted - packets_before;
    const int64_t moves = end.moves - moves_before;
    CHECK_MSG(packets * 2 < static_cast<uint64_t>(moves), what + ": " + std::to_string(packets) +
                                                              " classic packets for " +
                                                              std::to_string(moves) + " moves");
    CHECK_MSG(sv_eve->ch.dropped == 0, what + ": " + std::to_string(sv_eve->ch.dropped) + " lost");
  }
}

// A sealed node (secure joins): the challenge names the host and its master, our client waits for
// a token, and with one joins through the node; a classic client beside it joins plainly. A token
// made for another host is refused by the node, and the client joins the classic way instead.
TEST(a_sealed_q2_node_takes_our_client_with_a_token_for_it) {
  for (const bool right_host : {true, false}) {
    ge::account::JoinKey jk;
    gn::Key master{};
    master[0] = 7;
    jk.host_id = 42;
    jk.key = gn::host_key(master, jk.host_id);
    jk.tag = "0123456789abcdef";
    jk.ready = true;
    cn::Q2NetConfig cfg;
    cfg.native = true;
    cfg.join_key = &jk;
    static int64_t unix0 = 0;
    cfg.unix_us = [] { return unix0; };
    auto r = rig(cfg);
    cn::Q2ClientConfig ours;
    ours.native = true;
    cn::Q2ClientEnd& window = join(*r, ours);
    cn::Q2ClientEnd& classic = join(*r, {});
    run(*r, 20);
    CHECK_MSG(window.join.waiting, "the window was not asked for a token");
    CHECK(window.join.host_id == 42 && window.join.tag == "0123456789abcdef");
    gn::TokenGrant grant;
    grant.client_id = 9;
    grant.host_id = right_host ? 42 : 43;
    grant.expire_us = r->now + 30000000;
    uint8_t random[gn::kTokenRandomBytes] = {};
    for (size_t i = 0; i < sizeof random; i++) random[i] = static_cast<uint8_t>(i * 5 + 1);
    window.join.token = gn::token_make(master, cn::native_protocol(), grant, random);
    window.join.have = true;
    run(*r, 600);
    CHECK_MSG(window.stage == cn::ClientStage::active, window.refused);
    CHECK_MSG(classic.stage == cn::ClientStage::active, classic.refused);
    const bool through = window.tunnel != nullptr && gn::tunnel_joined(*window.tunnel);
    CHECK_MSG(through == right_host, right_host ? "the token did not take the window through"
                                                : "a token for another host was taken");
  }
}

// Our client asked for a token that never comes waits, then asks for the challenge again before its
// classic connect, so the wait is no part of the ping sv_join_maxping reads.
TEST(a_token_that_never_comes_is_no_part_of_the_join_ping) {
  ge::account::JoinKey jk;
  jk.host_id = 42;
  jk.tag = "0123456789abcdef";
  jk.ready = true;
  cn::Q2NetConfig cfg;
  cfg.native = true;
  cfg.join_key = &jk;
  cfg.unix_us = [] { return int64_t{0}; };
  cfg.join_ping.max = 200;
  auto r = rig(cfg);
  cn::Q2ClientConfig ours;
  ours.native = true;
  cn::Q2ClientEnd& window = join(*r, ours);
  run(*r, 20);
  CHECK(window.join.waiting);
  run(*r, 600);
  CHECK_MSG(window.stage == cn::ClientStage::active, window.refused);
  CHECK(window.tunnel == nullptr);
}

// sv_iplimit (3 by default here): a fourth client from one host is refused, another host's taken.

// Our client of another native version asks with its number: a hybrid server offers it no node and
// prints that it joins the classic way, a native-only one refuses its connect with which side is
// behind; the server's own version is still offered the node.
TEST(a_q2_native_ask_of_another_version_is_told_which_side_is_behind) {
  for (const char* mode : {"hybrid", "native"}) {
    cn::Q2NetConfig cfg;
    std::string error;
    CHECK_MSG(cn::protocol_mode(mode, cfg.native, cfg.native_only, error), error);
    auto r = rig(cfg);
    gn::Transport raw;
    const gn::Address server = gn::sim_address(0, cn::kPortQ2);
    gn::open_sim_transport(raw, r->net, gn::sim_address(5, 27950));
    const auto ask = [&](const std::string& text) {
      const std::string d = "\xff\xff\xff\xff" + text;
      gn::transport_send(raw, server, reinterpret_cast<const uint8_t*>(d.data()), d.size(), r->now);
      run(*r, 20);
      std::vector<std::string> out;
      uint8_t buf[2048];
      gn::Address from;
      int n;
      while ((n = gn::transport_receive(raw, buf, sizeof buf, from, r->now)) >= 4)
        out.emplace_back(reinterpret_cast<const char*>(buf) + 4, static_cast<size_t>(n) - 4);
      return out;
    };
    const auto has = [](const std::vector<std::string>& v, const std::string& what) {
      return std::any_of(v.begin(), v.end(),
                         [&](const std::string& s) { return s.find(what) != std::string::npos; });
    };
    std::vector<std::string> a =
        ask("getchallenge native " + std::to_string(cn::kNativeVersion) + "\n");
    CHECK_MSG(has(a, " native"),
              std::string(mode) + ": the server's own version is offered the node");
    a = ask("getchallenge native " + std::to_string(cn::kNativeVersion + 1) + "\n");
    std::string challenge;
    for (const std::string& s : a)
      if (s.rfind("challenge ", 0) == 0) challenge = s.substr(10, s.find_first_of(" \n", 10) - 10);
    CHECK_MSG(!challenge.empty(), mode);
    CHECK_MSG(!has(a, " native"), std::string(mode) + ": another version is offered no node");
    const bool only = std::string(mode) == "native";
    CHECK(has(a, "older Shooter's Edge than yours, so you join it the classic way") != only);
    a = ask("connect 34 100 " + challenge + " \"\\name\\x\"\n");
    if (only)
      CHECK_MSG(has(a,
                    "This server runs an older Shooter's Edge than yours and takes only its own "
                    "protocol. It can be joined again once it is updated."),
                a.empty() ? std::string("no answer") : a.back());
    else
      CHECK_MSG(has(a, "client_connect"), a.empty() ? std::string("no answer") : a.back());
  }
}

// A server that a sleeping port woke never saw the number its client joins with: the port gave it.
// Who comes by the link is let in; who comes around it, or with no port in front, is not.
TEST(a_q2_server_behind_a_front_lets_in_who_comes_by_the_link_with_the_fronts_number) {
  for (const bool behind : {true, false})
    for (const bool native : {true, false}) {
      const BehindFront front(behind);
      cn::Q2NetConfig cfg;
      cfg.native = true;
      auto r = rig(cfg);
      cn::Q2ClientConfig ours;
      ours.native = native;
      cn::Q2ClientEnd& window = join(*r, ours);
      for (int f = 0; f < 600 && window.stage != cn::ClientStage::active; f++) {
        r->server.challenges.entries.clear();
        run(*r, 1);
      }
      const std::string at = std::string(behind ? "behind a front" : "alone") +
                             (native ? ", by the link: " : ", plainly: ") + window.refused;
      CHECK_MSG((window.stage == cn::ClientStage::active) == (behind && native), at);
      if (behind && native) CHECK_MSG(window.tunnel && gn::tunnel_joined(*window.tunnel), at);
    }
}

// A goodbye through the native link goes at once, with no frame of its own end after it: the
// player who quits leaves the server, and the server that quits lets its players go.
TEST(q2_a_goodbye_through_the_native_link_is_sent_at_once) {
  for (const bool server_quits : {false, true}) {
    cn::Q2NetConfig cfg;
    cfg.native = true;
    auto r = rig(cfg);
    cn::Q2ClientConfig ours;
    ours.native = true;
    cn::Q2ClientEnd& window = join(*r, ours);
    run(*r, 120);
    CHECK_MSG(window.stage == cn::ClientStage::active, window.refused);
    CHECK(window.tunnel != nullptr && gn::tunnel_joined(*window.tunnel));
    if (server_quits)
      cn::q2_net_shutdown(r->server, "Server quit: maintenance\n", false);
    else
      cn::q2_client_stop(window);
    for (int i = 0; i < 10; i++) {  // the other end alone runs on
      r->now += 13000;
      gn::sim_advance(r->net, r->now);
      if (server_quits)
        cn::q2_client_tick(window, r->now);
      else
        cn::q2_net_frame(r->server, r->now);
    }
    if (server_quits)
      CHECK_MSG(
          window.stage == cn::ClientStage::dropped && window.refused == "Server quit: maintenance",
          window.refused);
    else
      CHECK_MSG(cn::q2_net_clients(r->server) == 0, "the server still holds the player");
  }
}
