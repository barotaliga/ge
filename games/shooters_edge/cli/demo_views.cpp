// The other views of a match (demo_finder_internal.hpp): what lies beside a recording at its
// source, fetched one at a time, and everything the player has grouped as DEMOS groups it.
//
// ge:summary A match's every view found for secli's demos play: fetched from beside it and grouped
// ge:keywords find_views match-views whole-match eyes beside demos-tried demos-play join
// ge:skill replay agent-interface
// ge:test tests/shooters_edge_cli_demos_views_test.cpp
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <map>
#include <thread>
#include <utility>

#include "core/json_tree.hpp"
#include "replay/library_groups.hpp"
#include "shooters_edge/cli/demo_finder_internal.hpp"
#include "shooters_edge/client/demos/demo_facts.hpp"
#include "shooters_edge/client/demos/demo_pack.hpp"
#include "shooters_edge/client/demos/together_play.hpp"

namespace shooters_edge::cli::demos {

namespace {

constexpr size_t kMostFiles = 200;  // fetched unasked
constexpr uint64_t kMostBytes = 300ull << 20;
constexpr int64_t kSameDayS = 86400;  // one may say its day alone, or a clock of elsewhere
constexpr int64_t kTriedS = int64_t{7} * 86400;
constexpr const char* kTriedFile = "demos-tried.json";

int64_t clock_s() {
  return std::chrono::duration_cast<std::chrono::seconds>(
             std::chrono::system_clock::now().time_since_epoch())
      .count();
}

// What would not come, and when it was asked for.
using Tried = std::map<std::string, int64_t>;

Tried read_tried(const gc::Ctx& ctx) {
  Tried out;
  std::string text, error;
  ge::core::JsonNode all;
  if (!gc::read_text(fs::path(ctx.places.state) / kTriedFile, text) ||
      !ge::core::parse_json(text, all, error))
    return out;
  for (const ge::core::JsonNode& t : all.items) {
    const ge::core::JsonNode *path = t.find("path"), *at = t.find("at");
    if (path == nullptr || at == nullptr) continue;
    const auto when = static_cast<int64_t>(at->number());
    if (clock_s() - when < kTriedS) out[path->text] = when;
  }
  return out;
}

void keep_tried(const gc::Ctx& ctx, const Tried& tried) {
  std::vector<std::string> rows;
  rows.reserve(tried.size());
  for (const auto& [path, at] : tried)
    rows.push_back(json_obj({{"path", json_str(path)}, {"at", json_num(at)}}));
  const std::string text = json_arr(rows);
  write_bytes(fs::path(ctx.places.state) / kTriedFile,
              {reinterpret_cast<const uint8_t*>(text.data()), text.size()});
}

// A folder's letters and digits: one at a site and the one its recordings are kept in here differ
// in the rest alone.
std::string bare(std::string_view folder) {
  std::string out;
  for (const char c : folder)
    if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) out += c;
  return out;
}

// Whether `file` was fetched from a site's `folder`.
bool lies_in(const std::string& file, const std::string& folder) {
  const std::string want = bare(folder);
  if (want.empty()) return false;
  for (fs::path at = fs::path(file).parent_path(); at.has_relative_path(); at = at.parent_path()) {
    const std::string name = at.filename().string();
    if (bare(name) == want) return true;
    if (name == "net-demos") return false;
  }
  return false;
}

// A list that says what a recording is tells two matches apart before either is fetched.
bool may_be(const gr::RecordingFacts& row, const gr::RecordingFacts& f) {
  if (!row.map.empty() && !f.map.empty() && row.map != f.map) return false;
  return row.start_s == 0 || f.start_s == 0 || std::abs(row.start_s - f.start_s) <= kSameDayS;
}

std::string megabytes(uint64_t bytes) {
  return std::to_string((bytes + (1u << 20) - 1) >> 20) + " MB";
}
void say(const std::string& line) {
  std::fprintf(stderr, "%s\n", line.c_str());
  std::fflush(stderr);
}

// Steps the sites until `done`, or `until`.
template <class Done>
bool step_until(gr::NetRecordings& net, double until, Done done) {
  for (;;) {
    net.step();
    if (done()) return true;
    if (now_s() >= until) return false;
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
}

constexpr size_t kMostBesideRead = 60;  // files of a folder DEMOS does not list

// The demos in the folder `file` lies in, which is none DEMOS looks in, added to `list`.
template <class List>
void add_folder(const GameDemos& g, const std::string& file, List& list) {
  std::error_code ec;
  size_t read = 0;
  std::vector<fs::path> beside;
  for (const fs::directory_entry& e : fs::directory_iterator(fs::path(file).parent_path(), ec))
    if (e.is_regular_file(ec) && e.path() != fs::path(file) && e.path().extension() != ".geds")
      beside.push_back(e.path());
  std::ranges::sort(beside);
  for (const fs::path& other : beside) {
    gr::RecordingFacts facts;
    std::string why;
    if (read >= kMostBesideRead) return;
    if (!cl::demo_name(other.filename().string())) continue;
    read++;
    if (cl::list_demo_file(other.string(), &cl::adapter_of(*g.game), facts, why) !=
        cl::ListedDemo::read)
      continue;
    facts.path = other.string();
    list.push_back(
        gr::make_recording(std::move(facts), [](std::string_view s) { return plain(s); }, 0));
  }
}

// Every recording the player has of `p`'s match, `p` first and each player once.
std::vector<MatchView> views_here(GameDemos& g, const Picked& p, const gr::RecordingFacts& f) {
  g.library.run_now();
  std::vector<gr::RecordingRef> list = g.library.rows()->list;
  std::error_code ec;
  auto at = std::ranges::find_if(list, [&](const gr::RecordingRef& r) {
    return r->facts.path == p.file || fs::equivalent(r->facts.path, p.file, ec);
  });
  if (at == list.end()) {
    gr::RecordingFacts mine = f;
    mine.path = p.file;
    list.push_back(
        gr::make_recording(std::move(mine), [](std::string_view s) { return plain(s); }, 0));
    at = list.end() - 1;
    // A joined demo has the others in it.
    if (fs::path(p.file).extension() != ".geds") add_folder(g, p.file, list);
    at = std::ranges::find_if(list, [&](const auto& r) { return r->facts.path == p.file; });
  }
  const auto row = static_cast<uint32_t>(at - list.begin());
  std::vector<gr::RecordingFacts> copies = {list[row]->facts};
  const gr::RecordingGroups groups = gr::group_recordings(list);
  if (const int32_t in = groups.copies_of[row]; in >= 0)
    for (const uint32_t other : groups.all[static_cast<size_t>(in)].rows)
      if (other != row) copies.push_back(list[other]->facts);
  std::vector<MatchView> out = {{plain(f.recorder), p.file}};
  const std::vector<std::string> join = cl::files_to_join(copies);
  for (const gr::RecordingFacts& c : copies)
    if (std::ranges::find(join, c.path) != join.end()) out.push_back({plain(c.recorder), c.path});
  return out;
}

}  // namespace

MatchViews find_views(gc::Ctx& ctx, const Picked& p, const gr::RecordingFacts& f, Beside beside,
                      double wait_s) {
  MatchViews out;
  GameDemos& g = *p.in;
  const bool from_net = p.file.find("net-demos") != std::string::npos;
  open_library(g, !from_net ? std::string() : p.from.empty() ? with_known_sites(g) : p.from);
  out.all = views_here(g, p, f);
  const auto players = static_cast<size_t>(std::ranges::count_if(
      f.players, [](const gr::RecordedPlayer& who) { return !who.spectator; }));
  const auto whole = [&] { return players > 0 && out.all.size() >= players; };
  if (!from_net || whole()) return out;

  const double until = now_s() + wait_s;
  g.net.open(now_s());
  step_until(g.net, until, [&] { return g.net.settled(); });
  Tried tried = read_tried(ctx);
  std::vector<gr::RecordingFacts> rest;
  for (const gr::RecordingRef& r : g.net.rows()->list)
    if (lies_in(p.file, r->facts.folder) && may_be(r->facts, f) && !tried.contains(r->facts.path) &&
        g.net.file_of(r->facts.path).empty()) {
      rest.push_back(r->facts);
      out.left_bytes += r->facts.bytes;
    }
  out.left = rest.size();
  out.too_many = out.left > kMostFiles || out.left_bytes > kMostBytes;
  if (rest.empty() || beside == Beside::leave || (out.too_many && beside != Beside::bring_all))
    return out;

  say("looking for the match's other views: " + std::to_string(rest.size()) +
      " recordings beside it at its source, " + megabytes(out.left_bytes) +
      " (kept, so only this once)");
  for (size_t i = 0; i < rest.size() && !whole() && now_s() < until; i++) {
    const gr::RecordingFacts& r = rest[i];
    say("  " + std::to_string(i + 1) + " of " + std::to_string(rest.size()) + "  " + r.name);
    g.net.fetch(r.path);
    const bool over = step_until(g.net, until, [&] {
      return !g.net.file_of(r.path).empty() ||
             g.net.fetching(r.path).state == gr::NetFetch::State::failed;
    });
    if (!over) break;
    out.left--;
    out.left_bytes -= std::min(out.left_bytes, r.bytes);
    if (g.net.file_of(r.path).empty()) {
      say("    not read: " + g.net.fetching(r.path).why);
      out.failed++;
      tried[r.path] = clock_s();
      keep_tried(ctx, tried);
      continue;
    }
    out.brought++;
    out.all = views_here(g, p, f);
  }
  return out;
}

}  // namespace shooters_edge::cli::demos
