// A data folder moved to another place (data_move.hpp).
//
// ge:summary Files linked or copied into the new data folder, compared, the old ones removed
// ge:keywords data-move copy compare hard-link remove same_bytes
// ge:skill shooter
// ge:test tests/shooters_edge_data_folders_test.cpp
#include "shooters_edge/client/content/data_move.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <fstream>
#include <map>
#include <set>
#include <system_error>
#include <utility>

#include "shooters_edge/client/content/data_folders.hpp"
#include "shooters_edge/client/content/take_in.hpp"

namespace shooters_edge::client {

namespace fs = std::filesystem;

namespace {

constexpr size_t kPiece = size_t(1) << 20;
// Files this large (packs, music, recordings) are never written in place once made, so the two
// folders may share one until the old name goes. A smaller one (settings) is always a copy.
constexpr uint64_t kLinkFrom = uint64_t(1) << 20;

std::string lower(std::string s) {
  for (char& c : s)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return s;
}

// The working files of an import and of this move are never data.
bool scratch(const fs::path& rel) {
  const std::string first = rel.empty() ? "" : rel.begin()->string();
  const std::string name = rel.filename().string();
  return first == ".unpacking" || name == ".write-check" || name.ends_with(".moving");
}

struct Found {
  fs::path rel;
  uint64_t size = 0;
  fs::file_time_type time = {};
  bool link = false;
};

// Every file under `dir`, by name; a link is one, whatever it names.
bool list(const fs::path& dir, std::vector<Found>& out, std::error_code& ec) {
  for (auto it = fs::recursive_directory_iterator(dir, ec);
       !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
    const fs::path rel = it->path().lexically_relative(dir);
    if (scratch(rel)) continue;
    std::error_code gone;
    Found f{.rel = rel, .link = it->is_symlink(gone)};
    if (!f.link) {
      if (!it->is_regular_file(gone)) continue;
      f.size = it->file_size(gone);
      f.time = it->last_write_time(gone);
      if (gone) continue;  // removed while it was listed
    }
    out.push_back(std::move(f));
  }
  std::sort(out.begin(), out.end(), [](const Found& a, const Found& b) { return a.rel < b.rel; });
  return !ec;
}

// The new folder's names, each folder listed once, so a name is found in any case.
class Names {
 public:
  // The path under `root` that `rel` has or would have.
  fs::path place(const fs::path& root, const fs::path& rel) {
    fs::path at = root;
    for (const fs::path& part : rel) {
      const std::map<std::string, std::string>& here = names(at);
      const std::string name = part.string();
      std::error_code ec;
      const auto known = here.find(lower(name));
      at /= known != here.end() && !fs::exists(at / name, ec) ? known->second : name;
    }
    return at;
  }

 private:
  const std::map<std::string, std::string>& names(const fs::path& dir) {
    const auto [it, fresh] = dirs_.try_emplace(dir.string());
    std::error_code ec;
    if (fresh)
      for (const fs::directory_entry& e : fs::directory_iterator(dir, ec))
        it->second.emplace(lower(e.path().filename().string()), e.path().filename().string());
    return it->second;
  }
  std::map<std::string, std::map<std::string, std::string>> dirs_;
};

using Told = std::function<bool(uint64_t)>;  // bytes gone through; false: stop

// Whether two files hold the same bytes; false too when one cannot be read or `told` stops it.
bool same_bytes(const fs::path& a, const fs::path& b, const Told& told = {}) {
  std::error_code ec;
  const uint64_t size = fs::file_size(a, ec);
  if (ec || fs::file_size(b, ec) != size || ec) return false;
  if (fs::equivalent(a, b, ec)) return true;
  std::ifstream x(a, std::ios::binary), y(b, std::ios::binary);
  std::vector<char> p(kPiece), q(kPiece);
  for (uint64_t left = size; left > 0;) {
    const auto n = static_cast<std::streamsize>(std::min<uint64_t>(left, kPiece));
    if (!x.read(p.data(), n) || !y.read(q.data(), n)) return false;
    if (std::memcmp(p.data(), q.data(), static_cast<size_t>(n)) != 0) return false;
    left -= static_cast<uint64_t>(n);
    if (told && !told(static_cast<uint64_t>(n))) return false;
  }
  return x && y;
}

enum class Put : uint8_t { done, stopped, failed };

// `from` as the new file `to` (nothing is there): linked, or copied, compared and named. `over`:
// `to` is a copy this move made of an older `from`, and is replaced.
Put put(const fs::path& from, const fs::path& to, bool over, const Told& told, std::string* error) {
  std::error_code ec;
  fs::create_directories(to.parent_path(), ec);
  fs::path part = to;
  part += ".moving";
  std::error_code ignored;
  fs::remove(part, ignored);
  const auto name_it = [&] {
    if (over) {
      fs::rename(part, to, ec);
    } else {
      // Never over a file another program put there meanwhile: a link refuses a name taken.
      fs::create_hard_link(part, to, ec);
      if (ec && !fs::exists(to, ignored)) fs::rename(part, to, ec);
      fs::remove(part, ignored);
    }
    return !ec;
  };
  const uint64_t size = fs::file_size(from, ec);
  if (size >= kLinkFrom) {
    fs::create_hard_link(from, part, ec);
    if (!ec && name_it()) return Put::done;
  }
  const auto refuse = [&](const std::string& why) {
    fs::remove(part, ignored);
    *error = why;
    return Put::failed;
  };
  if (const fs::space_info room = fs::space(to.parent_path(), ec); !ec && room.available < size)
    return refuse("There is no room left on the disk for " + short_path(to.string()) + ".");
  bool stopped = false;
  const Told half = [&](uint64_t n) {
    stopped = told && !told(n);
    return !stopped;
  };
  {
    std::ifstream in(from, std::ios::binary);
    std::ofstream out(part, std::ios::binary | std::ios::trunc);
    if (!in) return refuse(short_path(from.string()) + " could not be read.");
    std::vector<char> piece(kPiece);
    for (uint64_t left = size; left > 0 && out;) {
      const auto n = static_cast<std::streamsize>(std::min<uint64_t>(left, kPiece));
      if (!in.read(piece.data(), n))
        return refuse(short_path(from.string()) + " could not be read.");
      out.write(piece.data(), n);
      left -= static_cast<uint64_t>(n);
      if (!half(static_cast<uint64_t>(n))) break;
    }
    out.close();
    if (!stopped && !out) return refuse(short_path(to.string()) + " could not be written.");
  }
  const bool same = !stopped && same_bytes(from, part, half);
  if (stopped) {
    fs::remove(part, ignored);
    return Put::stopped;
  }
  if (!same) return refuse(short_path(to.string()) + " did not come out the same as the original.");
  if (const auto time = fs::last_write_time(from, ec); !ec) fs::last_write_time(part, time, ec);
  if (!name_it()) return refuse(short_path(to.string()) + " could not be written.");
  return Put::done;
}

// A link made again at `to`, naming what it named (its new place when that moves too).
bool put_link(const fs::path& from, const fs::path& to, const fs::path& old_root,
              const fs::path& new_root) {
  std::error_code ec;
  fs::path target = fs::read_symlink(from, ec);
  if (ec) return false;
  if (target.is_relative()) target = from.parent_path() / target;
  target = target.lexically_normal();
  if (inside(target.string(), old_root.string()))
    target = new_root / target.lexically_relative(old_root);
  fs::create_directories(to.parent_path(), ec);
  if (fs::is_directory(from, ec))
    fs::create_directory_symlink(target, to, ec);
  else
    fs::create_symlink(target, to, ec);
  return !ec;
}

std::string bytes_words(uint64_t bytes) {
  const std::array<std::pair<uint64_t, const char*>, 3> units = {
      {{uint64_t(1000) * 1000 * 1000, "GB"}, {uint64_t(1000) * 1000, "MB"}, {1000, "KB"}}};
  for (const auto& [unit, name] : units)
    if (bytes >= unit) {
      const uint64_t tenths = bytes * 10 / unit;
      return std::to_string(tenths / 10) +
             (tenths < 1000 ? "." + std::to_string(tenths % 10) : std::string()) + " " + name;
    }
  return std::to_string(bytes) + " bytes";
}

}  // namespace

FolderSize folder_size(const std::string& dir) {
  FolderSize size;
  std::vector<Found> files;
  std::error_code ec;
  list(dir, files, ec);
  for (const Found& f : files) size.files++, size.bytes += f.size;
  return size;
}

std::string size_words(const FolderSize& size) {
  return std::to_string(size.files) + (size.files == 1 ? " file, " : " files, ") +
         bytes_words(size.bytes);
}

bool move_copy(MoveState& m, std::string* error, const std::function<void(double)>& share,
               const std::atomic<bool>* stop) {
  error->clear();
  const fs::path from(m.from), to(m.to);
  std::vector<Found> files;
  std::error_code ec;
  if (!list(from, files, ec)) {
    *error = short_path(m.from) + " could not be read (" + ec.message() + ").";
    return false;
  }
  fs::create_directories(to, ec);
  std::map<std::string, MovedFile> before;  // what an earlier pass brought over
  for (MovedFile& f : m.files) before.emplace(f.rel, std::move(f));
  m.files.clear();
  m.left.clear();
  m.bytes = 0;
  uint64_t total = 0, done = 0;
  for (const Found& f : files) total += 2 * f.size;  // written, then read back
  const Told told = [&](uint64_t n) {
    done += n;
    if (share && total > 0)
      share(std::min(1.0, static_cast<double>(done) / static_cast<double>(total)));
    return stop == nullptr || !stop->load();
  };
  Names names;
  std::set<std::string> used;  // two old names one new file would answer to
  for (const Found& f : files) {
    if (stop != nullptr && stop->load()) return false;
    const fs::path old = from / f.rel;
    MovedFile out{.rel = f.rel.generic_string(),
                  .to = names.place(to, m.place ? m.place(f.rel) : f.rel),
                  .size = f.size,
                  .time = f.time};
    const uint64_t at = done;
    const auto was = before.find(out.rel);
    const bool again = was != before.end() && was->second.ours && was->second.to == out.to;
    const bool there = fs::exists(fs::symlink_status(out.to, ec));
    if (!used.insert(out.to.string()).second) {
      m.left.push_back(out.rel);
      continue;
    }
    if (f.link) {
      if (there ? !again : !put_link(old, out.to, from, to)) {
        m.left.push_back(out.rel);
        continue;
      }
      out.ours = true;
    } else if (there && same_bytes(old, out.to, told)) {
      out.ours = again;
    } else if (there && !again) {
      if (stop != nullptr && stop->load()) return false;
      m.left.push_back(out.rel);
      done = at + 2 * f.size;
      continue;
    } else {
      const Put did = put(old, out.to, there, told, error);
      if (did != Put::done) return false;
      out.ours = true;
    }
    done = at + 2 * f.size;
    told(0);
    m.bytes += f.size;
    m.files.push_back(std::move(out));
  }
  return true;
}

bool move_again(MoveState& m, std::string* error) { return move_copy(m, error); }

void move_remove(MoveState& m) {
  const fs::path from(m.from);
  std::error_code ec;
  for (const MovedFile& f : m.files) {
    const fs::path old = from / fs::path(f.rel);
    if (!fs::exists(fs::symlink_status(old, ec))) continue;
    if (!fs::is_symlink(old, ec)) {
      const bool as_copied =
          fs::file_size(old, ec) == f.size && fs::last_write_time(old, ec) == f.time;
      // Settings the game wrote once more as it left: the new folder's are the newer.
      const bool settings = fs::path(f.rel).parent_path().filename() == "settings";
      if (!fs::exists(f.to, ec) || (!as_copied && !settings && !same_bytes(old, f.to))) {
        m.left.push_back(f.rel);
        continue;
      }
    }
    if (fs::remove(old, ec))
      m.removed++;
    else
      m.left.push_back(f.rel);
  }
  // The folders emptied, the deepest first; one that still holds a file refuses.
  std::vector<fs::path> dirs;
  for (auto it = fs::recursive_directory_iterator(from, ec);
       !ec && it != fs::recursive_directory_iterator(); it.increment(ec))
    if (!it->is_symlink(ec) && it->is_directory(ec)) dirs.push_back(it->path());
  std::sort(dirs.begin(), dirs.end(), [](const fs::path& a, const fs::path& b) {
    return a.native().size() > b.native().size();
  });
  dirs.push_back(from);
  for (const fs::path& d : dirs) {
    std::error_code kept;
    if (fs::is_empty(d, kept) && !kept) fs::remove(d, kept);
  }
}

std::vector<std::string> move_words(const MoveState& m) {
  std::vector<std::string> out;
  out.push_back("Moved " + size_words({.files = m.files.size(), .bytes = m.bytes}) + " to " +
                short_path(m.to) + ".");
  if (m.left.empty()) return out;
  constexpr size_t kNamed = 8;
  out.push_back(std::to_string(m.left.size()) + (m.left.size() == 1 ? " file" : " files") +
                " stayed in " + short_path(m.from) +
                ", because the new folder has another of the same name or the file was in use:");
  for (size_t i = 0; i < std::min(kNamed, m.left.size()); i++) out.push_back("  " + m.left[i]);
  if (m.left.size() > kNamed)
    out.push_back("  and " + std::to_string(m.left.size() - kNamed) + " more");
  return out;
}

DataMove::~DataMove() {
  stop_ = true;
  if (thread_.joinable()) thread_.join();
}

void DataMove::start(const std::string& from, const std::string& to,
                     std::function<fs::path(const fs::path&)> place) {
  if (thread_.joinable()) return;
  state_ = {};
  state_.from = from;
  state_.to = to;
  state_.place = std::move(place);
  error_.clear();
  share_ = 0;
  done_ = false;
  stop_ = false;
  thread_ = std::thread([this] {
    std::string error;
    move_copy(
        state_, &error,
        [this](double share) {
          const std::lock_guard<std::mutex> lock(mu_);
          share_ = share;
        },
        &stop_);
    const std::lock_guard<std::mutex> lock(mu_);
    error_ = error;
    done_ = true;
  });
}

bool DataMove::finished(std::string* error) {
  if (!thread_.joinable()) return false;
  {
    const std::lock_guard<std::mutex> lock(mu_);
    if (!done_) return false;
  }
  thread_.join();
  *error = error_;
  return true;
}

void DataMove::show(ge::console::ConsoleView& view) {
  const bool moving = thread_.joinable();
  if (moving) {
    const std::lock_guard<std::mutex> lock(mu_);
    view.set_foot("Moving your data", share_);
  }
  if (moving != held_) {
    held_ = moving;
    view.set_full(moving);
    if (!moving) view.set_foot("");
  }
}

}  // namespace shooters_edge::client
