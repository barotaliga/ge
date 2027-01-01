// One dedicated server's frame loop, defined: the terminal and its editor, the frames paced at the
// game's speed, the console lines, the errors, the map's commands, the recordings each frame, the
// status lines, then the end: the TV drained, the recording and the input log written.
//
// ge:summary One dedicated server's frame loop and its end
// ge:keywords run-loop realtime pace hitch status digest mod-switch fatal-error input-log
// ge:skill net
// ge:test tests/server_core_test.cpp
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "console/commands_file.hpp"
#include "core/num.hpp"
#include "loop/game_speed.hpp"
#include "net/address.hpp"
#include "net/net_commands.hpp"
#include "net/packet_log.hpp"
#include "net/rates.hpp"
#include "net/udp_socket.hpp"
#include "server/accounts.hpp"
#include "server/admin.hpp"
#include "server/autorecord.hpp"
#include "server/console_log.hpp"
#include "server/demo_folder.hpp"
#include "server/demo_master.hpp"
#include "server/error_storm.hpp"
#include "server/hand_record.hpp"
#include "server/macros.hpp"
#include "server/main_internal.hpp"
#include "server/net_restart.hpp"
#include "server/pace.hpp"
#include "server/pov_record.hpp"
#include "server/record.hpp"
#include "server/router.hpp"
#include "server/spectators.hpp"
#include "server/terminal.hpp"

namespace ge::server::main_detail {

namespace {

// Whether another server of the host still runs (it keeps the terminal when this one ends).
bool others_running() {
  if (g_host == nullptr) return false;
  for (size_t i = 0; i < g_host->running.size(); i++)
    if (i != g_index && g_host->running[i]) return true;
  return false;
}

}  // namespace

void ServerRun::edit_off() {
  TermEdit& edit = *edit_at;
  console_log_close(g_log);
  gn::packet_log_close(g_netlog);
  if (!edit_on || g_edit == nullptr || others_running()) return;
  g_edit = nullptr;
  std::fputs(term_hide().c_str(), stdout);
  term_history_save(edit, history_file, c.con_history);
}

bool ServerRun::switch_mods() {
  switch_asked = false;
  std::string why;
  const std::vector<std::string> was = cfg.mods;
  if (!server_switch_mods(con, cfg, c, asked, why)) {
    say(stdout, "mod: not switched: %s\n", why.c_str());
    return true;
  }
  if (rec.open) {
    record_finish(rec, s);
    rec_write();
    if (rec_out.is_open()) {
      rec_out.close();
      say(stdout, "recording: %s ended at the mod switch\n", c.record.c_str());
    }
    if (tv.on) {
      server_tv_end(tv);
      say(stdout,
          "tv: the broadcast ended at the mod switch; spectators join again to watch the "
          "next match\n");
    }
  }
  match_stop();
  hand_stop();
  matches = MatchRecorder{};  // the next match is looked for from the new map's start
  server_close(s);
  sync_created(con, c, game, nullptr);
  const auto open = [&] {
    return server_open(s, game, c, c.offline ? nullptr : &sock, have_lan ? &lan : nullptr, why);
  };
  if (!open()) {
    // A folder that isn't there, or one the game cannot run: the server stays up on the mods it
    // had, for one mistyped word must not end it.
    say(stdout, "mod: %s did not start: %s\n",
        cfg.mods.empty() ? "the base game" : joined(cfg.mods).c_str(), why.c_str());
    if (!server_switch_mods(con, cfg, c, was, why)) {
      say(stderr, "%s: the mods before did not come back: %s\n", game.binary, why.c_str());
      return false;
    }
    sync_created(con, c, game, nullptr);
    if (!open()) {
      say(stderr, "%s: the match did not restart under the mods before either: %s\n", game.binary,
          why.c_str());
      return false;
    }
  }
  std::string read;
  for (const std::string& f : cfg.read) read.append(read.empty() ? "" : " ").append(f);
  say(stdout, "mod: %s (read %s); the match restarts\n%s\n",
      cfg.mods.empty() ? "none, the base game alone" : joined(cfg.mods).c_str(),
      read.empty() ? "no cfg file" : read.c_str(), server_banner(s).c_str());
  if (want_tv) {  // a new match on a new broadcast, the TV's port kept
    server_tv_close(tv, s.now_us);
    rec = Recording{};
    if (record_begin(rec, s, why)) {
      server_tv_open(tv, s, tv_sock);
      rec_write();
    } else {
      say(stderr, "%s: the TV is off for this match: %s\n", game.binary, why.c_str());
    }
  }
  std::fflush(stdout);
  return true;
}

void ServerRun::print_lines() {
  if (game.console_lines == nullptr || s.state == nullptr) return;
  printed.clear();
  game.console_lines(s.state, printed);
  for (std::string& line : printed) {
    while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) line.pop_back();
    terminal_print("", line);
    features_log(features, line);
  }
  if (!printed.empty()) std::fflush(stdout);
}

void ServerRun::log_check() {
  std::string said;
  const std::string folder =
      con.search_path().empty()
          ? (std::filesystem::path(c.root.empty() ? "." : c.root) / game.base_dir).string()
          : con.search_path().front().string();
  console_log_update(g_log, c.con_logfile, folder, c.con_logfile_name, 0, said);
  if (!gn::packet_log_update(g_netlog, c.net_log, folder, c.net_log_name, 0, said)) {
    con.cvars().set("net_log", "0", console::Source::code);
    g_netlog.mode = 0;
  }
  sock.log = g_netlog.file != nullptr ? &g_netlog : nullptr;
  lan.log = sock.log;
  if (said.empty()) return;
  said.pop_back();  // each line ends in a newline; print adds the last
  con.print(said);
}

void ServerRun::loop_begin() {
  if (!hosted) stop_signals();
  // The commands file (`--commands`, console/commands_file.hpp): its present lines are old.
  commands = console::commands_file_open(c.commands);
  terminal = hosted || c.offline || !terminal_ours() ? nullptr : &terminal_lines();
  // The editor over a raw terminal, its history read from the base game folder.
  history_file =
      (std::filesystem::path(c.root.empty() ? "." : c.root) / game.base_dir / ".syshistory")
          .string();
  // A host's servers share one editor, read by whichever of them reads the terminal now.
  edit_at = g_host != nullptr ? &g_host->edit : &own_edit;
  TermEdit& edit = *edit_at;
  edit_on = terminal != nullptr && terminal->raw;
  if (edit_on && (g_host == nullptr || !g_host->history_loaded)) {
    if (g_host != nullptr) g_host->history_loaded = true;
    term_history_load(edit, history_file, c.con_history);
    g_edit = &edit;
    std::fputs(term_redraw(edit).c_str(), stdout);
    std::fflush(stdout);
  }
  poll_frames = std::max<int64_t>(1, static_cast<int64_t>(core::num::round(0.25 / s.frame_s)));

  char span[32] = "until stopped";
  if (c.seconds > 0) std::snprintf(span, sizeof span, "%g s", c.seconds);
  say(stdout, "%s, %s\n", server_banner(s).c_str(), span);
  std::fflush(stdout);

  frames = static_cast<int64_t>(core::num::round(c.seconds / s.frame_s));
  status_frames = static_cast<int64_t>(core::num::round(c.status_every / s.frame_s));
  // The next frame's due: a step at the game's speed each frame, and the catch-up clamp
  // (pace.hpp).
  start = std::chrono::steady_clock::now();
  last_began = start;
  began_run = start;
  // The console log brought to its settings each frame (a change closes and opens it again).
  g_log_prefix = &kConsoleLogPrefix;
  created_seen = cfg.sets;
  server_take_settings(s, c, con.cvars(), taken);  // noted: the server opened with them
}

std::chrono::steady_clock::time_point ServerRun::frame_due() const {
  // Each frame one step of game time after the last, at the game's speed (`timescale`,
  // loop/game_speed.hpp); at 1, start + n steps.
  if (n == 0) return start;
  return start + std::chrono::duration_cast<std::chrono::steady_clock::duration>(
                     std::chrono::duration<double>(loop::wall_seconds(c.speed, s.frame_s)));
}

void ServerRun::pace(std::chrono::steady_clock::time_point began) {
  start = frame_due();
  // Late: a long gap since the last frame warns, and more than the catch-up's worth of missed
  // frames is skipped rather than run back to back (pace.hpp).
  const PaceCheck check =
      pace_check(n == 0 ? 0.0 : std::chrono::duration<double>(began - last_began).count(),
                 std::chrono::duration<double>(began - start).count());
  last_began = began;
  if (check.hitch_ms > 0) con.print(hitch_line(check.hitch_ms));
  if (check.skip_s > 0) {
    start += std::chrono::duration_cast<std::chrono::steady_clock::duration>(
        std::chrono::duration<double>(check.skip_s));
  }
}

int ServerRun::loop() {
  loop_begin();
  for (;;) {
    if (c.realtime) {
      host_sleep_until(frame_due());
      pace(std::chrono::steady_clock::now());
    }
    if (const int code = frame(); code != -1) return code == -2 ? loop_end() : code;
  }
}

int ServerRun::frame() {
  if (c.seconds != 0 && n >= frames) return -2;
  TermEdit& edit = *edit_at;
  const auto reads_terminal = [] { return g_host == nullptr || g_host->terminal == g_index; };
  log_check();
  // What the console set since the last frame, told to the game: a created setting or a rule as its
  // line, the core's own settings whole, a refused one put back (server_follow_console).
  if (cfg.sets != created_seen) {
    created_seen = cfg.sets;
    if (const std::string why = server_follow_console(s, con, c, taken); !why.empty())
      con.print(why);
  }
  s.config.bots_rest = c.bots_rest;  // read each frame, as the console may change it
  s.config.speed = c.speed;          // the status record's `timescale` (server_public_status)
  if (const std::string said =
          pov_sync(s, c.demo_pov, std::filesystem::path(c.root) / game.base_dir);
      !said.empty())
    con.print(said);
  const bool was_resting = s.resting;
  server_frame(s);
  print_lines();
  if (s.resting != was_resting)  // sv_bots_rest: only bots on, or a person back
    con.print(s.resting ? "Only bots are left, so the match rests until a player joins."
              : game.people != nullptr && game.people(s.state) > 0
                  ? "A player is on: the match goes on."
                  : "The match no longer rests.");
  router_now = s.now_us;  // sv_open_port: the home router asked to forward the game port
  router_keep(router, c.offline || c.open_port == 0 ? 0 : static_cast<uint16_t>(c.port), c.gateway,
              router_now);
  for (const std::string& line : router.r.said) con.print(line);
  router.r.said.clear();
  // A recoverable error the game raised: its players dropped, or the process ended with it.
  if (game.drop_error != nullptr && s.state != nullptr) {
    std::string e = game.drop_error(s.state);
    // The fourth in a row, each close behind the last, is fatal whatever sv_fatalerror says.
    const bool storm =
        !e.empty() &&
        error_storm(storm_watch, std::chrono::duration_cast<std::chrono::microseconds>(
                                     std::chrono::steady_clock::now().time_since_epoch())
                                     .count());
    if (storm) e += " (" + std::to_string(kStormErrors) + " errors in a row)";
    if (!e.empty() && (c.fatal_errors != 0 || storm)) {
      if (game.crash != nullptr) game.crash(s.state, "Server fatal crashed: " + e + "\n");
      if (g_log.file != nullptr) {
        std::fputs(("FATAL: " + e + "\n").c_str(), g_log.file);
      }
      edit_off();
      say(stderr, "********************\nFATAL: %s\n********************\n", e.c_str());
      tv_off();
      server_close(s);
      close_all();
      return 1;
    }
    if (!e.empty()) {
      con.print("********************\nERROR: " + e + "\n********************");
      if (game.crash != nullptr) game.crash(s.state, "Server crashed: " + e + "\n");
      std::fflush(stdout);
    }
  }
  // At each map change, seen within a quarter of a second: the seats an `sv_maxclients` waiting
  // asks for, then sv_mapcmd.
  if (n % poll_frames == 0 && server_map_loaded(s, map_seen)) {
    if (const std::string seats = server_seats_at_map(s, con.cvars()); !seats.empty())
      con.print(seats);
    if (!c.mapcmd.empty()) con.execute(c.mapcmd);
    std::fflush(stdout);
  }
  if (edit_on && reads_terminal()) {  // every key as it comes, each finished line run
    const std::string keys = terminal_typed(*terminal);
    std::string shown;
    std::vector<std::string> done;
    edit.mode = c.con_tab_mode;
    edit.threshold = std::max(c.con_tab_threshold, 1);
    for (const char k : keys) term_feed(edit, con, k, shown, done);
    if (!shown.empty()) {
      std::fputs(shown.c_str(), stdout);
      std::fflush(stdout);
    }
    for (const std::string& line : done) {
      // A host's typed line goes to the server it names (`@PORT`, host_route).
      const std::string here = g_host != nullptr ? host_route(*g_host, con, line) : line;
      if (!here.empty()) con.execute(here);
      std::fflush(stdout);
    }
  }
  if ((hosted || !commands.path.empty() || (terminal != nullptr && !edit_on) ||
       g_host != nullptr) &&
      n % poll_frames == 0) {
    std::string lines = console::commands_added(commands);
    if (g_host != nullptr) lines = host_mine(*g_host, lines);
    if (terminal != nullptr && !edit_on && reads_terminal()) {
      const std::string typed = terminal_typed(*terminal);
      if (g_host == nullptr) {
        lines += typed;
      } else {
        size_t at = 0;
        while (at < typed.size()) {
          size_t end = typed.find('\n', at);
          if (end == std::string::npos) end = typed.size();
          const std::string here = host_route(*g_host, con, typed.substr(at, end - at));
          if (!here.empty()) lines += here + "\n";
          at = end + 1;
        }
      }
    }
    if (g_host != nullptr) {  // what the terminal's server routed here
      for (const std::string& line : g_host->inbox[g_index]) lines += line + "\n";
      g_host->inbox[g_index].clear();
    }
    if (!lines.empty()) {
      con.execute(lines);
      std::fflush(stdout);
    }
    if (switch_asked && !switch_mods()) {
      edit_off();
      tv_off();
      server_close(s);
      close_all();
      return 1;
    }
  }
  if (rec.open) {
    record_frame(rec, s);
    rec_write();
  }
  hand_record_frame(hand, s);
  if (!hand.path.empty() && demo_full(demo_folder(s.config), hand.rec.bytes.size())) {
    std::string said;  // sv_demo_maxsize: the operator's recording ends there too
    hand_end(said);
    say(stdout, "serverrecord: passed sv_demo_maxsize; %s\n", said.c_str());
  }
  if (!c.offline) gn::rates_step(rates, static_cast<double>(s.now_us) / 1e6, sock, 0, 3);
  match_frame();
  demo_master_set(demo_master, c.demo_master, game_dir, master_lines);
  demo_master_take(demo_master, game.recording_done, s.state, master_lines);
  demo_master_update(demo_master, static_cast<double>(wall_unix_us()) / 1e6,
                     wall_unix_us() / 1000000, master_lines);
  master_say();
  if (!hosted && !quit_asked && stop_asked()) {
    say(stdout, "stopped by a signal: the server ends as quit ends it (again: at once)\n");
    quit_asked = true;
    quit_restart = false;
    quit_reason.clear();
  }
  if (quit_asked) {
    close_recordings();  // while the players are still on: a game's farewell may drop them
    if (game.quit != nullptr && s.state != nullptr) game.quit(s.state, quit_reason, quit_restart);
    print_lines();  // what the game said as it ended
    return -2;
  }
  server_accounts_update(accounts, wall_unix_us());
  server_accounts_reports(accounts, s, wall_unix_us());
  if (status_frames > 0 && (n + 1) % status_frames == 0) {
    const std::string watching = server_tv_status(tv);
    say(stdout, "%s%s%s\n", server_status(s).c_str(), watching.empty() ? "" : " ",
        watching.c_str());
    std::fflush(stdout);
  }
  n++;
  return -1;
}

int ServerRun::loop_end() {
  const double wall =
      std::chrono::duration<double>(std::chrono::steady_clock::now() - began_run).count();
  const double step = s.frame_s;
  say(stdout, "done: %lld frames, server time %.3f s, wall %.2f s, digest %016llx\n",
      static_cast<long long>(s.frame), server_time(s), wall,
      static_cast<unsigned long long>(server_digest(s)));
  int code = 0;
  close_recordings();
  if (tv.on) {
    // The spectators are sent the end of the match: the TV runs on past the last frame until
    // every one has it, or the delay and 2 s more have gone.
    server_tv_end(tv);
    const int64_t until =
        s.now_us + static_cast<int64_t>(core::num::round((c.tv_delay_s + 2) * 1e6));
    const auto drained = [&] {
      for (const tv::Viewer& v : tv.host.tv.viewers)
        if (v.greeted && !v.files_only && !v.ended) return false;
      return true;
    };
    const auto step_us = static_cast<int64_t>(core::num::round(step * 1e6));
    int64_t at = s.now_us;
    const auto from = std::chrono::steady_clock::now();
    while (at < until && !drained()) {
      at += step_us;
      if (c.realtime) host_sleep_until(from + std::chrono::microseconds(at - s.now_us));
      server_tv_frame(tv, {}, at);
    }
    say(stdout, "tv: the match's end sent to %lld spectators\n",
        static_cast<long long>(server_tv_watching(tv)));
    server_tv_close(tv, at);
  }
  tv_off();
  if (rec_out.is_open()) {
    rec_out.close();
    if (!rec_out) {
      say(stderr, "%s: the recording %s was cut short: check the disk\n", game.binary,
          c.record.c_str());
      code = 1;
    } else {
      say(stdout, "recording: %s (%zu bytes, %lld frames)\n", c.record.c_str(), rec.bytes.size(),
          static_cast<long long>(s.frame));
    }
  }
  if (!c.log.empty()) {
    std::vector<uint8_t> bytes;
    if (!game.save_log || !game.save_log(s.state, bytes, error)) {
      say(stderr, "%s: no input log to write: %s\n", game.binary,
          game.save_log ? error.c_str() : "this game keeps none");
      code = 1;
    } else {
      std::ofstream out(c.log, std::ios::binary);
      out.write(reinterpret_cast<const char*>(bytes.data()),
                static_cast<std::streamsize>(bytes.size()));
      if (!out) {
        say(stderr, "%s: cannot write %s: check the directory\n", game.binary, c.log.c_str());
        code = 1;
      } else {
        say(stdout, "input log: %s (%zu bytes); replay it with --replay=%s\n", c.log.c_str(),
            bytes.size(), c.log.c_str());
      }
    }
  }
  edit_off();
  server_close(s);
  close_all();
  return code;
}

}  // namespace ge::server::main_detail
