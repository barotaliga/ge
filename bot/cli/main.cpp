// SEBOT, THE STANDALONE BOTS (docs/sebot.md): `sebot connect <host:port> --count 4 --team <name>
// --basedir <the player's packs>` joins a server with a squad of bots of the game `--game` names
// (`q1` QuakeWorld, `q2` Quake II: those this program was built with, bot/squad/squad_games.hpp)
// (bot/squad/team.hpp) and plays until stopped. A flag's value follows it after `=` or a space: a
// tick every 13 ms on the wall clock, every line typed on stdin a console line for the bots (`bot2
// skill novice`, `ready`, `status`, `quit`), what the server prints and the bots say written to
// stdout, and the team's report every
// `--report` seconds. With `--out=<folder>` the match folder is written when it stops (each bot's
// client recording, the team's lines, the log). `--seconds` stops it after that long; `--until-end`
// when the match mod says the match is over. `--view=<file.mp4>` records the team's picture
// (bot/squad/team_view.hpp: the map, the bots, their routes, goals, beliefs and plans) as a video
// at
// `--view-fps`; `--snapshot=<file.png>` rewrites one picture of it every `--snapshot-every` s.
//
// voice: agent (a command-line tool's main: its errors are for whoever scripts it;
// docs/architecture.md § Player text).
//
// ge:summary sebot: `sebot connect <host:port> --count N`, bots joining a server, a stdin console
// ge:keywords sebot sebot-connect bots-cli headless-bots live-server stdin-console match-folder
// ge:skill bots net
#include <algorithm>
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include <vector>

#include "bot/brain/handles.hpp"
#include "bot/brain/nets.hpp"
#include "bot/squad/feed.hpp"
#include "bot/squad/squad_games.hpp"
#include "bot/squad/team.hpp"
#include "bot/squad/team_view.hpp"
#include "lab/png.hpp"
#include "shooters_edge/bots/bot_table.hpp"
#include "shooters_edge/classic/content/profile.hpp"

// The OS header last: windows.h defines `near` and `far` as empty macros, which would wipe the
// bots' fields of those names out of the headers above.
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#undef near
#undef far
#else
#include <unistd.h>
#endif

namespace sn = shooters_edge::net;

namespace {

volatile std::sig_atomic_t g_stop = 0;
void on_signal(int) { g_stop = 1; }

// Whether the process that started this one (`--parent`, a game's window) still runs: its bots
// leave with it, however it ended.
bool parent_alive(long pid) {
#ifdef _WIN32
  HANDLE h = OpenProcess(SYNCHRONIZE, FALSE, static_cast<DWORD>(pid));
  if (h == nullptr) return false;
  const bool running = WaitForSingleObject(h, 0) == WAIT_TIMEOUT;
  CloseHandle(h);
  return running;
#else
  return getppid() == static_cast<pid_t>(pid) || kill(static_cast<pid_t>(pid), 0) == 0;
#endif
}

// The console's lines from stdin, read on a thread of their own so the tick never blocks on them
// and no OS header is needed (Windows has no poll on a console handle). The thread is detached:
// it may sit in a read until the process exits (`leave`).
struct StdinLines {
  std::mutex m;
  std::vector<std::string> lines;
};
std::atomic<bool> stdin_read{false};  // the thread sits in a read, or may
StdinLines& stdin_lines() {
  static StdinLines* s = [] {
    auto* in = new StdinLines;
    stdin_read = true;
    std::thread([in] {
      std::string line;
      while (std::getline(std::cin, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const std::lock_guard<std::mutex> lock(in->m);
        in->lines.push_back(line);
      }
      stdin_read = false;
    }).detach();
    return in;
  }();
  return *s;
}
std::vector<std::string> take_stdin_lines() {
  StdinLines& in = stdin_lines();
  const std::lock_guard<std::mutex> lock(in.m);
  std::vector<std::string> out;
  out.swap(in.lines);
  return out;
}

// The command line with every `--name value` joined as `--name=value`, so each flag is read one
// way: a word after a flag is its value unless it is a flag itself (`--until-end`, `--no-ready`
// take none).
std::vector<std::string> joined_flags(int argc, char** argv, int from) {
  std::vector<std::string> out;
  for (int i = from; i < argc; i++) {
    std::string a = argv[i];
    const bool bare = a == "--until-end" || a == "--no-ready" || a == "--help" || a == "-h";
    if (!bare && a.rfind("--", 0) == 0 && a.find('=') == std::string::npos && i + 1 < argc &&
        std::string(argv[i + 1]).rfind("--", 0) != 0)
      a += std::string("=") + argv[++i];
    out.push_back(a);
  }
  return out;
}

// THE SQUAD'S SETTINGS FILE, `bot.cfg`: one flag a line, its name without the dashes and its value
// after a space (`count 4`, `skills expert,average`, `until-end`); `//` starts a comment. Read
// before the command line, so a flag typed there wins. Found as `--config=<file>`, else `bot.cfg`
// in the working folder, else in `<basedir>/id1/`. False (and `error`) when a named file is
// missing.
bool config_flags(const std::string& path, std::vector<std::string>& out, std::string& error) {
  std::ifstream in(path);
  if (!in) {
    error = "sebot: " + path + " does not open; next: a bot.cfg that exists, or no --config";
    return false;
  }
  std::string line;
  while (std::getline(in, line)) {
    if (const size_t c = line.find("//"); c != std::string::npos) line.resize(c);
    const size_t a = line.find_first_not_of(" \t\r");
    if (a == std::string::npos) continue;
    const size_t b = line.find_last_not_of(" \t\r");
    line = line.substr(a, b - a + 1);
    const size_t gap = line.find_first_of(" \t");
    if (gap == std::string::npos) {
      out.push_back("--" + line);
      continue;
    }
    const size_t v = line.find_first_not_of(" \t", gap);
    out.push_back("--" + line.substr(0, gap) + "=" + line.substr(v));
  }
  return true;
}

// The first line of `path`: a password kept where its owner alone reads it, not in a command line
// everyone on the machine sees. False when there is none.
bool first_line(const std::string& path, std::string& out) {
  std::ifstream f(path, std::ios::binary);
  if (!f || !std::getline(f, out)) return false;
  if (!out.empty() && out.back() == '\r') out.pop_back();
  return !out.empty();
}

bool flag(const std::string& a, const char* name, std::string& out) {
  const std::string p = std::string("--") + name + "=";
  if (a.rfind(p, 0) != 0) return false;
  out = a.substr(p.size());
  return true;
}

std::vector<std::string> split(const std::string& s) {
  std::vector<std::string> out;
  size_t at = 0;
  while (at <= s.size()) {
    const size_t end = std::min(s.find(',', at), s.size());
    if (end > at) out.push_back(s.substr(at, end - at));
    at = end + 1;
  }
  return out;
}

void usage() {
  std::printf(
      "sebot connect <host:port> [--game=<id: the game the server plays>] [--config=bot.cfg]\n"
      "  [--count 4] [--team bots] [--colour 4]\n"
      "  [--password-file=<file whose first line is the server's password>]\n"
      "  [--basedir=<folder holding the game's folder>] [--skills=expert,average,...]\n"
      "  [--traits=<a,b,...>]\n"
      "  [--features=<-name,+name,...: every bot's; ';' between bots' own> "
      "(shooterbots/features.hpp)]\n"
      "  [--name=<prefix: name1, name2 ...> | --names=<a,b,c,d>: else made-up handles]\n"
      "  [--feed=<file: the match as JSON lines>] [--feed-every=5] [--control=<file: lines\n"
      "  appended to it are console lines>] [--out=<match folder>] [--seconds=<n>] [--until-end]\n"
      "  [--report=10] [--parent=<pid: the bots leave when that process ends>]\n"
      "  [--no-ready] [--paths=0|1] [--seed=1] [--qport=<random>] [--view=<file.mp4>] "
      "[--view-fps=10] "
      "[--view-size=1280x720]\n"
      "  [--snapshot=<file.png>] [--snapshot-every=5] [--locs=<folder with locs/>]\n"
      "  [--hotspots=<folder of the server's <map>.hot: default <basedir>/<game "
      "folder>/hotspots>]\n"
      "  [--brain=own|shared: each bot its own mind, or what any sees all know]\n"
      "  [--voice=1|0: the bots' voice to each other, at the pace of speech] [--say-gap=0: s\n"
      "  between one bot's teamsays] [--coop=escort|helper: a co-op campaign's companions, at the\n"
      "  first player's shoulder or working the level near the people]\n"
      "  [--net=<file.genet: a trained net the bots move with>] [--where=<file.genet: a trained\n"
      "  where head they choose the key area to hold with; QuakeWorld's default is the server's\n"
      "  own nets/where.genet beside it, else the one built in; off: their own rules>] (a path\n"
      "  not found as given is read under <basedir>/<the\n"
      "  game's folder>)\n"
      "bot.cfg (--config, else ./bot.cfg, else <basedir>/<the game's folder>/bot.cfg): one flag\n"
      "a line without\n"
      "the dashes ('count 4', 'skills expert,average'); the command line wins over it.\n"
      "Console (stdin): a line goes to every bot; 'bot<N> <line>' to one. Bot settings: skill,\n"
      "temper, traits, <trait> <1..10>, features <-name,+name>; 'status'; 'why'; 'autoready 0|1'; "
      "'paths "
      "0|1'; 'quit'. Anything "
      "else is sent\n"
      "to the server as the bot's console line (ready, break, say ...).\n");
}

}  // namespace

int run(int argc, char** argv) {
  sn::BotTeamConfig cfg;
  // Each program its own qports, as a player's client picks one at random: a server knows a
  // client by its host and qport, so two programs on one host with the same ones would take each
  // other's packets (`--qport` sets them).
  cfg.first_qport = static_cast<uint16_t>(2048 + std::random_device{}() % 28000u);
  double seconds = 0, report_s = 10, view_fps = 10, snapshot_every = 5;
  bool until_end = false, named = false;
  long parent = 0;  // --parent: the process whose end ends this one (0: none)
  std::string feed_file;
  double feed_every = 5;
  sn::ControlFile control;
  std::string view_file, snapshot_file, locs_folder = "ezquake";
  int view_w = 1280, view_h = 720;
  const std::string command = argc > 1 ? argv[1] : "";
  if (command == "--help" || command == "-h" || command == "help") {
    usage();
    return 0;
  }
  if (command != "connect" || argc < 3 || std::string(argv[2]).rfind("--", 0) == 0) {
    std::fprintf(stderr,
                 "sebot: no server to join; next: sebot connect <host:port> --count 4 "
                 "(sebot --help lists the flags)\n");
    return 2;
  }
  cfg.server = argv[2];
  // bot.cfg first, then the command line over it.
  const std::vector<std::string> typed = joined_flags(argc, argv, 3);
  std::string config, basedir = ".", game_id;
  for (const std::string& a : typed) {
    std::string v;
    if (flag(a, "config", v)) config = v;
    if (flag(a, "basedir", v)) basedir = v;
    if (flag(a, "game", v)) game_id = v;
  }
  if (sn::squad_games().empty()) {
    std::fprintf(stderr,
                 "sebot: built with no game's bots; next: build it with SE_GAMES naming one\n");
    return 2;
  }
  cfg.game = game_id.empty() ? sn::squad_games()[0] : sn::squad_game(game_id);
  if (cfg.game == nullptr) {
    std::string ids;
    for (const sn::SquadGame* g : sn::squad_games())
      ids += (ids.empty() ? "" : ", ") + std::string(g->id);
    std::fprintf(stderr, "sebot: this sebot holds no bots for the game '%s'; next: --game=<%s>\n",
                 game_id.c_str(), ids.c_str());
    return 2;
  }
  std::vector<std::string> args;
  bool where_given = false;  // --where named (a file, or off)
  {
    std::error_code ec;
    if (config.empty() && std::filesystem::exists("bot.cfg", ec)) config = "bot.cfg";
    const ge::classic::content::Profile* row =
        ge::classic::content::find_profile(cfg.game->content);
    const std::string beside =
        basedir + "/" + std::string(row != nullptr ? row->base_dir : "id1") + "/bot.cfg";
    if (config.empty() && std::filesystem::exists(beside, ec)) config = beside;
    std::string error;
    if (!config.empty() && !config_flags(config, args, error)) {
      std::fprintf(stderr, "%s\n", error.c_str());
      return 2;
    }
  }
  args.insert(args.end(), typed.begin(), typed.end());
  for (const std::string& a : args) {
    std::string v;
    if (a == "--help" || a == "-h") {
      usage();
      return 0;
    } else if (flag(a, "config", v) || flag(a, "game", v)) {
      // Read above.
    } else if (flag(a, "count", v)) {
      cfg.bots = std::atoi(v.c_str());
    } else if (flag(a, "team", v)) {
      cfg.team = v;
    } else if (flag(a, "colour", v) || flag(a, "color", v)) {
      cfg.colour = std::atoi(v.c_str());
    } else if (flag(a, "password-file", v)) {
      if (!first_line(v, cfg.password)) {
        std::fprintf(stderr,
                     "sebot: --password-file=%s has no password in it; next: a file whose first "
                     "line is the server's password\n",
                     v.c_str());
        return 2;
      }
    } else if (flag(a, "basedir", v)) {
      cfg.basedir = v;
    } else if (flag(a, "skills", v)) {
      cfg.skills = split(v);
    } else if (flag(a, "traits", v)) {
      cfg.traits = split(v);
    } else if (flag(a, "features", v)) {
      // One set for every bot, or each bot's apart by ';' (shooterbots/features.hpp).
      cfg.features.clear();
      for (size_t at = 0; at <= v.size();) {
        const size_t end = std::min(v.find(';', at), v.size());
        cfg.features.push_back(v.substr(at, end - at));
        at = end + 1;
      }
    } else if (flag(a, "name", v)) {
      cfg.name_prefix = v;
      named = true;
    } else if (flag(a, "names", v)) {
      cfg.names = split(v);
      named = true;
    } else if (flag(a, "feed", v)) {
      feed_file = v;
    } else if (flag(a, "feed-every", v)) {
      feed_every = std::atof(v.c_str());
    } else if (flag(a, "control", v)) {
      control.path = v;
    } else if (flag(a, "out", v)) {
      cfg.out = v;
    } else if (flag(a, "seconds", v)) {
      seconds = std::atof(v.c_str());
    } else if (flag(a, "report", v)) {
      report_s = std::atof(v.c_str());
    } else if (flag(a, "locs", v)) {
      locs_folder = v;
    } else if (flag(a, "hotspots", v)) {
      cfg.hotspots = v;
    } else if (flag(a, "qport", v)) {
      cfg.first_qport = static_cast<uint16_t>(std::atoi(v.c_str()));
    } else if (flag(a, "seed", v)) {
      cfg.seed = static_cast<uint32_t>(std::atoi(v.c_str()));
    } else if (flag(a, "view", v)) {
      view_file = v;
    } else if (flag(a, "view-fps", v)) {
      view_fps = std::atof(v.c_str());
    } else if (flag(a, "view-size", v)) {
      if (std::sscanf(v.c_str(), "%dx%d", &view_w, &view_h) != 2) {
        std::fprintf(stderr, "sebot: --view-size=%s is not WxH\n", v.c_str());
        return 2;
      }
    } else if (flag(a, "snapshot", v)) {
      snapshot_file = v;
    } else if (flag(a, "snapshot-every", v)) {
      snapshot_every = std::atof(v.c_str());
    } else if (flag(a, "parent", v)) {
      parent = std::atol(v.c_str());
    } else if (a == "--until-end") {
      until_end = true;
    } else if (a == "--no-ready") {
      cfg.ready = false;
    } else if (flag(a, "paths", v)) {
      cfg.paths = v != "0";
    } else if (flag(a, "brain", v)) {
      if (v != "own" && v != "shared") {
        std::fprintf(stderr, "sebot: --brain is own or shared, not '%s'\n", v.c_str());
        return 2;
      }
      cfg.shared_brain = v == "shared";
    } else if (flag(a, "voice", v)) {
      cfg.voice = v != "0";
    } else if (flag(a, "say-gap", v)) {
      cfg.say_gap_s = std::atof(v.c_str());
    } else if (flag(a, "where", v) && v == "off") {
      where_given = true;  // their own rules, not the shipped head
    } else if (flag(a, "net", v) || flag(a, "where", v)) {
      const bool move = flag(a, "net", v);
      if (!move) where_given = true;
      std::string path = v, said;
      std::error_code ec;
      if (!std::filesystem::exists(path, ec)) {
        const ge::classic::content::Profile* row =
            ge::classic::content::find_profile(cfg.game->content);
        path = basedir;
        path.append("/").append(row != nullptr ? row->base_dir : "id1").append("/").append(v);
      }
      (move ? cfg.net : cfg.where) =
          move ? sn::open_move_net(path, said) : sn::open_where_net(path, said);
      std::fprintf(stderr, "sebot: %s\n", said.c_str());
    } else if (flag(a, "coop", v)) {
      if (v != "escort" && v != "helper") {
        std::fprintf(stderr, "sebot: --coop is escort or helper, not '%s'\n", v.c_str());
        return 2;
      }
      cfg.coop = v;
      cfg.ready = false;  // a campaign has no lobby to be ready in
    } else {
      std::fprintf(stderr, "sebot: unknown argument '%s'; next: --help\n", a.c_str());
      return 2;
    }
  }
  // QuakeWorld's bots choose where to hold with the where head unless told otherwise: the server's
  // own when sebot runs beside it and it refines one (`sv_botnets`: <game
  // folder>/nets/where.genet), else the shipped one.
  if (!where_given && std::strcmp(cfg.game->id, "q1") == 0) {
    std::string said;
    const ge::classic::content::Profile* row =
        ge::classic::content::find_profile(cfg.game->content);
    const std::string own =
        basedir + "/" + std::string(row != nullptr ? row->base_dir : "id1") + "/nets/where.genet";
    std::error_code ec;
    if (std::filesystem::exists(own, ec)) cfg.where = sn::open_where_net(own, said);
    if (!cfg.where) {
      if (!said.empty()) std::fprintf(stderr, "sebot: %s\n", said.c_str());
      cfg.where = sn::built_in_where_net(said);
    }
    std::fprintf(stderr, "sebot: %s\n", said.c_str());
  }
  if (!cfg.out.empty()) {
    std::error_code ec;
    std::filesystem::create_directories(cfg.out, ec);
  }
  // Among people a bot is a person by its name too: made-up handles unless names were asked for.
  if (!named) cfg.names = shooters_edge::bots::bot_handles(cfg.seed, cfg.bots);
  std::FILE* feed = feed_file.empty() ? nullptr : std::fopen(feed_file.c_str(), "a");
  if (!feed_file.empty() && feed == nullptr) {
    std::fprintf(stderr, "sebot: --feed=%s does not open; next: a folder that exists\n",
                 feed_file.c_str());
    return 1;
  }
  if (!control.path.empty()) {
    // Only what is appended from now on: a control file kept from an earlier match is not replayed.
    control.offset = 0;
    (void)sn::control_poll(control);
  }
  // The maps' place names: `locs/<map>.loc` in a game folder of the player's (a client's own).
  sn::bot_team_locs_from(cfg, locs_folder);
  if (cfg.hotspots.empty()) {  // the server's own when sebot runs beside it: its game folder's
    const ge::classic::content::Profile* row =
        ge::classic::content::find_profile(cfg.game->content);
    cfg.hotspots =
        basedir + "/" + std::string(row != nullptr ? row->base_dir : "id1") + "/hotspots";
  }
  std::signal(SIGINT, on_signal);
  std::signal(SIGTERM, on_signal);
  cfg.nav_beside = true;
  sn::BotTeam team;
  std::string error;
  if (!sn::bot_team_start(team, cfg, error)) {
    std::fprintf(stderr, "%s\n", error.c_str());
    return 1;
  }
  sn::TeamView view;
  sn::TeamViewVideo video;
  if (!view_file.empty() &&
      !sn::team_view_video_open(video, view_file, view_w & ~1, view_h & ~1, view_fps, error)) {
    std::fprintf(stderr, "sebot: --view=%s: %s\n", view_file.c_str(), error.c_str());
    return 1;
  }
  double next_view = 0, next_snapshot = 0, next_feed = 0, next_parent = 0;
  const auto start = std::chrono::steady_clock::now();
  int64_t next_tick = 0;
  double next_report = report_s;
  bool ended = false, entered = false, shut_out = false;
  while (!g_stop) {
    const int64_t now = std::chrono::duration_cast<std::chrono::microseconds>(
                            std::chrono::steady_clock::now() - start)
                            .count();
    if (now < next_tick) {
      std::this_thread::sleep_for(std::chrono::microseconds(next_tick - now));
      continue;
    }
    next_tick += 13000;
    if (now - next_tick > 200000) next_tick = now;  // a stall: never a flood of ticks after it
    sn::bot_team_tick(team, now);
    // None of them on the server any more (refused, kicked, or the server shut down): a bot dropped
    // never joins again, so nothing is left to wait for.
    shut_out = true;
    for (const auto& s : team.seats) {
      entered = entered || s->c->in_game();
      shut_out = shut_out && s->c->stage() == sn::ClientStage::dropped;
    }
    // The console.
    for (const std::string& line : take_stdin_lines()) {
      if (line == "quit" || line == "/quit")
        g_stop = 1;
      else
        sn::bot_team_command(team, line);
    }
    const double now_s = static_cast<double>(now) / 1e6;
    if (!control.path.empty() && team.ticks % 8 == 0)
      for (const std::string& line : sn::control_poll(control)) {
        if (feed)
          std::fprintf(feed, "%s\n", sn::bot_feed_line(team, now_s, "control: " + line).c_str());
        if (line == "quit" || line == "/quit")
          g_stop = 1;
        else
          sn::bot_team_command(team, line);
      }
    if (feed && now_s >= next_feed) {
      next_feed = now_s + feed_every;
      std::fprintf(feed, "%s\n", sn::bot_feed_status(team, now_s).c_str());
    }
    for (; team.log_read < team.log.size(); team.log_read++) {
      const std::string& l = team.log[team.log_read];
      std::printf("%s\n", l.c_str());
      if (feed) std::fprintf(feed, "%s\n", sn::bot_feed_line(team, now_s, l).c_str());
      if (until_end &&
          (l.find("match over") != std::string::npos || l.find("Match over") != std::string::npos ||
           l.find("The match is over") != std::string::npos))
        ended = true;
    }
    std::fflush(stdout);
    if (feed) std::fflush(feed);
    const double t = static_cast<double>(now) / 1e6;
    if (report_s > 0 && t >= next_report) {
      next_report += report_s;
      std::printf("%s", sn::bot_team_report(team).c_str());
    }
    if (video.open && t >= next_view) {
      next_view += 1.0 / view_fps;
      if (!sn::team_view_video_frame(video, sn::team_view(view, team, view_w & ~1, view_h & ~1),
                                     error))
        std::fprintf(stderr, "sebot: the view's video: %s\n", error.c_str());
    }
    if (!snapshot_file.empty() && t >= next_snapshot) {
      next_snapshot += snapshot_every;
      ge::lab::write_png(snapshot_file, sn::team_view(view, team, view_w & ~1, view_h & ~1));
    }
    if (ended) {
      std::printf("bots: the match is over; stopping in 5 s\n");
      until_end = false;
      ended = false;
      seconds = t + 5;
    }
    if (shut_out || (seconds > 0 && t >= seconds)) break;
    if (parent > 0 && t >= next_parent) {  // once a second
      next_parent = t + 1;
      if (!parent_alive(parent)) break;
    }
  }
  if (!sn::team_view_video_close(video, error))
    std::fprintf(stderr, "sebot: the view's video: %s\n", error.c_str());
  else if (!view_file.empty())
    std::printf("bots: the team's view is %s (%lld pictures)\n", view_file.c_str(),
                static_cast<long long>(video.frames));
  if (feed) {
    std::fprintf(feed, "%s\n",
                 sn::bot_feed_status(team, static_cast<double>(team.now_us) / 1e6).c_str());
    std::fclose(feed);
  }
  if (!sn::bot_team_stop(team, error)) {
    std::fprintf(stderr, "%s\n", error.c_str());
    return 1;
  }
  std::printf("%s", sn::bot_team_report(team).c_str());
  if (!cfg.out.empty()) std::printf("bots: the match folder is %s\n", cfg.out.c_str());
  if (!entered && !team.seats.empty()) {
    const std::string why = team.seats[0]->c->refused();
    std::fprintf(stderr, "sebot: no bot got into %s: %s\n", cfg.server.c_str(),
                 why.empty() ? "the server did not let them in, or did not answer; next: secli "
                               "server info <its address>, and --game=<the game it plays>"
                             : why.c_str());
    return 1;
  }
  return 0;
}

// The process's end. A thread that sits in a read holds stdin's lock, and the C library's exit
// takes every stream's lock to flush it: from an open terminal or pipe the exit would wait for the
// next line typed. So the output is flushed here and the process ends at once.
int leave(int status) {
  if (!stdin_read) return status;
  std::fflush(stdout);
  std::fflush(stderr);
  std::_Exit(status);
}

int main(int argc, char** argv) {
  try {
    return leave(run(argc, argv));
  } catch (const std::exception& e) {
    std::fprintf(stderr,
                 "sebot: stopped by an error: %s; next: run it again, and report it "
                 "with the command line\n",
                 e.what());
    return leave(1);
  }
}
