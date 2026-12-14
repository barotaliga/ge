// A hosted run, defined: the dedicated server's own settings and run (main.cpp's ServerProcess,
// main_run.cpp's and main_run_loop.cpp's ServerRun) opened and stepped from another program's
// frame, every printed line handed to that program.
//
// ge:summary A game's dedicated server run hosted in another program, defined
// ge:keywords hosted-run hosted-server step printed-lines one-per-process
// ge:skill net
// ge:test tests/server_hosted_test.cpp
#include "server/hosted.hpp"

#include <atomic>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "server/main_internal.hpp"

namespace ge::server {

using namespace main_detail;

namespace {

// Whether the process has a hosted run open: there is one at most.
std::atomic<bool> g_hosted_open{false};

// The flags of a process of its own, refused for a hosted run.
constexpr const char* kProcessFlags[] = {"--replay", "--explain", "--manual", "--ports"};

// A hosted run's lines on this thread while one of its calls runs.
class LinesOn {
 public:
  explicit LinesOn(HostedRun::Lines* lines) : was_(g_lines) { g_lines = lines; }
  ~LinesOn() { g_lines = was_; }
  LinesOn(const LinesOn&) = delete;
  LinesOn& operator=(const LinesOn&) = delete;

 private:
  HostedRun::Lines* was_;
};

}  // namespace

struct HostedRun::Impl {
  Lines host;              // the host's callback
  Lines lines;             // what the server prints: the last error kept, then the host's
  std::string last_error;  // the last line printed as an error
  std::unique_ptr<ServerProcess> process;
  std::unique_ptr<ServerRun> run;
  int code = -1;
  bool ended = false;
};

HostedRun::HostedRun() : impl_(std::make_unique<Impl>()) {}

HostedRun::~HostedRun() { close(); }

bool HostedRun::open(const std::vector<std::string>& args, const ServerGame& game, Lines lines,
                     std::string& error) {
  Impl& m = *impl_;
  if (m.process != nullptr) {
    error = "this hosted server is open already: close it before opening it again";
    return false;
  }
  for (const std::string& a : args) {
    const std::string key = a.substr(0, a.find('='));
    for (const char* flag : kProcessFlags) {
      if (key != flag) continue;
      error = key + " is for a server process of its own (" + game.binary +
              "), not a hosted one; leave it out";
      return false;
    }
  }
  if (g_hosted_open.exchange(true)) {
    error =
        "another hosted server is open in this process: close it before opening one (one at "
        "most)";
    return false;
  }
  m.host = std::move(lines);
  m.last_error.clear();
  m.lines = [&m](std::string_view line, bool is_error) {
    if (is_error) m.last_error = line;
    if (m.host) m.host(line, is_error);
  };
  m.code = -1;
  m.ended = false;
  const LinesOn on(&m.lines);
  const auto refuse = [&] {
    error = m.last_error.empty() ? std::string(game.binary) + ": the server did not open"
                                 : m.last_error;
    m.run.reset();
    m.process.reset();
    g_log_prefix = nullptr;
    g_hosted_open = false;
    m.code = 1;
    m.ended = true;
    return false;
  };
  m.process = std::make_unique<ServerProcess>();
  if (m.process->configure(args, game, {}) >= 0) return refuse();
  ServerProcess& p = *m.process;
  m.run = std::make_unique<ServerRun>(game, p.con, p.c, p.cfg, p.features);
  m.run->hosted = true;
  if (m.run->open() >= 0) return refuse();
  m.run->add_commands();
  m.run->loop_begin();
  return true;
}

bool HostedRun::step(std::chrono::steady_clock::time_point now) {
  Impl& m = *impl_;
  if (m.run == nullptr || m.ended) return false;
  const LinesOn on(&m.lines);
  ServerRun& r = *m.run;
  while (now >= r.frame_due()) {
    r.pace(now);
    if (const int code = r.frame(); code != -1) {
      m.code = code == -2 ? r.loop_end() : code;
      m.ended = true;
      return false;
    }
  }
  return true;
}

bool HostedRun::console(const std::string& line) {
  Impl& m = *impl_;
  if (m.run == nullptr || m.ended) return false;
  const LinesOn on(&m.lines);
  m.process->con.execute(line);
  return true;
}

int HostedRun::close() {
  Impl& m = *impl_;
  if (m.process == nullptr) return m.code;
  {
    const LinesOn on(&m.lines);
    if (!m.ended) {
      m.code = m.run->loop_end();
      m.ended = true;
    }
    m.run.reset();
    m.process.reset();
    g_log_prefix = nullptr;
  }
  g_hosted_open = false;
  return m.code;
}

bool HostedRun::running() const { return impl_->run != nullptr && !impl_->ended; }

int HostedRun::code() const { return impl_->code; }

const Server* HostedRun::server() const { return impl_->run != nullptr ? &impl_->run->s : nullptr; }

}  // namespace ge::server
