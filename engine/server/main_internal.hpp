// The dedicated server's process, its parts shared by the files that define it (main.cpp,
// main_terminal.cpp, main_run.cpp, main_run_loop.cpp); not a public header.
//
// ge:summary The dedicated server's process parts: the terminal, the host, one server's run
// ge:keywords server-run run-loop terminal host ports say wall-clock main-detail
// ge:skill net
// ge:test tests/server_core_test.cpp
#pragma once

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

#include "console/commands_file.hpp"
#include "net/front_link.hpp"
#include "net/packet_log.hpp"
#include "net/rates.hpp"
#include "net/transport.hpp"
#include "server/accounts.hpp"
#include "server/admin.hpp"
#include "server/autorecord.hpp"
#include "server/console_log.hpp"
#include "server/demo_master.hpp"
#include "server/error_storm.hpp"
#include "server/hand_record.hpp"
#include "server/main.hpp"
#include "server/order.hpp"
#include "server/record.hpp"
#include "server/router.hpp"
#include "server/server.hpp"
#include "server/spectators.hpp"
#include "server/terminal.hpp"

namespace ge::server::main_detail {

namespace gn = ge::net;

inline std::vector<std::string> split_commas(const std::string& s) {
  std::vector<std::string> out;
  size_t at = 0;
  while (at <= s.size()) {
    size_t end = s.find(',', at);
    if (end == std::string::npos) end = s.size();
    if (end > at) out.push_back(s.substr(at, end - at));
    at = end + 1;
  }
  return out;
}

inline std::string joined(const std::vector<std::string>& parts) {
  std::string out;
  for (const std::string& p : parts) out += (out.empty() ? "" : ",") + p;
  return out;
}

// The wall clock in microseconds since the Unix epoch.
int64_t wall_unix_us();

// THE TERMINAL (main_terminal.cpp): lines typed on the server's own terminal, read on a thread of
// their own; whole lines, or the raw keys when `raw`.
struct TerminalLines {
  std::mutex m;
  std::string lines;
  bool raw = false;
};

// The editor while the terminal is raw (null otherwise).
extern TermEdit* g_edit;
// Each server's own console log, packet log, log prefix setting and line tag ("[27501] ").
extern thread_local ConsoleLog g_log;
extern thread_local gn::PacketLog g_netlog;
extern thread_local const std::string* g_log_prefix;
// What the console log puts before each line: the local date and time.
inline const std::string kConsoleLogPrefix = "[%Y-%m-%d %H:%M] ";
extern thread_local std::string g_tag;
// A HOSTED RUN's printed lines (hosted.hpp): while set on this thread, `say` and `terminal_print`
// hand each whole line here (true for an error) instead of writing it to the terminal.
extern thread_local std::function<void(std::string_view line, bool error)>* g_lines;

// STOPPED BY A SIGNAL: from the first call on, the first interrupt, terminate or hang-up signal the
// process gets is kept for its servers (`stop_asked`), each of which then ends as `quit` ends it:
// the players told, the recordings finished. A second one ends the process at once. A signal
// ignored when the process started stays ignored.
void stop_signals();
bool stop_asked();

// Whether the process's input is a terminal in the foreground.
bool terminal_ours();
// The one reader of the terminal, started on the first call.
TerminalLines& terminal_lines();
// A line printed on the terminal, above the line being typed when there is one.
void terminal_print(const std::string& head, std::string_view line);
// What the terminal sent since the last call.
std::string terminal_typed(TerminalLines& t);

// A server's own line to `out`, printf's way, each line after the server's tag when the process
// hosts several.
#if defined(__GNUC__)
__attribute__((format(printf, 2, 3)))
#endif
void say(FILE* out, const char* format, ...);

// THE HOST OF SEVERAL SERVERS (`--ports=27500,27501`): one server a port, each on a thread of its
// own, taking turns: a server holds `turn` while it runs a frame (main_terminal.cpp).
struct Host {
  std::mutex turn;
  std::vector<int> ports;                       // one server each, in the order given
  std::vector<std::vector<std::string>> inbox;  // lines for each server, run at its next poll
  std::vector<bool> running;
  size_t terminal = 0;  // the server that reads the terminal (the first still running)
  size_t selected = 0;  // the server an untagged typed line goes to
  bool history_loaded = false;
  TermEdit edit;  // the terminal's editor, kept across the servers that read it
};
extern Host* g_host;
extern thread_local size_t g_index;  // this thread's server in the host

// Waits for `due`, letting the other servers of the host run their frames meanwhile.
void host_sleep_until(std::chrono::steady_clock::time_point due);
// A typed line routed by `@PORT`; returns the line to run here ("" none).
std::string host_route(Host& h, console::Console& con, const std::string& line);
// A commands file's lines for this server.
std::string host_mine(const Host& h, const std::string& lines);

// ONE SERVER'S SETTINGS AND CONSOLE, as a process (or a hosted run) keeps them for its whole run:
// the console with the clock's macros and `macrolist`, its lines through `terminal_print`, the
// administrator's features, the layers and the command line read (main.cpp). Not movable: the
// console's commands hold the settings by reference.
struct ServerProcess {
  ServerProcess() = default;
  ServerProcess(const ServerProcess&) = delete;
  ServerProcess& operator=(const ServerProcess&) = delete;
  // -1 to go on to the run, else the exit code (0 after `--explain` printed, 1 refused).
  int configure(const std::vector<std::string>& args, const ServerGame& game,
                const console::ManualInfo& manual);

  console::Console con{true};
  ServerConfig c;
  ServerCfg cfg;
  AdminFeatures admin;
  OrderFeatures order;
  Features features;
};

// ONE SERVER'S RUN, from its sockets to its end: what `run` kept as locals, as members, so its
// parts live in two files: the opening, the recordings and the console's commands (main_run.cpp),
// the frame loop and the end (main_run_loop.cpp).
struct ServerRun {
  ServerRun(const ServerGame& game_in, console::Console& con_in, ServerConfig& c_in,
            ServerCfg& cfg_in, Features& features_in)
      : game(game_in),
        con(con_in),
        c(c_in),
        cfg(cfg_in),
        features(features_in),
        good_ip(c_in.ip),
        good_port(c_in.port) {}

  // The sockets, the accounts, the match and the recordings opened: -1 to go on, else the exit
  // code.
  int open();
  // The commands the console has while the server runs (`mod`, `serverrecord`, `quit`, ...).
  void add_commands();
  // `--manual`: every command and setting registered, written as the manual's source.
  int write_manual();
  // The frames until the end, then everything closed; the exit code. Its parts, which a hosted
  // run (hosted.cpp) calls from its host's frame instead: `loop_begin` (the commands file, the
  // terminal unless hosted, the banner), `frame_due` (the next frame's due time on the wall
  // clock, at the game's speed), `pace` (the hitch line and the catch-up clamp for a frame that
  // began at `began`), `frame` (one frame: -1 to go on, -2 ended well, so `loop_end` follows,
  // else the exit code with everything closed) and `loop_end` (the end, everything closed).
  int loop();
  void loop_begin();
  std::chrono::steady_clock::time_point frame_due() const;
  void pace(std::chrono::steady_clock::time_point began);
  int frame();
  int loop_end();

  void close_all();
  void rec_write();
  void tv_open();  // the TV on its port, for the game's viewers and for browsers
  void tv_off();
  void master_say();
  void master_keep(const std::string& path);
  void match_write();
  void match_done();
  void match_frame();
  void match_stop();
  bool hand_end(std::string& said);
  void ask_quit(const console::Args& a, bool restart);
  void hand_stop();
  // Every recording that is open closed with the match as it stands; again does nothing.
  void close_recordings();
  void edit_off();
  bool switch_mods();
  void print_lines();
  void log_check();

  // BEHIND A FRONT (`--scale`, scale_run.hpp): what sets this server apart from its game's others
  // (its name, its TV's port, its logs' names), then the report and the front's lines each frame.
  void front_settings();
  void front_frame();

  // The members are ordered to pack (largest alignment first, the flags last).
  const ServerGame& game;
  console::Console& con;
  ServerConfig& c;
  ServerCfg& cfg;
  Features& features;
  int64_t router_now = 0;  // the server's clock at its last frame
  // The frame loop's state, kept between `frame` calls.
  int64_t n = 0;              // the frames run
  int64_t frames = 0;         // `--for`'s frames (0: until stopped)
  int64_t status_frames = 0;  // a status line every this many frames
  int64_t poll_frames = 1;    // the commands file, the typed lines and the map change, this often
  uint64_t created_seen = 0;  // ServerCfg::sets at the last created-settings sync
  TakenSettings taken;        // the settings the running server last took (server_take_settings)
  std::chrono::steady_clock::time_point start;       // the next frame's due on the wall clock
  std::chrono::steady_clock::time_point began_run;   // when the loop began, for the end line
  std::chrono::steady_clock::time_point last_began;  // when the previous frame began
  std::string map_seen;                              // the map sv_mapcmd last ran after
  TerminalLines* terminal = nullptr;
  TermEdit* edit_at = &own_edit;
  ErrorStorm storm_watch;  // recoverable errors in a row (error_storm.hpp)
  std::vector<std::string> master_lines;
  std::vector<std::string> asked;
  std::vector<std::string> printed;  // the game's console lines of one frame
  std::string error;
  std::string match_path;
  std::string quit_reason;  // the words after the command, joined by single spaces
  std::string good_ip;      // `net_restart`: the last address that opened (good_port its port)
  std::string history_file;
  std::filesystem::path game_dir;  // what the server writes: kept_dir of the base game
  // The commands file, the terminal and its editor (`terminal`, `edit_at`, `own_edit`, `edit_on`;
  // set as the loop starts).
  console::CommandsFile commands;
  // `$net_uprate` and `$net_dnrate`: the bytes a second sent and received.
  gn::Rates rates;
  SeriesKeeper lineups;  // kept across map and mod changes: a clan fight spans maps
  TermEdit own_edit;
  // The link to the process that holds this server's public port; null when it has a port to
  // itself.
  std::unique_ptr<gn::FrontLink> front;
  gn::Transport sock;
  gn::Transport lan;
  gn::Transport tv_sock;
  // THE RECORDING: the stream's bytes written as each block closes, so a server stopped hard
  // keeps every whole second before it; the same bytes feed the server's own TV (spectators.hpp).
  Recording rec;
  // EVERY MATCH KEPT (autorecord.hpp): with sv_autorecord, each match to its own file under the
  // game folder's demos/, written as it goes; with 1, a match with the last one's line-up joins it
  // in one demo series.
  MatchRecorder matches;
  std::ofstream rec_out;
  std::ofstream match_out;
  RouterKeep router;  // sv_open_port: the forward on the home router, a socket of its own
  // `serverrecord <name>` and `serverstop` (hand_record.hpp): the operator's own recording.
  HandRecording hand;
  // SENT TO A DEMO MASTER (demo_master.hpp): with sv_demo_master, each finished recording goes to
  // that hub's archive, signed with this server's key.
  DemoMaster demo_master;
  ServerTv tv;
  ServerAccounts accounts;
  Server s;
  int good_port = 0;
  bool have_lan = false;
  bool want_tv = false;
  // THE CONSOLE AT RUN TIME: `mod` asks for a switch (`asked`), made between frames (the layers
  // are read again outside the console's own run).
  bool switch_asked = false;
  // `quit [reason]` and `recycle [reason]`: the server ends after this frame.
  bool quit_asked = false;
  bool quit_restart = false;
  bool edit_on = false;
  bool hosted = false;  // stepped by another program (hosted.hpp): no terminal, no sleeping
};

// One server's run (main_run.cpp).
int run(const ServerGame& game, console::Console& con, ServerConfig& c, ServerCfg& cfg,
        Features& features);

}  // namespace ge::server::main_detail
