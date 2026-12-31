// THE se-q3-serve LAB: Quake III Arena served (games/shooters_edge/games/q3/net/q3_serve.hpp): the
// rules behind the server end, clients of both kinds joining over each network and playing a
// match on the rules' scripted hall, one joining late, one leaving, the map restarted once. Does
// every client end up holding what the server holds, and what is each one sent?
//
//   --basedir=<install> --map=<name>   the match on one of the game's own maps out of the
//                                      player's packs instead of the hall
//   --listen=<port>                    (with a map) THE MATCH ON A REAL SOCKET for wall seconds:
//                                      any client of the protocol may join; `--companions`
//                                      scripted clients of ours join over loopback and fight
//
// ge:summary The se-q3-serve lab: a Quake III Arena match served to joined clients, each network
// ge:keywords lab q3 serve match clients late-join leave restart entities-seen score presets
// ge:skill net labs
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "core/num_text.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "net/transport.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/net/q3_serve.hpp"
#include "shooters_edge/games/q3/net/q3_serve_level.hpp"
#include "shooters_edge/games/q3/net/q3_serve_trial.hpp"

namespace {

namespace gl = ge::lab;
namespace cn = shooters_edge::net;
namespace gn = ge::net;
namespace gc = ge::classic;
namespace sv = shooters_edge::server;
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

// The level `--map` names out of the packs under `--basedir`; null (and the lab told why) when
// it cannot be had.
std::unique_ptr<cn::Q3ServeLevel> packed_level(gl::Lab& lab) {
  const std::string &basedir = lab.arg("basedir"), &name = lab.arg("map");
  const gc::content::Profile* q3 = gc::content::find_profile("q3");
  gc::content::SearchPath files;
  std::string error;
  if (!q3 || !gc::content::open_game_dir(basedir, "", files, error, *q3)) {
    lab.fail("se-q3-serve: the game's files under `" + basedir + "` do not open: " + error,
             "next: point --basedir at the folder that holds the game's base folder; skill: "
             "classic");
    return nullptr;
  }
  std::vector<uint8_t> store;
  const std::span<const uint8_t> bytes =
      gc::content::find_file(files, "maps/" + name + ".bsp", store);
  auto level = std::make_unique<cn::Q3ServeLevel>();
  if (bytes.empty() || !cn::q3_serve_read_level(bytes, name, *level, error)) {
    lab.fail("se-q3-serve: " + (bytes.empty() ? "no pack holds the map `" + name + "`" : error),
             "next: name one of the game's maps in --map; skill: bsp");
    return nullptr;
  }
  return level;
}

int64_t micros_since(std::chrono::steady_clock::time_point start) {
  return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() -
                                                               start)
      .count();
}

// THE MATCH ON A REAL SOCKET: the level served on UDP `port` for wall seconds. Ends early once
// a client that is not one of ours has come, played and gone.
void live(gl::Lab& lab, const cn::Q3ServeLevel& level, int port) {
  const double seconds = lab.arg_num("seconds");
  const int companions = std::clamp(int(lab.arg_num("companions")), 0, 6);
  std::string error;
  gn::Transport socket;
  if (!gn::open_udp_transport(socket, gn::ipv4(0, 0, 0, 0, uint16_t(port)), &error)) {
    lab.fail("se-q3-serve: UDP port " + std::to_string(port) + " does not open: " + error,
             "next: pick a free port with --listen=<port>; skill: net");
    return;
  }
  auto serve = std::make_unique<cn::Q3Serve>();
  cn::Q3ServeConfig config;
  config.host.protocol = "hybrid";
  config.host.server.max_clients = 8;
  config.host.server.seed = uint32_t(lab.arg_num("seed")) * 2654435761u + 5;
  config.seed = uint32_t(lab.arg_num("seed"));
  config.rules.frag_limit = 0;
  if (!cn::q3_serve_open(*serve, socket, config, error) || !cn::q3_serve_start(*serve, level)) {
    lab.fail(
        "se-q3-serve: the match on `" + level.name + "` did not start: " + error + serve->fault,
        "next: read games/shooters_edge/games/q3/net/q3_serve.cpp's `q3_serve_level`; skill: net");
    return;
  }

  struct Companion {
    gn::Transport socket;
    cn::Q3Join join;
    int32_t load_until_ms = 0, next_frame_ms = 0, snapshot_ms = 0;
  };
  std::vector<std::unique_ptr<Companion>> ours;
  const gn::Address to = gn::loopback_v4(uint16_t(port));
  const auto start = std::chrono::steady_clock::now();
  for (int c = 0; c < companions; c++) {
    ours.push_back(std::make_unique<Companion>());
    Companion& peer = *ours.back();
    if (!gn::open_udp_transport(peer.socket, gn::ipv4(0, 0, 0, 0, 0), &error)) {
      lab.fail("se-q3-serve: a companion's socket does not open: " + error, "skill: net");
      return;
    }
    cn::Q3ClientConfig cc;
    cc.qport = uint16_t(5000 + c);
    cc.info = "\\name\\Companion" + std::to_string(c + 1) + "\\rate\\25000\\snaps\\20";
    cc.resend_ms = 600;
    cn::q3_join_start(peer.join, peer.socket, cc, to, c % 2 == 0, 104729ull + uint64_t(c),
                      micros_since(start));
  }

  // Who else came: by slot, as the rules name them.
  struct Guest {
    std::string name;
    double came_s = -1, gone_s = -1;
    int32_t score = 0, health = 0;
    int ping = 0;
  };
  std::vector<Guest> guests(size_t(config.host.server.max_clients));
  int64_t now_us = 0, empty_since_us = -1;
  bool anyone = false;
  while (now_us < int64_t(seconds * 1e6)) {
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
    now_us = micros_since(start);
    const int32_t now = int32_t(now_us / 1000);
    cn::q3_serve_frame(*serve, now_us);
    if (!serve->fault.empty()) break;
    for (size_t c = 0; c < ours.size(); c++) {
      Companion& peer = *ours[c];
      cn::Q3ClientEnd& end = peer.join.end;
      cn::q3_join_frame(peer.join, now_us);
      for (const cn::Q3ClientEvent& e : end.events) {
        if (e.kind == cn::Q3ClientEvent::Kind::game_state) peer.load_until_ms = now + 300;
        if (e.kind == cn::Q3ClientEvent::Kind::snapshot) peer.snapshot_ms = now;
      }
      end.events.clear();
      if (end.stage >= cn::Q3ClientStage::primed && now >= peer.load_until_ms &&
          now >= peer.next_frame_ms) {
        peer.next_frame_ms = now + 10;
        cn::q3_client_move(end, cn::q3_scripted_move(end, int(c), now, peer.snapshot_ms, false),
                           now);
      }
      cn::q3_join_flush(peer.join, now_us);
    }
    int in = 0;
    for (size_t n = 0; n < guests.size(); n++) {
      const cn::Q3ServerSlot& slot = serve->host.end.slots[n];
      const sv::Q3Client& player = serve->game->clients[n];
      // Ours are told apart by their names.
      const bool here = slot.state >= cn::Q3SlotState::connected &&
                        player.pers.name.compare(0, 9, "Companion") != 0;
      Guest& g = guests[n];
      if (here) {
        in++;
        if (g.came_s < 0 || g.gone_s >= 0) {
          g = Guest{};
          g.came_s = double(now_us) / 1e6;
        }
        g.name = player.pers.name;
        g.score = player.ps.persistant[gc::kQ3PersScore];
        g.health = player.ps.stats[gc::kQ3StatHealth];
        g.ping = player.ps.ping;
      } else if (g.came_s >= 0 && g.gone_s < 0) {
        g.gone_s = double(now_us) / 1e6;
      }
    }
    anyone = anyone || in > 0;
    empty_since_us = in > 0 || !anyone ? -1 : (empty_since_us < 0 ? now_us : empty_since_us);
    if (empty_since_us >= 0 && now_us - empty_since_us > 1'000'000) break;
  }

  const sv::Q3Game& g = *serve->game;
  const auto lines = [&](std::string_view word) {
    int n = 0;
    for (size_t at = g.log.find(word); at != std::string::npos; at = g.log.find(word, at + 1)) n++;
    return n;
  };
  gl::LabTable match{"the match on the real socket", {"what", "value"}, {}};
  match.rows.push_back({"level", level.name});
  match.rows.push_back({"UDP port", std::to_string(port)});
  match.rows.push_back({"wall seconds", to_fixed(double(now_us) / 1e6, 1)});
  match.rows.push_back({"rules' frames", std::to_string(serve->frames)});
  match.rows.push_back({"snapshots sent", std::to_string(serve->snapshots)});
  match.rows.push_back(
      {"entities a snapshot",
       to_fixed(serve->snapshots ? double(serve->entities_sent) / double(serve->snapshots) : 0,
                1)});
  int linked = 0;
  for (int n = 0; n < g.level.entity_count; n++) linked += g.ents[n].r.linked ? 1 : 0;
  match.rows.push_back({"entities linked at the end", std::to_string(linked)});
  match.rows.push_back(
      {"entities a snapshot had no room for", std::to_string(serve->entities_kept_back)});
  match.rows.push_back({"kills", std::to_string(lines("Kill:"))});
  match.rows.push_back({"items taken", std::to_string(lines("Item:"))});
  match.rows.push_back({"the rules stopped", serve->fault.empty() ? "no" : serve->fault});
  lab.table(match);

  gl::LabTable who{"clients that were not ours",
                   {"slot", "name", "came (s)", "gone (s)", "score", "health", "ping (ms)"},
                   {}};
  int came = 0;
  for (size_t n = 0; n < guests.size(); n++) {
    const Guest& guest = guests[n];
    if (guest.came_s < 0) continue;
    came++;
    who.rows.push_back({std::to_string(n), guest.name, to_fixed(guest.came_s, 2),
                        guest.gone_s < 0 ? "still in" : to_fixed(guest.gone_s, 2),
                        std::to_string(guest.score), std::to_string(guest.health),
                        std::to_string(guest.ping)});
  }
  lab.table(who);
  gl::LabTable mine{"our companions", {"name", "came", "snapshots", "score"}, {}};
  for (size_t c = 0; c < ours.size(); c++) {
    const cn::Q3ClientEnd& end = ours[c]->join.end;
    mine.rows.push_back({"Companion" + std::to_string(c + 1),
                         cn::q3_join_carried(ours[c]->join) ? "inside the link" : "the classic way",
                         std::to_string(end.snapshots),
                         std::to_string(end.stream.newest.player.persistant[gc::kQ3PersScore])});
  }
  lab.table(mine);
  lab.metric("guests", double(came), "count");
  lab.metric("kills", double(lines("Kill:")), "count");
  if (!serve->fault.empty())
    lab.fail(
        "se-q3-serve: the rules stopped on `" + level.name + "`: " + serve->fault,
        "next: read the rules' file the message names under games/shooters_edge/games/q3/server; "
        "skill: shooter");
}

void run(gl::Lab& lab) {
  cn::Q3ServeTrialOptions options;
  options.seconds = lab.arg_num("seconds");
  options.seed = uint32_t(lab.arg_num("seed"));
  options.clients = int(lab.arg_num("clients"));
  options.late_s = lab.arg_num("late");
  options.leave_s = lab.arg_num("leave");
  options.restart_s = lab.arg_num("restart");
  std::unique_ptr<cn::Q3ServeLevel> level;
  if (!lab.arg("map").empty()) {
    level = packed_level(lab);
    if (!level) return;
    options.level = level.get();
    if (const int port = int(lab.arg_num("listen")); port > 0) {
      live(lab, *level, port);
      return;
    }
  }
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
               "games/shooters_edge/games/q3/net/q3_serve.cpp; skill: net");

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
    "games/shooters_edge/games/q3/net/q3_serve (Quake III Arena's rules behind the server end): a "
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
        {"basedir", "", "with --map: the install whose packs hold the map"},
        {"map", "", "one of the game's own maps to play on (empty: the rules' hall)"},
        {"listen", "0", "with --map: serve on this UDP port for wall seconds (0: simulated)"},
        {"companions", "2", "with --listen: scripted clients of ours that join over loopback"},
    },
    "--presets=lan,wifi --seconds=12 --restart=6 --leave=9",
    run,
};
GE_LAB(kSpec);

}  // namespace
