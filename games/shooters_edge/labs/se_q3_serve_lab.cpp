// THE se-q3-serve LAB: Quake III Arena served (games/shooters_edge/q3/net/q3_serve.hpp): the
// rules behind the server end, clients of both kinds joining over each network and playing a
// match on the rules' scripted hall, one joining late, one leaving, the map restarted once. Does
// every client end up holding what the server holds, and what is each one sent?
//
// ge:summary The se-q3-serve lab: a Quake III Arena match served to joined clients, each network
// ge:keywords lab q3 serve match clients late-join leave restart entities-seen score presets
// ge:skill net labs
#include <cstdio>
#include <string>
#include <vector>

#include "core/num_text.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "shooters_edge/q3/net/q3_serve_trial.hpp"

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

void run(gl::Lab& lab) {
  cn::Q3ServeTrialOptions options;
  options.seconds = lab.arg_num("seconds");
  options.seed = uint32_t(lab.arg_num("seed"));
  options.clients = int(lab.arg_num("clients"));
  options.late_s = lab.arg_num("late");
  options.leave_s = lab.arg_num("leave");
  options.restart_s = lab.arg_num("restart");
  const std::vector<std::string> presets = list_of(lab.arg("presets"));
  const std::string charted = lab.arg("chart");

  gl::LabTable matches{
      "the match the server ran, each network",
      {"network", "rules' frames", "level clock (s)", "snapshots sent", "entities a snapshot",
       "kept back", "kills", "items taken", "restarts", "asked of the owner", "faults", "digest"},
      {}};
  gl::LabTable players{
      "what each client ended with",
      {"network", "client", "came", "in the game at (s)", "snapshots", "as deltas",
       "entities seen: mean", "most", "score it knows", "the rules' score", "deaths",
       "texts that differ", "told of the restart", "bytes a second in", "out"},
      {}};
  for (const std::string& preset : presets) {
    options.preset = preset;
    const cn::Q3ServeTrialReport r = cn::run_q3_serve_trial(options);
    if (!r.ok) {
      lab.fail("se-q3-serve: the match over `" + preset + "` did not run: " + r.error,
               "next: name one of engine/net's presets in --presets; skill: net");
      return;
    }
    char digest[20];
    std::snprintf(digest, sizeof digest, "%016llx", static_cast<unsigned long long>(r.digest));
    matches.rows.push_back(
        {preset, std::to_string(r.frames), to_fixed(r.level_time / 1000.0, 1),
         std::to_string(r.snapshots),
         to_fixed(r.snapshots ? double(r.entities_sent) / double(r.snapshots) : 0, 1),
         std::to_string(r.kept_back), std::to_string(r.kills), std::to_string(r.items),
         std::to_string(r.restarts), std::to_string(r.asked.size()), std::to_string(r.faults),
         digest});
    for (const cn::Q3ServeTrialClient& c : r.clients) {
      players.rows.push_back(
          {preset, c.name, c.carried ? "inside the link" : "the classic way",
           c.active_s < 0 ? "never" : to_fixed(c.active_s, 2), std::to_string(c.snapshots),
           std::to_string(c.deltas),
           to_fixed(c.snapshots ? double(c.entities_seen) / double(c.snapshots) : 0, 1),
           std::to_string(c.most_entities), std::to_string(c.score), std::to_string(c.server_score),
           std::to_string(c.deaths), c.left ? "left" : std::to_string(c.texts_differ),
           std::to_string(c.restarts_told), to_fixed(double(c.bytes_in) / options.seconds, 0),
           to_fixed(double(c.bytes_out) / options.seconds, 0)});
    }
    lab.metric(preset + ".faults", double(r.faults), "count");
    lab.metric(preset + ".kills", double(r.kills), "count");
    lab.metric(preset + ".snapshots", double(r.snapshots), "count");
    lab.metric(preset + ".digest-low", double(r.digest & 0xFFFFFFFFu), "bits");
    lab.metric(preset + ".digest-high", double(r.digest >> 32), "bits");
    if (r.faults != 0)
      lab.fail("se-q3-serve: over `" + preset + "` the match ended with " +
                   std::to_string(r.faults) + " faults" +
                   (r.fault.empty() ? std::string() : " (the rules stopped: " + r.fault + ")"),
               "next: read the players table's row that differs (a client not in the game, "
               "texts that differ, a score ahead of the rules'), then "
               "games/shooters_edge/q3/net/q3_serve.cpp; skill: net");

    if (preset != charted) continue;
    const std::vector<std::pair<std::string, std::string>> args = {
        {"chart", preset}, {"seconds", lab.arg("seconds")}, {"clients", lab.arg("clients")}};
    const std::string of = "the `" + preset + "` network, seed " + lab.arg("seed");
    const auto mark = [&](gl::LineChart& chart) {
      if (options.late_s >= 0) chart.marks.push_back({options.late_s, "the last client joins"});
      if (options.restart_s >= 0) chart.marks.push_back({options.restart_s, "map restart"});
      if (options.leave_s >= 0) chart.marks.push_back({options.leave_s, "a client leaves"});
    };

    gl::LineChart seen;
    seen.frame = {"ENTITIES IN EACH CLIENT'S SNAPSHOT", of, "session time (s)", "entities"};
    seen.spikes = false;
    seen.traces.push_back({"linked on the server", r.sample_s, r.linked});
    for (size_t c = 0; c < r.clients.size(); c++)
      seen.traces.push_back({r.clients[c].name, r.sample_s, r.seen[c]});
    mark(seen);
    lab.shot({"seen", seen.frame.title,
              "How many entities the newest snapshot each client holds carries, against how "
              "many the server has linked. A client is sent what its eye may see and what is "
              "flagged for everyone, never its own player, never what is flagged for nobody.",
              "every client's line below the server's, moving with it as shots, bodies and "
              "items come and go; a line starts when its client is in the game and ends when "
              "it leaves",
              args},
             gl::to_picture(gl::line_chart(seen).plot));

    gl::LineChart score;
    score.frame = {"EACH CLIENT'S SCORE AS ITS OWN SNAPSHOTS TELL IT", of, "session time (s)",
                   "score"};
    score.spikes = false;
    for (size_t c = 0; c < r.clients.size(); c++)
      score.traces.push_back({r.clients[c].name, r.sample_s, r.score[c]});
    mark(score);
    lab.shot({"score", score.frame.title,
              "The match as the clients know it: each one's score off its own player's state. "
              "The clients fight by what their snapshots show: each turns to the nearest "
              "player it is sent and fires.",
              "steps up as kills land (down for a fall or a self-kill); everyone back to 0 at "
              "the restart",
              args},
             gl::to_picture(gl::line_chart(score).plot));
  }
  lab.table(matches);
  lab.table(players);
  lab.metric("networks", double(presets.size()), "count");
}

const gl::LabSpec kSpec{
    "se-q3-serve",
    gl::LabKind::sim,
    "game:shooters_edge",
    "games/shooters_edge/q3/net/q3_serve (Quake III Arena's rules behind the server end): a "
    "match on the rules' hall played by joined clients of both kinds over each network",
    "net",
    "Does a Quake III Arena match served to joined clients run as the rules say on every "
    "network (a late join, a leaver, a restart), does every client hold what the server holds, "
    "and what is each one sent?",
    {
        {"presets", "lan,wifi,bad", "the networks, engine/net's presets"},
        {"chart", "lan", "the network the pictures are of"},
        {"seconds", "30", "a match's length"},
        {"clients", "4", "clients (2 to 6); every second one asks for the link"},
        {"late", "4", "when the last client starts to join (s; below 0: with the others)"},
        {"leave", "22", "when the second client leaves (s; below 0: never)"},
        {"restart", "15", "when the console restarts the map (s; below 0: never)"},
        {"seed", "1", "the network's seed"},
    },
    "--presets=lan,wifi --seconds=12 --restart=6 --leave=9",
    run,
};
GE_LAB(kSpec);

}  // namespace
