// LAB `se-q3-match`: WHOLE QUAKE III ARENA MATCHES PLAYED BY BOTS ALONE, FASTER THAN REAL TIME. The
// dedicated server opens on `--root`'s game folder (or the recorded matches' hall), on `--map` and
// then the maps of `--rotation` in turn, with `--set`'s settings (fraglimit, timelimit, game type),
// and `--addbot` seats the bots by name. Nobody joins: the server is told not to rest while only
// bots play (`sv_bots_rest 0`), and its frames run as fast as the machine allows, so a fifteen
// minute match takes a minute or less. Each match plays until the rules end it (a limit hit:
// `Exit:` in the match log), `--matches` times. The game's rules leave an intermission only once
// a person there is ready, so with bots alone they wait there for good, as the game always did; the
// lab is the server's admin who then types `map` with the next map of the rotation. The match log
// is the game's own
// (`games.log`'s lines: kills by means, the exit, the scores), the same lines the game's original
// server writes, so the two can be set side by side; it is attached whole and held by the digest.
// The table is a row a match; the chart every player's score over the first match's time.
//
// ge:summary Lab: whole Quake III Arena matches played by bots alone on the dedicated server
// ge:keywords lab q3 full-match bots-only simulated-match fraglimit timelimit rotation match-log
// ge:keywords games-log means-of-death se-q3-match
// ge:skill bots net labs
// ge:test tests/shooters_edge_q3_serve_bots_test.cpp
#include <algorithm>
#include <array>
#include <chrono>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "core/num_text.hpp"
#include "gen3/text.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "net/sim_network.hpp"
#include "server/server.hpp"
#include "shooters_edge/games/q3/labs/q3_lab_bots.hpp"
#include "shooters_edge/games/q3/labs/q3_lab_maps.hpp"
#include "shooters_edge/games/q3/net/q3_dedicated.hpp"
#include "shooters_edge/games/q3/net/q3_dedicated_internal.hpp"
#include "shooters_edge/games/q3/net/q3_serve.hpp"
#include "shooters_edge/games/q3/server/q3_game.hpp"
#include "shooters_edge/net/net_module.hpp"

namespace {

namespace fs = std::filesystem;
namespace gl = ge::lab;
namespace gn = ge::net;
namespace gs = ge::server;
namespace sv = shooters_edge::server;
namespace lb = shooters_edge::labs;
using namespace shooters_edge::net;

// The lab's own roster, for a run on the hall (no bot files: a stand-in plays the seats).
constexpr std::string_view kRoster = R"(
{ name Rook  aifile bots/rook_c.c }
{ name Gull  aifile bots/gull_c.c }
{ name Wren  aifile bots/wren_c.c }
{ name Kite  aifile bots/kite_c.c }
)";

// The means of death no player deals: the map's own harm.
constexpr std::string_view kWorldMeans[] = {"MOD_TRIGGER_HURT", "MOD_FALLING", "MOD_LAVA",
                                            "MOD_SLIME",        "MOD_CRUSH",   "MOD_WATER"};
constexpr int32_t kStayMs = 5000;       // the least an intermission lasts
constexpr int32_t kWorldNumber = 1022;  // the killer's number in a `Kill:` line for the map's harm

std::string fixed(double v, int places) { return ge::core::num::to_fixed(v, places); }

// One match as its log tells it.
struct Match {
  std::string map;
  int32_t ended_s = -1;  // the log's clock at `Exit:`
  std::string why;
  int32_t kills = 0, world = 0, suicides = 0;
  std::map<std::string, int32_t> means;
  std::vector<std::pair<int32_t, std::string>> scores;  // at the exit, highest first
  std::string teams;                                    // a team game's `red:N blue:M`
  // Each player's score over the match: (seconds, client, score).
  std::vector<std::array<int32_t, 3>> steps;
  std::map<int32_t, int32_t> running;
  std::map<int32_t, std::string> names;
};

// A match log's line with its clock taken off: `  m:ss text`.
bool split_line(std::string_view line, int32_t& seconds, std::string_view& text) {
  size_t i = line.find_first_not_of(' ');
  const size_t colon = line.find(':', i);
  if (i == std::string_view::npos || colon == std::string_view::npos || colon + 3 >= line.size())
    return false;
  int32_t minutes = 0;
  for (; i < colon; i++) {
    if (line[i] < '0' || line[i] > '9') return false;
    minutes = minutes * 10 + (line[i] - '0');
  }
  seconds = minutes * 60 + (line[colon + 1] - '0') * 10 + (line[colon + 2] - '0');
  text = line.substr(colon + 4);
  return true;
}

int32_t number_at(std::string_view text, size_t& at) {
  while (at < text.size() && text[at] == ' ') at++;
  bool minus = at < text.size() && text[at] == '-';
  if (minus) at++;
  int32_t n = 0;
  while (at < text.size() && text[at] >= '0' && text[at] <= '9') n = n * 10 + (text[at++] - '0');
  return minus ? -n : n;
}

// The log's next line read into the matches.
void read_line(std::vector<Match>& matches, std::string_view line) {
  int32_t t = 0;
  std::string_view text;
  if (!split_line(line, t, text)) return;
  if (text.rfind("InitGame:", 0) == 0) {
    Match m;
    const size_t at = text.find("\\mapname\\");
    if (at != std::string_view::npos) {
      const std::string_view rest = text.substr(at + 9);
      m.map = std::string(rest.substr(0, rest.find('\\')));
    }
    matches.push_back(std::move(m));
    return;
  }
  if (matches.empty()) return;
  Match& m = matches.back();
  if (text.rfind("ClientUserinfoChanged:", 0) == 0) {
    size_t at = 22;
    const int32_t client = number_at(text, at);
    const size_t n = text.find("n\\", at);
    if (n != std::string_view::npos) {
      const std::string_view rest = text.substr(n + 2);
      m.names[client] = ge::gen3::clean_text(rest.substr(0, rest.find('\\')));
    }
  } else if (text.rfind("Kill:", 0) == 0 && m.ended_s < 0) {
    size_t at = 5;
    const int32_t killer = number_at(text, at), victim = number_at(text, at);
    const std::string mod(text.substr(text.rfind(' ') + 1));
    m.kills++;
    m.means[mod]++;
    const bool world =
        std::find(std::begin(kWorldMeans), std::end(kWorldMeans), mod) != std::end(kWorldMeans);
    if (world || killer == kWorldNumber) m.world++;
    if (killer == victim) m.suicides++;
    // The rules' scoring: a kill is a frag, the map's harm and a suicide cost one.
    if (killer == victim || killer == kWorldNumber) {
      m.steps.push_back({t, victim, --m.running[victim]});
    } else {
      m.steps.push_back({t, killer, ++m.running[killer]});
    }
  } else if (text.rfind("Exit:", 0) == 0) {
    m.ended_s = t;
    m.why = std::string(text.substr(6));
  } else if (text.rfind("red:", 0) == 0) {
    m.teams = std::string(text);
  } else if (text.rfind("score:", 0) == 0) {
    size_t at = 6;
    const int32_t score = number_at(text, at);
    const size_t client = text.find("client:");
    if (client == std::string_view::npos) return;
    size_t name_at = client + 7;
    number_at(text, name_at);
    m.scores.emplace_back(score, ge::gen3::clean_text(text.substr(name_at + 1)));
  }
}

void run(gl::Lab& lab) {
  fs::path root(lab.arg("root"));
  const bool hall = root.empty();
  if (hall && !lb::hall_folder(lab, "ge-se-q3-match", kRoster, root)) return;
  gs::ServerConfig c;
  c.root = root.string();
  c.map = hall ? "hall" : lab.arg("map");
  // The maps in turn: the first, then the rotation's, round again.
  std::vector<std::string> maps{c.map};
  for (std::string rest = hall ? std::string() : lab.arg("rotation"); !rest.empty();) {
    const size_t space = rest.find(' ');
    if (space > 0) maps.push_back(rest.substr(0, space));
    rest = space == std::string::npos ? std::string() : rest.substr(space + 1);
  }
  c.seed = static_cast<uint32_t>(lab.arg_num("seed"));
  c.bots_rest = 0;  // nobody joins: the match plays on with only bots in it
  c.maxclients = 16;
  c.created["fraglimit"] = lab.arg("fraglimit");
  c.created["timelimit"] = lab.arg("timelimit");
  c.created["g_gametype"] = lab.arg("gametype");
  // `--set` last, so it may override the limits.
  for (std::string sets = lab.arg("set"); !sets.empty();) {
    const size_t bar = sets.find('|');
    const std::string one = sets.substr(0, bar);
    sets = bar == std::string::npos ? std::string() : sets.substr(bar + 1);
    const size_t space = one.find(' ');
    if (space == std::string::npos) continue;
    const std::string name = one.substr(0, space);
    (name.rfind("sv_", 0) == 0 ? c.rules : c.created)[name] = one.substr(space + 1);
  }
  c.rules["sv_protocol"] = "classic";
  c.created["g_log"] = "";  // the lab reads the log as the rules write it; no file
  gn::SimNetwork net = gn::make_sim_network(1, {});
  gn::Transport port;
  gn::open_sim_transport(port, net, gn::sim_address(0, kPortQ3));
  gs::Server server;
  std::string error;
  if (!gs::server_open(server, q3_dedicated_game(), c, &port, nullptr, error) ||
      server.state == nullptr) {
    lab.fail("Quake III Arena's dedicated server did not open " + c.map + ": " + error,
             "Read the reason above, and q3_dedicated.cpp's open_on. Skill: net.");
    return;
  }
  lb::lab_stand_in(detail::q3_dedicated::of(server.state).bots.seats);  // a hall has no bot files
  const auto type = [&](const std::string& line) {
    q3_dedicated_game().console(server.state, line);
  };
  for (std::string words = lab.arg("addbot"); !words.empty();) {
    const size_t comma = words.find(',');
    type("addbot " + words.substr(0, comma));
    words = comma == std::string::npos ? std::string() : words.substr(comma + 1);
  }

  const int want = std::max(1, static_cast<int>(lab.arg_num("matches")));
  const double most_s = lab.arg_num("minutes") * 60;
  std::vector<Match> matches;
  std::vector<std::string> printed;
  const sv::Q3Game* log_of = nullptr;
  size_t log_at = 0;
  size_t typed_after = 0;  // the matches there were when the admin last typed the next map
  std::string whole_log;
  const auto wall_start = std::chrono::steady_clock::now();
  const auto ended = [&]() {
    int n = 0;
    for (const Match& m : matches) n += m.ended_s >= 0 ? 1 : 0;
    return n;
  };
  // Play on until the last match wanted has ended and the next one has begun (its map loaded),
  // or until the run's most game time.
  while (double(server.now_us) * 1e-6 < most_s) {
    gn::sim_advance(net, server.now_us);
    gs::server_frame(server);
    std::vector<std::string> lines;
    q3_dedicated_game().console_lines(server.state, lines);
    for (std::string& l : lines) printed.push_back(std::move(l));
    const sv::Q3Game& game = *q3_dedicated_serve(server.state).game;
    if (log_of != &game || game.log.size() < log_at) log_of = &game, log_at = 0;
    while (log_at < game.log.size()) {
      const size_t end = game.log.find('\n', log_at);
      if (end == std::string::npos) break;
      const std::string_view line = std::string_view(game.log).substr(log_at, end - log_at);
      whole_log.append(line).push_back('\n');
      read_line(matches, line);
      log_at = end + 1;
    }
    if (ended() >= want && !matches.empty() && matches.back().ended_s < 0) break;
    // The intermission's least stay is over: the admin moves the server on.
    if (!matches.empty() && matches.back().ended_s >= 0 && game.level.intermission_time != 0 &&
        game.level.time >= game.level.intermission_time + kStayMs &&
        typed_after != matches.size()) {
      typed_after = matches.size();
      type("map " + maps[matches.size() % maps.size()]);
    }
  }
  const double wall_s =
      std::chrono::duration<double>(std::chrono::steady_clock::now() - wall_start).count();
  const double game_s = double(server.now_us) * 1e-6;
  if (!matches.empty() && matches.back().ended_s < 0) matches.pop_back();  // the next one, begun

  gl::LabTable table{
      "Whole matches played by bots alone on " + c.map,
      {"#", "map", "minutes", "end", "kills", "world", "suicides", "frags/min", "scores"},
      {}};
  std::map<std::string, int32_t> means;
  int32_t kills = 0, world = 0;
  double minutes = 0;
  for (size_t i = 0; i < matches.size(); i++) {
    const Match& m = matches[i];
    std::string scores = m.teams.empty() ? std::string() : m.teams + "; ";
    const size_t first = scores.size();
    for (const auto& [score, name] : m.scores) {
      if (scores.size() > first) scores += ", ";
      scores += name;
      scores += " ";
      scores += std::to_string(score);
    }
    const double mins = m.ended_s / 60.0;
    table.rows.push_back(
        {std::to_string(i + 1), m.map, fixed(mins, 2), m.why, std::to_string(m.kills),
         std::to_string(m.world), std::to_string(m.suicides),
         fixed(mins > 0 ? (m.kills - m.world - m.suicides) / mins : 0, 2), scores});
    for (const auto& [mod, n] : m.means) means[mod] += n;
    kills += m.kills;
    world += m.world;
    minutes += mins;
  }
  lab.table(table);
  gl::LabTable by_means{"Deaths by means over every match", {"means", "deaths", "share"}, {}};
  for (const auto& [mod, n] : means)
    by_means.rows.push_back(
        {mod, std::to_string(n), fixed(kills > 0 ? 100.0 * n / kills : 0, 1) + "%"});
  lab.table(by_means);
  lab.metric("matches", double(matches.size()), "count");
  lab.metric("minutes", minutes, "min");
  lab.metric("kills", kills, "count");
  lab.metric("world-deaths", world, "count");
  lab.metric("world-share", kills > 0 ? 100.0 * world / kills : 0, "%");
  lab.metric("speed", wall_s > 0 ? game_s / wall_s : 0, "x real time", gl::Det::measured);
  lab.metric("wall", wall_s, "s", gl::Det::measured);
  lab.attach("games.log", std::vector<uint8_t>(whole_log.begin(), whole_log.end()));

  if (!matches.empty()) {
    const Match& m = matches.front();
    gl::LineChart ch;
    ch.frame = {"Scores over the first match on " + m.map, m.why.empty() ? "the match" : m.why,
                "t (s)", "score"};
    ch.spikes = false;
    std::map<int32_t, gl::Trace> traces;
    for (const auto& [t, client, score] : m.steps) {
      gl::Trace& tr = traces[client];
      if (tr.x.empty()) {
        tr.label = m.names.count(client) ? m.names.at(client) : "client " + std::to_string(client);
        tr.x.push_back(0);
        tr.y.push_back(0);
      }
      tr.x.push_back(t);
      tr.y.push_back(tr.y.back());
      tr.x.push_back(t);
      tr.y.push_back(score);
    }
    for (auto& [client, tr] : traces) ch.traces.push_back(std::move(tr));
    lab.shot({"scores",
              "SCORES OVER A WHOLE MATCH",
              "Every bot's score through the first match, read from the match log's kills: a "
              "frag up, a death to the map's harm or by its own hand down.",
              "steps climbing to the limit, dips at the falls",
              {{"map", m.map}, {"end", m.why}}},
             gl::to_picture(gl::line_chart(ch).plot));
  }

  for (const std::string& line : printed)
    if (line.find("could not join") != std::string::npos ||
        line.find("No bot") != std::string::npos)
      lab.fail(line, "Read q3_serve_bots.cpp and the roster. Skill: bots.");
  if (ended() < want)
    lab.fail(
        std::to_string(ended()) + " of " + std::to_string(want) + " matches ended in " +
            fixed(game_s / 60, 1) + " minutes of game time",
        "Raise --minutes, or read the match's end in games/q3/server/q3_match.cpp. Skill: bots.");
  if (hall) {
    std::error_code ec;
    fs::remove_all(root, ec);
  }
}

const gl::LabSpec kSpec{
    "se-q3-match",
    gl::LabKind::drive,
    "game:shooters_edge",
    "Whole Quake III Arena matches played by bots alone on the dedicated server",
    "bots",
    "Do bots alone play whole Quake III Arena matches to their end, map after map, and how do the "
    "matches go (length, kills, deaths to the map, scores)?",
    {{"root", "", "a folder holding the game's baseq3 with its packs (none: the hall)"},
     {"map", "q3dm17", "the first map with --root"},
     {"rotation", "", "the maps after the first, a space apart: \"q3dm6 q3dm1\""},
     {"addbot", "rook 3,gull 3,wren 3,kite 3", "bots by name, comma separated: \"sarge 3,doom 3\""},
     {"fraglimit", "20", "the match's fraglimit"},
     {"timelimit", "15", "the match's timelimit, in minutes"},
     {"gametype", "0", "g_gametype: 0 free for all, 1 tournament, 3 team, 4 capture the flag"},
     {"set", "", "more settings the server starts with, '|' between: \"capturelimit 8\""},
     {"matches", "1", "matches played to their end"},
     {"minutes", "120", "the run's most game time, in minutes"},
     {"seed", "1", "the server's seed"}},
    "--fraglimit=3 --timelimit=1 --matches=2",
    run,
};
GE_LAB(kSpec);

}  // namespace
