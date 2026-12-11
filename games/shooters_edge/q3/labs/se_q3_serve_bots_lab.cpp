// LAB `se-q3-serve-bots`: QUAKE III ARENA'S BOTS ON THE DEDICATED SERVER. The dedicated server is
// opened on a simulated network on the hall (or `--root`'s game folder, `--mod` over it and
// `--map`, started with `--set`'s settings), a client of the game's own protocol joins it,
// `--addbot` seats bots by name and `bot_minplayers` is set to
// `--most`, then to `--fewer` for the run's last part. The chart is the players in the match over
// time against the setting; the plan the paths every player took, the client's among the bots'; the
// table every bot that joined or left and when.
//
// ge:summary Lab: Quake III Arena's bots on the dedicated server beside a network client
// ge:keywords lab q3 dedicated-bots addbot bot_minplayers serve-bots se-q3-serve-bots
// ge:skill bots net labs
// ge:test tests/shooters_edge_q3_serve_bots_test.cpp
#include <chrono>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include "brush/map.hpp"
#include "core/num_text.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "net/sim_network.hpp"
#include "server/server.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/q3/defs/q3_trajectory.hpp"
#include "shooters_edge/q3/labs/q3_lab_maps.hpp"
#include "shooters_edge/q3/net/q3_dedicated.hpp"
#include "shooters_edge/q3/net/q3_host.hpp"
#include "shooters_edge/q3/net/q3_serve.hpp"
#include "shooters_edge/q3/net/q3_serve_trial.hpp"
#include "shooters_edge/q3/server/q3_game.hpp"
#include "shooters_edge/q3/server/q3_oob.hpp"
#include "shooters_edge/q3/server/q3_scenarios.hpp"
#include "shooters_edge/q3/server/q3_text.hpp"

namespace {

namespace fs = std::filesystem;
namespace gl = ge::lab;
namespace gn = ge::net;
namespace gs = ge::server;
namespace gc = ge::classic;
namespace sv = shooters_edge::server;
namespace lb = shooters_edge::labs;
using namespace shooters_edge::net;

// The lab's own roster, for a run on the hall.
constexpr const char* kRoster = R"(
{ name Rook  aifile bots/rook_c.c }
{ name Gull  aifile bots/gull_c.c }
{ name Wren  aifile bots/wren_c.c }
{ name Kite  aifile bots/kite_c.c }
{ name Tern  aifile bots/tern_c.c }
)";

std::string fixed(double v, int places) { return ge::core::num::to_fixed(v, places); }

// The hall and the roster as a game folder under the system's temporary folder.
bool hall_folder(gl::Lab& lab, fs::path& root) {
  // A folder of its own each run: the smoke runs the lab twice, side by side.
  const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
  root = fs::temp_directory_path() / ("ge-se-q3-serve-bots-" + std::to_string(stamp));
  std::error_code ec;
  fs::remove_all(root, ec);
  fs::create_directories(root / "baseq3" / "maps", ec);
  fs::create_directories(root / "baseq3" / "scripts", ec);
  std::vector<uint8_t> bytes;
  std::string error;
  if (ec || !sv::q3_scenario_hall_file(bytes, &error)) {
    lab.fail("the hall's game folder was not written under " + root.string() + ": " +
                 (ec ? ec.message() : error),
             "Read q3_scenario_hall_file (q3/server/q3_scenarios.cpp). Skill: labs.");
    return false;
  }
  std::ofstream(root / "baseq3" / "maps" / "hall.bsp", std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
  std::ofstream(root / "baseq3" / "scripts" / "bots.txt", std::ios::binary) << kRoster;
  return true;
}

struct Run {
  gn::SimNetwork net = gn::make_sim_network(1, {});
  gn::Transport port, mine;
  gs::Server server;
  std::unique_ptr<Q3Join> join = std::make_unique<Q3Join>();
  int32_t next_move = 0, snapshot_ms = 0;
  std::vector<std::string> printed;

  Q3Serve& serve() { return q3_dedicated_serve(server.state); }
  void type(const std::string& line) { q3_dedicated_game().console(server.state, line); }
  // One pass of the server and the client, 5 ms of the network's clock.
  void pass() {
    const int32_t now = int32_t(server.now_us / 1000);
    gn::sim_advance(net, server.now_us);
    q3_join_frame(*join, server.now_us);
    for (const Q3ClientEvent& e : join->end.events)
      if (e.kind == Q3ClientEvent::Kind::snapshot) snapshot_ms = now;
    join->end.events.clear();
    if (join->end.stage >= Q3ClientStage::primed && now >= next_move) {
      next_move = now + 10;
      q3_client_move(join->end, q3_scripted_move(join->end, 0, now, snapshot_ms, true), now);
    }
    q3_join_flush(*join, server.now_us);
    gs::server_frame(server);
    std::vector<std::string> lines;
    q3_dedicated_game().console_lines(server.state, lines);
    for (std::string& l : lines) printed.push_back(std::move(l));
  }
};

void run(gl::Lab& lab) {
  fs::path root(lab.arg("root"));
  const bool hall = root.empty();
  if (hall && !hall_folder(lab, root)) return;
  gs::ServerConfig c;
  c.root = root.string();
  c.map = hall ? "hall" : lab.arg("map");
  c.mod = lab.arg("mod");
  // `--set` settings the server starts with ("g_gametype 5|sv_packrules 1"), as its command
  // line's: the server's own (sv_) among its rules, the match's as made by `set`.
  for (std::string sets = lab.arg("set"); !sets.empty();) {
    const size_t bar = sets.find('|');
    const std::string one = sets.substr(0, bar);
    sets = bar == std::string::npos ? std::string() : sets.substr(bar + 1);
    const size_t space = one.find(' ');
    if (space == std::string::npos) continue;
    const std::string name = one.substr(0, space);
    (name.rfind("sv_", 0) == 0 ? c.rules : c.created)[name] = one.substr(space + 1);
  }
  c.maxclients = 8;
  c.rules["sv_protocol"] = "classic";
  c.created["g_log"] = "";  // no match log written into the game folder
  Run r;
  gn::open_sim_transport(r.port, r.net, gn::sim_address(0, kPortQ3));
  gn::open_sim_transport(r.mine, r.net, gn::sim_address(1, kPortQ3));
  std::string error;
  if (!gs::server_open(r.server, q3_dedicated_game(), c, &r.port, nullptr, error) ||
      r.server.state == nullptr) {
    lab.fail("Quake III Arena's dedicated server did not open " + c.map + ": " + error,
             "Read the reason above, and q3_dedicated.cpp's open_on. Skill: net.");
    return;
  }
  Q3ClientConfig cc;
  cc.info = "\\name\\Walker\\rate\\25000\\snaps\\20";
  cc.packs = r.serve().host.end.packs;
  q3_join_start(*r.join, r.mine, cc, gn::sim_address(0, kPortQ3), false, 7, r.server.now_us);

  const int most = static_cast<int>(lab.arg_num("most"));
  const int fewer = static_cast<int>(lab.arg_num("fewer"));
  const double seconds = lab.arg_num("seconds");
  const double turn_at = seconds * 0.6;
  std::vector<std::string> asked;
  for (std::string words = lab.arg("addbot"); !words.empty();) {
    const size_t comma = words.find(',');
    asked.push_back(words.substr(0, comma));
    words = comma == std::string::npos ? std::string() : words.substr(comma + 1);
  }
  // Console lines typed as the client comes in, and at the turn: ';' between them.
  const auto lines_of = [](std::string text) {
    std::vector<std::string> out;
    while (!text.empty()) {
      const size_t semi = text.find(';');
      out.push_back(text.substr(0, semi));
      text = semi == std::string::npos ? std::string() : text.substr(semi + 1);
    }
    return out;
  };
  const std::vector<std::string> typed = lines_of(lab.arg("type"));
  const std::vector<std::string> typed_later = lines_of(lab.arg("type-later"));
  bool ended = false;
  gl::LineChart ch;
  ch.frame = {"Players in the served match on " + c.map,
              "a network client, " + std::to_string(asked.size()) +
                  (asked.size() == 1 ? " bot" : " bots") + " by name, " + "bot_minplayers " +
                  std::to_string(most) + " then " + std::to_string(fewer) + " at " +
                  fixed(turn_at, 0) + " s",
              "t (s)", "players"};
  ch.spikes = false;
  gl::Trace in_match{"players in the match", {}, {}}, wanted{"bot_minplayers", {}, {}};
  gl::LabTable table{"Bots joining and leaving the served match on " + c.map,
                     {"t (s)", "slot", "bot", "what"},
                     {}};
  std::vector<std::vector<ge::shooter::Vec3f>> paths(8);
  std::string names[8];
  bool started = false, turned = false;
  int peak = 0, joins = 0, leaves = 0, client_slot = -1;
  const int64_t start_us = r.server.now_us;
  for (int step = 0;; step++) {
    r.pass();
    const double t = double(r.server.now_us - start_us) * 1e-6;
    if (t > seconds) break;
    Q3Serve& s = r.serve();
    if (!started && r.join->end.stage == Q3ClientStage::active) {
      started = true;
      for (const std::string& words : asked) r.type("addbot " + words);
      r.type("bot_minplayers " + std::to_string(most));
      for (const std::string& line : typed) r.type(line);
      ch.marks.push_back({t, "client in"});
    }
    if (started && !turned && t >= turn_at) {
      turned = true;
      r.type("bot_minplayers " + std::to_string(fewer));
      for (const std::string& line : typed_later) r.type(line);
      ch.marks.push_back({t, "set to " + std::to_string(fewer)});
    }
    if (const bool over = r.serve().game->level.intermission_time != 0; over != ended) {
      ended = over;
      table.rows.push_back({fixed(t, 1), "", "", over ? "the match ended" : "a match began"});
    }
    int n = 0;
    for (int slot = 0; slot < 8; slot++) {
      const bool in = s.game->clients[slot].pers.connected == sv::Q3Connected::yes;
      const bool bot = in && ((s.host.end.bots >> slot) & 1u) != 0;
      if (in && !bot) client_slot = slot;
      n += in ? 1 : 0;
      const std::string now =
          bot ? sv::q3_clean_text(sv::q3_info_get(s.game->user_info[slot], "name")) : std::string();
      if (now != names[slot]) {
        if (!names[slot].empty())
          table.rows.push_back({fixed(t, 1), std::to_string(slot), names[slot], "left"}), leaves++;
        if (!now.empty())
          table.rows.push_back({fixed(t, 1), std::to_string(slot), now, "joined"}), joins++;
        names[slot] = now;
      }
      if (in && step % 40 == 0)
        paths[size_t(slot)].push_back(gc::q3_vec(s.game->clients[slot].ps.origin));
    }
    if (step % 100 == 0) {
      peak = std::max(peak, n);
      in_match.x.push_back(t);
      in_match.y.push_back(n);
      wanted.x.push_back(t);
      wanted.y.push_back(!started ? 0 : turned ? fewer : most);
    }
  }
  int last = 0;
  for (int slot = 0; slot < 8; slot++)
    last += r.serve().game->clients[slot].pers.connected == sv::Q3Connected::yes ? 1 : 0;
  ch.traces = {wanted, in_match};
  lab.table(table);
  lab.metric("players.peak", peak, "players");
  lab.metric("players.last", last, "players");
  lab.metric("bots.joined", joins, "bots");
  lab.metric("bots.left", leaves, "bots");
  lab.shot({"players",
            "PLAYERS IN THE SERVED MATCH",
            "The players in the dedicated server's match every half second against bot_minplayers: "
            "a network client, the bots added by name, and the bots the setting adds and lets go "
            "every ten seconds.",
            "the line stepping up to the setting, then down to the new one",
            {{"peak", std::to_string(peak)}, {"last", std::to_string(last)}}},
           gl::to_picture(gl::line_chart(ch).plot));
  // The level playing at the end: a map change replaces the one the run began on.
  if (const ge::brush::Map* map = r.serve().sight.map; map != nullptr) {
    lb::Plan plan = lb::plan_of(*map);
    for (int slot = 0; slot < 8; slot++) {
      const auto& p = paths[size_t(slot)];
      const gl::Rgba colour = lb::kSeatColours[slot % 8];
      for (size_t i = 1; i < p.size(); i++)
        gl::draw_line(plan.picture, plan.px(p[i - 1].x), plan.py(p[i - 1].y), plan.px(p[i].x),
                      plan.py(p[i].y), colour);
    }
    lab.shot(
        {"paths",
         "EVERY PLAYER'S PATH FROM ABOVE",
         "The served map from above, each slot's path in its colour: the network client's (slot " +
             std::to_string(client_slot) + ") among the bots the server seated itself.",
         "bots walking the map beside the client",
         {}},
        plan.picture);
  }
  {
    const Q3Serve& s = r.serve();
    std::string scores = "scores at the end (timelimit " + std::to_string(s.game->set.time_limit) +
                         ", fraglimit " + std::to_string(s.game->set.frag_limit) + "):";
    for (int slot = 0; slot < 8; slot++)
      if (s.game->clients[slot].pers.connected == sv::Q3Connected::yes)
        scores += " " + sv::q3_clean_text(sv::q3_info_get(s.game->user_info[slot], "name")) + " " +
                  std::to_string(s.game->clients[slot].ps.persistant[gc::kQ3PersScore]);
    lab.note(scores);
    if (s.game->set.game_type >= gc::kQ3GameTeam) {  // a team game: its teams' points
      lab.metric("team.red", s.game->level.team_scores[gc::kQ3TeamRed], "points");
      lab.metric("team.blue", s.game->level.team_scores[gc::kQ3TeamBlue], "points");
    }
  }
  for (const std::string& line : r.printed)  // a map with no bot map: the shared bots play
    if (line.find("without its own mind") != std::string::npos) lab.note(line);
  for (const std::string& line : r.printed)
    if (line.find("could not join") != std::string::npos ||
        line.find("No bot") != std::string::npos)
      lab.fail(line, "Read q3_serve_bots.cpp and the roster. Skill: bots.");
  if (r.join->end.stage != Q3ClientStage::active)
    lab.fail("the network client never played on the server",
             "Read q3_dedicated.cpp's pass and q3_serve_bots_before. Skill: net.");
  // In a team game bot_minplayers counts each team's players, so the peak is not held to it.
  const bool team_game = r.serve().game->set.game_type >= gc::kQ3GameTeam;
  if (typed.empty() && !team_game && peak != std::max(most, 1 + int(asked.size())))
    lab.fail("the match peaked at " + std::to_string(peak) + " players, not " +
                 std::to_string(std::max(most, 1 + int(asked.size()))),
             "Read q3_bot_wish (q3/server/q3_bot_fill.cpp) and q3_serve_bots_after. Skill: bots.");
  if (hall) {
    std::error_code ec;
    fs::remove_all(root, ec);
  }
}

const gl::LabSpec kSpec{
    "se-q3-serve-bots",
    gl::LabKind::drive,
    "game:shooters_edge",
    "Quake III Arena's bots on the dedicated server",
    "bots",
    "Do bots added by name and by bot_minplayers play on the dedicated server beside a network "
    "client, and leave when the setting is lowered?",
    {{"seconds", "80", "seconds of the run"},
     {"most", "4", "bot_minplayers for the first 60% of the run"},
     {"fewer", "2", "bot_minplayers after"},
     {"addbot", "", "bots added by name first, comma separated: \"rook 5,gull 3\""},
     {"root", "", "a folder holding the game's baseq3 with its packs (none: the hall)"},
     {"map", "q3dm17", "the map played with --root"},
     {"mod", "", "the mod folder under --root played over its baseq3 (\"missionpack\")"},
     {"set", "", "settings the server starts with, '|' between: \"g_gametype 5|sv_packrules 1\""},
     {"type", "", "console lines typed as the client comes in, ';' between: \"spmap q3dm1\""},
     {"type-later", "", "console lines typed with the turn to --fewer: \"timelimit 1\""}},
    "--seconds=60",
    run,
};
GE_LAB(kSpec);

}  // namespace
