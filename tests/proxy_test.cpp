// Proxy (engine/hops/proxy/proxy.hpp): packing round-trips and refuses to grow; one link end to the
// other drops repeats and takes a packed frame only against a datagram it still holds; and a
// game's client and server through a near and a far proxy on the simulated network: with 10% loss
// between the proxies, three copies each way cut the loss the game sees more than five times, and
// packing at least halves the link's bytes for a game whose datagrams change little; a server off
// the far proxy's allow list is refused with the reason; a datagram sent while the session opens
// is held and arrives once it does; each proxy records what it passes as a
// replay file that reads back to exactly what the game's ends got, and a TV node fed the file as
// it grows serves an observer who joins mid-match the whole match from its start.
//
// ge:summary Tests the proxy: packing, repeats, the near and far pair under loss, the allow list
// ge:keywords test proxy pack repeat loss link near far allow-list session
// ge:skill net testing
#include <cstring>
#include <string>
#include <vector>

#include "check.hpp"
#include "core/prng.hpp"
#include "hops/proxy/link_code.hpp"
#include "hops/proxy/proxy.hpp"
#include "hops/proxy/record.hpp"
#include "hops/proxy/trial.hpp"
#include "net/sim_network.hpp"
#include "tv/node.hpp"

namespace px = ge::proxy;
namespace net = ge::net;

namespace {

// A snapshot-like datagram: `n` bytes, most of them the same from one tick to the next.
std::vector<uint8_t> snapshot(int tick, size_t n) {
  std::vector<uint8_t> d(n);
  for (size_t i = 0; i < n; i++) d[i] = static_cast<uint8_t>(i * 7 + 3);
  for (size_t i = 0; i < n; i += 12) d[i] = static_cast<uint8_t>(tick + static_cast<int>(i));
  d[0] = static_cast<uint8_t>(tick);
  d[1] = static_cast<uint8_t>(tick >> 8);
  return d;
}

}  // namespace

TEST(packing_round_trips_and_never_grows) {
  ge::core::Rng rng = ge::core::make_rng(3);
  for (int k = 0; k < 200; k++) {
    std::vector<uint8_t> ref = snapshot(k, 300 + static_cast<size_t>(k));
    std::vector<uint8_t> d = snapshot(k + 1, 290 + static_cast<size_t>(k) * 2);
    if (k % 3 == 0)
      for (uint8_t& b : d) b = static_cast<uint8_t>(ge::core::int_in(rng, 0, 255));  // noise
    uint8_t out[2000];
    const size_t n = px::pack_datagram(d, ref, out, sizeof out);
    if (k % 3 == 0) {
      CHECK(n == 0);  // noise does not get smaller: sent plain
      continue;
    }
    CHECK(n > 0 && n < d.size() / 2);
    std::vector<uint8_t> back;
    CHECK(px::unpack_datagram({out, n}, ref, back));
    CHECK(back == d);
    CHECK(!px::unpack_datagram({out, n - 1}, ref, back));  // cut short: refused
  }
}

// The coder (link_code.hpp): a datagram back to the byte from its coding and the same reference,
// both ends' models left the same, never bigger than the datagram, a cut or damaged coding never
// read past its bounds; and a snapshot like the last costs a small share of its bytes.
TEST(coding_round_trips_leaves_both_models_alike_and_never_grows) {
  ge::core::Rng rng = ge::core::make_rng(4);
  px::LinkModels sent, got;
  size_t coded = 0, plain = 0;
  for (int k = 0; k < 200; k++) {
    std::vector<uint8_t> ref = snapshot(k, 300 + static_cast<size_t>(k));
    std::vector<uint8_t> d = snapshot(k + 1, 300 + static_cast<size_t>(k + k % 4));
    if (k % 5 == 0)
      for (uint8_t& b : d) b = static_cast<uint8_t>(ge::core::int_in(rng, 0, 255));  // noise
    uint8_t out[2000];
    const px::LinkModels before = sent;
    const size_t n = px::code_datagram(d, ref, sent, out, sizeof out);
    if (n == 0) {
      CHECK(k % 5 == 0);  // only noise fails to get smaller, and leaves the models as they were
      CHECK(sent.tree == before.tree);
      continue;
    }
    CHECK(n < d.size());
    std::vector<uint8_t> back;
    CHECK(px::decode_datagram({out, n}, ref, got, back, px::kMostDatagram));
    CHECK(back == d);
    CHECK(got.tree == sent.tree);
    if (k >= 100 && k % 5 != 0) {
      coded += n;
      plain += d.size();
    }
    // Damaged: whatever comes back stays within the bound and leaves the models untouched.
    px::LinkModels scratch = got;
    out[n / 2] ^= 0x5A;
    if (px::decode_datagram({out, n}, ref, scratch, back, px::kMostDatagram))
      CHECK(back.size() <= px::kMostDatagram);
    CHECK(!px::decode_datagram({out, n}, ref, scratch, back, 3) || back.size() <= 3);
  }
  CHECK(plain > 0 && coded * 8 < plain);  // learned: an eighth of the bytes and less
}

// A coding link under loss: every datagram that arrives is the one sent, frames whose reference
// was lost are dropped and counted, and the two ends' models never part (no frame is broken).
TEST(a_coding_link_under_loss_keeps_both_ends_models_in_step) {
  px::LinkEnd a, b;
  a.config.code = true;
  a.config.pack = true;
  ge::core::Rng rng = ge::core::make_rng(9);
  std::vector<std::vector<uint8_t>> sent;
  std::vector<std::vector<uint8_t>> wire;
  const px::FrameOut out = [&](std::span<const uint8_t> f) {
    wire.emplace_back(f.begin(), f.end());
  };
  std::vector<uint8_t> d;
  int got = 0;
  for (int64_t k = 0; k < 400; k++) {
    const auto s = snapshot(static_cast<int>(k), 120 + static_cast<size_t>(k % 7) * 9);
    px::link_send(a, s, k * 10000, out);
    for (const auto& f : wire) {
      if (ge::core::int_in(rng, 0, 99) < 15) continue;  // 15% lost
      if (px::link_receive(b, f, d) == 1) {
        got++;
        CHECK(d == s);
      }
    }
    wire.clear();
    if (k % 3 == 0) {  // b's ack back, now and then, itself lost at times
      b.last_out_us = 0;
      px::link_update(b, k * 10000 + 100000, [&](std::span<const uint8_t> f) {
        std::vector<uint8_t> none;
        if (ge::core::int_in(rng, 0, 99) >= 15) CHECK(px::link_receive(a, f, none) == 0);
      });
    }
  }
  CHECK(b.stats.broken == 0);
  CHECK(a.stats.coded > 250);
  CHECK(got + static_cast<int>(b.stats.no_ref) > 300);
  CHECK(a.stats.bytes_out * 4 < a.stats.payload_out);  // a quarter of the game's bytes and less
}

TEST(one_end_drops_repeats_and_packs_only_against_what_the_other_holds) {
  px::LinkEnd a, b;
  a.config.repeat = 3;
  a.config.gap_us = 1000;
  a.config.pack = true;
  std::vector<std::vector<uint8_t>> wire;
  const px::FrameOut out = [&](std::span<const uint8_t> f) {
    wire.emplace_back(f.begin(), f.end());
  };
  std::vector<uint8_t> d;
  int got = 0;
  for (int64_t k = 0; k < 20; k++) {
    const auto s = snapshot(static_cast<int>(k), 200);
    px::link_send(a, s, k * 10000, out);
    px::link_update(a, k * 10000 + 5000, out);
    for (const auto& f : wire)
      if (px::link_receive(b, f, d) == 1) {
        got++;
        CHECK(d == s);
      }
    wire.clear();
    // b's ack back to a, so a may pack against what b has.
    b.last_out_us = 0;
    px::link_update(b, k * 10000 + 100000, [&](std::span<const uint8_t> f) {
      std::vector<uint8_t> none;
      CHECK(px::link_receive(a, f, none) == 0);
    });
  }
  CHECK(got == 20);
  CHECK(b.stats.duplicates == 40);
  CHECK(a.stats.packed >= 18);
  CHECK(a.stats.bytes_out * 2 < a.stats.payload_out * 3);  // three copies cost under one and a half
}

// A proxy whose loop runs no faster than the game sends: the copies of one datagram fall due
// while the next one arrives, and they go first, so a lost first copy is made good before the
// newer datagram and the far end passes the game's datagrams on in the order they were sent.
TEST(due_copies_go_before_a_newer_datagram) {
  px::LinkEnd a, b;
  a.config.repeat = 2;
  a.config.gap_us = 4000;
  std::vector<std::vector<uint8_t>> wire;
  const px::FrameOut out = [&](std::span<const uint8_t> f) {
    wire.emplace_back(f.begin(), f.end());
  };
  std::vector<uint8_t> d;
  std::vector<int> order;
  for (int64_t k = 0; k < 10; k++) {
    // The proxy's frame: what came from the game, then what is due. Every other datagram's first
    // frame is lost on the way, so only its copy arrives.
    px::link_send(a, snapshot(static_cast<int>(k), 100), k * 13000, out);
    if (k % 2 == 0) wire.pop_back();
    px::link_update(a, k * 13000, out);
    for (const auto& f : wire)
      if (px::link_receive(b, f, d) == 1) order.push_back(d[0]);
    wire.clear();
  }
  px::link_update(a, 200000, out);
  for (const auto& f : wire)
    if (px::link_receive(b, f, d) == 1) order.push_back(d[0]);
  CHECK(order.size() == 10);
  CHECK(b.stats.duplicates == 5);
  for (size_t i = 0; i < order.size(); i++) CHECK(order[i] == static_cast<int>(i));
}

TEST(repeats_cut_the_loss_a_game_sees_and_packing_halves_the_link) {
  const auto trial = [](double loss, int repeat, bool pack, bool code = false) {
    px::TrialConfig c;
    c.loss = loss;
    c.repeat = repeat;
    c.pack = pack;
    c.code = code;
    return px::run_proxy_trial(c);
  };
  const px::TrialResult plain = trial(0.10, 1, false), repeated = trial(0.10, 3, false);
  const px::TrialResult packed = trial(0, 1, true), unpacked = trial(0, 1, false);
  const px::TrialResult coded = trial(0, 1, true, true), coded_lossy = trial(0.10, 3, true, true);
  const auto lost = [](const px::TrialResult& r) { return px::trial_lost(r); };
  CHECK(lost(plain) > 0.05);
  CHECK(lost(repeated) * 5 < lost(plain));
  CHECK(lost(unpacked) < 0.01);
  CHECK(packed.got_down == packed.sent_down);
  CHECK(packed.link_down * 2 <= unpacked.link_down);
  // Coding halves the packed link again, and loses nothing more than plain copies do.
  CHECK(coded.got_down == coded.sent_down);
  CHECK(coded.link_down * 2 <= packed.link_down);
  CHECK(lost(coded_lossy) * 5 < lost(plain));
}

// Players join behind one near proxy, the server saying one large thing after another and each
// again until it is answered: every size up to the largest datagram passes, whole, so no player is
// held at one for good.
TEST(several_players_join_at_once_whatever_the_size_of_what_they_are_told) {
  const auto joins = [](double loss, int repeat, bool pack, bool code) {
    px::JoinsConfig c;
    c.loss = loss;
    c.repeat = repeat;
    c.pack = pack;
    c.code = code;
    return px::run_proxy_joins(c);
  };
  for (const px::JoinsResult& r : {joins(0, 1, false, false), joins(0, 1, true, false),
                                   joins(0, 1, true, true), joins(0.10, 2, true, true)}) {
    CHECK_MSG(r.joined == 6, std::to_string(r.joined) + " of 6, the first got to thing " +
                                 std::to_string(r.heard[0]));
    CHECK(r.wrong == 0);
  }
}

// A frame too large for one datagram goes as two halves: in either order and doubled they make the
// datagram once, and a half whose other never came is not joined to a newer frame's.
TEST(the_largest_datagram_goes_as_two_halves) {
  px::LinkEnd a, b;
  std::vector<std::vector<uint8_t>> wire;
  const px::FrameOut out = [&](std::span<const uint8_t> f) {
    CHECK(f.size() <= net::kMaxDatagram);
    wire.emplace_back(f.begin(), f.end());
  };
  std::vector<uint8_t> d;
  const auto first = snapshot(1, net::kMaxDatagram), second = snapshot(2, net::kMaxDatagram);
  px::link_send(a, first, 0, out);
  CHECK(wire.size() == 2 && a.stats.halved == 1);
  if (wire.size() != 2) return;
  CHECK(px::link_receive(b, wire[1], d) == 0);
  CHECK(px::link_receive(b, wire[1], d) == 0);
  CHECK(px::link_receive(b, wire[0], d) == 1);
  CHECK(d == first);
  CHECK(px::link_receive(b, wire[0], d) == 0);
  CHECK(px::link_receive(b, wire[1], d) == 0);  // the repeat, whole again, is dropped as one
  CHECK(b.stats.duplicates == 1);
  wire.clear();
  px::link_send(a, second, 1000, out);  // its second half is lost
  for (int k = 0; k < px::kHalved; k++) px::link_send(a, snapshot(3 + k, 1472), 2000, out);
  CHECK(px::link_receive(b, wire[0], d) == 0);
  for (size_t k = 2; k < wire.size(); k++) {
    const int got = px::link_receive(b, wire[k], d);
    CHECK(got == static_cast<int>(k % 2));
    if (got == 1) CHECK(d == snapshot(static_cast<int>(3 + (k - 2) / 2), 1472));
  }
  CHECK(b.stats.datagrams_in == 9 && b.stats.broken == 0);
  // Halves that make more than a datagram holds (no sender of ours writes them) are refused.
  for (auto& f : wire) f.resize(net::kMaxDatagram);
  px::LinkEnd fresh;
  CHECK(px::link_receive(fresh, wire[0], d) == 0 && px::link_receive(fresh, wire[1], d) == 0);
  CHECK(fresh.stats.broken == 1 && fresh.stats.datagrams_in == 0);
}

TEST(a_server_off_the_far_proxys_allow_list_is_refused_with_the_reason) {
  px::TrialConfig c;
  c.seconds = 2;
  c.allowed = false;
  const px::TrialResult r = px::run_proxy_trial(c);
  CHECK(r.got_up == 0);
  CHECK(r.refused == "proxy does not reach sim:2:27500");
}

// A game that says its first datagram once and repeats it only seconds later: the near proxy holds
// the newest one while its session with the far proxy opens and passes it on the moment it does.
TEST(a_datagram_sent_before_the_session_opens_arrives_once_it_does) {
  net::LinkConditions path;
  path.latency_ms = 20;
  net::SimNetwork sim = net::make_sim_network(7, path);
  const net::Address near_at = net::sim_address(0, 27000), far_at = net::sim_address(1, 31000);
  const net::Address server_at = net::sim_address(2, 27500);
  net::Transport client, near_client, near_link, far_link, server;
  net::open_sim_transport(client, sim, net::sim_address(0, 5000));
  net::open_sim_transport(near_client, sim, near_at);
  net::open_sim_transport(near_link, sim, net::sim_address(0, 27001));
  net::open_sim_transport(far_link, sim, far_at);
  net::open_sim_transport(server, sim, server_at);
  px::ProxyConfig pc;
  pc.seed = 11;
  px::ProxyNear near;
  px::proxy_near_init(near, pc, near_client, near_link, far_at, server_at);
  pc.allow = {server_at};
  px::ProxyFar far;
  uint16_t next_up = 40000;
  px::proxy_far_init(far, pc, far_link, [&](net::Transport& t) {
    return net::open_sim_transport(t, sim, net::sim_address(1, next_up++));
  });
  // Two before the session can be open, 5 ms apart, and then silence: the newer one arrives.
  const std::vector<uint8_t> first = snapshot(1, 40), second = snapshot(2, 40);
  std::vector<std::vector<uint8_t>> got;
  int64_t arrived_us = -1;
  uint8_t buf[net::kMaxDatagram];
  for (int64_t now = 0; now < 1000000; now += 1000) {
    if (now == 0) net::transport_send(client, near_at, first.data(), first.size(), now);
    if (now == 5000) net::transport_send(client, near_at, second.data(), second.size(), now);
    px::proxy_near_update(near, now);
    px::proxy_far_update(far, now);
    net::sim_advance(sim, now + 1000);
    net::Address from;
    int n = 0;
    while ((n = net::transport_receive(server, buf, sizeof buf, from, now + 1000)) >= 0) {
      got.emplace_back(buf, buf + n);
      if (arrived_us < 0) arrived_us = now + 1000;
    }
  }
  CHECK(got.size() == 1);
  if (got.size() == 1) CHECK(got[0] == second);
  // The handshake is two round trips of the 20 ms path, then the datagram's own way there:
  // 140 ms here, where it used to wait for the game to say it again.
  CHECK(arrived_us > 0 && arrived_us < 250000);
  CHECK(near.clients.size() == 1 && near.clients[0]->held.empty());
  px::proxy_far_close(far);
  for (net::Transport* tr : {&client, &near_client, &near_link, &far_link, &server})
    net::close_transport(*tr);
}

// The far proxy restarted under a player: the near one, no longer hearing it, asks for the session
// again, and the game goes on over a link both ends start anew.
TEST(a_restarted_far_proxy_takes_the_session_up_again) {
  net::LinkConditions path;
  path.latency_ms = 20;
  net::SimNetwork sim = net::make_sim_network(7, path);
  const net::Address near_at = net::sim_address(0, 27000), far_at = net::sim_address(1, 31000);
  const net::Address server_at = net::sim_address(2, 27500);
  net::Transport client, near_client, near_link, far_link, server;
  net::open_sim_transport(client, sim, net::sim_address(0, 5000));
  net::open_sim_transport(near_client, sim, near_at);
  net::open_sim_transport(near_link, sim, net::sim_address(0, 27001));
  net::open_sim_transport(far_link, sim, far_at);
  net::open_sim_transport(server, sim, server_at);
  px::ProxyConfig pc;
  pc.seed = 11;
  pc.link.pack = true;
  px::ProxyNear near;
  px::proxy_near_init(near, pc, near_client, near_link, far_at, server_at);
  pc.allow = {server_at};
  px::ProxyFar far;
  uint16_t next_up = 40000;
  const auto start_far = [&](uint64_t seed) {
    pc.seed = seed;
    px::proxy_far_init(far, pc, far_link, [&](net::Transport& t) {
      return net::open_sim_transport(t, sim, net::sim_address(1, next_up++));
    });
  };
  start_far(12);
  int up = 0, down = 0;  // what each end got in the last two seconds
  uint8_t buf[net::kMaxDatagram];
  net::Address from;
  for (int64_t now = 0; now < 10000000; now += 5000) {
    if (now == 4000000) start_far(13);
    if (now == 8000000) up = down = 0;
    const auto d = snapshot(static_cast<int>(now / 20000), 60);
    if (now % 20000 == 0) net::transport_send(client, near_at, d.data(), d.size(), now);
    px::proxy_near_update(near, now);
    px::proxy_far_update(far, now);
    net::sim_advance(sim, now + 5000);
    int n = 0;
    while ((n = net::transport_receive(server, buf, sizeof buf, from, now + 5000)) >= 0) {
      up++;
      net::transport_send(server, from, buf, static_cast<size_t>(n), now + 5000);
    }
    while (net::transport_receive(client, buf, sizeof buf, from, now + 5000) >= 0) down++;
  }
  CHECK_MSG(up > 90 && down > 90, std::to_string(up) + " " + std::to_string(down));
  CHECK(near.clients.size() == 1 && near.refused == 0);
  px::proxy_far_close(far);
  for (net::Transport* tr : {&client, &near_client, &near_link, &far_link, &server})
    net::close_transport(*tr);
}

TEST(each_proxy_records_what_it_passes_as_a_replay_file) {
  px::TrialConfig c;
  c.seconds = 4;
  c.loss = 0.10;
  c.repeat = 2;
  c.record = true;
  const px::TrialResult r = px::run_proxy_trial(c);
  std::string error;
  std::vector<px::Recorded> near, far;
  CHECK_MSG(px::proxy_read_recording(r.near_file, near, error), error);
  CHECK_MSG(px::proxy_read_recording(r.far_file, far, error), error);
  const auto pick = [](const std::vector<px::Recorded>& in, bool to_server) {
    std::vector<std::vector<uint8_t>> out;
    int64_t last = 0;
    bool ordered = true;
    for (const px::Recorded& d : in) {
      ordered = ordered && d.time_ms >= last;
      last = d.time_ms;
      if (d.to_server == to_server) out.push_back(d.bytes);
    }
    CHECK(ordered);
    return out;
  };
  // The near proxy gave the client exactly what it recorded; the far one gave the server so.
  CHECK(!r.client_got.empty() && !r.server_got.empty());
  CHECK(pick(near, false) == r.client_got);
  CHECK(pick(far, true) == r.server_got);
  // The far proxy took every snapshot from the server; the near one every command once open.
  CHECK(static_cast<int>(pick(far, false).size()) == r.server_sent);
  CHECK(pick(near, true).size() >= r.server_got.size());
  // Packed: well under the game's bytes for datagrams that change little.
  size_t payload = 0;
  for (const auto& d : near) payload += d.bytes.size();
  CHECK(r.near_file.size() * 3 < payload);
  // A replay file that is not a proxy's is refused with the reason.
  std::vector<uint8_t> other;
  ge::replay::StreamWriter w;
  ge::replay::stream_begin(w, {}, other);
  ge::replay::stream_finish(w, {});
  CHECK(!px::proxy_read_recording(other, near, error));
  CHECK(error.find("not a proxy's recording") != std::string::npos);
}

TEST(an_observer_watches_the_recording_through_a_tv_node_as_it_grows) {
  px::ProxyRecording rec;
  rec.block_us = 500000;
  proxy_record_begin(rec, "trial", {{"side", "near"}}, 0);
  ge::tv::Node node;
  ge::tv::Watch early, late;
  const ge::tv::Send send = [&](int link, std::span<const uint8_t> m) {
    return ge::tv::watch_receive(link == 1 ? early : late, m);
  };
  ge::tv::tv_join(node, 1);
  CHECK(ge::tv::tv_receive(node, 1, ge::tv::tv_hello("early", false)));
  for (int64_t t = 0; t <= 6000000; t += 10000) {
    if (t % 20000 == 0) px::proxy_record(rec, true, snapshot(static_cast<int>(t / 20000), 24), t);
    if (t % 50000 == 0) px::proxy_record(rec, false, snapshot(static_cast<int>(t / 50000), 400), t);
    if (t == 3000000) {  // half way through
      ge::tv::tv_join(node, 2);
      CHECK(ge::tv::tv_receive(node, 2, ge::tv::tv_hello("late", false)));
    }
    if (t == 6000000) px::proxy_record_finish(rec, t);
    CHECK(ge::tv::tv_feed(node, px::proxy_record_fresh(rec), t / 1000));
    ge::tv::tv_update(node, t / 1000, send);
  }
  CHECK_MSG(node.finished, node.error);
  ge::tv::tv_update(node, 7000, send);
  CHECK(early.ended && late.ended);
  // Both observers hold the whole match: the late one was sent it from the start.
  std::vector<px::Recorded> got, want;
  std::string error;
  CHECK_MSG(px::proxy_read_recording(rec.bytes, want, error), error);
  CHECK_MSG(px::proxy_read_recording(late.stream, got, error), error);
  CHECK(want.size() == 300 + 120 + 2);
  CHECK(got.size() == want.size());
  bool same = got.size() == want.size();
  for (size_t i = 0; same && i < got.size(); i++)
    same = got[i].bytes == want[i].bytes && got[i].to_server == want[i].to_server;
  CHECK(same);
  CHECK_MSG(px::proxy_read_recording(early.stream, got, error), error);
  CHECK(got.size() == want.size());
}
