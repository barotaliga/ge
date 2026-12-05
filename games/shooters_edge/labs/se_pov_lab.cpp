// LAB `se-pov`: EVERY PLAYER'S OWN CLIENT RECORDING, WRITTEN BY THE SERVER (sv_demo_pov,
// q1/net/qw_pov_record.hpp), HELD TO THE ONE HIS OWN CLIENT KEPT. A match of bots, each a
// QuakeWorld client of our server over the simulated network (q1/net/qw_team.hpp), every client
// recording its own game from before it connects while the server writes one file a player. With
// `--basedir` the match is on a map of a game folder (dm2 by default); without it, on the fixture
// halls (the smoke run).
//
// Each client packet is found in the server's file by its sequence and held to it byte for byte;
// the commands are held in order. `--loss` loses that share of the packets both ways: the
// server's file then holds packets the client never got, and the commands lost on the way up are
// taken from the packets after them.
//
// Pictured: each player's share of packets alike, every five seconds of the match (a full row:
// the file is his own recording); the time each record has in the server's file against the
// client's (the client's clock the server never sees); and the table of counts and sizes.
//
// ge:summary Lab: the server's recording of each player's view against his own, byte for byte
// ge:keywords lab se-pov sv_demo_pov pov client-recording byte-identical every-player qwd
// ge:keywords training-data packets commands loss
// ge:skill replay labs
// ge:test tests/shooters_edge_qw_pov_record_test.cpp
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "brush/write.hpp"
#include "core/num_text.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "lab/plot.hpp"
#include "shooters_edge/bots/pilot_run.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/demo.hpp"
#include "shooters_edge/client/files.hpp"
#include "shooters_edge/client/listen.hpp"
#include "shooters_edge/q1/net/qw_team.hpp"

namespace {

namespace gl = ge::lab;
namespace cn = shooters_edge::net;
namespace cl = shooters_edge::client;

// One record of a client recording: its time and kind, and for a packet its sequence.
struct Rec {
  float time = 0;
  uint8_t kind = 0;
  uint32_t sequence = 0;
  std::vector<uint8_t> bytes;
};

bool records_of(const std::vector<uint8_t>& f, std::vector<Rec>& out) {
  size_t at = 0;
  while (at < f.size()) {
    if (at + 5 > f.size()) return false;
    Rec r;
    std::memcpy(&r.time, f.data() + at, 4);
    r.kind = f[at + 4];
    at += 5;
    size_t n = 0;
    if (r.kind == 0) {
      n = 36;
    } else if (r.kind == 1) {
      if (at + 4 > f.size()) return false;
      uint32_t len = 0;
      std::memcpy(&len, f.data() + at, 4);
      at += 4;
      n = len;
    } else if (r.kind == 2) {
      n = 8;
    } else {
      return false;
    }
    if (at + n > f.size()) return false;
    r.bytes.assign(f.begin() + static_cast<std::ptrdiff_t>(at),
                   f.begin() + static_cast<std::ptrdiff_t>(at + n));
    if (r.kind == 1 && n >= 4) {
      std::memcpy(&r.sequence, r.bytes.data(), 4);
      r.sequence &= 0x7fffffffu;
    }
    at += n;
    out.push_back(std::move(r));
  }
  return true;
}

struct Held {
  std::string name;
  int64_t client_packets = 0, server_packets = 0, alike = 0, not_alike = 0, missing = 0;
  int64_t client_commands = 0, server_commands = 0, commands_alike = 0;
  int64_t client_bytes = 0, server_bytes = 0, frames_played = 0;
  std::vector<double> share;  // packets alike a window
  std::vector<double> lost;   // of the server's packets a window, the share he never got
  std::vector<double> t, dt;  // a matched packet's client time, and the server's minus it (ms)
};

Held hold(const cn::TeamMatchReport::PovPair& p, double window_s) {
  Held h;
  h.name = p.name;
  h.client_bytes = static_cast<int64_t>(p.client.size());
  h.server_bytes = static_cast<int64_t>(p.server.size());
  std::vector<Rec> mine, its;
  records_of(p.client, mine);
  records_of(p.server, its);
  std::map<uint32_t, const Rec*> by_seq;
  std::vector<const Rec*> its_cmds, my_cmds;
  for (const Rec& r : its) {
    if (r.kind == 1) {
      h.server_packets++;
      by_seq.emplace(r.sequence, &r);
    } else if (r.kind == 0) {
      its_cmds.push_back(&r);
    }
  }
  const float t0 = mine.empty() ? 0.f : mine.front().time;
  std::vector<int64_t> win_alike, win_all;
  for (const Rec& r : mine) {
    if (r.kind == 0) {
      my_cmds.push_back(&r);
      continue;
    }
    if (r.kind != 1) continue;
    h.client_packets++;
    const auto w = static_cast<size_t>(std::max(0.0, (r.time - t0) / window_s));
    if (win_all.size() <= w) win_all.resize(w + 1), win_alike.resize(w + 1);
    win_all[w]++;
    const auto it = by_seq.find(r.sequence);
    if (it == by_seq.end()) {
      h.missing++;
      continue;
    }
    if (it->second->bytes == r.bytes) {
      h.alike++;
      win_alike[w]++;
    } else {
      h.not_alike++;
    }
    h.t.push_back(r.time - t0);
    h.dt.push_back((it->second->time - r.time) * 1000.0);
  }
  {
    std::map<uint32_t, bool> got;
    for (const Rec& r : mine)
      if (r.kind == 1) got[r.sequence] = true;
    const float s0 = its.empty() ? 0.f : its.front().time;
    std::vector<int64_t> all, missed;
    for (const Rec& r : its) {
      if (r.kind != 1) continue;
      const auto w = static_cast<size_t>(std::max(0.0, (r.time - s0) / window_s));
      if (all.size() <= w) all.resize(w + 1), missed.resize(w + 1);
      all[w]++;
      if (!got.count(r.sequence)) missed[w]++;
    }
    for (size_t w = 0; w < all.size(); w++)
      h.lost.push_back(all[w] ? double(missed[w]) / double(all[w]) : std::nan(""));
  }
  for (size_t w = 0; w < win_all.size(); w++)
    h.share.push_back(win_all[w] ? double(win_alike[w]) / double(win_all[w]) : std::nan(""));
  h.client_commands = static_cast<int64_t>(my_cmds.size());
  h.server_commands = static_cast<int64_t>(its_cmds.size());
  for (size_t k = 0; k < my_cmds.size() && k < its_cmds.size(); k++)
    h.commands_alike += my_cmds[k]->bytes == its_cmds[k]->bytes ? 1 : 0;
  cl::Demo d;
  std::string error;
  if (cl::open_demo(p.server, d, error))
    while (cl::next_frame(d, error) == cl::DemoRead::frame) h.frames_played++;
  return h;
}

std::string pct(int64_t a, int64_t b) {
  return b > 0 ? ge::core::num::to_fixed(100.0 * double(a) / double(b), 2) + "%" : "-";
}

void run(gl::Lab& lab) {
  const double minutes = lab.arg_num("minutes");
  const std::string basedir = lab.arg("basedir");
  std::string error, name = "halls";
  std::vector<uint8_t> bytes;
  if (!basedir.empty()) {
    cl::SearchPath files;
    if (!cl::open_game_dir(basedir, lab.arg("game"), files, error)) {
      lab.fail(error, "next: pass --basedir=<the folder that holds the game folder>");
      return;
    }
    name = lab.arg("map");
    std::vector<uint8_t> store;
    const std::span<const uint8_t> f = cl::find_file(files, "maps/" + name + ".bsp", store);
    if (f.empty()) {
      lab.fail("se-pov: no maps/" + name + ".bsp in the game folder",
               "next: name a map the game folder holds (--map)");
      return;
    }
    bytes.assign(f.begin(), f.end());
  } else if (!ge::brush::write_bsp(ge::brush::sample_fixture(), ge::brush::Family::v29, &bytes,
                                   &error)) {
    lab.fail("se-pov: the fixture halls: " + error, "next: run tests/brush_write_test.cpp");
    return;
  }
  ge::progs::Progs progs;
  if (!cl::baseline_progs(progs, error)) {
    lab.fail("se-pov: the baseline mod: " + error,
             "next: run tests/shooters_edge_baseline_mod_test.cpp");
    return;
  }
  cn::TeamMatchOptions o;
  o.map = bytes;
  o.map_name = name;
  if (basedir.empty()) o.entities = cn::kTeamHallsEntities;
  o.progs = &progs;
  o.seed = static_cast<uint32_t>(lab.arg_num("seed"));
  o.record = false;
  o.pov = true;
  o.loss = lab.arg_num("loss");
  const int size = std::clamp(static_cast<int>(lab.arg_num("size")), 1, 4);
  for (cn::TeamSide& side : o.teams) {
    side.skills.assign(static_cast<size_t>(size), ge::shooterbots::AimSkill::expert);
  }
  o.frames = static_cast<int>(std::lround(minutes * 60 * 1000 / shooters_edge::bots::kPilotMsec));
  const cn::TeamMatchReport r = cn::run_team_match(o);
  if (!r.error.empty()) {
    lab.fail("se-pov: the match: " + r.error, "next: run the se-team lab on the same map");
    return;
  }
  const double window_s = 5;
  std::vector<Held> held;
  held.reserve(r.pov.size());
  for (const cn::TeamMatchReport::PovPair& p : r.pov) held.push_back(hold(p, window_s));

  gl::LabTable table{"each player's recording: his client's own against the server's",
                     {"player", "client packets", "server packets", "alike", "differ",
                      "not in server's", "client commands", "server commands", "commands alike",
                      "client kB", "server kB", "frames played"},
                     {}};
  int64_t packets = 0, alike = 0, cmds = 0, cmds_alike = 0, missing = 0;
  for (const Held& h : held) {
    packets += h.client_packets;
    alike += h.alike;
    missing += h.missing;
    cmds += h.client_commands;
    cmds_alike += h.commands_alike;
    table.rows.push_back(
        {h.name, std::to_string(h.client_packets), std::to_string(h.server_packets),
         pct(h.alike, h.client_packets), std::to_string(h.not_alike), std::to_string(h.missing),
         std::to_string(h.client_commands), std::to_string(h.server_commands),
         pct(h.commands_alike, h.client_commands), std::to_string(h.client_bytes / 1024),
         std::to_string(h.server_bytes / 1024), std::to_string(h.frames_played)});
  }
  lab.table(table);
  lab.metric("pov.players", double(held.size()), "count");
  lab.metric("pov.client-packets", double(packets), "count");
  lab.metric("pov.packets-alike", double(alike), "count");
  lab.metric("pov.packets-missing", double(missing), "count");
  lab.metric("pov.client-commands", double(cmds), "count");
  lab.metric("pov.commands-alike", double(cmds_alike), "count");

  const std::vector<std::pair<std::string, std::string>> in = {{"map", name},
                                                               {"minutes", lab.arg("minutes")},
                                                               {"loss", lab.arg("loss")},
                                                               {"size", lab.arg("size")}};
  // Each player's share of packets alike, every window.
  {
    std::vector<std::string> rows;
    std::vector<double> values;
    size_t cols = 0;
    for (const Held& h : held) cols = std::max(cols, h.share.size());
    for (const Held& h : held) {
      rows.push_back(h.name);
      for (size_t c = 0; c < cols; c++)
        values.push_back(c < h.share.size() ? h.share[c] : std::nan(""));
    }
    if (!rows.empty()) {
      rows.push_back("(scale)");
      for (size_t c = 0; c < cols; c++)
        values.push_back(c == 0 ? 0.9 : c == 1 ? 1.0 : std::nan(""));
    }
    gl::ChartFrame f;
    f.title = "Packets in the server's file byte for byte as in the player's own recording";
    f.subtitle = name + ", " + lab.arg("minutes") + " min, loss " + lab.arg("loss") +
                 ": share alike every 5 s, held from 90% to 100% (dark: all)";
    f.x_label = "match time (s)";
    lab.shot({"alike", "EVERY PLAYER'S PACKETS, THE SERVER'S FILE AGAINST HIS OWN",
              "Each player's own client recording, kept from before he connected, against the "
              "file the server wrote of what it sent him (sv_demo_pov). Every packet he got is "
              "looked up in the server's file by its sequence and compared byte for byte; a cell "
              "is the share alike in five seconds of the match.",
              "every row dark from end to end: each packet of his own recording is in the "
              "server's, the same bytes",
              in},
             gl::to_picture(gl::heatmap_chart(f, rows, values, 0, double(cols) * window_s).plot));
  }
  // What the server's file holds that the client never got.
  {
    std::vector<std::string> rows;
    std::vector<double> values;
    size_t cols = 0;
    for (const Held& h : held) cols = std::max(cols, h.lost.size());
    for (const Held& h : held) {
      rows.push_back(h.name);
      for (size_t c = 0; c < cols; c++)
        values.push_back(c < h.lost.size() ? h.lost[c] : std::nan(""));
    }
    // The scale held from 0 to 10%, so a run with nothing lost reads as light from end to end.
    if (!rows.empty()) {
      rows.push_back("(scale)");
      for (size_t c = 0; c < cols; c++)
        values.push_back(c == 0 ? 0.0 : c == 1 ? 0.1 : std::nan(""));
    }
    gl::ChartFrame f;
    f.title = "Packets the server sent that never reached the player";
    f.subtitle = name + ", loss " + lab.arg("loss") +
                 ": share of the server's file every 5 s the client's recording lacks";
    f.x_label = "match time (s)";
    lab.shot({"lost", "WHAT THE SERVER'S FILE HOLDS THAT HIS OWN DOES NOT",
              "The server writes every packet it sends; a client records only what arrives. A "
              "cell is the share of the server's packets in five seconds that the player's own "
              "recording lacks: the packets lost on the way.",
              "light rows with nothing lost; with --loss each row near the loss asked for", in},
             gl::to_picture(gl::heatmap_chart(f, rows, values, 0, double(cols) * window_s).plot));
  }
  // The clock: the server's times against the client's.
  if (!held.empty()) {
    gl::LineChart ch;
    ch.frame.title = "A packet's time in the server's file minus its time in the client's";
    ch.frame.subtitle = name + ": the server's clock plus half the round trip, the client's own";
    ch.frame.x_label = "match time (s)";
    ch.frame.y_label = "difference (ms)";
    for (size_t k = 0; k < held.size() && k < 4; k++)
      ch.traces.push_back({held[k].name, held[k].t, held[k].dt});
    lab.shot({"clock", "THE ONE THING THE SERVER CANNOT KNOW: THE CLIENT'S CLOCK",
              "A record's time in a client recording is the client's own clock when the packet "
              "came in. The server writes its own clock plus half the round trip; the lines are "
              "how far that lands from the client's.",
              "flat lines near zero over the simulated LAN: the times differ by a fraction of a "
              "frame",
              in},
             gl::to_picture(gl::line_chart(ch).plot));
  }
  if (lab.arg_num("loss") <= 0 && (alike != packets || cmds_alike + int64_t(held.size()) < cmds))
    lab.fail("se-pov: " + std::to_string(packets - alike) + " of " + std::to_string(packets) +
                 " packets and " + std::to_string(cmds - cmds_alike) + " of " +
                 std::to_string(cmds) + " commands differ with nothing lost",
             "next: run make test T=shooters_edge_qw_pov_record and compare the first packet "
             "that differs (qw_pov_record.cpp's split against qw_client.cpp's read_payload)");
}

const gl::LabSpec kSpec{
    "se-pov",
    gl::LabKind::scenario,
    "game:shooters_edge",
    "q1/net/qw_pov_record.hpp: the server's recording of each player's view (sv_demo_pov) "
    "against the player's own client recording",
    "replay",
    "Is the file the server writes of each player's view the recording his own client keeps, "
    "byte for byte, and what changes when packets are lost?",
    {
        {"minutes", "2", "the match's length"},
        {"seed", "1", "the mod's and the fighters' seed"},
        {"basedir", "", "a folder holding a game folder: play one of its maps (empty: the halls)"},
        {"game", ge::classic::content::kProfiles[0].base_dir.data(),
         "the game folder under --basedir"},
        {"map", "dm2", "with --basedir: the map"},
        {"size", "2", "the players a side, 1 to 4"},
        {"loss", "0", "the share of packets lost each way, 0..1"},
    },
    "--minutes=0.2",
    run,
};
GE_LAB(kSpec);

}  // namespace
