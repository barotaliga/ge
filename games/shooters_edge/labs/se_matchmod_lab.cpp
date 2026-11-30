// LAB `se-matchmod`: does our own match mod's match run with the engine's match tools, on a modern
// server? Shooter's Edge's dedicated server (QuakeWorld's protocol) with `sv_modern 1`, the lobby
// (`sv_lobby 1`) and team play, on the simulated network; three classic clients play and a fourth
// watches, on the arena or a real map (`--root=<install> --map=dm4`). ana and cid take red and ben
// blue; the spectator asks to coach
// red and the players elect him; red's team lines reach him and his reach red alone; he tracks a
// blue player and is moved on to a red one; a vote for the fraglimit passes; the players ready up,
// the match counts down and starts; a timeout stops it and play resumes. Each tool's lines as every
// client read them in a table, a count of who read the team lines, and the coach's console and a
// blue player's drawn side by side over the game.
//
// ge:summary Lab: our match mod's match on a modern server: coach, team chat, vote, ready, timeout
// ge:keywords lab se-matchmod match-mod sv_modern coach coach-chat vote timeout ready lobby
// ge:keywords match-tools dedicated-server qw-coach
// ge:skill net shooter labs
// ge:test tests/shooters_edge_qw_coach_test.cpp
#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "console/console.hpp"
#include "console/cvar.hpp"
#include "console/view.hpp"
#include "lab/lab.hpp"
#include "lab/png.hpp"
#include "net/conditions.hpp"
#include "net/sim_network.hpp"
#include "server/main.hpp"
#include "server/server.hpp"
#include "shooters_edge/net/protocol.hpp"
#include "shooters_edge/net/qw_client.hpp"
#include "shooters_edge/net/qw_game.hpp"
#include "ui/console.hpp"
#include "ui/raster.hpp"

namespace {

namespace gl = ge::lab;
namespace gn = ge::net;
namespace gs = ge::server;
namespace se = shooters_edge::net;
namespace con = ge::console;

constexpr uint16_t kPort = 27500, kClientPort = 27001;
constexpr size_t kClients = 4;
struct Who {
  const char* name;
  bool spectator;
};
constexpr Who kWho[kClients] = {{"ana", false}, {"ben", false}, {"cid", false}, {"dee", true}};

// A line a client says, at a time in seconds.
struct Act {
  double at;
  size_t who;
  const char* line;
};
constexpr Act kActs[] = {
    {1.4, 0, "team red"},
    {1.5, 1, "team blue"},
    {1.6, 2, "team red"},
    {2.0, 3, "coach red"},
    {2.4, 0, "yes"},
    {2.6, 1, "yes"},
    {3.2, 0, "say_team \"hold the quad\""},
    {3.6, 3, "say_team \"push them now\""},
    {4.0, 3, "ptrack ben"},  // ben's slot, as the spectator's own client names it
    {4.6, 2, "vote fraglimit 30"},
    {5.0, 0, "vote yes"},
    {5.2, 1, "vote yes"},
    {6.0, 0, "ready"},
    {6.1, 1, "ready"},
    {6.2, 2, "ready"},
    {14.0, 1, "timeout"},
};

struct Session {
  std::string error;
  std::vector<std::string> read[kClients];  // every line each client read, in order
  int active = 0;
};

std::vector<std::string> lines_of(const std::vector<std::string>& texts) {
  std::vector<std::string> out;
  for (const std::string& t : texts)
    for (size_t at = 0; at < t.size();) {
      const size_t end = std::min(t.find('\n', at), t.size());
      if (end > at) out.push_back(t.substr(at, end - at));
      at = end + 1;
    }
  return out;
}

Session run_session(gl::Lab& lab) {
  Session r;
  gn::LinkConditions link;
  gn::conditions_preset("lan", link);
  const auto seed = static_cast<uint32_t>(lab.arg_num("seed"));
  gn::SimNetwork net = gn::make_sim_network(seed, link);
  gn::Transport port;
  gn::open_sim_transport(port, net, gn::sim_address(0, kPort));
  gs::ServerConfig c;
  c.hostname = "Team Night";
  c.map = lab.arg("map");
  c.root = lab.arg("root").empty() ? "." : lab.arg("root");
  c.maxclients = 8;
  c.seed = seed;
  c.lobby = 1;
  c.timeout_length_s = 10;
  c.timeout_resume_s = 2;
  c.rules["teamplay"] = "1";
  {
    // sv_modern as the server's console sets it: the game's own modern settings.
    con::Cvars cvars;
    gs::add_server_cvars(cvars, c, se::qw_game());
    cvars.set("sv_modern", lab.arg("modern"), con::Source::local);
  }
  gs::Server s;
  if (!gs::server_open(s, se::qw_game(), c, &port, nullptr, r.error)) return r;
  std::unique_ptr<gn::Transport> ct[kClients];
  std::unique_ptr<se::QwClientEnd> ends[kClients];
  for (size_t i = 0; i < kClients; i++) {
    ct[i] = std::make_unique<gn::Transport>();
    gn::open_sim_transport(*ct[i], net, gn::sim_address(static_cast<uint32_t>(i + 1), kClientPort));
    ends[i] = std::make_unique<se::QwClientEnd>();
    se::ClientConfig cc;
    cc.name = kWho[i].name;
    cc.spectator = kWho[i].spectator;
    cc.files = {"skins/base.pcx"};
    cc.seed = static_cast<int>(i) + 1;
    cc.qport = static_cast<uint16_t>(1000 + i);
    se::client_start(*ends[i], *ct[i], gn::sim_address(0, kPort), cc, 0);
  }
  const int frames = static_cast<int>(lab.arg_num("seconds") / s.frame_s);
  size_t next = 0;
  for (int f = 0; f < frames; f++) {
    const double t = static_cast<double>(f) * s.frame_s;
    while (next < std::size(kActs) && kActs[next].at <= t) {
      std::string line = kActs[next].line;
      if (line == "ptrack ben") line = "ptrack " + std::to_string(ends[1]->playernum);
      se::client_command(*ends[kActs[next].who], line);
      next++;
    }
    gn::sim_advance(net, s.now_us);
    for (auto& e : ends) se::client_tick(*e, s.now_us);
    gs::server_frame(s);
  }
  for (size_t i = 0; i < kClients; i++) {
    r.active += ends[i]->stage == se::ClientStage::active ? 1 : 0;
    r.read[i] = lines_of(ends[i]->prints);
  }
  return r;
}

bool read_it(const Session& r, size_t who, const std::string& part) {
  for (const std::string& l : r.read[who])
    if (l.find(part) != std::string::npos) return true;
  return false;
}

// The game behind a console: `--backdrop`'s picture (its top 16:9), scaled; else a dark wall.
gl::Picture backdrop(gl::Lab& lab, int w, int h) {
  gl::Picture p = gl::create_picture(w, h, {24, 20, 16});
  if (lab.arg("backdrop").empty()) return p;
  const std::optional<gl::Picture> from = gl::read_png(lab.arg("backdrop"));
  if (!from || from->width <= 0) {
    lab.fail("--backdrop " + lab.arg("backdrop") + " did not read as a PNG",
             "give a picture a lab wrote (previews/se-client@<tag>/enhanced-0.png); skill: labs.");
    return p;
  }
  const int fh = std::min(from->height, from->width * 9 / 16);
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) {
      const size_t src = (static_cast<size_t>(y * fh / h) * static_cast<size_t>(from->width) +
                          static_cast<size_t>(x * from->width / w)) *
                         4;
      const size_t dst =
          (static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)) * 4;
      for (int k = 0; k < 4; k++) p.rgba[dst + k] = from->rgba[src + k];
    }
  return p;
}

// One client's console, down over the game, holding the lines it read.
gl::Picture console_shot(gl::Lab& lab, const std::vector<std::string>& lines, int w, int h) {
  con::Console console;
  con::ConsoleView v(console);
  console.execute("con_height 0.85");
  for (const std::string& l : lines) v.add(con::LineKind::server, l);
  v.set_open(true);
  for (int f = 0; f < 600 && v.drop() < 1; f++) v.frame(1.0 / 60);
  gl::Picture p = backdrop(lab, w, h);
  ge::ui::Image img;
  img.width = p.width, img.height = p.height;
  img.rgba = std::move(p.rgba);
  ge::ui::DrawList dl;
  dl.begin(img.width, img.height);
  ge::ui::draw_console(dl, v);
  ge::ui::render(dl, img);
  p.rgba = std::move(img.rgba);
  return p;
}

void run(gl::Lab& lab) {
  const Session r = run_session(lab);
  if (!r.error.empty()) {
    lab.fail("the dedicated server did not open: " + r.error,
             "check --map names a map (arena is built in; a real one needs --root=<install>); "
             "skill: net.");
    return;
  }
  // Who read each team line: red is ana and cid (the lobby's sides), dee coaches it, ben is blue.
  const char* names[kClients] = {"ana", "ben", "cid", "dee"};
  int heard_player = 0, heard_coach = 0;
  for (size_t i = 0; i < kClients; i++) {
    heard_player += read_it(r, i, "(ana): hold the quad") ? 1 : 0;
    heard_coach += read_it(r, i, "(Coach dee): push them now") ? 1 : 0;
  }
  const bool elected = read_it(r, 0, "dee now coaches");
  const bool tracked = read_it(r, 3, "You coach red: tracking");
  const bool voted = read_it(r, 0, "Vote passed: fraglimit 30");
  const bool timeout = read_it(r, 0, "calls a timeout") && read_it(r, 0, "Play!");
  const bool blue_out = !read_it(r, 1, "hold the quad") && !read_it(r, 1, "push them now");
  lab.metric("clients_active", r.active, "clients");
  lab.metric("coach_elected", elected ? 1 : 0, "yes");
  lab.metric("read_the_players_team_line", heard_player, "clients");
  lab.metric("read_the_coachs_team_line", heard_coach, "clients");
  lab.metric("coach_tracking_moved_to_his_team", tracked ? 1 : 0, "yes");
  lab.metric("vote_passed", voted ? 1 : 0, "yes");
  lab.metric("timeout_and_resume", timeout ? 1 : 0, "yes");
  if (r.active != static_cast<int>(kClients) || !elected || !tracked || !voted || !timeout ||
      !blue_out || heard_player != 3 || heard_coach != 3)
    lab.fail("the match did not go as the match tools say",
             "run tests/shooters_edge_qw_coach_test.cpp and "
             "tests/shooters_edge_qw_game_test.cpp; skill: net.");

  gl::LabTable who{"who read the team lines (red: ana and cid, coached by dee; blue: ben)",
                   {"client", "side", "(ana): hold the quad", "(Coach dee): push them now"},
                   {}};
  const char* sides[kClients] = {"red", "blue", "red", "coach of red"};
  for (size_t i = 0; i < kClients; i++)
    who.rows.push_back({names[i], sides[i], read_it(r, i, "(ana): hold the quad") ? "read" : "-",
                        read_it(r, i, "(Coach dee): push them now") ? "read" : "-"});
  lab.table(std::move(who));
  gl::LabTable lines{"every line the coach read, in order", {"dee read"}, {}};
  for (const std::string& l : r.read[3]) lines.rows.push_back({l});
  lab.table(std::move(lines));

  const int w = static_cast<int>(lab.arg_num("width"));
  const int h = static_cast<int>(lab.arg_num("height"));
  const std::vector<std::pair<std::string, std::string>> in = {
      {"map", lab.arg("map")}, {"sv_modern", lab.arg("modern")}, {"seconds", lab.arg("seconds")}};
  lab.shot({"coach", "THE COACH'S CONSOLE",
            "dee watches, asks to coach red and is elected by the players' yes; he reads red's "
            "team line, his own reaches red as (Coach dee), his tracking of ben (blue) is moved "
            "on to a red player; then the vote, the ready, the countdown, the match and the "
            "timeout as everyone read them.",
            "(ana): hold the quad is here; You coach red: tracking a red player; Vote passed; "
            "Play! after the timeout",
            in},
           console_shot(lab, r.read[3], w, h));
  lab.shot({"blue", "A BLUE PLAYER'S CONSOLE",
            "ben plays for blue: the same match, without red's team lines or its coach's.",
            "no hold the quad and no push them now anywhere", in},
           console_shot(lab, r.read[1], w, h));
}

const gl::LabSpec kSpec{
    "se-matchmod",
    gl::LabKind::sim,
    "game:shooters_edge",
    "games/shooters_edge/net (our match mod's tools: qw_coach, the vote, the lobby, the timeout)",
    "net",
    "Does our own match mod play a team match on a modern server with the engine's match tools: "
    "a coach elected who talks with his team alone, a vote, the ready and the countdown, a "
    "timeout and the resume?",
    {
        {"map", "arena", "the map (arena is built in; a real one needs --root)"},
        {"root", "", "the folder holding the game folder (id1) with its packs"},
        {"modern", "1", "sv_modern: the game's modern network settings on"},
        {"seconds", "34", "the session's length, s"},
        {"seed", "1", "the network's and the game's stream"},
        {"backdrop", "", "a PNG of the game behind the consoles (a se-client shot); empty: none"},
        {"width", "1280", "each picture's width, px"},
        {"height", "720", "each picture's height, px"},
    },
    "--width=640 --height=360",
    run,
};
GE_LAB(kSpec);

}  // namespace
