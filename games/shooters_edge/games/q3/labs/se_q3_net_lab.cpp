// LAB `se-q3-net`: A QUAKE III ARENA SESSION HELD THROUGH A BAD NETWORK. Our server end and four
// scripted client ends (games/q3/net/q3_trial.hpp) on the engine's simulated network, once under
// each condition preset from a cable across a room to a phone on a moving train. The script puts
// every part of the protocol to work: the way in, the level's game state, snapshots as deltas of a
// world whose entities come and go, numbered commands both ways, a config string long enough to
// go in pieces, a new level part way, one client leaving and coming back, one dropped.
//
// WHAT MUST HOLD on every network (a fault fails the lab): every snapshot a client could use is,
// field for field, what the server built for that message; numbered commands arrive once each
// and in order, both ways; every client still in ends in the game holding the server's strings.
// What a worse network may cost is time and bytes, and the table says how much: how long the
// way in took, how often a command had to be sent, how many moves never ran.
//
// The pictures are of one preset (`--chart`): the bytes of each snapshot's message to the first
// client, whole ones and deltas apart, and each client's stage along the session's clock; and
// across the presets, what loss costs in repeats.
//
// ge:summary Lab: a Quake III Arena session of our two ends held through each network preset
// ge:keywords lab se-q3-net q3 server-end client-end simulated-network loss presets snapshot
// ge:keywords delta reliable-commands repeats way-in stage-timeline trial
// ge:skill net shooter labs
#include <algorithm>
#include <string>
#include <vector>

#include "core/num_text.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "shooters_edge/games/q3/net/q3_trial.hpp"

namespace {

namespace gl = ge::lab;
namespace cn = shooters_edge::net;
using ge::core::num::to_fixed;

std::vector<std::string> list_of(const std::string& text) {
  std::vector<std::string> out;
  for (std::string rest = text; !rest.empty();) {
    const size_t comma = rest.find(',');
    out.push_back(rest.substr(0, comma));
    rest = comma == std::string::npos ? "" : rest.substr(comma + 1);
  }
  return out;
}

double mean(const std::vector<double>& values) {
  double sum = 0;
  for (const double v : values) sum += v;
  return values.empty() ? 0 : sum / double(values.size());
}

void run(gl::Lab& lab) {
  cn::Q3TrialOptions options;
  options.seconds = lab.arg_num("seconds");
  options.clients = int(lab.arg_num("clients"));
  options.seed = uint32_t(lab.arg_num("seed"));
  options.packet_repeats = int(lab.arg_num("repeats"));
  const std::vector<std::string> presets = list_of(lab.arg("presets"));
  const std::string charted =
      std::find(presets.begin(), presets.end(), lab.arg("chart")) != presets.end()
          ? lab.arg("chart")
      : presets.empty() ? std::string()
                        : presets.back();

  gl::LabTable held{"what held on each network",
                    {"network", "datagrams", "lost", "connects", "game states", "snapshots checked",
                     "not the server's", "commands out of order", "strings not the server's",
                     "not in the game at the end", "faults", "digest"},
                    {}};
  gl::LabTable cost{
      "what each network cost",
      {"network", "in the game after (s), first", "last", "whole snapshots", "deltas",
       "bytes a whole one", "bytes a delta", "server commands arrived", "sends each",
       "client commands arrived", "sends each", "moves made", "moves run", "share run"},
      {}};
  std::vector<double> lost_share, server_sends, client_sends, moves_share;
  int all_held = 0;
  for (const std::string& preset : presets) {
    options.preset = preset;
    const cn::Q3TrialReport r = cn::run_q3_trial(options);
    if (!r.ok) {
      lab.fail("se-q3-net: the session over `" + preset +
                   "` did not hold: " + (r.error.empty() ? std::string("no report") : r.error) +
                   " (" + std::to_string(r.faults) + " faults)",
               "next: run tests/shooters_edge_q3_net_test.cpp, then read the end that fault "
               "names (games/q3/net/q3_net_server.cpp, q3_net_client.cpp); skill: net");
      if (r.clients.empty()) return;
    } else {
      all_held++;
    }
    char digest[20];
    std::snprintf(digest, sizeof digest, "%016llx", static_cast<unsigned long long>(r.digest));
    held.rows.push_back({preset, std::to_string(r.net_sent), std::to_string(r.net_lost),
                         std::to_string(r.connects), std::to_string(r.game_states_sent),
                         std::to_string(r.snapshots_checked), std::to_string(r.snapshots_unequal),
                         std::to_string(r.commands_out_of_order), std::to_string(r.strings_unequal),
                         std::to_string(r.not_active), std::to_string(r.faults), digest});

    double first_in = -1, last_in = -1;
    int64_t whole = 0, deltas = 0, prints = 0, print_sends = 0, says = 0, say_sends = 0;
    int64_t made = 0, ran = 0;
    for (const cn::Q3TrialClient& c : r.clients) {
      if (c.active_s >= 0) {
        first_in = first_in < 0 ? c.active_s : std::min(first_in, c.active_s);
        last_in = std::max(last_in, c.active_s);
      }
      whole += c.snapshots - c.deltas;
      deltas += c.deltas;
      prints += c.prints;
      print_sends += c.print_sends;
      says += c.says;
      say_sends += c.say_sends;
      made += c.moves_made;
      ran += c.moves_run;
    }
    const double each_print = double(print_sends) / double(std::max<int64_t>(1, prints));
    const double each_say = double(say_sends) / double(std::max<int64_t>(1, says));
    const double share = 100.0 * double(ran) / double(std::max<int64_t>(1, made));
    cost.rows.push_back({preset, to_fixed(first_in, 2), to_fixed(last_in, 2), std::to_string(whole),
                         std::to_string(deltas), to_fixed(mean(r.whole_bytes), 0),
                         to_fixed(mean(r.delta_bytes), 0), std::to_string(prints),
                         to_fixed(each_print, 1), std::to_string(says), to_fixed(each_say, 1),
                         std::to_string(made), std::to_string(ran), to_fixed(share, 1) + " %"});
    lost_share.push_back(100.0 * double(r.net_lost) / double(std::max<int64_t>(1, r.net_sent)));
    server_sends.push_back(each_print);
    client_sends.push_back(each_say);
    moves_share.push_back(share);

    lab.metric(preset + ".faults", double(r.faults), "count");
    lab.metric(preset + ".snapshots-checked", double(r.snapshots_checked), "count");
    lab.metric(preset + ".lost", double(r.net_lost), "datagrams");
    lab.metric(preset + ".in-after-last", last_in, "s");
    lab.metric(preset + ".sends-a-server-command", each_print, "sends");
    lab.metric(preset + ".moves-run", share, "%");
    lab.metric(preset + ".digest-low", double(r.digest & 0xFFFFFFFFu), "bits");
    lab.metric(preset + ".digest-high", double(r.digest >> 32), "bits");

    if (preset != charted) continue;
    const std::vector<std::pair<std::string, std::string>> args = {
        {"chart", preset},
        {"seconds", lab.arg("seconds")},
        {"seed", lab.arg("seed")},
    };
    const std::string of = "the `" + preset + "` network, seed " + lab.arg("seed") + ", " +
                           std::to_string(r.clients.size()) + " clients";
    gl::LineChart bytes;
    bytes.frame = {"BYTES A SNAPSHOT'S MESSAGE, THE FIRST CLIENT", of, "session time (s)", "bytes"};
    bytes.points = true;
    bytes.spikes = false;
    bytes.traces = {{"a delta from a snapshot the client has", r.delta_s, r.delta_bytes},
                    {"whole: nothing to be a delta from", r.whole_s, r.whole_bytes}};
    for (const cn::Q3TrialReport::Moment& m : r.moments) bytes.marks.push_back({m.s, m.what});
    lab.shot({"bytes", bytes.frame.title,
              "Each snapshot the first client could use, by the bytes of the message that "
              "brought it. A delta carries only what changed since a snapshot the client said "
              "it has; a whole one comes when there is none (the first, the first of a new "
              "level). Commands the client has not acknowledged ride every message until it "
              "does: the long string's pieces lift a few messages well above the band.",
              "a low band of deltas, a whole one at the start and after the new level, a short "
              "rise at the long string",
              args},
             gl::to_picture(gl::line_chart(bytes).plot));

    gl::LineChart stages;
    stages.frame = {
        "EACH CLIENT'S WAY IN AND OUT", of, "session time (s)",
        "stage (0 idle, 1 asking, 2 connecting, 3 connected, 4 level in, 5 in the game)"};
    stages.spikes = false;
    for (size_t c = 0; c < r.clients.size(); c++) {
      gl::Trace trace{"client " + std::to_string(c), {}, {}};
      const double lift = 0.06 * double(c);  // so the lines lie beside each other
      double stage = 0;
      for (const cn::Q3TrialReport::StageChange& change : r.stages) {
        if (change.client != int(c)) continue;
        trace.x.push_back(change.s);
        trace.y.push_back(stage + lift);
        trace.x.push_back(change.s);
        trace.y.push_back(double(change.stage) + lift);
        stage = double(change.stage);
      }
      trace.x.push_back(r.seconds);
      trace.y.push_back(stage + lift);
      stages.traces.push_back(std::move(trace));
    }
    for (const cn::Q3TrialReport::Moment& m : r.moments) stages.marks.push_back({m.s, m.what});
    lab.shot({"stages", stages.frame.title,
              "Each client's stage along the session: up the steps of the way in, back to "
              "`level in` and up again when the server starts a new level, down to idle for the "
              "one that leaves (and up again when it returns) and for the one the server drops. A "
              "line that dips late after the new level lost that level's game state to a run of "
              "lost datagrams and was sent it again.",
              "every line climbs to 5; each dips to 4 for the new level (together on a clean "
              "network); one line drops to 0 and climbs back; one drops to 0 and stays",
              args},
             gl::to_picture(gl::line_chart(stages).plot));
  }
  lab.table(held);
  lab.table(cost);
  lab.metric("networks", double(presets.size()), "count");
  lab.metric("networks-held", all_held, "count");

  if (presets.size() >= 2) {
    gl::LineChart repeats;
    repeats.frame = {"WHAT LOSS COSTS: SENDS A COMMAND",
                     "one point a network, seed " + lab.arg("seed"), "datagrams lost (%)",
                     "times a command was sent"};
    repeats.points = true;
    repeats.spikes = false;
    repeats.traces = {{"the server's commands to a client", lost_share, server_sends},
                      {"a client's commands to the server", lost_share, client_sends}};
    lab.shot({"repeats",
              repeats.frame.title,
              "A command rides every message until the other end says it has it, so a slow or "
              "lossy link pays in repeats, never in lost or doubled commands. Latency costs "
              "more than loss here: every message sent inside one round trip carries the "
              "command again.",
              "points rising to the right; none below 1",
              {{"presets", lab.arg("presets")}, {"seconds", lab.arg("seconds")}}},
             gl::to_picture(gl::line_chart(repeats).plot));
  }
}

const gl::LabSpec kSpec{
    "se-q3-net",
    gl::LabKind::sim,
    "game:shooters_edge",
    "games/shooters_edge/games/q3/net (Quake III Arena's server end and client end): a scripted "
    "session held over the simulated network under each condition preset",
    "net",
    "Do our Quake III Arena server end and client end hold a session through loss, reordering "
    "and delay (every snapshot the server's, every command once and in order), and what does "
    "each network cost in time and repeats?",
    {
        {"presets", "lan,broadband,wifi,mobile,bad,awful", "the networks, engine/net's presets"},
        {"chart", "bad", "the network the pictures are of"},
        {"seconds", "20", "a session's length"},
        {"clients", "4", "clients at the server (1 to 8)"},
        {"seed", "1", "the network's and the challenges' seed"},
        {"repeats", "1", "messages each move rides beside its own (0 to 5)"},
    },
    "--presets=lan,bad",
    run,
};
GE_LAB(kSpec);

}  // namespace
