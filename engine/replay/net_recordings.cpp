// The sites asked and the recordings fetched. Each site's list is read by a worker of its own from
// the first question to the last archive looked into; one more worker makes the rows of all of
// them, and one fetches. The game's thread only takes what they have finished.
//
// ge:summary Sites' lists read and recordings fetched by workers, rows of them all, files checked
// ge:keywords net_recordings workers list-site look-into-archives ranged-reads git-blob sha256
// ge:keywords part-file rename kept_at rows list-cache kept-lists
// ge:skill replay net
// ge:test tests/replay_recordings_page_net_test.cpp tests/replay_net_archive_test.cpp
#include "replay/net_recordings.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <deque>
#include <filesystem>
#include <fstream>
#include <future>
#include <map>
#include <mutex>
#include <optional>
#include <thread>
#include <utility>

#include "assets/sha256.hpp"
#include "core/busy.hpp"
#include "net/http_fetch.hpp"
#include "net/sha1.hpp"
#include "replay/demo_name.hpp"
#include "vfs/browse.hpp"
#include "vfs/unpack.hpp"

namespace ge::replay {

namespace {

namespace fs = std::filesystem;
using State = NetFetch::State;

constexpr double kAgainS = 600;
constexpr size_t kMostList = size_t{64} << 20;  // bytes of a list, or of an archive's directory
constexpr size_t kMostFile = size_t{1} << 30;   // of a recording
constexpr size_t kWindow = size_t{64} << 10;    // the least asked of an archive at once
constexpr size_t kManyArchives = 64;            // with more than these at one site ...
constexpr uint64_t kSmallArchive = uint64_t{4} << 20;  // ... those under this are not looked into
constexpr size_t kAtOnce = 4;                          // archives looked into at the same time
constexpr double kDayS = 86400;
constexpr size_t kMostQuestions = 16;  // whose answers a site's are kept of
constexpr double kPageStallS = 120;  // a page that lists an archive is made while it is waited for
constexpr size_t kMostInArchive = 500;  // recordings taken out of one that came whole

double seconds() {
  return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

template <class T>
bool ready(const std::future<T>& f) {
  return f.valid() && f.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
}

struct Progress {
  std::atomic<uint64_t> received = 0, total = 0;
  core::Busy* busy = nullptr;  // the fetching worker's own, told as the bytes come
};

std::string put_file(const fs::path& to, const std::vector<uint8_t>& bytes) {
  std::error_code bad;
  fs::create_directories(to.parent_path(), bad);
  fs::path part = to;
  part += ".part";
  {
    std::ofstream out(part, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char*>(bytes.data()),
              static_cast<std::streamsize>(bytes.size()));
    out.flush();
    if (!out) {
      out.close();
      fs::remove(part, bad);
      return "the disk did not take it";
    }
  }
  fs::rename(part, to, bad);
  return bad ? "the disk did not take it" : "";
}

// What the sites answered, on disk (net_recordings.hpp, WHAT A SITE LISTED IS KEPT).
struct KeptLists {
  std::string folder;  // "" nothing is kept
  double for_s = kAgainS;
  bool pass_over = false;  // asked anew, and kept again

  fs::path file(const std::string& what) const {
    return fs::path(folder) / (net::sha1_hex(what) + ".list");
  }
  static double age_s(const fs::path& file, std::error_code& bad) {
    const auto at = fs::last_write_time(file, bad);
    return std::chrono::duration<double>(fs::file_time_type::clock::now() - at).count();
  }
  bool find(const std::string& what, std::vector<uint8_t>& out) const {
    if (folder.empty() || pass_over) return false;
    const fs::path from = file(what);
    std::error_code bad;
    const double age = age_s(from, bad);
    if (bad || age < -60 || age > for_s) return false;
    const auto size = fs::file_size(from, bad);
    if (bad || size > kMostList) return false;
    out.resize(static_cast<size_t>(size));
    std::ifstream in(from, std::ios::binary);
    in.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(out.size()));
    return in.good() || (in.eof() && static_cast<size_t>(in.gcount()) == out.size());
  }
  void keep(const std::string& what, const std::vector<uint8_t>& bytes) const {
    if (!folder.empty()) put_file(file(what), bytes);
  }
  void drop(const std::string& what) const {
    std::error_code bad;
    if (!folder.empty()) fs::remove(file(what), bad);
  }
  // Those nobody would read again.
  void clear_old() const {
    std::error_code bad;
    std::vector<fs::path> old;
    if (folder.empty()) return;
    for (fs::directory_iterator it(folder, bad), end; !bad && it != end; it.increment(bad)) {
      std::error_code gone;
      if (it->path().extension() == ".list" && age_s(it->path(), gone) > kDayS && !gone)
        old.push_back(it->path());
    }
    for (const fs::path& f : old) fs::remove(f, bad);
  }
};

// A worker's way to the net: a request and its answer, waited for.
struct Line {
  std::string agent, proxy;
  std::shared_ptr<const std::atomic<bool>> stop;

  bool get(const std::string& url, net::HttpFetch& f, std::string& why, size_t most,
           Progress* progress = nullptr, int64_t from = 0, int64_t to = -1, double stall_s = 20,
           std::string headers = {}) const {
    net::HttpOptions how;
    // What a site's own headers say is for that address alone.
    if (!headers.empty()) how.redirects = 0;
    how.headers = std::move(headers);
    how.user_agent = agent;
    how.proxy = proxy;
    how.stall_s = stall_s;
    how.most_bytes = most;
    how.from = from;
    how.to = to;
    net::http_start(f, url, how, seconds());
    while (!net::http_step(f, seconds())) {
      if (*stop) {
        net::http_cancel(f);
        why = "it was called off";
        return false;
      }
      if (progress != nullptr) {
        progress->received = net::http_received(f);
        if (f.total > 0) progress->total = static_cast<uint64_t>(f.total);
        const uint64_t all = progress->total;
        if (progress->busy != nullptr && all > 0)
          progress->busy->share(static_cast<double>(progress->received) / static_cast<double>(all));
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    if (f.state != net::HttpState::done) {
      why = f.error;
      return false;
    }
    if (f.status != 200 && f.status != 206) {
      why = net::http_status_text(f.status);
      return false;
    }
    return true;
  }
  // A list, as it is kept or as the site has it now.
  bool list(const std::string& url, const KeptLists& kept, std::vector<uint8_t>& body,
            std::string& why, double stall_s = 20) const {
    if (kept.find(url, body)) return true;
    net::HttpFetch f;
    if (!get(url, f, why, kMostList, nullptr, 0, -1, stall_s)) return false;
    body = std::move(f.body);
    kept.keep(url, body);
    return true;
  }
};

std::string_view text_of(const std::vector<uint8_t>& bytes) {
  return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

// An archive at a site read by place: what was fetched stays, so its directory comes once.
class Ranged {
 public:
  Ranged(const Line& line, std::string url, uint64_t size, size_t most, Progress* progress,
         const KeptLists* kept = nullptr)
      : line_(line),
        url_(std::move(url)),
        size_(size),
        most_(most),
        progress_(progress),
        kept_(kept) {}

  bool read(uint64_t at, std::span<uint8_t> out) {
    if (out.empty()) return true;
    if (at > size_ || out.size() > size_ - at || out.size() > most_) return false;
    const auto holds = [&](const Window& w) {
      return at >= w.at && at + out.size() <= w.at + w.bytes.size();
    };
    auto w = std::find_if(windows_.begin(), windows_.end(), holds);
    if (w == windows_.end()) {
      const uint64_t end = std::min(size_, at + std::max(out.size(), kWindow));
      // The size is in the name: an archive that changed is another one.
      const std::string name = url_ + '#' + std::to_string(size_) + '@' + std::to_string(at);
      Window got{at, {}};
      if (kept_ == nullptr || !kept_->find(name, got.bytes) || !holds(got)) {
        net::HttpFetch f;
        if (!line_.get(url_, f, why_, most_ + kWindow, progress_, static_cast<int64_t>(at),
                       static_cast<int64_t>(end) - 1))
          return false;
        got = {static_cast<uint64_t>(f.offset), std::move(f.body)};
        if (!holds(got)) return false;
        if (kept_ != nullptr && got.at == at) kept_->keep(name, got.bytes);
      }
      windows_.push_back(std::move(got));
      w = windows_.end() - 1;
    }
    std::copy_n(w->bytes.begin() + static_cast<std::ptrdiff_t>(at - w->at), out.size(),
                out.begin());
    return true;
  }
  vfs::BytesAt reader() {
    return [this](uint64_t at, std::span<uint8_t> out) { return read(at, out); };
  }
  const std::string& why() const { return why_; }  // the net's own reason; "" it was not the net

 private:
  struct Window {
    uint64_t at = 0;
    std::vector<uint8_t> bytes;
  };
  const Line& line_;
  std::string url_, why_;
  uint64_t size_;
  size_t most_;
  Progress* progress_;
  const KeptLists* kept_;
  std::vector<Window> windows_;
};

using Recordings = std::shared_ptr<const std::vector<SiteRecording>>;

// Where a site's worker leaves what it has: once after the list, and once after the archives.
struct Shelf {
  std::mutex lock;
  Recordings has;
  int left = 0;
};
void leave(Shelf& shelf, const SiteListing& got) {
  auto all = std::make_shared<std::vector<SiteRecording>>(got.recordings);
  part_names(*all);
  const std::lock_guard hold(shelf.lock);
  shelf.has = std::move(all);
  shelf.left++;
}

// At a site with many archives the small ones stay shut, or it would be asked hundreds of times: a
// kind that is a recording to the game is then a row as it is.
void leave_small(const SiteReading& how, SiteListing& got) {
  if (got.archives.size() <= kManyArchives) return;
  std::vector<SiteArchive> large;
  for (SiteArchive& a : got.archives)
    if (a.bytes >= kSmallArchive)
      large.push_back(std::move(a));
    else
      add_whole(a, how, got);
  got.archives = std::move(large);
}

// "" when each archive a page lists was listed, else why one was not.
std::string look_into(const Line& line, const SiteReading& how, const KeptLists& kept,
                      SiteListing& got) {
  std::vector<std::vector<ArchivedRecording>> inside(got.archives.size());
  std::vector<SiteListing> paged(got.archives.size());
  std::vector<std::string> bad(got.archives.size());
  std::atomic<size_t> next = 0;
  const auto work = [&] {
    for (size_t i = next++; i < got.archives.size() && !*line.stop; i = next++) {
      const SiteArchive& a = got.archives[i];
      std::string why;
      if (a.kind == kListedByPage) {
        std::vector<uint8_t> body;
        const std::string page = archive_page(a);
        if (!line.list(page, kept, body, why, kPageStallS) ||
            !read_archive_page(a, text_of(body), how, paged[i], why)) {
          kept.drop(page);
          bad[i] = std::string(a.path).append(": ").append(why);
        }
        continue;
      }
      Ranged from(line, a.url, a.bytes, kMostList, nullptr, &kept);
      // One that cannot be read has no recordings to tell of; the others do.
      if (!how.archives[static_cast<size_t>(a.kind)].list(from.reader(), a.bytes, inside[i], why))
        inside[i].clear();
    }
  };
  std::vector<std::future<void>> hands;
  for (size_t n = 1; n < std::min(kAtOnce, got.archives.size()); n++)
    hands.push_back(std::async(std::launch::async, work));
  work();
  for (std::future<void>& h : hands) h.get();
  std::string why;
  for (size_t i = 0; i < got.archives.size(); i++) {
    if (why.empty()) why = bad[i];
    if (got.archives[i].kind == kListedByPage)
      std::move(paged[i].recordings.begin(), paged[i].recordings.end(),
                std::back_inserter(got.recordings));
    else
      add_archived(got.archives[i], inside[i], how, got);
  }
  return why;
}

// Everything a site lists, left on `shelf`. "" when it answered, else why not.
std::string list_site(const Line& line, const RecordingSite& site, const SiteReading& how,
                      const KeptLists& kept, Shelf& shelf) {
  kept.clear_old();
  std::string first_why;
  for (SiteQuestion ask : site_questions(site, how)) {
    SiteListing got;
    std::string why;
    bool answered = false;
    while (!ask.url.empty()) {
      std::vector<uint8_t> body;
      const bool ok = line.list(ask.url, kept, body, why) &&
                      read_site_list(site, ask, text_of(body), how, got, why);
      if (!ok) {  // a later page that does not come leaves what the earlier ones told
        kept.drop(ask.url);
        break;
      }
      answered = true;
      ask.url = got.next;
    }
    if (*line.stop) return "it was called off";
    if (first_why.empty()) first_why = why;
    if (!answered) continue;
    leave_small(how, got);
    leave(shelf, got);
    if (!got.archives.empty()) {
      why = look_into(line, how, kept, got);
      leave(shelf, got);
      return why;
    }
    return {};
  }
  return first_why.empty() ? "it did not answer" : first_why;
}

// What a game's own kind of site has for `words`, left on `shelf`. "" when it answered.
std::string find_at_site(const Line& line, const RecordingSite& site, const SiteReading& how,
                         const std::string& words, Shelf& shelf) {
  const SiteGet get = [&line](const std::string& url,
                              const std::vector<std::pair<std::string, std::string>>& headers,
                              std::string& body, std::string& why) {
    std::string lines;
    for (const auto& [name, value] : headers) {
      if ((name + value).find_first_of("\r\n") != std::string::npos) {
        why = "a header of its request has a line's end in it";
        return false;
      }
      lines.append(name).append(": ").append(value).append("\r\n");
    }
    net::HttpFetch f;
    if (!line.get(url, f, why, kMostList, nullptr, 0, -1, 20, std::move(lines))) return false;
    body = text_of(f.body);
    return true;
  };
  SiteListing got;
  std::string why;
  if (!how.own[site.own].find(get, site, words, got, why))
    return why.empty() ? "it did not answer" : why;
  std::erase_if(got.recordings, [&](const SiteRecording& r) {
    return r.url.empty() || (r.opens < 0 && !vfs::named_as(r.facts.name, how.endings));
  });
  for (SiteRecording& r : got.recordings) {
    r.facts.name = file_name_of(r.facts.name);
    if (r.facts.path.empty()) r.facts.path = r.url;
  }
  leave(shelf, got);
  return {};
}

std::string lower(std::string s) {
  for (char& c : s)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return s;
}

// Whether the bytes are what the site said it has. "" when they are.
std::string check_file(const SiteRecording& r, const net::HttpFetch& f,
                       const std::vector<uint8_t>& bytes, const SiteReading& how) {
  if (bytes.empty()) return "the site sent an empty file";
  if (r.archive < 0) {
    if (r.facts.bytes != 0 && bytes.size() != r.facts.bytes) return "it did not come whole";
    if (!net::http_digest_ok(f, bytes)) return "it was damaged on its way";
  }
  if (!r.sha256.empty() && assets::sha256_hex(bytes) != r.sha256)
    return "it is not the file the site says it is";
  if (!r.sha1.empty()) {
    std::string all;
    if (r.blob) {
      all = "blob " + std::to_string(bytes.size());
      all += '\0';
    }
    all.append(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    if (lower(net::sha1_hex(all)) != r.sha1) return "it is not the file the site says it is";
  }
  if (r.opens >= 0) return {};
  const size_t dot = r.facts.name.rfind('.');
  if (dot == std::string::npos || !vfs::wrapper_extension(r.facts.name.substr(dot))) return {};
  vfs::Unpacked plain;
  std::string why;
  const auto ours = [&](std::string_view name) { return vfs::named_as(name, how.endings); };
  return vfs::unpack_one(bytes, plain, why, ours) ? "" : "its packing is damaged";
}

// An archive's recordings in the folder `to`, all of them or none. The names in it are a
// stranger's: only the last part of each is taken, as a name every system may have.
std::string put_archive(const fs::path& to, const std::vector<uint8_t>& bytes,
                        const ArchiveKind& kind, const SiteReading& how) {
  const vfs::BytesAt from = [&](uint64_t at, std::span<uint8_t> out) {
    if (at > bytes.size() || out.size() > bytes.size() - at) return false;
    std::copy_n(bytes.begin() + static_cast<std::ptrdiff_t>(at), out.size(), out.begin());
    return true;
  };
  std::vector<ArchivedRecording> inside;
  std::string why;
  if (!kind.list(from, bytes.size(), inside, why)) return "its archive is damaged";
  SiteArchive here;
  SiteListing got;
  add_archived(here, inside, how, got);
  if (got.recordings.empty()) return "there is no demo in it";
  uint64_t all = 0;
  for (const SiteRecording& r : got.recordings)
    all += std::min<uint64_t>(r.inside.bytes, kMostFile);
  if (all > kMostFile || got.recordings.size() > kMostInArchive) return "it is too large";
  for (SiteRecording& r : got.recordings) r.folder.clear();  // they come to lie side by side
  part_names(got.recordings);
  fs::path part = to;
  part += ".part";
  std::error_code bad;
  fs::remove_all(part, bad);  // of a fetch that was broken off
  for (const SiteRecording& r : got.recordings) {
    std::vector<uint8_t> one;
    if (!kind.take(from, bytes.size(), r.inside, one, why))
      why = "its archive is damaged";
    else
      why = put_file(part / r.facts.name, one);
    if (!why.empty()) break;
  }
  if (why.empty()) {
    fs::rename(part, to, bad);
    if (bad) why = "the disk did not take it";
  }
  if (!why.empty()) fs::remove_all(part, bad);
  return why;
}

// "" when the recording is at `to`, else why not.
std::string bring(const Line& line, const SiteRecording& r, const fs::path& to,
                  const SiteReading& how, Progress& progress) {
  std::error_code bad;
  if (fs::exists(to, bad)) return {};
  net::HttpFetch f;
  std::vector<uint8_t> bytes;
  std::string why;
  if (r.archive >= 0) {
    Ranged from(line, r.url, r.archive_bytes, kMostFile, &progress);
    if (!how.archives[static_cast<size_t>(r.archive)].take(from.reader(), r.archive_bytes, r.inside,
                                                           bytes, why))
      return from.why().empty() ? "its archive is damaged" : from.why();
  } else {
    progress.total = r.facts.bytes;
    if (!line.get(r.url, f, why, kMostFile, &progress, 0, -1, r.slow ? kPageStallS : 20))
      return why;
    bytes = std::move(f.body);
  }
  why = check_file(r, f, bytes, how);
  if (!why.empty()) return why;
  return r.opens < 0 ? put_file(to, bytes)
                     : put_archive(to, bytes, how.archives[static_cast<size_t>(r.opens)], how);
}

// The files a fetch left at `to`, by name: itself, or what its folder has.
std::vector<std::string> files_at(const std::string& to) {
  std::error_code bad;
  if (!fs::is_directory(to, bad)) return {to};
  std::vector<std::string> out;
  for (fs::directory_iterator it(to, bad), end; !bad && it != end; it.increment(bad))
    out.push_back(it->path().string());
  std::sort(out.begin(), out.end());
  return out;
}

}  // namespace

struct NetRecordings::Works {
  struct Site {
    RecordingSite what;
    bool good = false;  // `what` could be read
    double asked_s = -1;
    std::shared_ptr<Shelf> shelf;
    int taken = 0;  // of the shelf
    Recordings has;
    std::future<std::string> work;
    // Of a game's own kind: what it is being asked, what it is to be asked after that, and what it
    // answered before; null: it gave no answer.
    struct Answer {
      std::string words;
      double at_s = 0;
      Recordings has;
    };
    std::string asked, next;
    std::vector<Answer> answers;
    bool own() const { return what.kind == SiteKind::own; }
  };
  // The rows of every site, and what stands behind each.
  struct Built {
    std::shared_ptr<const RecordingRows> rows = make_rows({}, 0);
    struct Behind {
      Recordings of;
      size_t at = 0;
      int site = -1;
      std::string file;  // where it goes
    };
    std::map<std::string, Behind> behind;  // by the row's path
    std::vector<size_t> counts;            // a site's recordings
  };
  struct Fetched {
    std::string path;
    std::future<std::string> work;
    std::shared_ptr<Progress> progress;
    Built::Behind of;
  };

  NetRecordingsSetup setup;
  std::shared_ptr<const SiteReading> how = std::make_shared<SiteReading>();
  std::string setting, read_setting = "\n";
  std::optional<std::string> instead;  // of the setting, for now
  const std::string& listed() const { return instead ? *instead : setting; }
  console::Cvars* cvars = nullptr;
  std::vector<Site> sites;
  std::vector<NetSite> told;
  std::shared_ptr<std::atomic<bool>> stop = std::make_shared<std::atomic<bool>>(false);

  std::shared_ptr<const Built> built = std::make_shared<Built>();
  std::future<std::shared_ptr<const Built>> building;
  bool stale = false;
  uint64_t number = 0;

  Fetched now;
  struct Waits {
    std::string path;
    Built::Behind of;  // kept with it: a site's rows may have given way to others by its turn
  };
  std::deque<Waits> waiting;
  std::map<std::string, std::string> failed;             // path to why
  std::map<std::string, std::vector<std::string>> here;  // path to its files
  std::vector<RecordingFacts> fresh;  // fetched since the start: the library may not have them yet
  double now_s = 0;

  Line line() const { return {setup.agent, setup.proxy ? setup.proxy() : std::string(), stop}; }
  void say(const std::string& words) const {
    if (setup.say) setup.say(words);
  }

  void read_sites() {
    if (listed() == read_setting) return;
    read_setting = listed();
    std::vector<Site> was = std::move(sites);
    sites.clear();
    told.clear();
    for (const std::string& words : site_words(listed())) {
      Site s;
      std::string why;
      s.good = read_site(words, s.what, why, how.get());
      if (!s.good) {
        s.what.words = s.what.shown = words;
        std::string line = "demo_sources: ";
        line.append(words).append(": ").append(why);
        say(line);
      }
      for (Site& w : was)  // one asked already goes on, with its time
        if (s.good && w.good && w.what.words == s.what.words) s = std::move(w);
      told.push_back({.words = s.what.words, .shown = s.what.shown, .why = why});
      if (!s.good) told.back().state = NetSite::State::failed;
      sites.push_back(std::move(s));
    }
    // A worker of a site taken off is let go when it ends: it would hold the game up here.
    for (Site& w : was)
      if (w.work.valid()) gone.push_back(std::move(w));
    stale = true;
  }
  std::vector<Site> gone;

  // A hub's and a relay's list grows by the minute, the others' hardly ever.
  KeptLists lists_of(const Site& s, bool anew) const {
    const bool live = s.what.kind == SiteKind::hub || s.what.kind == SiteKind::relay;
    return {setup.cache, live ? kAgainS : kDayS, anew};
  }
  void ask(Site& s, bool anew = false) {
    if (!s.good || s.own() || s.work.valid()) return;
    s.asked_s = now_s;
    s.shelf = std::make_shared<Shelf>();
    s.taken = 0;
    s.work = std::async(std::launch::async, [l = line(), site = s.what, reading = how,
                                             shelf = s.shelf, kept = lists_of(s, anew)] {
      return list_site(l, site, *reading, kept, *shelf);
    });
  }

  // `words` asked of a site of a game's own kind, or what it said to them not long ago.
  void look(Site& s, const std::string& words) {
    if (!s.good || !s.own()) return;
    if (s.work.valid()) {
      s.next = words == s.asked ? std::string() : words;
      return;
    }
    const double t = seconds();
    std::erase_if(s.answers, [&](const Site::Answer& a) { return t - a.at_s >= kAgainS; });
    const auto had = std::find_if(s.answers.begin(), s.answers.end(),
                                  [&](const Site::Answer& a) { return a.words == words; });
    if (had != s.answers.end()) {
      s.asked = words;
      if (had->has == nullptr || had->has == s.has) return;
      s.has = had->has;
      stale = true;
      return;
    }
    s.asked = words;
    s.shelf = std::make_shared<Shelf>();
    s.taken = 0;
    s.work = std::async(std::launch::async,
                        [l = line(), site = s.what, reading = how, words, shelf = s.shelf] {
                          return find_at_site(l, site, *reading, words, *shelf);
                        });
  }
  void answered(Site& s, bool good) {
    if (s.answers.size() >= kMostQuestions) s.answers.erase(s.answers.begin());
    s.answers.push_back({s.asked, seconds(), good ? s.has : nullptr});
    if (const std::string next = std::exchange(s.next, {}); !next.empty()) look(s, next);
  }

  void take_lists() {
    std::erase_if(gone, [](const Site& s) { return ready(s.work); });
    for (size_t i = 0; i < sites.size(); i++) {
      Site& s = sites[i];
      NetSite& t = told[i];
      if (s.shelf != nullptr) {
        const std::lock_guard hold(s.shelf->lock);
        if (s.shelf->left != s.taken) {
          s.taken = s.shelf->left;
          s.has = s.shelf->has;
          stale = true;
        }
      }
      if (s.work.valid()) t.state = NetSite::State::asking;
      if (!ready(s.work)) continue;
      t.why = s.work.get();
      t.state = t.why.empty() ? NetSite::State::listed : NetSite::State::failed;
      if (!t.why.empty()) say("The demos at " + t.shown + " could not be listed: " + t.why);
      if (s.own()) answered(s, t.why.empty());
      if (s.work.valid()) t.state = NetSite::State::asking;
    }
  }

  void build() {
    if (ready(building)) {
      built = building.get();
      for (size_t i = 0; i < told.size() && i < built->counts.size(); i++)
        told[i].count = built->counts[i];
    }
    if (!stale || building.valid()) return;
    stale = false;
    std::vector<std::pair<RecordingSite, Recordings>> all;
    all.reserve(sites.size());
    for (const Site& s : sites) all.emplace_back(s.what, s.has);
    building = std::async(
        std::launch::async,
        [all = std::move(all), folder = setup.folder, fresh_ones = fresh, n = ++number,
         plain = setup.library != nullptr ? setup.library->plain_name() : PlainName{}] {
          auto out = std::make_shared<Built>();
          std::vector<RecordingRef> list;
          const auto add = [&](RecordingFacts facts) {
            facts.read = ReadState::ok;
            const int64_t off = local_utc_offset(facts.when_s());
            list.push_back(make_recording(std::move(facts), plain, off));
          };
          std::error_code bad;
          for (size_t i = 0; i < all.size(); i++) {
            const auto& [site, has] = all[i];
            out->counts.push_back(has != nullptr ? has->size() : 0);
            for (size_t k = 0; has != nullptr && k < has->size(); k++) {
              const SiteRecording& r = (*has)[k];
              std::string file = (fs::path(folder) / kept_at(site, r)).make_preferred().string();
              if (fs::exists(file, bad)) continue;
              const bool first =
                  out->behind
                      .emplace(r.facts.path,
                               Built::Behind{has, k, static_cast<int>(i), std::move(file)})
                      .second;
              if (!first) continue;
              RecordingFacts facts = r.facts;
              facts.folder = r.folder;
              add(std::move(facts));
            }
          }
          for (const RecordingFacts& f : fresh_ones)
            if (fs::exists(f.path, bad)) add(f);
          out->rows = make_rows(std::move(list), n);
          return std::shared_ptr<const Built>(std::move(out));
        });
  }

  void take_fetched() {
    if (ready(now.work)) {
      const std::string why = now.work.get();
      if (why.empty()) {
        const std::vector<std::string> files = files_at(now.of.file);
        for (const std::string& file : files) {
          RecordingFacts facts = (*now.of.of)[now.of.at].facts;
          facts.path = file;
          facts.folder = (*now.of.of)[now.of.at].folder;
          if (file != now.of.file) {
            facts.name = fs::path(file).filename().string();
            std::error_code bad;
            facts.bytes = fs::file_size(file, bad);
          }
          fresh.push_back(std::move(facts));
        }
        here[now.path] = files;
        stale = true;
        if (setup.library != nullptr) setup.library->refresh();
      } else {
        failed[now.path] = why;
        say("A demo could not be fetched from " + (*now.of.of)[now.of.at].url + ": " + why);
      }
      now = {};
    }
    if (now.work.valid() || waiting.empty()) return;
    now.path = std::move(waiting.front().path);
    now.of = std::move(waiting.front().of);
    waiting.pop_front();
    now.progress = std::make_shared<Progress>();
    now.work = std::async(std::launch::async,
                          [l = line(), of = now.of, reading = how, progress = now.progress] {
                            core::Busy busy("Downloading demo");
                            progress->busy = &busy;
                            return bring(l, (*of.of)[of.at], of.file, *reading, *progress);
                          });
  }

  void keep(const std::vector<std::string>& all) {
    std::string text;
    for (const std::string& s : all) text += (text.empty() ? "" : ";") + s;
    if (instead) {
      instead = text;
    } else {
      if (cvars != nullptr) cvars->set("demo_sources", text, console::Source::local);
      setting = text;
    }
    read_sites();
    for (Site& s : sites)
      if (s.asked_s < 0) ask(s);
  }
  std::vector<std::string> kept() const {
    std::vector<std::string> out;
    out.reserve(sites.size());
    for (const Site& s : sites) out.push_back(s.what.words);
    return out;
  }
  // `typed` as the setting keeps it; "" when it may not be put at `i`.
  std::string taken_as(const std::string& typed, size_t i, std::string& why) const {
    RecordingSite site;
    if (!read_site(typed, site, why, how.get())) return {};
    for (size_t k = 0; k < sites.size(); k++)
      if (k != i && sites[k].what.words == site.words) {
        why = "That one is listed already.";
        return {};
      }
    return site.words;
  }
};

NetRecordings::NetRecordings() : works_(std::make_unique<Works>()) {}
NetRecordings::~NetRecordings() { *works_->stop = true; }

void NetRecordings::add_settings(console::Cvars& cvars) {
  works_->cvars = &cvars;
  cvars.bind(
      {.name = "demo_sources",
       .fallback = "",
       .flags = console::kArchive | console::kPerGame,
       .help = "The sites on the net whose demos DEMOS lists beside yours. "
               "Each game keeps its own list.",
       .kind = console::CvarKind::text,
       .values = "TEXT: addresses with semicolons between, as hub:<host>, relay:<host>:<port>, "
                 "archive:<item> or github:<owner>/<repository>. None is asked before DEMOS "
                 "is opened"},
      &works_->setting);
}

void NetRecordings::set(NetRecordingsSetup setup) {
  Works& w = *works_;
  // The last game's workers stop at once, and are waited for.
  *w.stop = true;
  auto next = std::make_unique<Works>();
  next->setting = w.setting;
  next->instead = w.instead;
  next->cvars = w.cvars;
  next->number = w.number + 1;
  next->setup = std::move(setup);
  auto how = std::make_shared<SiteReading>(next->setup.reading);
  how->archives.insert(how->archives.begin(), zip_archives());
  next->how = std::move(how);
  std::swap(w, *next);
}

void NetRecordings::open(double now_s) {
  Works& w = *works_;
  w.now_s = now_s;
  w.read_sites();
  for (Works::Site& s : w.sites)
    if (s.asked_s < 0 || now_s - s.asked_s >= kAgainS) w.ask(s);
  w.stale = true;  // files may have gone since
  step();
}

void NetRecordings::ask_again() {
  for (Works::Site& s : works_->sites) {
    works_->ask(s, true);
    s.answers.clear();
    if (s.own() && !s.asked.empty()) works_->look(s, s.asked);
  }
}

void NetRecordings::look_for(std::string_view words) {
  const size_t from = words.find_first_not_of(' ');
  if (from == std::string_view::npos) return;
  const std::string asked(words.substr(from, words.find_last_not_of(' ') - from + 1));
  works_->read_sites();
  for (Works::Site& s : works_->sites) works_->look(s, asked);
}

void NetRecordings::set_sites(const std::vector<std::string>& sites) {
  std::string all;
  for (const std::string& s : sites) all += s + ';';
  works_->instead = std::move(all);
}

std::vector<KnownSite> NetRecordings::known() const {
  const Works& w = *works_;
  std::vector<KnownSite> out;
  for (const KnownSite& k : w.how->known) {
    RecordingSite site;
    std::string why;
    if (!read_site(k.words, site, why, w.how.get())) continue;
    if (std::none_of(w.sites.begin(), w.sites.end(),
                     [&](const Works::Site& s) { return s.what.words == site.words; }))
      out.push_back({site.words, k.what});
  }
  return out;
}

void NetRecordings::step() {
  Works& w = *works_;
  w.take_lists();
  w.take_fetched();
  w.build();
}

const std::vector<NetSite>& NetRecordings::sites() const { return works_->told; }
bool NetRecordings::asking() const {
  return std::any_of(works_->sites.begin(), works_->sites.end(),
                     [](const Works::Site& s) { return s.work.valid(); });  // `next` is behind one
}
bool NetRecordings::settled() const {
  const Works& w = *works_;
  return !asking() && !w.stale && !w.building.valid() && w.listed() == w.read_setting;
}
std::shared_ptr<const RecordingRows> NetRecordings::rows() const { return works_->built->rows; }
int NetRecordings::site_of(const std::string& path) const {
  const auto b = works_->built->behind.find(path);
  return b == works_->built->behind.end() ? -1 : b->second.site;
}

void NetRecordings::fetch(const std::string& path) {
  Works& w = *works_;
  const State now = fetching(path).state;
  if (now == State::waiting || now == State::coming) return;
  std::error_code bad;
  if (const auto h = w.here.find(path); h != w.here.end()) {
    if (std::any_of(h->second.begin(), h->second.end(),
                    [&](const std::string& file) { return fs::exists(file, bad); }))
      return;
    w.here.erase(h);  // it was taken away since
  }
  const auto b = w.built->behind.find(path);
  if (b == w.built->behind.end()) return;
  w.failed.erase(path);
  w.waiting.push_back({path, b->second});
  w.take_fetched();
}

NetFetch NetRecordings::fetching(const std::string& path) const {
  const Works& w = *works_;
  if (w.now.work.valid() && w.now.path == path)
    return {.state = State::coming,
            .received = w.now.progress->received,
            .total = w.now.progress->total};
  if (std::any_of(w.waiting.begin(), w.waiting.end(),
                  [&](const Works::Waits& one) { return one.path == path; }))
    return {.state = State::waiting};
  if (const auto f = w.failed.find(path); f != w.failed.end())
    return {.state = State::failed, .why = f->second};
  return {};
}

std::string NetRecordings::file_of(const std::string& path) const {
  const auto h = works_->here.find(path);
  return h == works_->here.end() || h->second.empty() ? std::string() : h->second.front();
}
std::vector<std::string> NetRecordings::files_of(const std::string& path) const {
  const auto h = works_->here.find(path);
  return h == works_->here.end() ? std::vector<std::string>{} : h->second;
}
size_t NetRecordings::coming() const {
  return works_->waiting.size() + (works_->now.work.valid() ? 1 : 0);
}

bool NetRecordings::change_site(size_t i, const std::string& typed, std::string& why) {
  Works& w = *works_;
  const std::string words = w.taken_as(typed, i, why);
  if (words.empty()) return false;
  std::vector<std::string> all = w.kept();
  if (i < all.size())
    all[i] = words;
  else
    all.push_back(words);
  w.keep(all);
  return true;
}
void NetRecordings::remove_site(size_t i) {
  std::vector<std::string> all = works_->kept();
  if (i >= all.size()) return;
  all.erase(all.begin() + static_cast<std::ptrdiff_t>(i));
  works_->keep(all);
}

}  // namespace ge::replay
