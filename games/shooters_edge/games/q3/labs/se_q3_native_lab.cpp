// THE se-q3-native LAB: Quake III Arena's host with the native link beside the classic protocol
// on one port (games/shooters_edge/games/q3/net/q3_host.hpp). Clients that ask for the link and
// clients that ask plainly, as a stock one does, join the same host under each `sv_protocol`; the
// lab says who came in and how, and what the link costs on the wire beside the classic way.
//
// ge:summary The se-q3-native lab: native and classic clients on one Quake III Arena host
// ge:keywords lab q3 native-protocol hybrid classic native-only one-port tunnel bytes sv_protocol
// ge:skill net labs
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "core/num_text.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "shooters_edge/games/q3/net/q3_host_trial.hpp"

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

std::string how(const cn::Q3HostTrialClient& c) {
  if (!c.active) return c.refusal.empty() ? "not in the game" : "refused";
  return c.carried ? "inside the link" : "the classic way";
}

void run(gl::Lab& lab) {
  cn::Q3HostTrialOptions options;
  options.seconds = lab.arg_num("seconds");
  options.seed = uint32_t(lab.arg_num("seed"));
  options.native_clients = int(lab.arg_num("native"));
  options.classic_clients = int(lab.arg_num("classic"));
  options.other_version = int(lab.arg_num("other"));
  const std::vector<std::string> presets = list_of(lab.arg("presets"));
  const std::string charted = presets.empty() ? std::string() : presets.front();

  gl::LabTable joined{
      "who joined, and how, under each sv_protocol",
      {"network", "sv_protocol", "client", "asked", "ended", "in the game after (s)", "snapshots",
       "deltas", "thrown away", "prints taken", "lines heard", "told"},
      {}};
  gl::LabTable cost{"what a client's socket carried, bytes a second",
                    {"network", "sv_protocol", "inside the link: in", "out", "the classic way: in",
                     "out", "the link's share more, in", "faults", "digest"},
                    {}};
  int sessions = 0, held = 0;
  for (const std::string& preset : presets) {
    for (const char* mode : {"hybrid", "classic", "native"}) {
      options.preset = preset;
      options.protocol = mode;
      const cn::Q3HostTrialReport r = cn::run_q3_host_trial(options);
      sessions++;
      if (!r.ok || r.faults != 0) {
        lab.fail("se-q3-native: the session over `" + preset + "` with sv_protocol " + mode +
                     " did not go as the mode says (" + std::to_string(r.faults) + " faults" +
                     (r.error.empty() ? "" : ": " + r.error) + ")",
                 "next: run tests/shooters_edge_q3_host_test.cpp, then read "
                 "games/shooters_edge/games/q3/net/q3_host.cpp; skill: net");
        if (!r.ok) return;
      } else {
        held++;
      }
      double link_in = 0, link_out = 0, plain_in = 0, plain_out = 0;
      int links = 0, plains = 0;
      for (size_t c = 0; c < r.clients.size(); c++) {
        const cn::Q3HostTrialClient& k = r.clients[c];
        joined.rows.push_back(
            {preset, mode, std::to_string(c),
             k.asked_native ? (k.other_version ? "the link, another version" : "the link")
                            : "plainly",
             how(k), k.active_s < 0 ? "never" : to_fixed(k.active_s, 2),
             std::to_string(k.snapshots), std::to_string(k.deltas), std::to_string(k.thrown),
             std::to_string(k.prints), std::to_string(k.says_heard), k.refusal});
        if (!k.active) continue;
        (k.carried ? link_in : plain_in) += double(k.bytes_in) / options.seconds;
        (k.carried ? link_out : plain_out) += double(k.bytes_out) / options.seconds;
        (k.carried ? links : plains)++;
      }
      const auto each = [](double sum, int n) { return n > 0 ? to_fixed(sum / n, 0) : "-"; };
      std::string more = "-";
      if (links > 0 && plains > 0 && plain_in > 0)
        more = to_fixed(100.0 * ((link_in / links) / (plain_in / plains) - 1.0), 1) + " %";
      char digest[20];
      std::snprintf(digest, sizeof digest, "%016llx", static_cast<unsigned long long>(r.digest));
      cost.rows.push_back({preset, mode, each(link_in, links), each(link_out, links),
                           each(plain_in, plains), each(plain_out, plains), more,
                           std::to_string(r.faults), digest});
      const std::string key = preset + "." + mode;
      lab.metric(key + ".faults", double(r.faults), "count");
      lab.metric(key + ".offers", double(r.offers), "count");
      lab.metric(key + ".refused-classic", double(r.refused_classic), "count");
      lab.metric(key + ".digest-low", double(r.digest & 0xFFFFFFFFu), "bits");
      lab.metric(key + ".digest-high", double(r.digest >> 32), "bits");

      if (preset != charted || std::string(mode) != "hybrid") continue;
      gl::LineChart rate;
      rate.frame = {"BYTES A SECOND INTO A CLIENT, ONE HOST, ONE PORT",
                    "the `" + preset + "` network, sv_protocol hybrid, seed " + lab.arg("seed"),
                    "session time (s)", "bytes a second (100 ms samples)"};
      rate.spikes = false;
      rate.traces = {
          {"our client, inside the link", r.sample_s, r.native_in_rate},
          {"a client that asked plainly, the classic way", r.sample_s, r.classic_in_rate}};
      lab.shot({"rate",
                rate.frame.title,
                "What arrived on the socket of the first client of each kind, the node's own "
                "framing counted. Both are sent the same game by the same host at once: the "
                "level's game state first, then delta snapshots twenty times a second and a "
                "print every half second.",
                "two lines that rise together at the start and settle into bands a little "
                "apart, the link's the higher by its framing",
                {{"presets", lab.arg("presets")}, {"seconds", lab.arg("seconds")}}},
               gl::to_picture(gl::line_chart(rate).plot));
    }
  }
  lab.table(joined);
  lab.table(cost);
  lab.metric("sessions", sessions, "count");
  lab.metric("sessions-held", held, "count");
}

const gl::LabSpec kSpec{
    "se-q3-native",
    gl::LabKind::sim,
    "game:shooters_edge",
    "games/shooters_edge/games/q3/net/q3_host (Quake III Arena's server end on a socket with the "
    "native link beside the classic protocol): both kinds of client on one port under each "
    "sv_protocol",
    "net",
    "Does one Quake III Arena host take our clients through the native link and stock ones the "
    "classic way at once, refuse as each sv_protocol says, and what does the link cost on the "
    "wire?",
    {
        {"presets", "lan,wifi,bad", "the networks, engine/net's presets; the first is charted"},
        {"seconds", "10", "a session's length"},
        {"native", "2", "clients that ask for the link (0 to 4)"},
        {"classic", "2", "clients that ask plainly (0 to 4)"},
        {"other", "0", "of the native ones, how many ask with another version"},
        {"seed", "1", "the network's and the challenges' seed"},
    },
    "--presets=lan --seconds=6",
    run,
};
GE_LAB(kSpec);

}  // namespace
