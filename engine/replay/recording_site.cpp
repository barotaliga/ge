// Sites with recordings: the address a player types, a site's file names, and the lists a hub, a
// relay, the Internet Archive and GitHub answer with, each read into the same rows.
//
// ge:summary Site addresses read, and each kind of site's list of recordings into rows
// ge:keywords recording_site hub-list relay-list archive-metadata github-tree json file_name_of
// ge:keywords kept_at part_names zip_archives git-blob
// ge:skill replay net
// ge:test tests/replay_recording_site_test.cpp
#include "replay/recording_site.hpp"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstdio>
#include <map>
#include <set>

#include "core/json_read.hpp"
#include "net/http_fetch.hpp"
#include "net/sha1.hpp"
#include "replay/demo_name.hpp"
#include "replay/recordings_page_state.hpp"
#include "vfs/browse.hpp"

namespace ge::replay {

namespace {

using core::JsonValue;

constexpr size_t kMostName = 150;  // bytes of a file's or a folder's name
constexpr size_t kMostText = 200;  // bytes of anything a site says of a match
constexpr size_t kMostListed = 100'000;
constexpr int kHubPage = 500, kHubPages = 200;
constexpr int64_t kMostZip = int64_t{1} << 32;  // a larger one has a directory not read here

char low(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }
std::string lower(std::string_view s) {
  std::string out(s);
  for (char& c : out) c = low(c);
  return out;
}
bool begins(std::string_view s, std::string_view with) {
  return s.size() >= with.size() && lower(s.substr(0, with.size())) == with;
}
// `with` taken off the front of `s`, in any case.
bool take(std::string_view& s, std::string_view with) {
  if (!begins(s, with)) return false;
  s.remove_prefix(with.size());
  return true;
}
std::string_view trimmed(std::string_view s, std::string_view of = " \t\r\n") {
  const size_t from = s.find_first_not_of(of);
  if (from == std::string_view::npos) return {};
  return s.substr(from, s.find_last_not_of(of) - from + 1);
}
std::string swapped(std::string s, char from, char to) {
  std::replace(s.begin(), s.end(), from, to);
  return s;
}

bool plain_byte(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
         std::string_view(" -_.,+()[]").find(c) != std::string_view::npos;
}

// The folders of a path as one name, and the file's own.
std::string folders_of(std::string_view path) {
  const size_t cut = path.rfind('/');
  return cut == std::string_view::npos ? std::string()
                                       : swapped(std::string(path.substr(0, cut)), '/', '_');
}
std::string_view last_of(std::string_view path) {
  const size_t cut = path.rfind('/');
  return cut == std::string_view::npos ? path : path.substr(cut + 1);
}

// `path` lies in `folder`, or is it.
bool within(std::string_view path, std::string_view folder) {
  return folder.empty() || path == folder ||
         (path.starts_with(folder) && path.size() > folder.size() && path[folder.size()] == '/');
}

std::string two(int n) { return (n < 10 ? "0" : "") + std::to_string(n); }

bool a_host(std::string_view host) {
  if (host.empty() || host.front() == ':' || host.front() == '.') return false;
  const size_t colon = host.find(':');
  if (colon != std::string_view::npos) {
    const std::string_view port = host.substr(colon + 1);
    int n = 0;
    const auto [end, bad] = std::from_chars(port.data(), port.data() + port.size(), n);
    if (bad != std::errc{} || end != port.data() + port.size() || n < 1 || n > 65535) return false;
  }
  return std::all_of(host.begin(), host.end(), [](char c) {
    return c == ':' ||
           (plain_byte(c) && std::string_view(" ,+()[]").find(c) == std::string_view::npos);
  });
}

bool read_hub(std::string_view at, RecordingSite& out, std::string& why) {
  if (take(at, "https://"))
    out.scheme = "https";
  else if (take(at, "http://"))
    out.scheme = "http";
  if (at.ends_with('/')) at.remove_suffix(1);
  if (!a_host(at)) {
    why = "That is not a hub's address: it is a name such as hub.example.org.";
    return false;
  }
  out.host = lower(at);
  out.keeps = file_name_of(std::string_view(out.host).substr(0, out.host.find(':')));
  out.shown = (out.scheme.empty() ? "" : out.scheme + "://") + out.host;
  return true;
}

bool read_relay(std::string_view at, RecordingSite& out, std::string& why) {
  take(at, "http://");
  if (at.ends_with('/')) at.remove_suffix(1);
  if (!a_host(at) || at.find(':') == std::string_view::npos) {
    why = "A relay's address is its name and port, such as relay:tv.example.org:28000.";
    return false;
  }
  out.host = out.shown = lower(at);
  out.keeps = file_name_of(out.host);
  return true;
}

bool read_item(std::string_view at, RecordingSite& out, std::string& why) {
  at = trimmed(at, "/");
  const size_t cut = at.find('/');
  out.item = at.substr(0, cut);
  if (cut != std::string_view::npos) out.folder = at.substr(cut + 1);
  if (out.item.empty()) {
    why = "Which item? It is the last part of its page's address at archive.org.";
    return false;
  }
  out.shown = std::string(at);
  out.keeps = file_name_of(out.item);
  return true;
}

bool read_repository(std::string_view at, bool page, RecordingSite& out, std::string& why) {
  at = trimmed(at, "/");
  const size_t cut = at.find('/');
  std::string_view owner = at.substr(0, cut), repo, rest;
  if (cut != std::string_view::npos) {
    repo = at.substr(cut + 1);
    const size_t end = repo.find('/');
    if (end != std::string_view::npos) {
      rest = repo.substr(end + 1);
      repo = repo.substr(0, end);
    }
  }
  if (page && (take(rest, "tree/") || take(rest, "blob/"))) {
    const size_t end = rest.find('/');
    out.ref = rest.substr(0, end);
    rest = end == std::string_view::npos ? std::string_view{} : rest.substr(end + 1);
  } else if (const size_t ref = repo.find('@'); ref != std::string_view::npos) {
    out.ref = repo.substr(ref + 1);
    repo = repo.substr(0, ref);
  }
  if (repo.ends_with(".git")) repo.remove_suffix(4);
  if (owner.empty() || repo.empty()) {
    why = "A repository's address is its owner and its name, such as github:someone/demos.";
    return false;
  }
  out.item = std::string(owner) + '/' + std::string(repo);
  out.folder = rest;
  out.shown = out.item + (out.ref.empty() ? "" : "@" + out.ref) +
              (out.folder.empty() ? "" : "/" + out.folder);
  out.keeps = file_name_of(out.item);
  return true;
}

// A site's words about a match: no control byte, and not too many.
std::string said(const JsonValue& v) {
  std::string out;
  for (const char c : v.text)
    if (static_cast<unsigned char>(c) >= ' ' && c != 0x7f && out.size() < kMostText) out += c;
  return out;
}
int64_t whole(const JsonValue& v) {  // archive.org writes its numbers as text
  int64_t n = 0;
  if (v.kind == JsonValue::Kind::string)
    std::from_chars(v.text.data(), v.text.data() + v.text.size(), n);
  else if (v.number > -9e15 && v.number < 9e15)
    n = static_cast<int64_t>(v.number);
  return n;
}
int32_t figure(const JsonValue& v) {
  return static_cast<int32_t>(std::clamp<int64_t>(whole(v), -1'000'000'000, 1'000'000'000));
}

// The next part of a dotted path, and that part as a place in a list of at most `most`.
std::string_view part(std::string_view& path) {
  const size_t dot = path.find('.');
  const std::string_view first = path.substr(0, dot);
  path = dot == std::string_view::npos ? std::string_view{} : path.substr(dot + 1);
  return first;
}
template <class T>
T* place(std::vector<T>& all, std::string_view& path, size_t most) {
  const std::string_view digits = part(path);
  size_t at = 0;
  const auto [end, bad] = std::from_chars(digits.data(), digits.data() + digits.size(), at);
  if (bad != std::errc{} || end != digits.data() + digits.size() || at >= most) return nullptr;
  if (at >= all.size()) all.resize(at + 1);
  return &all[at];
}

struct HubRow {
  RecordingFacts facts;
  std::string sha, file, kind, plays;
  std::string relay;  // of a relay's row
};

void hub_word(HubRow& r, std::string_view path, const JsonValue& v) {
  static const std::map<std::string_view, std::string RecordingFacts::*> kTexts = {
      {"map", &RecordingFacts::map},
      {"mode", &RecordingFacts::mode},
      {"server", &RecordingFacts::server},
      {"game", &RecordingFacts::game}};
  const std::string_view field = part(path);
  if (const auto text = kTexts.find(field); text != kTexts.end()) {
    r.facts.*text->second = said(v);
  } else if (field == "players") {
    if (RecordedPlayer* p = place(r.facts.players, path, 256)) {
      if (path == "name") p->name = said(v);
      if (path == "team") p->team = said(v);
      if (path == "score") p->score = figure(v);
    }
  } else if (field == "teams") {
    if (RecordedTeam* t = place(r.facts.teams, path, 32)) {
      if (path == "name") t->name = said(v);
      if (path == "score") t->score = figure(v);
    }
  } else if (field == "sides") {
    if (RecordedTeam* t = place(r.facts.teams, path, 32)) t->name = said(v);
  } else if (field == "start" || field == "time") {
    r.facts.start_s = whole(v);
  } else if (field == "duration_ms") {
    r.facts.duration_ms = whole(v);
  } else if (field == "size") {
    r.facts.bytes = static_cast<uint64_t>(std::max<int64_t>(0, whole(v)));
  } else if (field == "sha256") {
    r.sha = said(v);
  } else if (field == "file") {
    r.file = v.text;
  } else if (field == "kind") {
    r.kind = v.text;
  } else if (field == "plays") {
    r.plays = v.text;
  } else if (field == "relay") {
    r.relay = v.text;
  } else if (field == "name") {
    r.facts.name = said(v);
  }
}

// What the site did not say, off the file's name.
void fill_by_name(RecordingFacts& f, std::string_view file, const SiteReading& how) {
  if (!how.by_name) return;
  RecordingFacts told;
  how.by_name(std::string(file), told);
  const auto fill = [](std::string& into, std::string& from) {
    if (into.empty()) into = std::move(from);
  };
  fill(f.map, told.map);
  fill(f.map_title, told.map_title);
  fill(f.mode, told.mode);
  fill(f.game, told.game);
  fill(f.server, told.server);
  fill(f.recorder, told.recorder);
  if (f.start_s == 0) f.start_s = told.start_s;
  if (f.players.empty() && f.teams.empty()) {
    f.players = std::move(told.players);
    f.teams = std::move(told.teams);
    f.teamplay = told.teamplay;
  }
}

std::string hub_file(const HubRow& r) {
  const DemoClock at = demo_clock(r.facts.start_s, 0);
  std::string out = std::to_string(at.year) + '-' + two(at.month) + '-' + two(at.day) + ' ' +
                    two(at.hour) + two(at.minute);
  for (const std::string& word : {r.facts.mode, r.facts.map})
    if (!word.empty()) out += ' ' + swapped(word, '/', '-');
  return out + whole_ending(last_of(r.file));
}

bool read_hub_list(const RecordingSite&, const SiteQuestion& asked, std::string_view body,
                   const SiteReading& how, SiteListing& out, std::string& why) {
  core::FlatJson all;
  if (!core::read_flat(body, all, why, true)) return false;
  if (!all.contains("total") || !all.contains("page")) {
    why = "it is no hub";
    return false;
  }
  std::vector<HubRow> rows, relayed;
  int page = 1, pages = 1;
  for (const auto& [key, v] : all) {
    std::string_view path(key);
    const std::string_view first = part(path);
    if (first == "page") page = figure(v);
    if (first == "pages") pages = figure(v);
    std::vector<HubRow>* into = first == "demos"         ? &rows
                                : first == "relay_demos" ? &relayed
                                                         : nullptr;
    if (into != nullptr)
      if (HubRow* r = place(*into, path, 10'000)) hub_word(*r, path, v);
  }
  const size_t scheme = asked.url.find("://");
  const std::string base = asked.url.substr(0, asked.url.find('/', scheme + 3));
  for (HubRow& r : rows) {
    const std::string& plays = r.plays.empty() ? r.facts.game : r.plays;
    if (r.kind == "run" || !r.file.starts_with('/') || r.file.starts_with("//")) continue;
    if (!how.plays.empty() && !plays.empty() && plays != how.plays) continue;
    SiteRecording one;
    r.facts.name = file_name_of(hub_file(r));
    r.facts.teamplay = r.facts.teams.size() > 1;
    one.url = r.facts.path = base + r.file;
    one.folder = r.facts.server.empty() ? "unnamed server" : swapped(r.facts.server, '/', '-');
    one.sha256 = lower(r.sha);
    one.facts = std::move(r.facts);
    out.recordings.push_back(std::move(one));
  }
  for (HubRow& r : relayed) {
    net::HttpUrl url;
    if (!net::read_http_url(r.file, url) || !vfs::named_as(r.facts.name, how.endings)) continue;
    SiteRecording one;
    one.url = r.facts.path = r.file;
    one.folder = swapped(r.relay, '/', '-');
    fill_by_name(r.facts, r.facts.name, how);
    r.facts.name = file_name_of(r.facts.name);
    one.facts = std::move(r.facts);
    out.recordings.push_back(std::move(one));
  }
  out.next.clear();
  if (page < std::min(pages, kHubPages))
    out.next = asked.url.substr(0, asked.url.rfind('=') + 1) + std::to_string(page + 1);
  return true;
}

// A file at a site: a recording, an archive to look into, or neither.
void add_file(const SiteReading& how, std::string_view path, SiteRecording one, SiteListing& out) {
  if (out.recordings.size() >= kMostListed) return;
  const std::string_view name = last_of(path);
  const std::string folded = lower(name);
  // A game's own kind of archive may be a recording to it too; looked into first.
  int kind = -1;
  for (size_t k = 0; k < how.archives.size() && kind < 0; k++)
    if (one.facts.bytes > 0 && folded.ends_with(lower(how.archives[k].ending)))
      kind = static_cast<int>(k);
  const bool packed =
      vfs::wrapper_extension(folded.substr(std::min(folded.rfind('.'), folded.size())));
  if (vfs::named_as(name, how.endings) && (kind < 0 || packed)) {
    fill_by_name(one.facts, name, how);
    one.facts.path = one.url;
    one.facts.name = file_name_of(name);
    one.folder = folders_of(path);
    out.recordings.push_back(std::move(one));
    return;
  }
  if (kind >= 0)
    out.archives.push_back({one.url, std::string(path), one.facts.bytes, one.facts.written_s, kind,
                            one.sha1, one.blob});
}

struct ListedFile {
  std::string path, type, sha;
  int64_t bytes = 0, written_s = 0;
};

// `list` ("files", "tree") of the answer, each with its place under `named`.
bool read_files(std::string_view body, std::string_view list, std::string_view named,
                std::vector<ListedFile>& out, std::string& why) {
  core::FlatJson all;
  if (!core::read_flat(body, all, why, true)) return false;
  for (const auto& [key, v] : all) {
    std::string_view path(key);
    if (part(path) != list) continue;
    ListedFile* f = place(out, path, 1'000'000);
    if (f == nullptr) continue;
    if (path == named) f->path = v.text;
    if (path == "type") f->type = v.text;
    if (path == "sha" || path == "sha1") f->sha = lower(v.text);
    if (path == "size") f->bytes = whole(v);
    if (path == "mtime") f->written_s = whole(v);
  }
  if (out.empty()) why = "it lists no files";
  return !out.empty();
}

// Where the last folder of `path` ends, past its '/'; 0 when it lies in none.
size_t folders_end(std::string_view path) {
  const size_t cut = path.rfind('/');
  return cut == std::string_view::npos ? 0 : cut + 1;
}

// A page's words from the end of the tag `text` begins in to `end`.
std::string page_text(std::string_view text, std::string_view end) {
  text.remove_prefix(std::min(text.find('>'), text.size()));
  if (!text.empty()) text.remove_prefix(1);
  text = trimmed(text.substr(0, text.find(end)));
  std::string out;
  while (!text.empty()) {
    static constexpr std::pair<std::string_view, char> kMarks[] = {
        {"&amp;", '&'},  {"&lt;", '<'},    {"&gt;", '>'},
        {"&quot;", '"'}, {"&#039;", '\''}, {"&#39;", '\''}};
    const auto mark = std::find_if(std::begin(kMarks), std::end(kMarks),
                                   [&](const auto& m) { return text.starts_with(m.first); });
    const bool found = mark != std::end(kMarks);
    const char c = found ? mark->second : text.front();
    if (static_cast<unsigned char>(c) >= ' ' && c != 0x7f) out += c;
    text.remove_prefix(found ? mark->first.size() : 1);
  }
  return out;
}

// "2011-01-22 15:02:46" as Unix seconds; 0 when it is none.
int64_t page_time(const std::string& text) {
  int y = 0, mo = 0, d = 0, h = 0, mi = 0, s = 0;
  if (std::sscanf(text.c_str(), "%4d-%2d-%2d %2d:%2d:%2d", &y, &mo, &d, &h, &mi, &s) < 5) return 0;
  const std::chrono::year_month_day day{std::chrono::year(y),
                                        std::chrono::month(static_cast<unsigned>(mo)),
                                        std::chrono::day(static_cast<unsigned>(d))};
  if (!day.ok()) return 0;
  return int64_t{std::chrono::sys_days(day).time_since_epoch().count()} * 86400 +
         int64_t{h} * 3600 + int64_t{mi} * 60 + s;
}

SiteRecording recording_of(const ListedFile& f, std::string url, bool blob) {
  SiteRecording one;
  one.url = std::move(url);
  one.sha1 = f.sha;
  one.blob = blob;
  one.facts.bytes = static_cast<uint64_t>(std::max<int64_t>(0, f.bytes));
  one.facts.written_s = f.written_s;
  return one;
}

}  // namespace

std::string file_name_of(std::string_view name) {
  std::string out(name);
  for (char& c : out)
    if (!plain_byte(c)) c = '_';
  out = trimmed(out, " .");
  if (out.size() > kMostName) {
    std::string ending = whole_ending(out);
    if (ending.size() > kMostName / 2) ending.clear();
    out = std::string(trimmed(out.substr(0, kMostName - ending.size()), " .")) + ending;
  }
  return out.empty() ? "_" : out;
}

bool read_site(std::string_view typed, RecordingSite& out, std::string& why,
               const SiteReading* how) {
  out = {};
  std::string_view at = trimmed(typed);
  if (at.find(';') != std::string_view::npos) {
    why = "One address at a time.";
    return false;
  }
  if (at.find_first_of(" \t") != std::string_view::npos) {
    why = "An address has no spaces in it.";
    return false;
  }
  if (at.empty()) {
    why = "Type a site's address first.";
    return false;
  }
  for (size_t i = 0; how != nullptr && i < how->own.size(); i++) {
    const std::string& its = how->own[i].word;
    if (!take(at, its)) continue;
    out.kind = SiteKind::own;
    out.own = i;
    out.item = at;
    out.words = its + out.item;
    out.shown = at.empty() ? its.substr(0, its.find(':')) : out.words;
    out.keeps = file_name_of(out.shown);
    return true;
  }
  std::string word = "hub:";
  bool ok = false;
  const auto page_at = [&at](std::string_view host) {
    std::string_view page = at;
    if (!take(page, "https://")) take(page, "http://");
    take(page, "www.");
    if (!take(page, host)) return std::string_view{};
    return page;
  };
  if (take(at, "relay:")) {
    word = "relay:";
    out.kind = SiteKind::relay;
    ok = read_relay(at, out, why);
  } else if (take(at, "archive:")) {
    word = "archive:";
    out.kind = SiteKind::archive;
    ok = read_item(at, out, why);
  } else if (take(at, "github:")) {
    word = "github:";
    out.kind = SiteKind::github;
    ok = read_repository(at, false, out, why);
  } else if (std::string_view page = page_at("archive.org/"); !page.empty()) {
    word = "archive:";
    out.kind = SiteKind::archive;
    if (!take(page, "details/")) take(page, "download/");
    ok = read_item(page, out, why);
  } else if (page = page_at("github.com/"); !page.empty()) {
    word = "github:";
    out.kind = SiteKind::github;
    ok = read_repository(page, true, out, why);
  } else {
    take(at, "hub:");
    ok = read_hub(at, out, why);
  }
  out.words = word + out.shown;
  return ok;
}

std::vector<std::string> site_words(std::string_view setting) {
  std::vector<std::string> out;
  while (!setting.empty()) {
    const size_t end = std::min(setting.find(';'), setting.size());
    if (const std::string_view one = trimmed(setting.substr(0, end)); !one.empty())
      out.emplace_back(one);
    setting.remove_prefix(std::min(end + 1, setting.size()));
  }
  return out;
}

std::vector<SiteQuestion> site_questions(const RecordingSite& site, const SiteReading& how) {
  const auto hub = [&](const std::string& scheme) {
    return SiteQuestion{scheme + "://" + site.host +
                            "/v1/demos?scores=1&per=" + std::to_string(kHubPage) + "&page=1",
                        SiteKind::hub};
  };
  const std::string relay = "http://" + site.host;
  switch (site.kind) {
    case SiteKind::hub: {
      if (!site.scheme.empty()) return {hub(site.scheme)};
      // A host with a port may be a relay; one without is asked the safe way first.
      if (site.host.find(':') == std::string::npos) return {hub("https"), hub("http")};
      return {hub("http"),
              hub("https"),
              {relay + "/demo_filenames", SiteKind::relay},
              {relay + "/demo_filenames.txt", SiteKind::relay}};
    }
    case SiteKind::relay:
      return {{relay + "/demo_filenames", SiteKind::relay},
              {relay + "/demo_filenames.txt", SiteKind::relay}};
    case SiteKind::archive:
      return {{how.archive_org + "/metadata/" + net::url_escape(site.item), SiteKind::archive}};
    case SiteKind::github:
      return {{how.github + "/repos/" + net::url_escape(site.item) + "/git/trees/" +
                   (site.ref.empty() ? "HEAD" : net::url_escape(site.ref)) + "?recursive=1",
               SiteKind::github}};
    case SiteKind::own:
      break;
  }
  return {};
}

std::vector<std::string> relay_list_names(std::string_view body,
                                          const std::function<bool(std::string_view)>& takes,
                                          size_t most) {
  std::vector<std::string> out;
  while (!body.empty() && out.size() < most) {
    const size_t end = std::min(body.find('\n'), body.size());
    std::string_view line = trimmed(body.substr(0, end));
    body.remove_prefix(std::min(end + 1, body.size()));
    const size_t space = line.find_last_of(" \t");
    if (space != std::string_view::npos) line.remove_prefix(space + 1);
    if (takes(line)) out.emplace_back(line);
  }
  return out;
}

bool read_site_list(const RecordingSite& site, const SiteQuestion& asked, std::string_view body,
                    const SiteReading& how, SiteListing& out, std::string& why) {
  if (asked.answers == SiteKind::hub) return read_hub_list(site, asked, body, how, out, why);
  out.next.clear();
  if (asked.answers == SiteKind::relay) {
    const auto takes = [&](std::string_view name) {
      return name.size() <= kMostText && !name.starts_with('.') &&
             name.find_first_of("/\\") == std::string_view::npos &&
             std::none_of(
                 name.begin(), name.end(),
                 [](char c) { return static_cast<unsigned char>(c) < ' ' || c == 0x7f; }) &&
             vfs::named_as(name, how.endings);
    };
    const std::vector<std::string> names = relay_list_names(body, takes, kMostListed);
    for (const std::string& name : names) {
      SiteRecording one;
      one.url = "http://" + site.host + "/demos/" + net::url_escape(name);
      add_file(how, name, std::move(one), out);
    }
    why = names.empty() ? "it lists no demos" : "";
    return !names.empty();
  }
  std::vector<ListedFile> files;
  const bool item = asked.answers == SiteKind::archive;
  if (!read_files(body, item ? "files" : "tree", item ? "name" : "path", files, why)) return false;
  const std::string base = item ? how.archive_org + "/download/" + net::url_escape(site.item) + "/"
                                : how.github_files + "/" + net::url_escape(site.item) + "/" +
                                      (site.ref.empty() ? "HEAD" : net::url_escape(site.ref)) + "/";
  for (const ListedFile& f : files) {
    if (f.path.empty() || (!item && f.type != "blob") || !within(f.path, site.folder)) continue;
    SiteRecording one = recording_of(f, base + net::url_escape(f.path), !item);
    const std::string name = lower(f.path);
    if (item && f.bytes > 0 &&
        (name.ends_with(".tar") || (name.ends_with(".zip") && f.bytes >= kMostZip))) {
      out.archives.push_back(
          {one.url, f.path, one.facts.bytes, f.written_s, kListedByPage, one.sha1, false});
      continue;
    }
    add_file(how, f.path, std::move(one), out);
  }
  return true;
}

std::string archive_page(const SiteArchive& archive) { return archive.url + '/'; }

bool read_archive_page(const SiteArchive& archive, std::string_view body, const SiteReading& how,
                       SiteListing& out, std::string& why) {
  std::vector<ListedFile> files;
  while (files.size() < kMostListed) {
    const size_t at = body.find("<tr");
    if (at == std::string_view::npos) break;
    body.remove_prefix(at + 3);
    std::string_view row = body.substr(0, body.find("<tr"));
    const size_t link = row.find("<a ");
    if (link == std::string_view::npos) continue;  // the heading, or a folder
    row.remove_prefix(link);
    ListedFile f;
    f.path = swapped(page_text(row, "</a>"), '\\', '/');
    // After the link: a picture's, when it was written, and its size.
    std::string_view written, size;
    for (size_t cell = row.find("<td"); cell != std::string_view::npos; cell = row.find("<td")) {
      row.remove_prefix(cell + 3);
      written = size;
      size = row.substr(0, row.find("<td"));
    }
    f.written_s = page_time(page_text(written, "<"));
    const std::string digits = page_text(size, "<");
    std::from_chars(digits.data(), digits.data() + digits.size(), f.bytes);
    if (f.bytes > 0 && !f.path.empty() && f.path.size() < 1024 && !f.path.ends_with('/'))
      files.push_back(std::move(f));
  }
  if (files.empty()) {
    why = "its page lists no files";
    return false;
  }
  // The folders they all lie in tell nothing of any one of them, but for the last.
  size_t shared = folders_end(files.front().path);
  for (const ListedFile& f : files)
    while (shared > 0 && f.path.compare(0, shared, files.front().path, 0, shared) != 0)
      shared = folders_end(std::string_view(files.front().path).substr(0, shared - 1));
  if (shared > 0) shared = folders_end(std::string_view(files.front().path).substr(0, shared - 1));
  for (const ListedFile& f : files) {
    if (out.recordings.size() >= kMostListed) break;
    const std::string_view name = last_of(f.path);
    SiteRecording one;
    if (!vfs::named_as(name, how.endings)) {
      for (size_t k = 0; k < how.archives.size() && one.opens < 0; k++)
        if (lower(name).ends_with(lower(how.archives[k].ending))) one.opens = static_cast<int>(k);
      if (one.opens < 0) continue;
    }
    // A member's own folders are one word in its address.
    std::string path = net::url_escape(f.path);
    for (size_t at = path.find('/'); at != std::string::npos; at = path.find('/', at))
      path.replace(at, 1, "%2F");
    one.url = one.facts.path = archive_page(archive) + path;
    one.slow = true;
    one.folder = folders_of(archive.path + '/' + f.path.substr(shared));
    one.facts.name = file_name_of(name);
    one.facts.bytes = static_cast<uint64_t>(f.bytes);
    one.facts.written_s = f.written_s;
    fill_by_name(one.facts, name, how);
    out.recordings.push_back(std::move(one));
  }
  return true;
}

void add_whole(const SiteArchive& archive, const SiteReading& how, SiteListing& out) {
  if (!vfs::named_as(last_of(archive.path), how.endings)) return;
  SiteRecording one;
  one.url = one.facts.path = archive.url;
  one.sha1 = archive.sha1;
  one.blob = archive.blob;
  one.folder = folders_of(archive.path);
  one.facts.name = file_name_of(last_of(archive.path));
  one.facts.bytes = archive.bytes;
  one.facts.written_s = archive.written_s;
  fill_by_name(one.facts, last_of(archive.path), how);
  out.recordings.push_back(std::move(one));
}

void add_archived(const SiteArchive& archive, const std::vector<ArchivedRecording>& inside,
                  const SiteReading& how, SiteListing& out) {
  for (const ArchivedRecording& a : inside) {
    const std::string path = archive.path + '/' + swapped(a.name, '\\', '/');
    if (out.recordings.size() >= kMostListed) return;
    if (!vfs::named_as(last_of(path), how.endings)) continue;
    SiteRecording one;
    one.url = archive.url;
    one.archive = archive.kind;
    one.archive_bytes = archive.bytes;
    one.inside = a;
    one.folder = folders_of(path);
    one.facts.path = archive.url + '#' + a.name;
    one.facts.name = file_name_of(last_of(path));
    one.facts.bytes = a.bytes;
    one.facts.written_s = archive.written_s;
    fill_by_name(one.facts, last_of(path), how);
    out.recordings.push_back(std::move(one));
  }
}

std::string kept_at(const RecordingSite& site, const SiteRecording& r) {
  std::string out = site.keeps + '/';
  if (!r.folder.empty()) out += file_name_of(r.folder) + '/';
  if (r.opens < 0) return out + r.facts.name;
  return out + file_name_of(r.facts.name.substr(0, r.facts.name.rfind('.')));
}

void part_names(std::vector<SiteRecording>& all) {
  std::set<std::string> taken;
  for (SiteRecording& r : all) {
    // Names that differ in their letters' case alone are one file on some systems.
    const std::string folder = lower(file_name_of(r.folder)) + '/';
    if (taken.insert(folder + lower(r.facts.name)).second) continue;
    const std::string own =
        lower((r.sha256.size() >= 8 ? r.sha256 : net::sha1_hex(r.facts.path)).substr(0, 8));
    const std::string ending = whole_ending(r.facts.name);
    std::string name = r.facts.name.substr(0, r.facts.name.size() - ending.size());
    name.resize(std::min(name.size(), kMostName - ending.size() - 9));
    name.append(" ").append(own).append(ending);
    r.facts.name = file_name_of(name);
    taken.insert(folder + lower(r.facts.name));
  }
}

ArchiveKind zip_archives() {
  return {.ending = ".zip",
          .list =
              [](const vfs::BytesAt& from, uint64_t size, std::vector<ArchivedRecording>& out,
                 std::string& why) {
                std::vector<vfs::ZipEntry> entries;
                if (!vfs::list_zip_in(from, size, "the archive", &entries, &why)) return false;
                out.clear();
                out.reserve(entries.size());
                for (vfs::ZipEntry& e : entries) out.push_back({std::move(e.name), e.size, {}});
                return true;
              },
          .take =
              [](const vfs::BytesAt& from, uint64_t size, const ArchivedRecording& which,
                 std::vector<uint8_t>& out, std::string& why) {
                return vfs::read_zip_in(from, size, "the archive", which.name, &out, &why);
              }};
}

}  // namespace ge::replay
