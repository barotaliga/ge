// server/scale_beside.hpp, defined.
//
// ge:summary The programs beside --scale's servers defined: words filled in, started, stopped
// ge:keywords server scaling beside template braces spawn restart backoff
// ge:skill net
// ge:test tests/server_scale_beside_test.cpp
#include "server/scale_beside.hpp"

#include <algorithm>
#include <filesystem>

#include "server/process.hpp"
#include "server/scale_config.hpp"

namespace ge::server {

namespace {

namespace fs = std::filesystem;
constexpr int64_t kSecond = 1'000'000;
constexpr int64_t kSettledUs = 60 * kSecond;  // up for so long: its start went well
constexpr int64_t kEndUs = 10 * kSecond;      // asked to end and still there: made to

void start(Beside& b, const BesideHost& host, int64_t now_us, std::vector<std::string>& said) {
  std::string file = b.name + ".log";
  std::replace(file.begin(), file.end(), ' ', '-');
  b.log = (fs::path(host.logs) / file).string();
  std::error_code ec;
  if (fs::exists(b.log, ec)) fs::rename(b.log, b.log + ".old", ec);
  std::vector<std::string> argv = b.words;
  argv[0] = program_path(host.folder, argv[0]);
  std::string error;
  if (!fs::exists(argv[0], ec))
    error = "there is no " + argv[0] + ": put it beside this program";
  else
    spawn_detached(argv, "", b.log, b.pid, error, b.gives_way);
  if (!error.empty()) {
    b.pid = 0;
    b.not_before_us = now_us + 60 * kSecond;
    if (b.trouble != error) said.push_back(b.name + " did not start: " + error);  // once
    b.trouble = error;
    return;
  }
  if (host.keeper != nullptr) keeper_add(*host.keeper, b.pid);
  b.started_us = now_us;
  b.stopping = false;
  b.cpu = b.memory_mb = 0;
  b.cpu_s = -1;
  said.push_back(b.name + " starts");
}

// It has ended, asked or not.
void ended(Beside& b, const BesideHost& host, int code, int64_t now_us,
           std::vector<std::string>& said) {
  if (host.keeper != nullptr) keeper_drop(*host.keeper, b.pid);
  b.pid = 0;
  b.cpu = b.memory_mb = 0;
  if (b.stopping) {
    b.stopping = false;
    said.push_back(b.name + " has ended");
    return;
  }
  b.fails = now_us - b.started_us > kSettledUs ? 1 : b.fails + 1;
  const int64_t wait = std::min<int64_t>(600, 5ll << std::min(b.fails - 1, 7));
  b.not_before_us = now_us + wait * kSecond;
  const std::string line = last_line(b.log);
  b.trouble = "it ended by itself: " + (line.empty() ? "its log is empty" : line);
  said.push_back(b.name + " ended by itself (" + std::to_string(code) + "), started again in " +
                 std::to_string(wait) + " s: " + line);
}

}  // namespace

std::vector<std::string> beside_words(
    const std::string& words, const std::vector<std::pair<std::string, std::string>>& with) {
  std::vector<std::string> out;
  for (std::string& w : scale_words(words)) {
    bool whole = true;
    for (size_t open = w.find('{'); whole && open != std::string::npos; open = w.find('{', open)) {
      const size_t close = w.find('}', open);
      if (close == std::string::npos) break;
      const std::string name = w.substr(open + 1, close - open - 1);
      const auto it =
          std::find_if(with.begin(), with.end(), [&](const auto& p) { return p.first == name; });
      whole = it != with.end() && !it->second.empty();
      if (!whole) break;
      w.replace(open, close - open + 1, it->second);
      open += it->second.size();
    }
    if (whole) out.push_back(std::move(w));
  }
  return out;
}

bool beside_up(const Beside& b) { return b.pid != 0 && !b.stopping; }

void beside_step(Beside& b, const BesideHost& host, const std::vector<std::string>& words,
                 int64_t now_us, std::vector<std::string>& said) {
  if (b.pid != 0) {
    int code = -1;
    if (!process_alive(b.pid, &code)) {
      ended(b, host, code, now_us, said);
    } else if (!b.stopping && now_us - b.started_us > kSettledUs) {
      b.trouble.clear();
    }
  }
  if (b.pid != 0) {
    if (!b.stopping && words != b.words) {
      b.stopping = true;
      b.stopping_us = now_us;
      process_ask_stop(b.pid);
    } else if (b.stopping && now_us - b.stopping_us > kEndUs) {
      std::string error;
      process_stop(b.pid, 0, error);
    }
    return;
  }
  if (words != b.words) {  // other words may fare better
    b.fails = 0;
    b.not_before_us = 0;
    b.trouble.clear();
    b.words = words;
  }
  if (!words.empty() && now_us >= b.not_before_us) start(b, host, now_us, said);
}

}  // namespace ge::server
