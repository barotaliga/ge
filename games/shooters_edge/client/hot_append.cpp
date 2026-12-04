// ge:summary sv_hotspots: reads a finished recording into the hot spot files of a folder
// ge:keywords hotspots sv_hotspots append_hotspots hot_recorded
// ge:skill shooterbots
// ge:test tests/shooters_edge_hot_append_test.cpp
#include "shooters_edge/client/hot_append.hpp"

#include <cctype>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <deque>
#include <fstream>
#include <iterator>
#include <mutex>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

#include "shooterbots/hotspots.hpp"
#include "shooters_edge/client/demo.hpp"
#include "shooters_edge/client/demo_hotspots.hpp"

namespace shooters_edge::client {

namespace fs = std::filesystem;
namespace sb = ge::shooterbots;

namespace {

bool read_bytes(const fs::path& p, std::vector<uint8_t>& out) {
  std::ifstream in(p, std::ios::binary);
  if (!in) return false;
  out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
  return true;
}

// Written beside the file and moved over it, so a reader never meets half a file.
bool write_text(const fs::path& p, const std::string& text) {
  fs::path part = p;
  part += ".part";
  {
    std::ofstream out(part, std::ios::binary | std::ios::trunc);
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
    if (!out) return false;
  }
  std::error_code ec;
  fs::rename(part, p, ec);
  return !ec;
}

// THE WORKER: one thread, started with the first job, that reads the recordings handed to it one
// after another (so two matches never write one file at once) and is joined when the process ends,
// its last job done first.
struct Job {
  std::vector<uint8_t> bytes;
  std::string name, path;
  fs::path dir;
};

class Worker {
 public:
  ~Worker() {
    {
      const std::lock_guard<std::mutex> lock(m_);
      stop_ = true;
    }
    wake_.notify_all();
    if (thread_.joinable()) thread_.join();
  }
  void add(Job job) {
    {
      const std::lock_guard<std::mutex> lock(m_);
      jobs_.push_back(std::move(job));
      if (!thread_.joinable()) thread_ = std::thread([this] { run(); });
    }
    wake_.notify_all();
  }
  std::vector<std::string> wait() {
    std::unique_lock<std::mutex> lock(m_);
    idle_.wait(lock, [this] { return jobs_.empty() && !busy_; });
    return std::exchange(said_, {});
  }

 private:
  void run() {
    std::unique_lock<std::mutex> lock(m_);
    for (;;) {
      wake_.wait(lock, [this] { return stop_ || !jobs_.empty(); });
      if (jobs_.empty()) return;  // stopped, and nothing left to read
      Job job = std::move(jobs_.front());
      jobs_.pop_front();
      busy_ = true;
      lock.unlock();
      HotAppend got;
      std::string error, line = "sv_hotspots: ";
      if (!append_hotspots(std::move(job.bytes), job.name, job.dir, got, error))
        line += error;
      else if (got.added == 0)
        line.append(job.path)
            .append(" added nothing (")
            .append(got.maps == 0 ? "no map was played in it)" : "it was read before)");
      else
        line.append(std::to_string(got.events))
            .append(" events of ")
            .append(job.path)
            .append(" added to ")
            .append(got.files);
      std::printf("%s\n", line.c_str());
      std::fflush(stdout);
      lock.lock();
      said_.push_back(std::move(line));
      busy_ = false;
      idle_.notify_all();
    }
  }

  std::mutex m_;
  std::condition_variable wake_, idle_;
  std::deque<Job> jobs_;
  std::vector<std::string> said_;
  bool busy_ = false, stop_ = false;
  std::thread thread_;
};

Worker& worker() {
  static Worker w;
  return w;
}

}  // namespace

bool is_hot_rule(std::string_view rule) {
  for (const ge::server::GameRule& r : kHotRules)
    if (rule == r.name) return true;
  return false;
}

bool append_hotspots(const fs::path& recording, const fs::path& dir, HotAppend& out,
                     std::string& error) {
  out = {};
  std::vector<uint8_t> bytes;
  if (!read_bytes(recording, bytes)) {
    error = "cannot read " + recording.string() + ": check that the recording is there";
    return false;
  }
  return append_hotspots(std::move(bytes), recording.filename().string(), dir, out, error);
}

bool append_hotspots(std::vector<uint8_t> bytes, const std::string& name, const fs::path& dir,
                     HotAppend& out, std::string& error) {
  out = {};
  Demo demo;
  if (!open_demo(std::move(bytes), demo, error)) {
    error.insert(0, name + " is not a recording: ");
    return false;
  }
  HotRead got;
  if (!demo_hotspots(demo, name, got, error)) return false;
  std::error_code ec;
  fs::create_directories(dir, ec);
  for (sb::HotSpots& h : got.maps) {
    for (char& ch : h.map) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    if (h.map.empty() || h.map.find_first_of("/\\.") != std::string::npos) continue;
    out.maps++;
    const fs::path file = dir / (h.map + ".hot");
    sb::HotSpots into;
    std::vector<uint8_t> old;
    if (read_bytes(file, old) &&
        !sb::read_hotspots({reinterpret_cast<const char*>(old.data()), old.size()}, into, error)) {
      error.insert(0, file.string() + " does not read: ");
      error += " (delete it to start it again)";
      return false;
    }
    if (!into.game.empty() && into.game != h.game) {
      error = file.string() + " is " + into.game + "'s and the recording is " + h.game +
              "'s: keep each game's hot spots in its own folder";
      return false;
    }
    into.map = h.map;
    if (!sb::merge_hotspots(into, h)) continue;  // read before
    if (!write_text(file, sb::write_hotspots(into))) {
      error = "cannot write " + file.string() + ": check the folder and the disk";
      return false;
    }
    out.added++;
    out.events += static_cast<int>(h.events.size());
    if (!out.files.empty()) out.files += ", ";
    out.files += file.string();
  }
  return true;
}

std::string hot_recorded(const ge::server::ServerConfig& config, std::string_view folder,
                         const std::string& path) {
  const auto rule = config.rules.find(kHotRules[0].name);
  if (rule == config.rules.end() || rule->second.empty() || rule->second == "0") return {};
  // The bytes are taken now (the file may join a series and go); the reading is the worker's.
  Job job;
  if (!read_bytes(path, job.bytes))
    return "sv_hotspots: cannot read " + path + ": check that the recording is there";
  job.path = path;
  job.name = fs::path(path).filename().string();
  job.dir = fs::path(config.root) / folder / kHotFolder;
  worker().add(std::move(job));
  return {};
}

std::vector<std::string> hot_wait() { return worker().wait(); }

}  // namespace shooters_edge::client
