// Quake III Arena's host: one port for a stock client and ours (q3_host.hpp), under each
// sv_protocol, and the offer's words in the game's own handshake.
//
// ge:summary Tests of the Quake III Arena host: hybrid, classic and native-only on one port
// ge:keywords q3 host native-protocol hybrid classic native-only offer refusal version test
// ge:skill net shooter
#include <memory>
#include <string>
#include <string_view>

#include "check.hpp"
#include "shooters_edge/games/q3/net/q3_host.hpp"
#include "shooters_edge/games/q3/net/q3_host_trial.hpp"
#include "shooters_edge/net/native.hpp"
#include "shooters_edge/net/scale_games.hpp"
#include "shooters_edge_front_env.hpp"

namespace cn = shooters_edge::net;

TEST(a_hybrid_host_carries_our_clients_and_serves_stock_ones_beside_them) {
  cn::Q3HostTrialOptions o;
  const cn::Q3HostTrialReport r = cn::run_q3_host_trial(o);
  CHECK(r.ok);
  CHECK(r.faults == 0);
  CHECK(r.clients.size() == size_t(4));
  for (size_t c = 0; c < r.clients.size(); c++) {
    CHECK(r.clients[c].active);
    CHECK(r.clients[c].carried == (c < 2));
    CHECK(r.clients[c].deltas > 50);
    CHECK(r.clients[c].thrown == uint64_t(0));
    CHECK(r.clients[c].says_heard >= 4);
  }
  CHECK(r.offers >= 2);
  CHECK(r.refused_classic == uint64_t(0));
}

TEST(a_classic_host_offers_nothing_and_everyone_joins_the_classic_way) {
  cn::Q3HostTrialOptions o;
  o.protocol = "classic";
  const cn::Q3HostTrialReport r = cn::run_q3_host_trial(o);
  CHECK(r.faults == 0);
  CHECK(r.offers == uint64_t(0));
  for (const cn::Q3HostTrialClient& c : r.clients) {
    CHECK(c.active);
    CHECK(!c.carried);
  }
}

TEST(a_native_only_host_refuses_a_client_that_comes_around_the_link_in_a_players_words) {
  cn::Q3HostTrialOptions o;
  o.protocol = "native";
  const cn::Q3HostTrialReport r = cn::run_q3_host_trial(o);
  CHECK(r.faults == 0);
  CHECK(r.clients[0].active && r.clients[0].carried);
  CHECK(r.clients[1].active && r.clients[1].carried);
  for (size_t c = 2; c < 4; c++) {
    CHECK(!r.clients[c].active);
    CHECK(r.clients[c].refusal == std::string(cn::kNativeRefusal));
  }
  CHECK(r.refused_classic >= 2);
}

TEST(a_client_of_another_version_joins_a_hybrid_host_classically_and_is_told_why_by_a_native_one) {
  cn::Q3HostTrialOptions o;
  o.other_version = 1;
  cn::Q3HostTrialReport r = cn::run_q3_host_trial(o);
  CHECK(r.faults == 0);
  CHECK(r.clients[0].active && !r.clients[0].carried);
  CHECK(r.clients[1].active && r.clients[1].carried);

  o.protocol = "native";
  r = cn::run_q3_host_trial(o);
  CHECK(r.faults == 0);
  CHECK(!r.clients[0].active);
  CHECK(r.clients[0].refusal == cn::native_version_refusal(cn::kNativeVersion + 1));
}

TEST(the_link_holds_on_a_bad_network_and_a_session_replays_to_the_bit) {
  cn::Q3HostTrialOptions o;
  o.preset = "bad";
  o.seconds = 12;
  const cn::Q3HostTrialReport a = cn::run_q3_host_trial(o);
  const cn::Q3HostTrialReport b = cn::run_q3_host_trial(o);
  CHECK(a.faults == 0);
  CHECK(a.digest == b.digest);
  for (const cn::Q3HostTrialClient& c : a.clients) CHECK(c.active);
}

TEST(a_word_that_is_no_protocol_mode_is_refused_with_the_settings_name) {
  ge::net::SimNetwork net = ge::net::make_sim_network(1, {});
  ge::net::Transport socket;
  CHECK(ge::net::open_sim_transport(socket, net, ge::net::sim_address(0, 27960)));
  cn::Q3Host host;
  cn::Q3HostConfig config;
  config.protocol = "both";
  std::string error;
  CHECK(!cn::q3_host_open(host, socket, config, error));
  CHECK(error.find("sv_protocol") != std::string::npos);
}

// A port that answers while its servers sleep gives out the first half of the link's handshake, and
// the server it started has to take the second as its own.
TEST(a_server_behind_a_front_takes_the_challenges_the_front_gave) {
  const BehindFront front;
  ge::net::SimNetwork net = ge::net::make_sim_network(1, {});
  ge::net::Transport socket;
  CHECK(ge::net::open_sim_transport(socket, net, ge::net::sim_address(0, 27960)));
  cn::Q3Host host;
  std::string error;
  const bool opened = cn::q3_host_open(host, socket, {}, error);
  std::unique_ptr<ge::net::Tunnel> other;  // QuakeWorld's and Quake II's way to the same link
  ge::net::Transport beside;
  CHECK(ge::net::open_sim_transport(beside, net, ge::net::sim_address(1, 27500)));
  bool up = false;
  CHECK(cn::native_host(other, beside, 1, nullptr, nullptr, 0, up, error) && up);
  CHECK_MSG(opened && host.tunnel, error);
  CHECK(host.tunnel->node->secret == ge::net::front_secret(front.place.key));
  CHECK(other->node->secret == ge::net::front_secret(front.place.key));
}

// The join inside the link names the number the front gave, which the server behind it never saw:
// it lets ours in by the link, and nobody who comes around it.
TEST(a_server_behind_a_front_lets_in_who_comes_by_the_link_with_the_fronts_number) {
  for (const bool behind : {true, false}) {
    const BehindFront front(behind);
    cn::Q3HostTrialOptions o;
    o.forget_numbers = true;
    const cn::Q3HostTrialReport r = cn::run_q3_host_trial(o);
    CHECK(r.ok && r.clients.size() == size_t(4));
    for (size_t c = 0; c < r.clients.size(); c++) {
      CHECK_MSG(r.clients[c].active == (behind && c < 2), r.clients[c].refusal);
      if (r.clients[c].active) CHECK(r.clients[c].carried);
    }
  }
}

// The first packet to a server whose program is not known: a community server program reads a
// second word after `getchallenge` as the name of the client's game and turns the client away.
TEST(our_client_asks_a_server_for_the_link_in_one_word) {
  ge::net::SimNetwork net = ge::net::make_sim_network(1, {});
  ge::net::Transport there, here;
  const ge::net::Address server = ge::net::sim_address(0, 27960);
  CHECK(ge::net::open_sim_transport(there, net, server));
  CHECK(ge::net::open_sim_transport(here, net, ge::net::sim_address(1, 27961)));
  cn::Q3Join join;
  cn::q3_join_start(join, here, {}, server, true, 7, 0);
  std::string heard;
  for (int64_t us = 0; us <= 1'000'000 && heard.empty(); us += 50'000) {
    ge::net::sim_advance(net, us);
    cn::q3_join_frame(join, us);
    cn::q3_join_flush(join, us);
    uint8_t bytes[2048];
    ge::net::Address from;
    const int size = ge::net::transport_receive(there, bytes, sizeof bytes, from, us);
    if (size > 4) heard.assign(reinterpret_cast<const char*>(bytes) + 4, size_t(size) - 4);
  }
  const std::string asked = "getchallenge native" + std::to_string(cn::kNativeVersion);
  CHECK_MSG(heard == asked, heard);
  // A port that answers while its server sleeps knows the same words, or our player would join
  // the classic way there.
  const ge::server::ServerGame none;
  const ge::server::ServerGame& served = cn::scaled_server_game(none);
  bool known = false;
  for (int i = 0; i < served.scale_count; i++) {
    if (std::string_view(served.scale_games[i].id) != "q3") continue;
    for (const ge::server::SleepAsk& a : served.scale_games[i].sleep->challenges)
      known = known || (!a.any && !a.echo && a.words == SE_OOB + heard);
  }
  CHECK_MSG(known, heard);
  // The ask as it once was is still understood.
  CHECK(cn::gen3_host_detail::asked_version("native 8") == 8);
  CHECK(cn::gen3_host_detail::asked_version("native8") == 8);
}
