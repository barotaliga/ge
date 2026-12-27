// Demos on the net for DEMOS (demo_net.hpp).
//
// ge:summary Demos on the net in DEMOS: the sites listed, one recording fetched when it is picked
// ge:keywords demo-net demo_sources hub relay download fetch online demos
// ge:skill replay net
// ge:test tests/shooters_edge_demo_net_test.cpp
#include "shooters_edge/client/demo_net.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <system_error>
#include <utility>

#include "console/console.hpp"
#include "shooters_edge/menu/demos_page.hpp"
#include "vfs/browse.hpp"

namespace shooters_edge::client {

namespace fs = std::filesystem;
namespace gr = ge::replay;

namespace {

constexpr double kAgainS = 600;  // an opening this long after the last listing asks again

std::string trimmed(const std::string& s) {
  const size_t from = s.find_first_not_of(" \t"), to = s.find_last_not_of(" \t");
  return from == std::string::npos ? std::string() : s.substr(from, to - from + 1);
}

std::vector<std::string> split(const std::string& setting) {
  std::vector<std::string> out;
  std::istringstream words(setting);
  for (std::string w; std::getline(words, w, ';');)
    if (w = trimmed(w); !w.empty()) out.push_back(w);
  return out;
}

// A name from a site as one of this computer's: no folder of its own making, no odd letter.
std::string file_name(std::string_view s) {
  std::string out;
  for (const char c : s) {
    const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                    std::string_view(" -_.,+()[]").find(c) != std::string_view::npos;
    out += ok ? c : '_';
  }
  while (!out.empty() && (out.front() == '.' || out.front() == ' ')) out.erase(0, 1);
  while (!out.empty() && (out.back() == '.' || out.back() == ' ')) out.pop_back();
  if (out.size() > 150) out.erase(0, out.size() - 150);  // the ending kept
  return out.empty() ? "demo" : out;
}

bool is_file(const std::string& path) {
  std::error_code ec;
  return fs::is_regular_file(path, ec);
}

}  // namespace

void DemoNet::attach(ge::console::Console& con, menu::DemosPage& page) {
  con_ = &con;
  page_ = &page;
  con.cvars().bind(
      {.name = "demo_sources",
       .fallback = "",
       .flags = ge::console::kArchive,
       .help = "Where on the net DEMOS lists recordings from. ENTER on one fetches it.",
       .kind = ge::console::CvarKind::text,
       .values = "TEXT: addresses, a semicolon between them; hub:<address>: a hub's demos; "
                 "relay:<host>:<port>: a relay's; archive:<item>: an Internet Archive item; "
                 "github:<owner>/<repo>: a repository"},
      &setting_);
  page.set_net({.sites = [this] { return sites(); },
                .add = [this](const std::string& a) { return add(a); },
                .remove = [this](const std::string& s) { remove(s); },
                .fetch = [this](const std::string& p) { fetch(p); },
                .file = [this](const std::string& p) { return file(p); },
                .words = [this](const std::string& p) { return words(p); },
                .listing = [this] { return listing(); }});
}

void DemoNet::show_game(const std::string& id, std::vector<std::string> kinds,
                        const std::string& folder) {
  id_ = id;
  kinds_ = std::move(kinds);
  folder_ = folder;
  show();
}

std::vector<std::string> DemoNet::sites() const { return split(setting_); }

std::string DemoNet::add(const std::string& address) {
  std::string named = trimmed(address);
  if (named.empty()) return "Type an address first.";
  if (named.find(';') != std::string::npos) return "One address at a time.";
  DemoSource source;
  const bool spaced = named.find_first_of(" \t") != std::string::npos;
  if (spaced || !read_demo_source(named, &source)) {
    named = "hub:" + named;  // an address alone
    if (spaced || !read_demo_source(named, &source))
      return "That is no address: a hub's (hub.example.org), a relay's (relay:host:port), an "
             "archive.org item's or a GitHub repository's.";
  }
  std::vector<std::string> all = sites();
  if (std::ranges::find(all, named) != all.end()) return "That one is listed already.";
  con_->cvars().set("demo_sources", (setting_.empty() ? "" : setting_ + ";") + named,
                    ge::console::Source::code);
  return {};
}

void DemoNet::remove(const std::string& site) {
  std::string left;
  for (const std::string& s : sites())
    if (s != site) left += (left.empty() ? "" : ";") + s;
  con_->cvars().set("demo_sources", left, ge::console::Source::code);
}

// The sites as the setting has them, those already listed kept.
void DemoNet::read_sites() {
  if (read_ == setting_) return;
  read_ = setting_;
  std::deque<Site> now;
  for (const std::string& named : split(setting_)) {
    const auto had = std::ranges::find(sites_, named, &Site::named);
    if (had != sites_.end()) {
      now.push_back(std::move(*had));
      had->named.clear();
    } else {
      now.push_back({.named = named, .list = {}});
    }
  }
  sites_ = std::move(now);
  show();
}

// Every site's recordings this game plays, in the page.
void DemoNet::show() {
  known_.clear();
  if (page_ == nullptr) return;
  std::vector<gr::RecordingFacts> facts;
  for (Site& s : sites_) {
    s.shown = s.list.state == SourceState::done;
    if (!s.shown) continue;
    const fs::path under = fs::path(folder_) / file_name(s.list.source.item);
    for (const SourceRecording& r : s.list.recordings) {
      const std::string name = r.path.substr(r.path.find_last_of('/') + 1);
      if (!ge::vfs::named_as(name, kinds_)) continue;
      gr::RecordingFacts f = r.told != nullptr ? *r.told : gr::RecordingFacts{};
      if (!f.game.empty() && f.game != id_) continue;
      f.path = "net:" + s.named + "|" + r.key;
      f.name = name;
      f.bytes = r.bytes;
      f.read = gr::ReadState::ok;
      const fs::path in = r.path.size() > name.size()
                              ? under / file_name(r.path.substr(0, r.path.size() - name.size() - 1))
                              : under;
      Known k{&r, (in / file_name(name)).string()};
      const bool have = is_file(k.file);
      known_[f.path] = std::move(k);
      if (!have) facts.push_back(std::move(f));
    }
  }
  page_->set_net_rows(std::move(facts));
}

bool DemoNet::listing() const {
  return std::ranges::any_of(sites_,
                             [](const Site& s) { return s.list.state == SourceState::running; });
}

ge::net::HttpOptions DemoNet::http() const {
  ge::net::HttpOptions o;
  if (const ge::console::Cvar* v = con_->cvars().find("cl_http_proxy"); v != nullptr)
    o.proxy = v->value;
  return o;
}

void DemoNet::frame(double now_s) {
  if (page_ == nullptr || con_ == nullptr) return;
  read_sites();
  if (page_->times_opened() != opened_) {
    opened_ = page_->times_opened();
    show();  // what was fetched meanwhile is a file now
  }
  bool came = false;
  for (Site& s : sites_) {
    if (opened_ > 0 && s.list.state != SourceState::running &&
        (s.listed_s < 0 || (now_s - s.listed_s > kAgainS && page_->up()))) {
      s.listed_s = now_s;
      DemoSource source;
      if (read_demo_source(s.named, &source)) {
        SourceOptions o;
        o.http = http();
        if (s.shown) {  // `known_` points into what goes
          s.list = {};
          show();
        }
        source_list_start(s.list, std::move(source), o, now_s);
      } else {
        s.list.state = SourceState::failed;
        con_->print("demo_sources: " + s.named + " is no address of demos.");
      }
    }
    if (s.list.state == SourceState::running && source_list_step(s.list, now_s)) {
      for (const std::string& line : s.list.said) con_->print("demos: " + line);
      if (s.list.state == SourceState::failed) {
        page_->tell("The demos at " + s.list.source.item + " could not be listed.");
        con_->print("demos: " + s.named + ": " + s.list.error);
      }
      came = true;
    }
  }
  if (came) show();
  step_fetch(now_s);
}

void DemoNet::fetch(const std::string& path) {
  const auto known = known_.find(path);
  if (known == known_.end()) return;
  std::erase_if(fetches_, [&](const Fetch& f) { return f.path == path && f.ended; });
  if (std::ranges::find(fetches_, path, &Fetch::path) != fetches_.end()) return;
  Fetch f;
  f.path = path;
  f.file = known->second.file;
  f.fetch.recording = *known->second.recording;
  fetches_.push_back(std::move(f));
}

void DemoNet::step_fetch(double now_s) {
  const auto at = std::ranges::find(fetches_, false, &Fetch::ended);
  if (at == fetches_.end()) return;
  Fetch& f = *at;
  if (!f.begun) {
    f.begun = true;
    const SourceRecording r = f.fetch.recording;
    source_fetch_start(f.fetch, r, http(), now_s);
  }
  if (!source_fetch_step(f.fetch, now_s)) return;
  f.ended = true;
  f.error = f.fetch.error;
  if (f.fetch.state == SourceState::done) {
    std::error_code ec;
    fs::create_directories(fs::path(f.file).parent_path(), ec);
    const std::string part = f.file + ".part";
    std::ofstream out(part, std::ios::binary);
    out.write(reinterpret_cast<const char*>(f.fetch.bytes.data()),
              static_cast<std::streamsize>(f.fetch.bytes.size()));
    out.close();
    if (out) fs::rename(part, f.file, ec);
    if (!out || ec) {
      fs::remove(part, ec);
      f.error = "there is no room for it on this disk";
    }
  } else if (f.error.empty()) {
    f.error = "it did not come";
  }
  if (!f.error.empty()) con_->print("demos: " + f.file + ": " + f.error);
  f.fetch = {};
}

std::string DemoNet::file(const std::string& path) const {
  const auto known = known_.find(path);
  return known != known_.end() && is_file(known->second.file) ? known->second.file : std::string();
}

std::string DemoNet::words(const std::string& path) const {
  const auto f = std::ranges::find(fetches_, path, &Fetch::path);
  if (f == fetches_.end() || (f->ended && f->error.empty())) return {};
  if (f->ended) return "It could not be fetched: " + f->error + ".";
  if (!f->begun) return "Waiting for another demo to be fetched.";
  const ge::net::HttpFetch& h = f->fetch.http;
  const size_t have = ge::net::http_received(h);
  if (h.total > 0) {
    const auto of = static_cast<uint64_t>(h.total);
    return "Fetching it: " + std::to_string(std::min<uint64_t>(100, have * 100 / of)) +
           "%, it opens once it is here.";
  }
  return "Fetching it: " + std::to_string(have / 1024) + " KB, it opens once it is here.";
}

}  // namespace shooters_edge::client
