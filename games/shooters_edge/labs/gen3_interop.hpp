// OUR CLIENTS PLAYING A SCRIPT ON A LIVE SERVER, as a lab shows it: the flags every
// third-generation game's interop lab takes, the script played over real UDP sockets
// (gen3_script_player.hpp) on the wall's clock, and what is reported. A game's lab is its table
// of words and `play_on_server<itsGame>(lab, tag, port, maps)`.
//
// THE FLAGS: `--server=<host[:port]>`; `--script=<file>` (none: `kInteropScript`, one player who
// walks a circle and talks); `--seconds` (0: two past the script's last line); `--name`;
// `--line=<a bad line's words>` (bad_line.hpp) with `--seed`; `--pack` and `--files` (the packs
// foreseeing reads the level from); `--to=<file>` keeps the transcript, to hold against the same
// script's on another server.
//
// ge:summary The interop labs' shared half: a play script on a live server over UDP, its
// ge:summary transcript, totals and path
// ge:keywords interop live-server existing-server script-player transcript play_on_server udp
// ge:keywords kinteropscript kinteropflags bad-line
// ge:skill net labs gen3
// ge:test tests/shooters_edge_gen3_script_player_test.cpp
#pragma once

#include <chrono>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "core/num_text.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "net/address.hpp"
#include "net/transport.hpp"
#include "shooters_edge/labs/gen3_script_player.hpp"

namespace shooters_edge::labs {

// What a server is asked when no script is given: a way in, moves run, lines come back.
inline constexpr std::string_view kInteropScript =
    "0   1 join\n"
    "2   1 go 0.5 0        # a small circle: a level's ledges are narrow\n"
    "2   1 turn 360\n"
    "3   1 server say interop line 1\n"
    "5   1 server say interop line 2\n"
    "7   1 server say interop line 3\n"
    "9   1 server say interop line 4\n"
    "10  1 where\n";

// The flags above, before a game's own.
inline std::vector<ge::lab::LabFlag> interop_flags(std::vector<ge::lab::LabFlag> own) {
  std::vector<ge::lab::LabFlag> all{
      {"server", "", "a live server of the protocol, as host:port (empty: not run)"},
      {"script", "", "a play script's file (labs/gen3_play_script.hpp); empty: one player walks"},
      {"seconds", "0", "wall seconds to play; 0: two past the script's last line"},
      {"name", "geInterop", "our players' name, each one's number after it"},
      {"line", "",
       "a line made worse on purpose: a preset, or loss=0.1,late=80,swap=0.05,twice=0.05"},
      {"seed", "1", "the bad line's draws"},
      {"pack", "", "the game's first pack, for the steps our players foresee"},
      {"files", "", "its later packs, comma separated"},
      {"to", "", "the file the transcript is written to"}};
  all.insert(all.end(), own.begin(), own.end());
  return all;
}

namespace interop_detail {

// What the lab was asked, read. False with why in `error`.
inline bool read_flags(ge::lab::Lab& lab, uint16_t port, PlayOptions& options,
                       std::vector<PlayLine>& script, std::string& error) {
  std::string server = lab.arg("server");
  if (server.find(':') == server.npos) server += ":" + std::to_string(port);
  if (!ge::net::parse_address(server, options.server)) {
    error = "'" + server + "' is not host:port; next: --server=127.0.0.1:" + std::to_string(port);
    return false;
  }
  std::string text(kInteropScript);
  if (const std::string& file = lab.arg("script"); !file.empty()) {
    std::ifstream in(file, std::ios::binary);
    if (!in) {
      error = "no script at " + file + "; next: --script=<a file of `<seconds> <player> <word>`>";
      return false;
    }
    text.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
  }
  if (!read_play_script(text, script, error) ||
      !bad_line_words(lab.arg("line"), options.line, error))
    return false;
  options.worse = !lab.arg("line").empty();
  options.name = lab.arg("name");
  options.seed = uint32_t(lab.arg_num("seed"));
  options.open = [](int, ge::net::Transport& t) {
    std::string why;
    return ge::net::open_udp_transport(t, ge::net::ipv4(0, 0, 0, 0, 0), &why);
  };
  return true;
}

inline void draw_paths(ge::lab::Lab& lab, const std::vector<const PlayTotals*>& players) {
  ge::lab::LineChart path;
  path.frame = {"WHERE THE SERVER MOVED OUR PLAYERS", "each snapshot's place, from above",
                "x (units)", "y (units)"};
  path.spikes = false;
  size_t places = 0;
  for (size_t i = 0; i < players.size(); i++) {
    path.traces.push_back(
        {"player " + std::to_string(i + 1), players[i]->path_x, players[i]->path_y});
    places = std::max(places, players[i]->path_x.size());
  }
  if (places < 2) return;
  lab.shot({"path",
            path.frame.title,
            "Our clients send the moves the script asks for; the server runs them and tells us "
            "where each player is.",
            "the way the script walks; a jump is a respawn or a teleporter",
            {{"server", lab.arg("server")}}},
           ge::lab::to_picture(ge::lab::line_chart(path).plot));
}

}  // namespace interop_detail

// The script played on `--server`, `port` when none is said. False when the lab failed.
template <class G>
bool play_on_server(ge::lab::Lab& lab, const std::string& tag, uint16_t port,
                    typename G::Maps maps) {
  namespace gl = ge::lab;
  using ge::core::num::to_fixed;
  PlayOptions options;
  std::vector<PlayLine> script;
  std::string error;
  if (!interop_detail::read_flags(lab, port, options, script, error)) {
    lab.fail(tag + ": " + error, "next: `labs " + tag + " --help` names the flags. Skill: net.");
    return false;
  }
  double seconds = lab.arg_num("seconds");
  if (seconds <= 0) seconds = script.back().at_s + 2;
  ScriptRun<G> run;
  run.maps = std::move(maps);
  play_begin(run, std::move(options), std::move(script));
  const auto start = std::chrono::steady_clock::now();
  for (double now = 0; now < seconds;) {
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
    now = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    play_step(run, now);
  }
  play_end(run);

  const std::string told = transcript(run.facts);
  if (const std::string to = lab.arg("to"); !to.empty())
    std::ofstream(to, std::ios::binary) << told;
  gl::LabTable facts{"what each player was told", {"at s", "player", "fact"}, {}};
  for (const PlayFact& f : run.facts)
    facts.rows.push_back({to_fixed(f.at_s, 3), std::to_string(f.player), f.text});
  lab.table(facts);

  std::vector<const PlayTotals*> players;
  PlayTotals all;
  int in = 0;
  for (const ScriptPlayer<G>& p : run.players) {
    const PlayTotals& t = p.totals;
    players.push_back(&t);
    in += t.path_x.empty() ? 0 : 1;
    all.snapshots += t.snapshots;
    all.thrown += t.thrown;
    all.told += t.told;
    all.walked += t.walked;
    all.answers += t.answers;
    all.misses += t.misses;
  }
  interop_detail::draw_paths(lab, players);
  lab.metric("interop.run", 1, "bool");
  lab.metric("interop.players_in", in, "players");
  lab.metric("interop.snapshots", double(all.snapshots), "snapshots");
  lab.metric("interop.snapshots_thrown", double(all.thrown), "snapshots");
  lab.metric("interop.told", double(all.told), "lines");
  lab.metric("interop.walked", all.walked, "units");
  lab.metric("interop.foreseen_answers", double(all.answers), "steps");
  lab.metric("interop.foreseen_wrong", double(all.misses), "steps");
  if (in == 0) {
    lab.fail(
        tag + ": none of our players reached the game on " + lab.arg("server"),
        "next: is the server up (`getstatus` answers)? then the table's `refused` or `dropped` "
        "line, and kits/gen3/client_end.hpp at the stage it stopped. Skill: net.");
    return false;
  }
  if (lab.arg("script").empty() && (all.walked < 50 || all.told == 0)) {
    lab.fail(tag + ": in the game, but the server did not act on what we sent (walked " +
                 to_fixed(all.walked, 0) + " units, " + std::to_string(all.told) +
                 " lines came back)",
             "next: the moves' key (ge::gen3::move_key) and the acknowledged command it reads; "
             "tests/gen3_client_message_test.cpp. Skill: net.");
    return false;
  }
  return true;
}

}  // namespace shooters_edge::labs
