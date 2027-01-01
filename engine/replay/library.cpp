// The recordings library at work: one thread of its own that walks the folders and then reads what
// is new with a crew (core/side_work.hpp), a list put out as it grows, the index saved.
//
// ge:summary The recordings library's thread: the walk, the crew that reads, the list, the index
// ge:keywords demo recordings library walk crew publish settle keep-known index symlink-circle
// ge:skill replay
// ge:test tests/replay_library_test.cpp
#include "replay/library.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <exception>
#include <fstream>
#include <iterator>
#include <mutex>
#include <optional>
#include <set>
#include <span>
#include <system_error>
#include <thread>
#include <unordered_map>
#include <utility>

#include "core/busy.hpp"
#include "core/file_time.hpp"
#include "core/replace_file.hpp"
#include "core/side_work.hpp"
#include "replay/demo_name.hpp"
#include "replay/library_index.hpp"
#include "vfs/browse.hpp"

namespace ge::replay {

namespace {

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;
using core::unix_seconds;

constexpr int kDeepest = 12;  // folders under a named one
constexpr auto kShowEvery = std::chrono::milliseconds(400);
constexpr auto kSaveEvery = std::chrono::seconds(20);

// A file's size and time, by which it is known again; false: it is gone.
bool measure(const fs::path& path, uint64_t& bytes, int64_t& stamp, int64_t& written_s) {
  std::error_code ec;
  bytes = fs::file_size(path, ec);
  if (ec) return false;
  const fs::file_time_type t = fs::last_write_time(path, ec);
  if (ec) return false;
  stamp = static_cast<int64_t>(t.time_since_epoch().count());
  written_s = unix_seconds(t);
  return true;
}

struct Given {
  std::vector<std::string> folders, extensions;
  RecordingReader reader;
  BesideNumber beside;
  std::string version;
  PlainName plain;
  fs::path index;
  size_t threads = 4;
  double settling = 5;
};

struct Found {
  std::vector<KeptRecording> files;
  std::vector<fs::path> shut;  // folders that did not open
};

// `under_it`: `dir` from the player's folder on, as a search reads it.
void walk(const fs::path& dir, const std::string& under_it, int depth, const Given& given,
          const std::function<bool()>& go_on, std::set<fs::path>& been, Found& out) {
  std::error_code ec;
  fs::path real = fs::canonical(dir, ec);
  if (ec) {
    out.shut.push_back(dir);
    return;
  }
  if (!been.insert(std::move(real)).second) return;
  std::vector<fs::path> under;
  fs::directory_iterator it(dir, ec);
  for (; !ec && it != fs::directory_iterator() && go_on(); it.increment(ec)) {
    const std::string name = it->path().filename().string();
    if (name.empty() || name[0] == '.') continue;
    std::error_code one;
    if (it->is_directory(one)) {
      under.push_back(it->path());
    } else if (it->is_regular_file(one) && vfs::named_as(name, given.extensions)) {
      KeptRecording k;
      k.facts.path = it->path().string();
      k.facts.name = name;
      k.facts.folder = under_it;
      if (!measure(it->path(), k.facts.bytes, k.stamp, k.facts.written_s)) continue;
      if (given.beside) k.beside = given.beside(k.facts.path);
      out.files.push_back(std::move(k));
    }
  }
  if (ec) out.shut.push_back(dir);
  if (depth >= kDeepest) return;
  for (const fs::path& d : under)
    if (go_on())
      walk(d, (under_it.empty() ? "" : under_it + '/') + d.filename().string(), depth + 1, given,
           go_on, been, out);
}

bool lies_under(const fs::path& path, const fs::path& dir) {
  const auto [d, p] = std::mismatch(dir.begin(), dir.end(), path.begin(), path.end());
  return d == dir.end() || (std::next(d) == dir.end() && d->empty());  // a slash at its end
}

std::vector<uint8_t> file_bytes(const fs::path& path) {
  std::ifstream in(path, std::ios::binary | std::ios::ate);
  if (!in) return {};
  std::vector<uint8_t> out(static_cast<size_t>(std::max<std::streamoff>(in.tellg(), 0)));
  in.seekg(0);
  in.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(out.size()));
  if (!in) out.clear();
  return out;
}

}  // namespace

struct RecordingLibrary::Works {
  // What the game asks for, and the calls that wake the thread.
  std::mutex asked_m;
  std::condition_variable asked_cv;
  Given given;
  bool look = false, forget = false, forget_words = false;
  std::atomic<bool> paused{false};
  std::atomic<bool> cut{false};  // the look going on is out of date: end it and look again
  std::unique_ptr<core::SideJob> job;
  std::thread thread;

  // What the thread has: its own, bar `list` and what goes with it while a crew reads.
  struct Known {
    std::shared_ptr<const KeptRecording> kept;
    RecordingRef row;
  };
  std::unordered_map<std::string, Known> known;
  std::string known_version;
  fs::path known_index;
  bool loaded = false, unsaved = false;
  std::mutex list_m;
  std::vector<Known> list;                                   // as shown, newest first
  std::vector<std::shared_ptr<const KeptRecording>> hidden;  // under a folder that is shut now
  Clock::time_point shown_at, saved_at;
  bool handing_out = false;
  uint64_t number = 0;

  // What the game sees.
  std::atomic<size_t> found{0}, read{0}, refused{0};
  std::atomic<bool> at_work{false};
  std::mutex rows_m;
  std::shared_ptr<const RecordingRows> newest = make_rows({}, 0);
  std::shared_ptr<const RecordingRows> held = newest;  // the game's thread's

  void ask(const std::function<void()>& change) {
    {
      const std::lock_guard lock(asked_m);
      change();
      look = true;
      cut = true;
    }
    asked_cv.notify_all();
  }

  bool ended() const { return job && job->given_up(); }
  bool goes_on() const { return !ended() && !cut; }

  void show(std::vector<Known> rows_now) {
    // Folders that hold another game's files: one not read yet may be the next.
    std::set<fs::path> shared;
    const auto folder = [](const Known& k) { return fs::path(k.kept->facts.path).parent_path(); };
    for (const Known& k : rows_now)
      if (k.kept->facts.read == ReadState::elsewhere) shared.insert(folder(k));
    std::vector<RecordingRef> refs;
    refs.reserve(rows_now.size());
    for (Known& k : rows_now) {
      const ReadState how = k.kept->facts.read;
      if (how == ReadState::elsewhere) continue;
      if (how == ReadState::waiting && !shared.empty() && shared.contains(folder(k))) continue;
      refs.push_back(std::move(k.row));
    }
    auto made = make_rows(std::move(refs), ++number);
    const std::lock_guard lock(rows_m);
    newest.swap(made);
  }

  void save(const Given& g, const std::vector<Known>& rows_now) {
    if (g.index.empty()) return;
    std::vector<const KeptRecording*> all;
    for (const Known& k : rows_now)
      if (k.kept->facts.read != ReadState::waiting) all.push_back(k.kept.get());
    for (const auto& k : hidden) all.push_back(k.get());
    std::error_code ec;
    fs::create_directories(g.index.parent_path(), ec);
    // One that cannot be kept is made again next time; nobody playing need hear of it.
    core::replace_file(g.index, std::span<const uint8_t>(write_library_index(g.version, all)));
  }

  static Known known_of(KeptRecording kept, const Given& g) {
    Known out;
    out.row = make_recording(kept.facts, g.plain, local_utc_offset(kept.facts.when_s()));
    out.kept = std::make_shared<const KeptRecording>(std::move(kept));
    return out;
  }

  void load(const Given& g) {
    if (loaded && known_version == g.version && known_index == g.index) return;
    known.clear();  // another game's, or read by another reader
    loaded = true;
    known_version = g.version;
    known_index = g.index;
    std::vector<KeptRecording> kept;
    if (!g.index.empty()) read_library_index(file_bytes(g.index), g.version, kept);
    for (KeptRecording& k : kept) {
      std::string path = k.facts.path;
      known.try_emplace(std::move(path), known_of(std::move(k), g));
    }
  }

  // The file read. Still waiting when it changed meanwhile or is gone.
  static KeptRecording read_one(KeptRecording k, const Given& g) {
    RecordingFacts got;
    std::string why;
    bool good = false, threw = false;
    try {
      good = g.reader && g.reader(k.facts.path, got, why);
    } catch (const std::exception&) {
      threw = true;
    }
    uint64_t bytes = 0;
    int64_t stamp = 0, written_s = 0;
    const bool same = measure(k.facts.path, bytes, stamp, written_s) && bytes == k.facts.bytes &&
                      stamp == k.stamp;
    if (!same) return k;
    const bool elsewhere = !good && !threw && got.read == ReadState::elsewhere;
    if (!good) got = {};
    got.path = std::move(k.facts.path);
    got.name = std::move(k.facts.name);
    got.folder = std::move(k.facts.folder);
    got.bytes = bytes;
    got.written_s = written_s;
    got.read = good ? ReadState::ok : elsewhere ? ReadState::elsewhere : ReadState::refused;
    got.why = good || elsewhere ? "" : why.empty() ? "This recording could not be read." : why;
    k.facts = std::move(got);
    return k;
  }

  void put_in(size_t i, Known k, const Given& g) {
    const ReadState how = k.kept->facts.read;
    if (how == ReadState::waiting) return;
    if (how == ReadState::elsewhere)
      found--;
    else
      (how == ReadState::ok ? read : refused)++;
    std::vector<Known> now;
    bool keep = false;
    {
      const std::lock_guard lock(list_m);
      list[i] = std::move(k);
      unsaved = true;
      const auto t = Clock::now();
      if (handing_out || t - shown_at < kShowEvery) return;
      handing_out = true;  // one of the crew at a time makes a list, the others read on
      keep = t - saved_at > kSaveEvery;
      now = list;
    }
    if (keep) save(g, now);
    show(std::move(now));
    const std::lock_guard lock(list_m);
    handing_out = false;
    shown_at = Clock::now();
    if (keep) saved_at = shown_at;
  }

  // One look through the folders. The seconds until a file that was still growing may be read; 0:
  // none was.
  double look_once(const Given& g, bool beside_a_game) {
    load(g);
    Found walked;
    std::set<fs::path> been;
    const auto go_on = [this] { return goes_on(); };
    for (const std::string& f : g.folders)
      if (!f.empty() && goes_on()) walk(f, "", 0, g, go_on, been, walked);
    if (!goes_on()) return 0;
    std::sort(walked.files.begin(), walked.files.end(),
              [](const KeptRecording& a, const KeptRecording& b) {
                return a.facts.written_s != b.facts.written_s
                           ? a.facts.written_s > b.facts.written_s
                           : a.facts.path < b.facts.path;
              });

    list.clear();
    hidden.clear();
    std::vector<size_t> to_read;
    double wait = 0;
    size_t n_read = 0, n_refused = 0, n_elsewhere = 0;
    const int64_t now = unix_seconds(fs::file_time_type::clock::now());
    for (KeptRecording& f : walked.files) {
      const auto it = known.find(f.facts.path);
      if (it != known.end()) {
        const KeptRecording& had = *it->second.kept;
        const bool same =
            had.stamp == f.stamp && had.facts.bytes == f.facts.bytes && had.beside == f.beside;
        if (same) {
          (had.facts.read == ReadState::ok          ? n_read
           : had.facts.read == ReadState::elsewhere ? n_elsewhere
                                                    : n_refused)++;
          if (had.facts.folder != f.facts.folder) {  // the player named another folder over it
            KeptRecording moved = had;
            moved.facts.folder = std::move(f.facts.folder);
            it->second = known_of(std::move(moved), g);
            unsaved = true;
          }
          list.push_back(std::move(it->second));
        } else {
          unsaved = true;
        }
        known.erase(it);
        if (same) continue;
      }
      const auto age = static_cast<double>(now - f.facts.written_s);
      if (age >= 0 && age < g.settling)
        wait = std::max(wait, g.settling - age);
      else
        to_read.push_back(list.size());
      list.push_back(known_of(std::move(f), g));
    }
    for (auto& [path, k] : known) {
      const bool shut = std::any_of(walked.shut.begin(), walked.shut.end(),
                                    [&p = path](const fs::path& d) { return lies_under(p, d); });
      if (shut)
        hidden.push_back(std::move(k.kept));
      else
        unsaved = true;
    }
    known.clear();
    found = list.size() - n_elsewhere;
    read = n_read;
    refused = n_refused;
    show(list);
    shown_at = saved_at = Clock::now();

    std::optional<core::Busy> busy;
    if (beside_a_game && !to_read.empty()) busy.emplace("Reading demos", 0);
    std::atomic<size_t> ended_reading{0};
    core::run_pieces(
        to_read.size(), {.beside_a_game = beside_a_game, .most = g.threads},
        job ? job->leg() : core::Leg(), [&](size_t i) {
          if (beside_a_game && paused) {
            busy->rest(true);
            wait_out_the_match();
            busy->rest(false);
          }
          if (!goes_on()) return;
          KeptRecording k;
          {
            const std::lock_guard lock(list_m);
            k = *list[to_read[i]].kept;
          }
          put_in(to_read[i], known_of(read_one(std::move(k), g), g), g);
          if (busy)
            busy->share(static_cast<double>(++ended_reading) / static_cast<double>(to_read.size()));
        });
    busy.reset();
    if (unsaved) save(g, list);
    unsaved = false;
    show(list);
    // What is known goes into the next look.
    for (Known& k : list)
      if (k.kept->facts.read != ReadState::waiting) known.try_emplace(k.kept->facts.path, k);
    for (auto& h : hidden) {
      Known k = known_of(*h, g);
      known.try_emplace(h->facts.path, std::move(k));
    }
    return wait;
  }

  void wait_out_the_match() {
    if (!paused) return;
    std::unique_lock lock(asked_m);
    asked_cv.wait(lock, [this] { return !paused || !goes_on(); });
  }

  void run() {
    core::give_way();
    double wait = 0;
    while (!ended()) {
      Given g;
      {
        std::unique_lock lock(asked_m);
        const auto woken = [this] { return ended() || (look && !paused); };
        at_work = false;
        if (wait > 0) {
          if (!asked_cv.wait_for(lock, std::chrono::duration<double>(wait), woken)) look = true;
        }
        asked_cv.wait(lock, woken);
        if (ended()) return;
        at_work = true;
        take(g);
      }
      wait = look_once(g, true);
    }
  }

  // `asked_m` held.
  void take(Given& g) {
    g = given;
    if (forget) {
      known.clear();
      loaded = true;  // the index is as out of date
      known_version = g.version;
      known_index = g.index;
    }
    if (forget_words)
      for (auto& [path, k] : known) k = known_of(*k.kept, g);
    look = forget = forget_words = false;
    cut = false;
  }
};

RecordingLibrary::RecordingLibrary() : works_(std::make_unique<Works>()) {}
RecordingLibrary::~RecordingLibrary() { stop(); }

void RecordingLibrary::set_folders(std::vector<std::string> folders) {
  works_->ask([&] { works_->given.folders = std::move(folders); });
}
void RecordingLibrary::set_extensions(std::vector<std::string> extensions) {
  works_->ask([&] { works_->given.extensions = std::move(extensions); });
}
void RecordingLibrary::set_reader(RecordingReader reader, std::string version) {
  works_->ask([&] {
    works_->given.reader = std::move(reader);
    works_->given.version = std::move(version);
  });
}
void RecordingLibrary::set_beside(BesideNumber beside) {
  works_->ask([&] { works_->given.beside = std::move(beside); });
}
void RecordingLibrary::set_plain_name(PlainName plain) {
  works_->ask([&] {
    works_->given.plain = std::move(plain);
    works_->forget_words = true;
  });
}
PlainName RecordingLibrary::plain_name() const {
  const std::lock_guard lock(works_->asked_m);
  return works_->given.plain;
}
void RecordingLibrary::set_index(const std::filesystem::path& folder, const std::string& game) {
  works_->ask(
      [&] { works_->given.index = folder.empty() ? fs::path() : folder / (game + ".recordings"); });
}
void RecordingLibrary::set_threads(size_t most) {
  works_->ask([&] { works_->given.threads = std::max<size_t>(most, 1); });
}
void RecordingLibrary::set_settling(double seconds) {
  works_->ask([&] { works_->given.settling = seconds; });
}

void RecordingLibrary::start() {
  Works& w = *works_;
  if (w.thread.joinable()) return;
  w.job = std::make_unique<core::SideJob>();
  w.at_work = !w.paused;
  w.ask([] {});
  w.thread = std::thread([&w] { w.run(); });
}

void RecordingLibrary::stop() {
  Works& w = *works_;
  if (!w.thread.joinable()) return;
  {
    const std::lock_guard lock(w.asked_m);
    w.job->give_up();
  }
  w.asked_cv.notify_all();
  w.thread.join();
  w.job.reset();
  w.at_work = false;
}

void RecordingLibrary::refresh(bool everything) {
  works_->ask([&] { works_->forget = works_->forget || everything; });
}

void RecordingLibrary::pause(bool paused) {
  if (works_->paused == paused) return;
  {
    const std::lock_guard lock(works_->asked_m);
    works_->paused = paused;
  }
  works_->asked_cv.notify_all();
}

void RecordingLibrary::run_now() {
  Works& w = *works_;
  if (w.thread.joinable()) return;
  Given g;
  {
    const std::lock_guard lock(w.asked_m);
    w.take(g);
  }
  w.look_once(g, false);
}

LibraryState RecordingLibrary::state() const {
  const Works& w = *works_;
  return {w.found, w.read, w.refused, w.at_work, w.paused};
}

std::shared_ptr<const RecordingRows> RecordingLibrary::rows() {
  Works& w = *works_;
  if (const std::unique_lock lock(w.rows_m, std::try_to_lock); lock.owns_lock()) w.held = w.newest;
  return w.held;
}

}  // namespace ge::replay
