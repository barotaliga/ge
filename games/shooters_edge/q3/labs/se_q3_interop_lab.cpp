// LAB `se-q3-interop`: do our Quake III Arena ends hold against another program of the protocol,
// on real UDP sockets? Two directions, each its own flag:
//
//   --server=<host:port>   OUR CLIENT END JOINS A LIVE SERVER and plays `--seconds` of wall time:
//                          it walks a small circle and says a numbered line every two seconds.
//                          Reported: each stage and when, the level it was sent, every snapshot
//                          (whole, delta, thrown away), the path the server moved it along, its
//                          lines coming back as chat, the commands printed to it. `--record=<file>`
//                          keeps every server message as a recording any program of the protocol
//                          plays.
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
// ge:summary Lab: our Quake III Arena client end against a live server, and a live client
// ge:summary against our server end, over UDP (else: not run)
// ge:keywords lab se-q3-interop q3 interop protocol-68 existing-server existing-client udp
// ge:keywords live-server recording served follow client-end server-end not-run
// ge:skill net labs
// ge:test tests/shooters_edge_q3_net_test.cpp
#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#include "core/num_text.hpp"
#include "gen3/oob.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "net/address.hpp"
#include "net/transport.hpp"
#include "shooters_edge/q3/client/q3_demo_dm68.hpp"
#include "shooters_edge/q3/net/q3_net_client.hpp"
#include "shooters_edge/q3/net/q3_net_server.hpp"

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

bool read_whole(const std::string& path, std::vector<uint8_t>& out) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return false;
  out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
  return true;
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
  steps.rows.push_back({"2. our client end joins it, plays and records",
                        "make lab LAB=se-q3-interop ARGS=\"--server=127.0.0.1:27961 "
                        "--record=/tmp/ours.dm_68\""});
  steps.rows.push_back({"3. our server end shows a client that recording",
                        "make lab LAB=se-q3-interop ARGS=\"--listen=27962 "
                        "--level=/tmp/ours.dm_68\"; <client> +set rate 25000 +connect "
                        "127.0.0.1:27962 (a virtual display: Xvfb)"});
  lab.table(steps);
  lab.metric("interop.run", 0, "bool");
  lab.note(
      "se-q3-interop: not run. Give --server=<host:port> of a live server, or "
      "--listen=<port> and --level=<recording> for a live client.");
}

// OUR CLIENT END AGAINST A LIVE SERVER.
void join(gl::Lab& lab, const std::string& server) {
  gn::Address to;
  std::string text = server;
  if (text.find(':') == std::string::npos) text += ":27960";
  if (!gn::parse_address(text, to)) {
    lab.note("se-q3-interop: '" + server + "' is not host:port; next: --server=127.0.0.1:27961");
    lab.metric("interop.run", 0, "bool");
    return;
  }
  gn::Transport t;
  std::string error;
  if (!gn::open_udp_transport(t, gn::ipv4(0, 0, 0, 0, 0), &error)) {
    lab.note("se-q3-interop: the UDP socket did not open: " + error);
    lab.metric("interop.run", 0, "bool");
    return;
  }
  const auto start = std::chrono::steady_clock::now();
  const std::string name = lab.arg("name");
  sn::Q3ClientConfig cfg;
  cfg.qport = uint16_t(std::chrono::steady_clock::now().time_since_epoch().count() & 0xffff);
  cfg.info = "\\name\\" + name +
             "\\rate\\25000\\snaps\\20\\model\\sarge\\headmodel\\sarge\\handicap\\100"
             "\\color1\\4\\color2\\5\\sex\\male\\cl_anonymous\\0\\cg_predictItems\\1\\teamtask\\0";
  sn::Q3ClientEnd c;
  sn::q3_client_start(c, cfg, [&t, start](const gn::Address& dest, std::span<const uint8_t> d) {
    gn::transport_send(t, dest, d.data(), d.size(), micros_since(start));
  });
  // The recording is the client end's own: from the join, or from `--record-at` seconds in
  // (a game state of the end's writing, then the first whole snapshot it asks for).
  const std::string record_to = lab.arg("record");
  const double record_at = lab.arg_num("record-at");
  bool record_started = false;
  if (!record_to.empty() && record_at <= 0) {
    sn::q3_client_record(c);
    record_started = true;
  }
  sn::q3_client_connect(c, to, 0);

  const double seconds = lab.arg_num("seconds");
  gl::LabTable stages{"stages reached (wall time)", {"stage", "at s"}, {}};
  sn::Q3ClientStage said = c.stage;
  stages.rows.push_back({sn::q3_client_stage_name(said), "0.000"});
  std::vector<std::string> printed, refusals;
  std::string dropped;
  std::vector<double> path_x, path_y, whole_s, whole_bytes, delta_s, delta_bytes;
  int says_sent = 0, says_back = 0;
  int32_t snapshot_at_ms = 0, move_at_ms = 0, say_at_ms = 0;
  int32_t first_time = 0, last_time = 0, lag_ms_most = 0;
  double travelled = 0;
  float last_origin[3] = {};
  bool have_origin = false;
  uint64_t bytes_before = 0;
  // A pack asked of the server once in the game (`--fetch`), as a window lacking it would.
  const std::string fetch = lab.arg("fetch");
  bool fetch_asked = false;
  double fetch_asked_at = 0, fetched_at = -1;
  std::vector<uint8_t> fetched_bytes;
  std::string unfetched;
  uint8_t buffer[ge::gen3::kMaxPacket + 64];
  int64_t now_us = 0;
  while (now_us < int64_t(seconds * 1e6) && dropped.empty()) {
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
    now_us = micros_since(start);
    const int32_t now_ms = int32_t(now_us / 1000);
    gn::Address from;
    for (int n; (n = gn::transport_receive(t, buffer, sizeof buffer, from, now_us)) >= 0;) {
      bytes_before = c.bytes_in;
      sn::q3_client_receive(c, from, {buffer, size_t(n)}, now_ms);
      for (const sn::Q3ClientEvent& e : c.events) {
        switch (e.kind) {
          case sn::Q3ClientEvent::Kind::refused:
            refusals.push_back(shown(e.text));
            break;
          case sn::Q3ClientEvent::Kind::fetched:
            fetched_at = double(now_us) / 1e6;
            fetched_bytes = c.fetch.bytes;
            break;
          case sn::Q3ClientEvent::Kind::unfetched:
          case sn::Q3ClientEvent::Kind::printed:
            unfetched = shown(e.text);
            break;
          case sn::Q3ClientEvent::Kind::dropped:
            dropped = e.text;
            break;
          case sn::Q3ClientEvent::Kind::command:
            if (e.text.find(name) != std::string::npos &&
                e.text.find("interop line") != std::string::npos)
              says_back++;
            if (printed.size() < kLinesKept) printed.push_back(shown(e.text));
            break;
          case sn::Q3ClientEvent::Kind::snapshot: {
            const sn::Q3Snapshot& s = c.stream.newest;
            snapshot_at_ms = now_ms;
            if (first_time == 0) first_time = s.server_time;
            last_time = s.server_time;
            const double at = double(now_us) / 1e6;
            const double size = double(c.bytes_in - bytes_before);
            (s.delta_message >= 0 ? delta_s : whole_s).push_back(at);
            (s.delta_message >= 0 ? delta_bytes : whole_bytes).push_back(size);
            if (s.flags & ge::gen3::kSnapNotActive) break;
            lag_ms_most = std::max(lag_ms_most, s.server_time - s.player.command_time);
            if (have_origin) {
              const double dx = double(s.player.origin[0]) - double(last_origin[0]);
              const double dy = double(s.player.origin[1]) - double(last_origin[1]);
              // A respawn's jump across the level is not walking.
              if (dx * dx + dy * dy < 100.0 * 100.0) travelled += std::sqrt(dx * dx + dy * dy);
            }
            have_origin = true;
            std::copy(s.player.origin, s.player.origin + 3, last_origin);
            path_x.push_back(double(s.player.origin[0]));
            path_y.push_back(double(s.player.origin[1]));
            break;
          }
          case sn::Q3ClientEvent::Kind::game_state:
            break;
        }
      }
      c.events.clear();
    }
    sn::q3_client_frame(c, now_ms);
    if (!record_to.empty() && !record_started && now_us >= int64_t(record_at * 1e6) &&
        c.stage == sn::Q3ClientStage::active) {
      sn::q3_client_record(c);
      record_started = true;
    }
    if (c.stage >= sn::Q3ClientStage::primed && now_ms - move_at_ms >= 13) {
      move_at_ms = now_ms;
      // A small circle (a level's ledges are narrow): half speed ahead, a turn a second, on the
      // server's clock as we know it.
      sn::Q3Command move = {};
      move.server_time = c.stream.newest.server_time + (now_ms - snapshot_at_ms);
      move.angles[1] = int32_t((int64_t(now_ms) * 65536 / 1000) & 0xffff);
      move.forward_move = 64;
      move.weapon = 2;
      sn::q3_client_move(c, move, now_ms);
    }
    if (c.stage == sn::Q3ClientStage::active && now_ms - say_at_ms >= 2000) {
      say_at_ms = now_ms;
      sn::q3_client_command(c, "say interop line " + std::to_string(++says_sent));
    }
    if (!fetch.empty() && !fetch_asked && c.stage == sn::Q3ClientStage::active &&
        now_us >= 3'000'000) {
      fetch_asked = true;
      fetch_asked_at = double(now_us) / 1e6;
      sn::q3_client_fetch(c, fetch);
    }
    if (c.stage != said) {
      said = c.stage;
      stages.rows.push_back({sn::q3_client_stage_name(said), to_fixed(double(now_us) / 1e6, 3)});
    }
  }
  const sn::Q3ClientStage ended = c.stage;
  if (dropped.empty()) sn::q3_client_disconnect(c, int32_t(now_us / 1000));
  lab.table(stages);

  const sn::Q3GameState& g = c.stream.game;
  int strings = 0, baselines = 0;
  for (const std::string& s : g.strings) strings += s.empty() ? 0 : 1;
  for (const sn::Q3EntityState& b : g.baselines) baselines += b.number != 0 ? 1 : 0;
  gl::LabTable facts{"the session", {"what", "value"}, {}};
  facts.rows.push_back({"server", text});
  facts.rows.push_back({"refused", refusals.empty() ? "-" : refusals.front()});
  facts.rows.push_back({"dropped", dropped.empty() ? "-" : dropped});
  if (!fetch.empty()) {
    std::string got = "not answered";
    if (!unfetched.empty()) got = "refused: " + unfetched;
    if (fetched_at >= 0)
      got = std::to_string(fetched_bytes.size()) + " bytes in " +
            to_fixed(fetched_at - fetch_asked_at, 2) + " s";
    facts.rows.push_back({"pack asked of the server: " + fetch, got});
    lab.metric("interop.fetched_bytes", double(fetched_bytes.size()), "bytes");
    if (const std::string to_file = lab.arg("fetch-to"); !to_file.empty() && fetched_at >= 0) {
      std::ofstream out(to_file, std::ios::binary);
      out.write(reinterpret_cast<const char*>(fetched_bytes.data()),
                std::streamsize(fetched_bytes.size()));
    }
  }
  facts.rows.push_back(
      {"level", ge::gen3::packet_info_value(g.strings[sn::kQ3CsServerInfo], "mapname") + ", id " +
                    std::to_string(c.server_id) + ", our number " + std::to_string(g.client)});
  facts.rows.push_back({"config strings / baselines / game states",
                        std::to_string(strings) + " / " + std::to_string(baselines) + " / " +
                            std::to_string(c.game_states)});
  facts.rows.push_back(
      {"snapshots whole / delta / thrown away", std::to_string(c.snapshots - c.snapshots_delta) +
                                                    " / " + std::to_string(c.snapshots_delta) +
                                                    " / " + std::to_string(c.snapshots_thrown)});
  facts.rows.push_back({"server messages lost (as the channel counts) / read",
                        std::to_string(c.channel.dropped) + " / " + std::to_string(c.messages_in)});
  facts.rows.push_back({"the server's clock over the session (s)",
                        to_fixed(double(last_time - first_time) / 1000.0, 2)});
  facts.rows.push_back({"moves sent (repeats counted) / messages out",
                        std::to_string(c.moves_out) + " / " + std::to_string(c.messages_out)});
  facts.rows.push_back(
      {"walked, as the server's snapshots tell it (units)", to_fixed(travelled, 0)});
  facts.rows.push_back(
      {"the server's clock ahead of our last move run, at most (ms)", std::to_string(lag_ms_most)});
  facts.rows.push_back({"our lines said / come back as chat",
                        std::to_string(says_sent) + " / " + std::to_string(says_back)});
  facts.rows.push_back(
      {"our commands acknowledged / sent",
       std::to_string(c.stream.command_acknowledged) + " / " + std::to_string(c.command_sequence)});
  facts.rows.push_back(
      {"bytes in / out", std::to_string(c.bytes_in) + " / " + std::to_string(c.bytes_out)});
  facts.rows.push_back({"server info", shown(g.strings[sn::kQ3CsServerInfo])});
  lab.table(facts);
  gl::LabTable lines{"server commands (the first kept)", {"command"}, {}};
  for (const std::string& p : printed) lines.rows.push_back({p});
  lab.table(lines);

  if (!record_to.empty()) {
    sn::q3_client_record_stop(c);
    const std::vector<uint8_t>& recording = c.recording.bytes;
    std::ofstream out(record_to, std::ios::binary);
    out.write(reinterpret_cast<const char*>(recording.data()),
              static_cast<std::streamsize>(recording.size()));
    sc::Q3DemoFacts read;
    std::string why;
    const bool ok = sc::q3_demo_facts(recording, read, why);
    lab.note(
        "se-q3-interop: the session recorded at " + record_to + " (" +
        std::to_string(recording.size()) + " bytes, " +
        (ok ? std::to_string(read.snapshots) + " snapshots on " + read.map : "unreadable: " + why) +
        "); any program of the protocol plays it from its demos folder");
    lab.metric("interop.recorded_snapshots", ok ? double(read.snapshots) : 0, "snapshots");
  }

  if (path_x.size() >= 2) {
    gl::LineChart path;
    path.frame = {
        "WHERE THE SERVER MOVED OUR PLAYER",
        "the origin in each snapshot, from above; " + std::to_string(path_x.size()) + " snapshots",
        "x (units)", "y (units)"};
    path.spikes = false;
    path.traces = {{"the player's origin", path_x, path_y}};
    lab.shot({"path",
              path.frame.title,
              "Our client end sends moves (half speed ahead, a turn a second); the server "
              "runs them and tells us where the player is. Circles mean the moves arrived, in "
              "order, under the right key.",
              "loops of one size; a jump is a respawn",
              {{"server", text}, {"seconds", lab.arg("seconds")}}},
             gl::to_picture(gl::line_chart(path).plot));
    gl::LineChart sizes;
    sizes.frame = {"A SNAPSHOT'S DATAGRAM", "bytes on the wire, by wall time", "time (s)", "bytes"};
    sizes.points = true;
    sizes.spikes = false;
    sizes.traces = {{"whole", whole_s, whole_bytes}, {"a delta", delta_s, delta_bytes}};
    lab.shot({"bytes",
              sizes.frame.title,
              "Every server message our end read. The first is whole; after it the server sends "
              "only what changed since the one we acknowledged.",
              "one whole snapshot at the start, deltas after; a whole one later is a lost message",
              {{"server", text}}},
             gl::to_picture(gl::line_chart(sizes).plot));
  }

  lab.metric("interop.run", 1, "bool");
  lab.metric("interop.active", ended == sn::Q3ClientStage::active ? 1 : 0, "bool");
  lab.metric("interop.snapshots", double(c.snapshots), "snapshots");
  lab.metric("interop.snapshots_thrown", double(c.snapshots_thrown), "snapshots");
  lab.metric("interop.walked", travelled, "units");
  lab.metric("interop.says_back", says_back, "lines");
  if (ended != sn::Q3ClientStage::active)
    lab.fail("se-q3-interop: our client end did not reach the game on " + text + " (it ended " +
                 sn::q3_client_stage_name(ended) + (dropped.empty() ? "" : ": " + dropped) + ")",
             "next: is the server up (`getstatus` answers)? then read q3/net/q3_net_client.cpp "
             "at the stage it stopped; skill: net");
  else if (travelled < 50 || says_back + 1 < says_sent)
    lab.fail("se-q3-interop: in the game, but the server did not act on what we sent (walked " +
                 to_fixed(travelled, 0) + " units, " + std::to_string(says_back) + " of " +
                 std::to_string(says_sent) + " lines came back)",
             "next: the moves' key (ge::gen3::move_key) and the acknowledged command it reads; "
             "tests/shooters_edge_q3_client_message_test.cpp; skill: net");
}

// OUR SERVER END SHOWING A LIVE CLIENT A RECORDING.
void serve(gl::Lab& lab, int port) {
  std::vector<uint8_t> file;
  const std::string level = lab.arg("level");
  if (level.empty() || !read_whole(level, file) || !sc::is_q3_demo(file)) {
    lab.note("se-q3-interop: --listen needs --level=<a recording of the protocol> (got '" + level +
             "'); next: make one with --server=... --record=<file>");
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
  const double seconds = lab.arg_num("seconds");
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
             lab.arg("seconds") +
             " s; next: <client> +set rate 25000 +connect 127.0.0.1:" + std::to_string(port));
    return;
  }
  if (began < came || moves == 0 || deltas == 0 || !all_acknowledged)
    lab.fail("se-q3-interop: a client came to our server end and the session did not hold (" +
                 std::to_string(began) + " of " + std::to_string(came) + " in the game, " +
                 std::to_string(moves) + " moves, " + std::to_string(deltas) +
                 " delta snapshots, commands " +
                 (all_acknowledged ? "acknowledged" : "left unacknowledged") + ")",
             "next: the client's own console says where it stopped; then q3/net/q3_net_server.cpp "
             "at that state; skill: net");
}

void run(gl::Lab& lab) {
  const std::string& server = lab.arg("server");
  const int port = int(lab.arg_num("listen"));
  if (!server.empty())
    join(lab, server);
  else if (port > 0)
    serve(lab, port);
  else
    not_run(lab);
}

const gl::LabSpec kSpec{
    "se-q3-interop",
    gl::LabKind::drive,
    "game:shooters_edge",
    "games/shooters_edge/q3/net (Quake III Arena's client end and server end) against another "
    "program of the protocol on real UDP sockets",
    "net",
    "Does our client end reach the game on a live server and have its moves run, and does a "
    "live client reach the game on our server end and follow a recording served to it? "
    "(--server=<host:port>, or --listen=<port> --level=<recording>; without either: not run.)",
    {{"server", "", "a live server of the protocol, as host:port (empty: not this direction)"},
     {"listen", "0", "our server end's UDP port for a live client (0: not this direction)"},
     {"level", "", "with --listen: the recording whose level and snapshots are served"},
     {"seconds", "12", "wall seconds to play, or to wait for clients"},
     {"name", "geInterop", "with --server: our player's name"},
     {"record", "", "with --server: write the session as a recording to this path"},
     {"record-at", "0", "with --record: seconds in at which the recording starts (0: the join)"},
     {"fetch", "", "with --server: a pack asked of the server once in the game (baseq3/x.pk3)"},
     {"fetch-to", "", "with --fetch: the file the fetched pack is written to"}},
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
