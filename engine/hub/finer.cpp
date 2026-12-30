// A plain content pack's finer files, defined (finer.hpp).
//
// ge:summary A pack's finer files defined: the game asked on a thread, each file kept by its hash
// ge:keywords hub finer finer_files worker list content-address zstd raw
// ge:skill net
// ge:test tests/hub_finer_test.cpp
#include "hub/finer.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <set>
#include <utility>

#include "hub/content.hpp"
#include "hub/content_files.hpp"
#include "hub/games.hpp"
#include "mod/sha256.hpp"
#include "vfs/zstd.hpp"
#include "web/file_list.hpp"

namespace ge::hub {

namespace fs = std::filesystem;

namespace {

constexpr std::string_view kEnd = ".finer";
constexpr vfs::ZstdLevel kFinerLevel{9};

std::string text_of(const fs::path& p) {
  std::vector<uint8_t> bytes;
  if (!read_file(p, bytes)) return {};
  return {bytes.begin(), bytes.end()};
}

bool write_text(const fs::path& p, std::string_view text) {
  return write_file(p, {reinterpret_cast<const uint8_t*>(text.data()), text.size()});
}

fs::path beside(const std::string& dir, std::string_view sha, std::string_view end) {
  return fs::path(dir) / "content" / (std::string(sha) + std::string(end));
}

// A name a browser's pack takes: relative, printable, no step upwards.
bool finer_name_ok(std::string_view n) {
  return !n.empty() && n.size() <= kMostFinerName && n.front() != '/' &&
         n.find("..") == std::string_view::npos &&
         std::all_of(n.begin(), n.end(), [](char c) { return c >= ' ' && c <= '~' && c != '\\'; });
}

void wait_answer(Answer& out) {
  out.code = 202;
  out.body = web::write_list_wait({});
}

}  // namespace

void note_pack_game(const std::string& dir, std::string_view sha, std::string_view game) {
  const fs::path p = beside(dir, sha, ".game");
  std::error_code ec;
  if (!fs::is_regular_file(p, ec)) write_text(p, std::string(game) + "\n");
}

Finer::Finer(const HubSpec& spec, std::string dir, bool worker)
    : dir_(std::move(dir)), files_(spec.finer_files), threaded_(worker) {}

Finer::~Finer() {
  {
    std::lock_guard<std::mutex> l(lock_);
    stop_ = true;
  }
  wake_.notify_all();
  if (worker_.joinable()) worker_.join();
}

void Finer::answer(std::string_view sha, const Site& site, int64_t now_s, Answer& out) {
  std::unique_lock<std::mutex> l(lock_);
  auto it = packs_.find(sha);
  if (it == packs_.end()) {
    std::error_code ec;
    if (!files_ || !fs::is_regular_file(fs::path(dir_) / content_list_path(sha), ec)) {
      out.code = 404;
      out.body = "no finer files: no such content pack\n";
      return;
    }
    const fs::path of = beside(dir_, sha, ".game");
    Pack p;
    p.game = text_of(of);
    while (!p.game.empty() && p.game.back() == '\n') p.game.pop_back();
    if (several_games(site)) {
      if (site.games->find(p.game) == nullptr) {
        out.code = 404;
        out.body = "no finer files: which game the pack is of is not known\n";
        return;
      }
      // The game reads its own files to make better ones: not before they are open.
      if (site.games->files(p.game).state == FilesState::opening) return wait_answer(out);
    }
    p.list = text_of(beside(dir_, sha, kEnd));
    it = packs_.emplace(std::string(sha), std::move(p)).first;
  }
  Pack& p = it->second;
  if (!p.queued && !p.none && (!p.asked || (p.more && now_s - p.asked_s >= kFinerAgainS))) {
    p.queued = true;
    p.asked_s = now_s;
    queue_.emplace_back(sha);
    if (threaded_ && !worker_.joinable()) worker_ = std::thread([this] { work(); });
    wake_.notify_one();
  }
  if (p.none) {
    out.code = 404;
    out.body = "no finer files: the game has none for this pack\n";
  } else if (p.list.empty()) {
    wait_answer(out);
  } else {
    out.body = p.list;
  }
}

void Finer::ask(const std::string& sha, const std::string& game) {
  web::FileList plain, list;
  std::string error;
  if (!web::read_file_list(text_of(fs::path(dir_) / content_list_path(sha)), plain, error)) return;
  std::vector<std::string> names;
  names.reserve(plain.files.size());
  for (const web::ListedFile& f : plain.files) names.push_back(f.name);
  std::vector<std::pair<std::string, std::vector<uint8_t>>> files;
  bool more = false;
  const bool any = files_(game, names, files, more);
  std::string said;
  std::set<std::string> taken;
  size_t left_out = 0;
  for (const auto& [name, bytes] : files) {
    if (!any) break;
    if (!finer_name_ok(name) || bytes.size() > web::kMostListedBytes ||
        !taken.insert(name).second) {
      if (left_out++ == 0) said = name;
      continue;
    }
    web::ListedFile l{mod::sha256_hex(bytes.data(), bytes.size()), bytes.size(), name};
    const fs::path one = fs::path(dir_) / content_file_path(l.sha);
    std::error_code ec;
    if (!fs::is_regular_file(one, ec)) {
      // A picture file is packed already: one that does not shrink is kept as it is, which the
      // page tells by its hash.
      const std::vector<uint8_t> packed = vfs::zstd_pack(bytes, kFinerLevel);
      if (!write_file(one, packed.size() < bytes.size() / 20 * 19
                               ? std::span<const uint8_t>(packed)
                               : std::span<const uint8_t>(bytes))) {
        said = "a finer file could not be written under " + one.parent_path().string() +
               "; next: check the room on the archive's disk";
        more = true;  // asked again
        left_out = 0;
        break;
      }
    }
    list.files.push_back(std::move(l));
  }
  if (left_out > 0)
    said = std::to_string(left_out) + " finer files left out, " + said +
           " the first; next: a name is relative, given once and at most " +
           std::to_string(kMostFinerName) + " characters, a file at most 256 MB";
  list.more = more;
  std::string text = web::write_file_list(list);
  std::lock_guard<std::mutex> l(lock_);
  Pack& p = packs_.at(sha);
  p.asked = true;
  p.none = !any;
  p.more = more;
  if (!said.empty()) said_.push_back(said);
  if (!any) return;
  if (list.files.empty() && more) return;  // nothing yet: the list there was, or the wait, stands
  if (text == p.list) return;
  write_text(beside(dir_, sha, kEnd), text);
  said_.push_back(std::to_string(list.files.size()) + " finer files for the pack " +
                  sha.substr(0, 12) + (game.empty() ? "" : " of " + game) +
                  (more ? ", more to come" : ", all of them"));
  p.list = std::move(text);
}

int Finer::ask_waiting() {
  int n = 0;
  for (;;) {
    std::string sha, game;
    {
      std::lock_guard<std::mutex> l(lock_);
      if (queue_.empty() || stop_) return n;
      sha = queue_.front();
      queue_.erase(queue_.begin());
      game = packs_.at(sha).game;
    }
    ask(sha, game);
    n++;
    std::lock_guard<std::mutex> l(lock_);
    packs_.at(sha).queued = false;
  }
}

void Finer::work() {
  for (;;) {
    ask_waiting();
    std::unique_lock<std::mutex> l(lock_);
    wake_.wait(l, [&] { return stop_ || !queue_.empty(); });
    if (stop_) return;
  }
}

std::vector<std::string> Finer::take_said() {
  std::lock_guard<std::mutex> l(lock_);
  return std::exchange(said_, {});
}

bool finer_answer(std::string_view path, const Site& site, Answer& out) {
  constexpr std::string_view kPrefix = "/content/";
  if (path.size() != kPrefix.size() + 64 + kEnd.size() || path.rfind(kPrefix, 0) != 0 ||
      path.substr(kPrefix.size() + 64) != kEnd || !is_hex64(path.substr(kPrefix.size(), 64)))
    return false;
  out = {};
  out.type = "text/plain; charset=utf-8";
  if (site.finer == nullptr) {
    out.code = 404;
    out.body = "no finer files: this hub's game makes none\n";
    return true;
  }
  site.finer->answer(path.substr(kPrefix.size(), 64), site, site.unix_s, out);
  return true;
}

}  // namespace ge::hub
