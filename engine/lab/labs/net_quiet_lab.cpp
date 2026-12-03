// LAB `net-quiet`: what a link costs when little or nothing is said on it. A host and one client
// over a clean simulated link, pumped (update, then flush) at each of a list of intervals, under
// four kinds of traffic: none at all, snapshots one way (the client only listens), a game's
// usual two ways (snapshots down, inputs up), and that with a reliable line a second. For each
// it counts what the client received and sent a second, in bytes and packets, how many of the
// packets carried no message (acks and keepalives), and holds the link's numbers to the truth:
// the round trip each end measured against the link's own, no packet counted lost, no reliable
// message sent twice. A quiet link must cost a few keepalives a second however fast it is
// pumped: an end that answers every packet at once, the other's answers too, sends one packet
// a pump for ever.
//
// ge:summary Lab: a quiet link's cost per pump interval and traffic: bytes, empty packets, RTT
// ge:keywords lab net quiet idle keepalive ack delayed-ack ack-only ping-pong bandwidth pump
// ge:keywords flush interval header-only empty-packet rtt hold overhead
// ge:skill net labs
// ge:test tests/net_node_test.cpp
#include <cstdio>
#include <string>
#include <vector>

#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "net/node.hpp"
#include "net/sim_network.hpp"
#include "net/transport.hpp"

namespace {

namespace gl = ge::lab;
namespace gn = ge::net;

std::string fmt(double v, int digits) {
  char b[32];
  std::snprintf(b, sizeof b, "%.*f", digits, v);
  return b;
}

std::vector<double> numbers(const std::string& s) {
  std::vector<double> out;
  size_t at = 0;
  while (at < s.size()) {
    size_t used = 0;
    out.push_back(std::stod(s.substr(at), &used));
    at += used;
    while (at < s.size() && (s[at] == ',' || s[at] == ' ')) at++;
  }
  return out;
}

// What rides the link: snapshots down and inputs up, a second, and reliable lines each way.
struct Traffic {
  const char* name;
  int snapshots_hz, inputs_hz, lines_hz;
};
constexpr Traffic kTraffic[] = {
    {"idle", 0, 0, 0},
    {"listening", 20, 0, 0},
    {"game", 20, 72, 0},
    {"game+chat", 20, 72, 1},
};
constexpr int kSnapshotBytes = 40, kInputBytes = 12, kLineBytes = 24;

struct End {
  gn::Transport transport;
  gn::Node node;
  int peer = -1;
};

struct Result {
  double in_bps = 0, out_bps = 0;  // the client's, bytes a second
  double in_pps = 0, out_pps = 0;
  double empty_share = 0;  // of everything both ends sent
  double client_rtt_ms = 0, host_rtt_ms = 0;
  uint64_t lost = 0, resends = 0;
  uint64_t lines_sent = 0, lines_got = 0;
};

gn::NodeConfig config(bool host, uint64_t seed) {
  gn::NodeConfig c;
  c.protocol = gn::protocol_id("net-quiet", 1);
  c.accept = host;
  c.max_peers = 1;
  c.channels.count = 3;
  c.channels.delivery[0] = gn::Delivery::unreliable;  // snapshots
  c.channels.delivery[1] = gn::Delivery::sequenced;   // inputs
  c.channels.delivery[2] = gn::Delivery::reliable;    // lines
  c.seed = seed;
  return c;
}

// Each update's events: note the peer, count the lines.
void take_events(End& e, uint64_t& lines) {
  for (const gn::Event& ev : e.node.events) {
    if (ev.type == gn::EventType::connected) e.peer = ev.peer;
    if (ev.type == gn::EventType::message && ev.channel == 2) lines++;
  }
}

// Due `hz` times a second: whether one falls in (from, to].
bool due(int hz, int64_t from_us, int64_t to_us) {
  if (hz <= 0) return false;
  return to_us * hz / 1000000 != from_us * hz / 1000000;
}

Result measure(const Traffic& traffic, double pump_ms, double latency_ms, double seconds,
               uint32_t seed) {
  gn::LinkConditions link;
  link.latency_ms = latency_ms;
  gn::SimNetwork net = gn::make_sim_network(seed, link);
  End host, client;
  gn::open_sim_transport(host.transport, net, gn::sim_address(0, 1));
  gn::open_sim_transport(client.transport, net, gn::sim_address(1, 1));
  gn::node_init(host.node, config(true, seed + 100), host.transport);
  gn::node_init(client.node, config(false, seed + 200), client.transport);

  const auto pump_us = static_cast<int64_t>(pump_ms * 1000.0);
  int64_t now = 0;
  uint64_t lines_got = 0, lines_sent = 0;
  uint64_t talks = 0;  // flushes an end had something to say in
  uint8_t bytes[64] = {};
  bool sending = false;
  const auto pump = [&] {
    const int64_t before = now;
    now += pump_us;
    gn::sim_advance(net, now);
    gn::node_update(host.node, now);
    take_events(host, lines_got);
    gn::node_update(client.node, now);
    take_events(client, lines_got);
    if (sending) {
      bool host_talks = false, client_talks = false;
      if (due(traffic.snapshots_hz, before, now)) {
        host_talks |= gn::node_send(host.node, host.peer, 0, bytes, kSnapshotBytes);
      }
      if (due(traffic.inputs_hz, before, now)) {
        client_talks |= gn::node_send(client.node, client.peer, 1, bytes, kInputBytes);
      }
      if (due(traffic.lines_hz, before, now)) {
        const bool down = gn::node_send(host.node, host.peer, 2, bytes, kLineBytes);
        const bool up = gn::node_send(client.node, client.peer, 2, bytes, kLineBytes);
        lines_sent += (down ? 1 : 0) + (up ? 1 : 0);
        host_talks |= down;
        client_talks |= up;
      }
      talks += (host_talks ? 1 : 0) + (client_talks ? 1 : 0);
    }
    gn::node_flush(host.node, now);
    gn::node_flush(client.node, now);
  };

  gn::node_connect(client.node, gn::sim_address(0, 1), now);
  while (now < 1000000) pump();  // the handshake, and a second for the link to settle
  Result r;
  if (host.peer < 0 || client.peer < 0) return r;
  const gn::LinkStats c0 = client.node.peers[client.peer].conn.stats;
  const gn::LinkStats h0 = host.node.peers[host.peer].conn.stats;
  sending = true;
  const auto until = now + static_cast<int64_t>(seconds * 1e6);
  while (now < until) pump();
  sending = false;
  const gn::LinkStats c1 = client.node.peers[client.peer].conn.stats;
  const gn::LinkStats h1 = host.node.peers[host.peer].conn.stats;
  for (int i = 0; i < 100; i++) pump();  // the last lines land

  r.in_bps = static_cast<double>(c1.bytes_received - c0.bytes_received) / seconds;
  r.out_bps = static_cast<double>(c1.bytes_sent - c0.bytes_sent) / seconds;
  r.in_pps = static_cast<double>(c1.packets_received - c0.packets_received) / seconds;
  r.out_pps = static_cast<double>(c1.packets_sent - c0.packets_sent) / seconds;
  // On a clean link every flush with something queued sends one packet with messages: the
  // packets past those carried none.
  const uint64_t packets =
      (c1.packets_sent - c0.packets_sent) + (h1.packets_sent - h0.packets_sent);
  r.empty_share =
      packets > talks ? static_cast<double>(packets - talks) / static_cast<double>(packets) : 0.0;
  r.client_rtt_ms = c1.rtt_ms;
  r.host_rtt_ms = h1.rtt_ms;
  r.lost = (c1.packets_lost - c0.packets_lost) + (h1.packets_lost - h0.packets_lost);
  r.resends = (c1.resends - c0.resends) + (h1.resends - h0.resends);
  r.lines_sent = lines_sent;
  r.lines_got = lines_got;
  return r;
}

void run(gl::Lab& lab) {
  const std::vector<double> pumps = numbers(lab.arg("pump-ms"));
  const double latency = lab.arg_num("latency-ms");
  const double seconds = lab.arg_num("seconds");
  const auto seed = static_cast<uint32_t>(lab.arg_num("seed"));
  gl::LabTable table{
      "one client on a clean link (" + fmt(latency, 0) + " ms each way) for " + fmt(seconds, 0) +
          " s; the client's bytes and packets a second, payload datagrams as the node counts them",
      {"traffic", "pump ms", "in B/s", "out B/s", "in pkt/s", "out pkt/s", "no message",
       "rtt client", "host", "true", "lost", "resends", "lines"},
      {}};
  gl::LineChart chart{{"WHAT THE CLIENT RECEIVES A SECOND, BY HOW OFTEN THE ENDS ARE PUMPED",
                       "bytes of payload datagrams; one line a kind of traffic",
                       "pump interval (ms)", "received (B/s)"},
                      {},
                      {},
                      {},
                      {},
                      true,
                      false,
                      false};
  for (const Traffic& t : kTraffic) {
    gl::Trace trace{t.name, {}, {}};
    for (const double pump : pumps) {
      const Result r = measure(t, pump, latency, seconds, seed);
      const std::string k = std::string(t.name) + "-" + fmt(pump, 1) + "-";
      table.rows.push_back({t.name, fmt(pump, 1), fmt(r.in_bps, 0), fmt(r.out_bps, 0),
                            fmt(r.in_pps, 1), fmt(r.out_pps, 1), fmt(100 * r.empty_share, 0) + "%",
                            fmt(r.client_rtt_ms, 1), fmt(r.host_rtt_ms, 1), fmt(2 * latency, 1),
                            std::to_string(r.lost), std::to_string(r.resends),
                            std::to_string(r.lines_got) + "/" + std::to_string(r.lines_sent)});
      lab.metric(k + "in-bps", r.in_bps, "B/s");
      lab.metric(k + "out-bps", r.out_bps, "B/s");
      lab.metric(k + "in-pps", r.in_pps, "1/s");
      lab.metric(k + "out-pps", r.out_pps, "1/s");
      lab.metric(k + "client-rtt-ms", r.client_rtt_ms, "ms");
      lab.metric(k + "host-rtt-ms", r.host_rtt_ms, "ms");
      lab.metric(k + "lost", static_cast<double>(r.lost), "count");
      lab.metric(k + "resends", static_cast<double>(r.resends), "count");
      lab.metric(k + "lines-got", static_cast<double>(r.lines_got), "count");
      trace.x.push_back(pump);
      trace.y.push_back(r.in_bps);
    }
    chart.traces.push_back(std::move(trace));
  }
  lab.note(
      "'idle' sends nothing; 'listening' is 20 snapshots a second down (40 B, unreliable) and a "
      "silent client; 'game' adds 72 inputs a second up (12 B, sequenced); 'game+chat' adds a "
      "reliable line (24 B) each way a second. 'no message' is the share of both ends' packets "
      "that carried none: acks and keepalives. 'true' is the link's own round trip; what an end "
      "measures may run over it by each end's wait for its next pump (a packet is read at a "
      "pump), and by the wait of an ack that rode a packet with messages, never under. A packet "
      "counted lost on a link that loses none, or a line sent twice, is a fault.");
  const gl::Chart c = gl::line_chart(chart);
  const std::string svg = gl::to_svg(c.plot);
  lab.attach("quiet.svg", std::vector<uint8_t>(svg.begin(), svg.end()));
  lab.shot({"quiet",
            c.title,
            "The client's received bytes a second against the pump interval, log scale, one line "
            "a kind of traffic.",
            "every line flat: what a link costs follows from what is said on it, never from how "
            "often it is pumped. A line climbing to the left is an end answering packets that "
            "asked for no answer.",
            {{"pump-ms", lab.arg("pump-ms")},
             {"latency-ms", lab.arg("latency-ms")},
             {"seconds", lab.arg("seconds")},
             {"seed", lab.arg("seed")}}},
           gl::to_picture(c.plot));
  lab.table(std::move(table));
}

const gl::LabSpec kSpec{
    "net-quiet",
    gl::LabKind::sim,
    "engine",
    "engine/net (connection, node: acks, keepalives)",
    "net",
    "What does a link cost when little or nothing is said on it, however fast its ends are "
    "pumped, and do its round trip and loss still read true?",
    {
        {"pump-ms", "2,4,10,16.7,33.3,50", "the intervals both ends update and flush at, ms"},
        {"latency-ms", "1", "the link's delay each way, ms (1: a LAN)"},
        {"seconds", "10", "how long each case is measured"},
        {"seed", "1", "the network's and the nodes' stream"},
    },
    "--seconds=4",
    run,
};
GE_LAB(kSpec);

}  // namespace
