// LAB `se-q3-interop`: do our Quake III Arena ends hold against another program of the protocol,
// on real UDP sockets? Two directions, each its own flag:
//
//   --server=<host:port>   OUR CLIENTS PLAY A SCRIPT ON A LIVE SERVER (labs/gen3_interop.hpp says
//                          what is told and its flags): the game's words are Q3PlayGame
//                          (q3_play_game.hpp). Without `--script` one player joins, walks a
//                          small circle and says a line every two seconds. The same script on
//                          the original's server and on ours, each kept with `--to=<file>`, shows
//                          where the two tell a player different things.
//   --listen=<port>        OUR SERVER END TAKES A LIVE CLIENT and shows it `--level=<recording>`:
//                          the recording's level is the game state, and its snapshots go out on
//                          the recording's own clock as what the client's player sees, with the
//                          "following" flag set so the client shows them as they are and predicts
//                          nothing. Reported: each client's way in, its moves and commands, the
//                          snapshots sent whole and as deltas, the numbered prints it acknowledged.
//
// Without either (the smoke run) the lab reports "not run" with the commands a session runs, so
// it stays deterministic in CI and the gap stays visible.
//
// THE RATE. Our server end paces every client by its `rate`; a client whose own is low (the
// classic default is 3000 bytes a second) gets a few snapshots a second. Start the client with
// a rate of 25000 for this lab.
//
// ge:summary Lab: our Quake III Arena clients playing a script on a live server, and a live
// ge:summary client against our server end, over UDP (else: not run)
// ge:keywords lab se-q3-interop q3 interop protocol-68 existing-server existing-client udp
// ge:keywords live-server play-script script-player recording served follow server-end not-run
// ge:skill net labs
// ge:test tests/shooters_edge_q3_script_player_test.cpp tests/shooters_edge_q3_net_test.cpp
#include <algorithm>
#include <chrono>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#include "core/num_text.hpp"
#include "gen3/oob.hpp"
#include "lab/lab.hpp"
#include "net/address.hpp"
#include "net/transport.hpp"
#include "shooters_edge/games/q3/client/q3_demo_dm68.hpp"
#include "shooters_edge/games/q3/labs/q3_lab_maps.hpp"
#include "shooters_edge/games/q3/labs/q3_play_game.hpp"
#include "shooters_edge/games/q3/net/q3_net_client.hpp"
#include "shooters_edge/games/q3/net/q3_net_server.hpp"
#include "shooters_edge/labs/gen3_interop.hpp"

namespace {

namespace gl = ge::lab;
namespace gn = ge::net;
namespace sn = shooters_edge::net;
namespace sc = shooters_edge::client;
using ge::core::num::to_fixed;

constexpr int32_t kFollowing = 4096;  // the move flag of a player shown through another's eyes
constexpr size_t kLinesKept = 24;

int64_t micros_since(std::chrono::steady_clock::time_point start) {
  return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() -
                                                               start)
      .count();
}

// A line as a table shows it: no line ends, no colour codes' carets left alone at the end.
std::string shown(std::string text) {
  for (char& c : text)
    if (c == '\n' || c == '\r') c = ' ';
  if (text.size() > 100) text = text.substr(0, 97) + "...";
  return text;
}

void not_run(gl::Lab& lab) {
  gl::LabTable steps{
      "what the lab runs (not run: no --server or --listen given)", {"step", "command"}, {}};
  steps.rows.push_back({"1. a server of the protocol beside the checkout",
                        "<server> +set dedicated 1 +set sv_pure 0 +set net_port 27961 +map <map> "
                        "(built outside the tree)"});
  steps.rows.push_back({"2. our clients play a script on it and keep what they were told",
                        "make lab LAB=se-q3-interop ARGS=\"--server=127.0.0.1:27961 "
                        "--script=<file> --to=/tmp/theirs.txt\""});
  steps.rows.push_back({"3. the same on our own server, and the two set side by side",
                        "sesv +set fs_basegame q3 --port=27963 --map=<map>; "
                        "--server=127.0.0.1:27963 --to=/tmp/ours.txt; diff"});
  steps.rows.push_back({"4. our server end shows a client a recording (the word `record` made it)",
                        "make lab LAB=se-q3-interop ARGS=\"--listen=27962 "
                        "--level=/tmp/ours.dm_68\"; <client> +set rate 25000 +connect "
                        "127.0.0.1:27962 (a virtual display: Xvfb)"});
  lab.table(steps);
  lab.metric("interop.run", 0, "bool");
  lab.note(
      "se-q3-interop: not run. Give --server=<host:port> of a live server, or "
      "--listen=<port> and --level=<recording> for a live client.");
}

double seconds_waited(gl::Lab& lab) {
  const double said = lab.arg_num("seconds");
  return said > 0 ? said : 12;
}

// OUR SERVER END SHOWING A LIVE CLIENT A RECORDING.
void serve(gl::Lab& lab, int port) {
  std::vector<uint8_t> file;
  const std::string level = lab.arg("level");
  if (level.empty() || !shooters_edge::labs::read_whole(level, file) || !sc::is_q3_demo(file)) {
    lab.note("se-q3-interop: --listen needs --level=<a recording of the protocol> (got '" + level +
             "'); next: make one with --server=... and a script with `record <file>`");
    lab.metric("interop.run", 0, "bool");
    return;
  }
  sc::Q3DemoReader demo;
  demo.file = file;
  std::string error;
  const auto next_snapshot = [&demo, &error](std::vector<std::string>& commands) {
    for (;;) {
      if (sc::q3_demo_next(demo, error) != sc::Q3DemoRead::message) return false;
      for (int32_t i = demo.news.first_command; i <= demo.news.last_command; i++)
        commands.push_back(demo.stream.command(i));
      if (demo.news.snapshot_valid && !(demo.stream.newest.flags & ge::gen3::kSnapNotActive))
        return true;
    }
  };
  std::vector<std::string> early;
  if (!next_snapshot(early)) {
    lab.note("se-q3-interop: '" + level + "' holds no snapshot of a player in the game" +
             (error.empty() ? "" : " (" + error + ")"));
    lab.metric("interop.run", 0, "bool");
    return;
  }
  gn::Transport t;
  if (!gn::open_udp_transport(t, gn::ipv4(0, 0, 0, 0, uint16_t(port)), &error)) {
    lab.note("se-q3-interop: the UDP socket did not open on port " + std::to_string(port) + ": " +
             error + "; next: pick a free port with --listen=<port>");
    lab.metric("interop.run", 0, "bool");
    return;
  }
  const auto start = std::chrono::steady_clock::now();
  sn::Q3ServerConfig cfg;
  cfg.seed = uint32_t(std::chrono::steady_clock::now().time_since_epoch().count());
  sn::Q3ServerEnd server;
  sn::q3_server_start(server, cfg, [&t, start](const gn::Address& to, std::span<const uint8_t> d) {
    gn::transport_send(t, to, d.data(), d.size(), micros_since(start));
  });
  const int32_t server_id = 4242;
  server.game = demo.stream.game;
  std::string& system = server.game.strings[sn::kQ3CsSystemInfo];
  ge::gen3::packet_info_set(system, "sv_serverid", std::to_string(server_id));
  ge::gen3::packet_info_set(system, "sv_pure", "0");
  sn::q3_server_level(server, server_id);
  const std::string map =
      ge::gen3::packet_info_value(server.game.strings[sn::kQ3CsServerInfo], "mapname");

  // What goes out: the recording's newest snapshot at the playback's clock.
  sn::Q3PlayerState player = demo.stream.newest.player;
  std::vector<sn::Q3EntityState> entities;
  uint8_t areas[ge::gen3::kAreaBytes] = {};
  uint8_t area_bytes = 0;
  int32_t held_time = 0;
  const auto hold = [&] {
    const sn::Q3Snapshot& s = demo.stream.newest;
    player = s.player;
    player.move_flags |= kFollowing;
    entities.clear();
    for (int i = 0; i < s.entity_count; i++) entities.push_back(demo.stream.entity(s, i));
    area_bytes = s.area_bytes;
    std::copy(s.areas, s.areas + ge::gen3::kAreaBytes, areas);
    held_time = s.server_time;
  };
  hold();
  const int32_t first_time = held_time;

  struct Seen {
    std::string name;
    double connected_s = -1, began_s = -1, dropped_s = -1;
    std::string why;
    uint64_t moves = 0;
    std::vector<std::string> commands;
  };
  std::vector<Seen> seen(size_t(cfg.max_clients));
  const double seconds = seconds_waited(lab);
  int64_t now_us = 0, play_from_us = -1;
  int32_t print_at_ms = 0, prints = 0, recorded_commands = 0, snapshots_played = 1;
  bool ended = false, anyone = false, over = false;
  int64_t empty_since_us = -1;
  uint8_t buffer[ge::gen3::kMaxPacket + 64];
  while (now_us < int64_t(seconds * 1e6) && !over) {
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
    now_us = micros_since(start);
    const int32_t now_ms = int32_t(now_us / 1000);
    const double now_s = double(now_us) / 1e6;
    gn::Address from;
    for (int n; (n = gn::transport_receive(t, buffer, sizeof buffer, from, now_us)) >= 0;)
      sn::q3_server_receive(server, from, {buffer, size_t(n)}, now_ms);
    sn::q3_server_frame(server, now_ms);
    for (const sn::Q3ServerEvent& e : server.events) {
      Seen& who = seen[size_t(e.slot)];
      switch (e.kind) {
        case sn::Q3ServerEvent::Kind::connected:
          who = Seen{};
          who.name = ge::gen3::packet_info_value(e.text, "name");
          who.connected_s = now_s;
          anyone = true;
          break;
        case sn::Q3ServerEvent::Kind::tail:
          break;
        case sn::Q3ServerEvent::Kind::began:
          who.began_s = now_s;
          if (play_from_us < 0) play_from_us = now_us;
          sn::q3_server_command(server, e.slot, "print \"ge: you are in, watching " + map + "\n\"");
          break;
        case sn::Q3ServerEvent::Kind::move:
          who.moves++;
          break;
        case sn::Q3ServerEvent::Kind::command:
          if (who.commands.size() < kLinesKept) who.commands.push_back(shown(e.text));
          break;
        case sn::Q3ServerEvent::Kind::dropped:
          who.dropped_s = now_s;
          who.why = e.text;
          break;
        case sn::Q3ServerEvent::Kind::info_changed:
          who.name = ge::gen3::packet_info_value(e.text, "name");
          break;
      }
    }
    server.events.clear();

    // The playback runs on the recording's clock from the first client's entry.
    int32_t time = first_time;
    if (play_from_us >= 0) {
      time = first_time + int32_t((now_us - play_from_us) / 1000);
      std::vector<std::string> commands;
      while (!ended && demo.stream.newest.server_time < time) {
        if (!next_snapshot(commands)) {
          ended = true;
          break;
        }
        snapshots_played++;
        hold();
      }
      for (const std::string& text : commands) {
        // What the recording's server said to its client is said to ours: a config string's
        // change is kept for the game state too; its own goodbye is not ours to say.
        std::vector<std::string> words;
        ge::gen3::line_words(text, words);
        if (words.empty() || words[0] == "disconnect") continue;
        recorded_commands++;
        if (words[0] == "cs" && words.size() >= 3 && ge::gen3::packet_number(words[1]) > 1) {
          std::string value = words[2];
          for (size_t i = 3; i < words.size(); i++) value += " " + words[i];
          sn::q3_server_set_string(server, ge::gen3::packet_number(words[1]), value);
        } else {
          sn::q3_server_command(server, -1, text);
        }
      }
      if (now_ms - print_at_ms >= 2000) {
        print_at_ms = now_ms;
        sn::q3_server_command(server, -1,
                              "print \"ge: interop print " + std::to_string(++prints) + "\n\"");
      }
    }
    bool in = false;
    for (int slot = 0; slot < cfg.max_clients; slot++) {
      const sn::Q3SlotState state = server.slots[size_t(slot)].state;
      in = in || state >= sn::Q3SlotState::connected;
      if (state != sn::Q3SlotState::active || !sn::q3_server_snapshot_due(server, slot, now_ms))
        continue;
      sn::Q3SnapshotOut out;
      out.server_time = std::max(time, held_time);
      out.areas = {areas, area_bytes};
      out.player = &player;
      out.entities = entities;
      sn::q3_server_snapshot(server, slot, out, now_ms);
    }
    // Everyone came and went: a second more for the zombies' last words, and the lab is done.
    if (anyone && !in) {
      if (empty_since_us < 0) empty_since_us = now_us;
      over = now_us - empty_since_us > 1000000;
    } else {
      empty_since_us = -1;
    }
  }
  // Whoever is still in is told why it ends, and its channel is given a moment to say so.
  for (int slot = 0; slot < cfg.max_clients; slot++)
    if (server.slots[size_t(slot)].state >= sn::Q3SlotState::connected) {
      seen[size_t(slot)].why = "still in when the lab's time ran out";
      sn::q3_server_drop(server, slot, "the lab is over");
    }
  server.events.clear();
  for (int i = 0; i < 20; i++) {
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    sn::q3_server_frame(server, int32_t(micros_since(start) / 1000));
  }

  gl::LabTable facts{"what was served", {"what", "value"}, {}};
  facts.rows.push_back({"the recording", level});
  facts.rows.push_back({"level", map + " as id " + std::to_string(server_id)});
  facts.rows.push_back(
      {"the recording's snapshots played / its commands passed on",
       std::to_string(snapshots_played) + " / " + std::to_string(recorded_commands)});
  facts.rows.push_back({"the recording ran out", ended ? "yes" : "no"});
  facts.rows.push_back(
      {"challenges / connects / refused / strangers / damaged",
       std::to_string(server.challenges_sent) + " / " + std::to_string(server.connects) + " / " +
           std::to_string(server.refused) + " / " + std::to_string(server.strangers) + " / " +
           std::to_string(server.damaged)});
  lab.table(facts);
  gl::LabTable clients{
      "each client",
      {"slot", "name", "connected s", "in the game s", "left s", "why", "moves", "snapshots whole",
       "delta", "game states", "our commands acknowledged", "sent", "bytes in", "bytes out"},
      {}};
  gl::LabTable said{"what clients sent the game", {"slot", "command"}, {}};
  int came = 0, began = 0;
  uint64_t moves = 0, deltas = 0;
  bool all_acknowledged = true;
  for (int slot = 0; slot < cfg.max_clients; slot++) {
    const Seen& who = seen[size_t(slot)];
    if (who.connected_s < 0) continue;
    const sn::Q3ServerSlot& s = server.slots[size_t(slot)];
    came++;
    began += who.began_s >= 0 ? 1 : 0;
    moves += who.moves;
    deltas += s.snapshots_delta;
    // The last print may still be on its way when a client leaves: one behind is whole.
    all_acknowledged = all_acknowledged && s.command_acknowledged + 2 >= s.command_sequence;
    clients.rows.push_back({std::to_string(slot), who.name, to_fixed(who.connected_s, 2),
                            who.began_s < 0 ? "-" : to_fixed(who.began_s, 2),
                            who.dropped_s < 0 ? "-" : to_fixed(who.dropped_s, 2),
                            who.why.empty() ? "-" : shown(who.why), std::to_string(who.moves),
                            std::to_string(s.snapshots_whole), std::to_string(s.snapshots_delta),
                            std::to_string(s.game_states), std::to_string(s.command_acknowledged),
                            std::to_string(s.command_sequence), std::to_string(s.bytes_in),
                            std::to_string(s.bytes_out)});
    for (const std::string& line : who.commands) said.rows.push_back({std::to_string(slot), line});
  }
  lab.table(clients);
  lab.table(said);
  lab.metric("interop.run", came > 0 ? 1 : 0, "bool");
  lab.metric("interop.clients", came, "clients");
  lab.metric("interop.clients_in_game", began, "clients");
  lab.metric("interop.moves", double(moves), "moves");
  lab.metric("interop.deltas", double(deltas), "snapshots");
  if (came == 0) {
    lab.note("se-q3-interop: nobody connected to port " + std::to_string(port) + " in " +
             to_fixed(seconds, 0) +
             " s; next: <client> +set rate 25000 +connect 127.0.0.1:" + std::to_string(port));
    return;
  }
  if (began < came || moves == 0 || deltas == 0 || !all_acknowledged)
    lab.fail(
        "se-q3-interop: a client came to our server end and the session did not hold (" +
            std::to_string(began) + " of " + std::to_string(came) + " in the game, " +
            std::to_string(moves) + " moves, " + std::to_string(deltas) +
            " delta snapshots, commands " +
            (all_acknowledged ? "acknowledged" : "left unacknowledged") + ")",
        "next: the client's own console says where it stopped; then games/q3/net/q3_net_server.cpp "
        "at that state; skill: net");
}

// OUR CLIENTS ON A LIVE SERVER.
void play(gl::Lab& lab) {
  shooters_edge::labs::Q3PlayMaps maps;
  if (!lab.arg("pack").empty()) {
    maps.files = shooters_edge::labs::packs_reader(lab.arg("pack"), lab.arg("files"));
    std::string nothing;
    maps.files("", nothing);  // the packs are read now, not while the script's clock runs
  }
  shooters_edge::labs::play_on_server<shooters_edge::labs::Q3PlayGame>(lab, "se-q3-interop", 27960,
                                                                       std::move(maps));
}

void run(gl::Lab& lab) {
  const int port = int(lab.arg_num("listen"));
  if (!lab.arg("server").empty())
    play(lab);
  else if (port > 0)
    serve(lab, port);
  else
    not_run(lab);
}

const gl::LabSpec kSpec{
    "se-q3-interop",
    gl::LabKind::drive,
    "game:shooters_edge",
    "games/shooters_edge/games/q3/net (Quake III Arena's client end and server end) against "
    "another "
    "program of the protocol on real UDP sockets",
    "net",
    "Do our clients reach the game on a live server and play a script there, and does a "
    "live client reach the game on our server end and follow a recording served to it? "
    "(--server=<host:port>, or --listen=<port> --level=<recording>; without either: not run.)",
    shooters_edge::labs::interop_flags(
        {{"listen", "0", "our server end's UDP port for a live client (0: not this direction)"},
         {"level", "", "with --listen: the recording whose level and snapshots are served"}}),
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
