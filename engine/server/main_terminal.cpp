// The dedicated server's terminal and its host of several servers, defined: the reader of the
// typed lines and keys, raw mode, the lines printed above the one being typed, each server's tag,
// and the servers of one process taking turns and routing typed lines by `@PORT`.
//
// ge:summary The dedicated server's terminal and the host of several servers on one process
// ge:keywords terminal raw-mode typed-lines sigterm sigint stop-signal clean-stop
// ge:keywords say tag host ports turn route at-port commands-file
// ge:skill net
// ge:test tests/server_core_test.cpp
#include <algorithm>
#include <atomic>
#include <csignal>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <thread>
#include <utility>

#if defined(_WIN32)
#include <io.h>
#else
#include <termios.h>
#include <unistd.h>
#endif

#include "server/main_internal.hpp"

namespace ge::server::main_detail {

int64_t wall_unix_us() {
  return static_cast<int64_t>(std::chrono::duration_cast<std::chrono::microseconds>(
                                  std::chrono::system_clock::now().time_since_epoch())
                                  .count());
}

// THE TERMINAL: lines typed on the server's own terminal, read on a thread of their own and run as
// the operator's console lines with the commands file's. One reader for the process, started by
// the first networked server whose input is a terminal it has in the foreground (a server started
// in the background, or with its input a pipe or a file, reads none); it ends at the input's end.
// Where the terminal can be edited (not Windows, `TERM` set and not `dumb`) it is put in raw mode
// and the reader hands over every key as it comes, for the editor (server/terminal.hpp).

// The editor while the terminal is raw (null otherwise): the sink and the game's lines put their
// line above the one being typed.
TermEdit* g_edit = nullptr;
// The console log (console_log.hpp) every printed line is copied to, and its prefix setting:
// each server's own, so one thread each when a process hosts several (`--ports`, the host below).
thread_local ConsoleLog g_log;
thread_local gn::PacketLog g_netlog;  // the packet log (net/packet_log.hpp) its sockets write to
thread_local const std::string* g_log_prefix = nullptr;
// What every line a hosted server prints starts with ("[27501] "); "" for a process's only server.
thread_local std::string g_tag;
thread_local std::function<void(std::string_view line, bool error)>* g_lines = nullptr;

namespace {

#if !defined(_WIN32)
termios g_cooked{};
bool g_raw = false;  // the terminal is raw: g_cooked puts it back
void terminal_restore() {
  if (g_raw) tcsetattr(STDIN_FILENO, TCSANOW, &g_cooked);
}
#else
void terminal_restore() {}
#endif

// A STOP SIGNAL (stop_signals): the first asks the servers to end as `quit` does, and a second
// ends the process at once.
std::atomic<bool> g_stop{false};
static_assert(std::atomic<bool>::is_always_lock_free);  // set inside a signal handler

extern "C" void ended_by_signal(int sig) {
  terminal_restore();
  std::signal(sig, SIG_DFL);
  std::raise(sig);
}
extern "C" void stopped_by_signal(int sig) {
  if (g_stop.exchange(true)) {
    ended_by_signal(sig);
    return;
  }
  std::signal(sig, stopped_by_signal);  // where a handler lasts for one signal
}

// `handler` for `sig`, unless whoever started the process had it ignored (nohup, a background
// shell).
void on_signal(int sig, void (*handler)(int)) {
  if (std::signal(sig, handler) == SIG_IGN) std::signal(sig, SIG_IGN);
}

// Raw mode (no line buffering, no echo; signals kept), undone at exit or by the signal that ends
// the process at once.
bool terminal_make_raw() {
#if defined(_WIN32)
  return false;
#else
  const char* term = std::getenv("TERM");
  if (term == nullptr || *term == 0 || std::strcmp(term, "dumb") == 0) return false;
  if (isatty(STDOUT_FILENO) == 0 || tcgetattr(STDIN_FILENO, &g_cooked) != 0) return false;
  termios raw = g_cooked;
  raw.c_lflag &= ~static_cast<tcflag_t>(ICANON | ECHO);
  raw.c_cc[VMIN] = 1;
  raw.c_cc[VTIME] = 0;
  if (tcsetattr(STDIN_FILENO, TCSANOW, &raw) != 0) return false;
  g_raw = true;
  std::atexit(terminal_restore);
  on_signal(SIGQUIT, ended_by_signal);
  return true;
#endif
}

// What the process's input has next, waited for: the bytes read, 0 or less at its end.
int read_input(char* to, unsigned size) {
#if defined(_WIN32)
  return _read(_fileno(stdin), to, size);
#else
  return static_cast<int>(read(STDIN_FILENO, to, size));
#endif
}

// The host's server on `port`, or the end of the list.
size_t host_find(const Host& h, int port) {
  return static_cast<size_t>(std::find(h.ports.begin(), h.ports.end(), port) - h.ports.begin());
}

// The servers and which one an untagged line goes to, for `@` alone.
std::string host_list(const Host& h) {
  std::string out = "servers:";
  for (size_t i = 0; i < h.ports.size(); i++) {
    out += " " + std::to_string(h.ports[i]);
    if (!h.running[i]) out += " (ended)";
    if (i == h.selected) out += " (typed lines go here)";
  }
  return out + "; @PORT picks one, @PORT LINE runs a line on one, @all LINE on every one";
}

}  // namespace

void stop_signals() {
  static std::once_flag once;
  std::call_once(once, [] {
    on_signal(SIGINT, stopped_by_signal);
    on_signal(SIGTERM, stopped_by_signal);
#if !defined(_WIN32)
    on_signal(SIGHUP, stopped_by_signal);
#endif
  });
}

bool stop_asked() { return g_stop.load(); }

bool terminal_ours() {
#if defined(_WIN32)
  return _isatty(_fileno(stdin)) != 0;
#else
  return isatty(STDIN_FILENO) != 0 && tcgetpgrp(STDIN_FILENO) == getpgrp();
#endif
}

TerminalLines& terminal_lines() {
  static TerminalLines* t = [] {
    auto* made = new TerminalLines;  // never freed: the reader may outlive every server
    made->raw = terminal_make_raw();
    std::thread([made] {
#if !defined(_WIN32)
      if (made->raw) {
        char c = 0;
        while (read(STDIN_FILENO, &c, 1) == 1) {
          const std::lock_guard<std::mutex> hold(made->m);
          made->lines.push_back(c);
        }
        return;
      }
#endif
      // The descriptor itself, never std::cin: a read waiting there holds the stream's lock, which
      // the process's exit waits for, so a server whose input stays open would never end.
      std::string line;
      char part[512];
      for (int got = 0; (got = read_input(part, sizeof part)) > 0;) {
        line.append(part, static_cast<size_t>(got));
        const size_t end = line.rfind('\n');
        if (end == std::string::npos) continue;
        const std::lock_guard<std::mutex> hold(made->m);
        made->lines.append(line, 0, end + 1);
        line.erase(0, end + 1);
      }
      if (line.empty()) return;
      const std::lock_guard<std::mutex> hold(made->m);
      made->lines += line + "\n";
    }).detach();
    return made;
  }();
  return *t;
}

// A line printed on the terminal, above the line being typed when there is one.
void terminal_print(const std::string& head, std::string_view line) {
  if (g_log.file != nullptr) {
    const std::time_t t = std::time(nullptr);
    std::tm now{};
#if defined(_WIN32)
    localtime_s(&now, &t);
#else
    localtime_r(&t, &now);
#endif
    console_log_line(g_log, g_log_prefix != nullptr ? *g_log_prefix : "", line, now);
  }
  if (g_lines != nullptr) {
    (*g_lines)(head + std::string(line), false);
    return;
  }
  if (g_edit == nullptr) {
    std::printf("%s%s%.*s\n", g_tag.c_str(), head.c_str(), static_cast<int>(line.size()),
                line.data());
    return;
  }
  std::printf("%s%s%s%.*s\n%s", term_hide().c_str(), g_tag.c_str(), head.c_str(),
              static_cast<int>(line.size()), line.data(), term_redraw(*g_edit).c_str());
}

// A server's own line to `out` (stdout or stderr), printf's way: as it stands for a process's only
// server, each line after the server's tag when the process hosts several.
#if defined(__GNUC__)
__attribute__((format(printf, 2, 3)))
#endif
void say(FILE* out, const char* format, ...) {
  va_list args;
  va_start(args, format);
  if (g_lines != nullptr) {  // a hosted run's: each whole line handed to its host
    va_list copy;
    va_copy(copy, args);
    // NOLINTNEXTLINE(clang-analyzer-valist.Uninitialized): va_copy above
    const int size = std::vsnprintf(nullptr, 0, format, copy);
    va_end(copy);
    std::string text(static_cast<size_t>(std::max(size, 0)) + 1, '\0');
    std::vsnprintf(text.data(), text.size(), format, args);
    va_end(args);
    text.pop_back();
    size_t at = 0;
    while (at < text.size()) {
      size_t end = text.find('\n', at);
      if (end == std::string::npos) end = text.size();
      (*g_lines)(std::string_view(text).substr(at, end - at), out == stderr);
      at = end + 1;
    }
    return;
  }
  if (g_tag.empty()) {
    // NOLINTNEXTLINE(clang-analyzer-valist.Uninitialized): va_start above
    std::vfprintf(out, format, args);
    va_end(args);
    return;
  }
  va_list copy;
  va_copy(copy, args);
  // NOLINTNEXTLINE(clang-analyzer-valist.Uninitialized): va_copy above
  const int size = std::vsnprintf(nullptr, 0, format, copy);
  va_end(copy);
  std::string text(static_cast<size_t>(std::max(size, 0)) + 1, '\0');
  std::vsnprintf(text.data(), text.size(), format, args);
  va_end(args);
  text.pop_back();
  std::string tagged;
  bool line_start = true;
  for (const char ch : text) {
    if (line_start && ch != '\n') tagged += g_tag;
    tagged += ch;
    line_start = ch == '\n';
  }
  std::fputs(tagged.c_str(), out);
}

// THE HOST OF SEVERAL SERVERS (`--ports=27500,27501`): one process, one server a port, each with
// its own console, settings (its own `servers/<port>.cfg` over the shared server.cfg), sockets,
// match and recordings, each run by `run` on a thread of its own. They take turns: a server holds
// `turn` while it runs a frame and lets it go only while it waits for its next one
// (host_sleep_until), so no two ever run game code at once and nothing the games share needs a
// lock of its own. The terminal is read by one of them (the first still running) and its lines
// routed by `@PORT` (host_route).
Host* g_host = nullptr;
thread_local size_t g_index = 0;  // this thread's server in the host

// Waits for `due`, letting the other servers of the host run their frames meanwhile.
void host_sleep_until(std::chrono::steady_clock::time_point due) {
  if (g_host == nullptr) {
    std::this_thread::sleep_until(due);
    return;
  }
  g_host->turn.unlock();
  std::this_thread::sleep_until(due);
  g_host->turn.lock();
}

// A line typed at the terminal (by the server that reads it), routed: `@` lists the servers,
// `@PORT` picks the one untagged lines go to, `@PORT LINE` runs LINE on that one, `@all LINE` on
// every one, and an untagged line goes to the one picked. Returns the line to run here ("" none).
std::string host_route(Host& h, console::Console& con, const std::string& line) {
  size_t at = line.find_first_not_of(" \t");
  if (at == std::string::npos || line[at] != '@') {
    if (h.selected == g_index) return line;
    h.inbox[h.selected].push_back(line);
    return "";
  }
  const size_t word_end = line.find_first_of(" \t", at);
  const std::string word =
      line.substr(at + 1, word_end == std::string::npos ? std::string::npos : word_end - at - 1);
  const size_t rest_at =
      word_end == std::string::npos ? std::string::npos : line.find_first_not_of(" \t", word_end);
  std::string rest = rest_at == std::string::npos ? "" : line.substr(rest_at);
  if (word.empty()) {
    con.print(host_list(h));
    return "";
  }
  if (word == "all") {
    for (size_t i = 0; i < h.ports.size(); i++)
      if (i != g_index && h.running[i]) h.inbox[i].push_back(rest);
    return rest;
  }
  int port = word.size() <= 5 ? 0 : -1;
  for (const char ch : word)
    if (port >= 0) port = ch >= '0' && ch <= '9' ? port * 10 + (ch - '0') : -1;
  const size_t i = port > 0 ? host_find(h, port) : h.ports.size();
  if (i == h.ports.size() || !h.running[i]) {
    con.print("@" + word + ": no server of this process runs on that port; " + host_list(h));
    return "";
  }
  if (rest.empty()) {
    h.selected = i;
    con.print("typed lines now go to the server on port " + std::to_string(port));
    return "";
  }
  if (i == g_index) return rest;
  h.inbox[i].push_back(rest);
  return "";
}

// A commands file's lines for this server: `@PORT LINE` only on that port, `@all LINE` and an
// untagged line on every server of the host.
std::string host_mine(const Host& h, const std::string& lines) {
  std::string out;
  size_t at = 0;
  while (at < lines.size()) {
    size_t end = lines.find('\n', at);
    if (end == std::string::npos) end = lines.size();
    std::string line = lines.substr(at, end - at);
    at = end + 1;
    const size_t start = line.find_first_not_of(" \t");
    if (start != std::string::npos && line[start] == '@') {
      const size_t sp = line.find_first_of(" \t", start);
      const std::string word = line.substr(start + 1, sp == std::string::npos ? 0 : sp - start - 1);
      if (sp == std::string::npos) continue;
      if (word != "all" && word != std::to_string(h.ports[g_index])) continue;
      line = line.substr(sp + 1);
    }
    out += line + "\n";
  }
  return out;
}

std::string terminal_typed(TerminalLines& t) {
  const std::lock_guard<std::mutex> hold(t.m);
  return std::exchange(t.lines, std::string());
}

}  // namespace ge::server::main_detail
