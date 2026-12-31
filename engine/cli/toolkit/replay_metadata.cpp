// Demo metadata at the command line: demos read by the linked games' readers, a `.ged` by the
// engine's.
//
// ge:summary replay metadata, index and find: demos read, their JSON shown, written, kept, searched
// ge:keywords toolkit replay find embed filter metadata index scoreboard summary again write
// ge:skill agent-interface replay
// ge:test tests/toolkit_replay_metadata_test.cpp
#include "cli/toolkit/replay_metadata.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "assets/sha256.hpp"
#include "core/file_time.hpp"
#include "core/json_write.hpp"
#include "core/replace_file.hpp"
#include "replay/library_search.hpp"
#include "replay/metadata_block.hpp"
#include "replay/metadata_facts.hpp"
#include "replay/metadata_index.hpp"
#include "replay/metadata_own.hpp"
#include "replay/metadata_stream.hpp"

namespace ge::toolkit {

namespace {

namespace fs = std::filesystem;
namespace md = replay::metadata;

// Grows when a reader tells more or differently: an index made before is then read anew.
constexpr std::string_view kReadersVersion = "1";

md::Generator program() {
  md::Generator g;
  g.name = "gameengine2";
  g.version = std::string(kReadersVersion);
  return g;
}

std::vector<md::DemoReader> readers_of(const Call& call) {
  std::vector<md::DemoReader> all(call.demo_readers.begin(), call.demo_readers.end());
  all.push_back(md::stream_reader());
  return all;
}

int64_t now_s() {
  return std::chrono::duration_cast<std::chrono::seconds>(
             std::chrono::system_clock::now().time_since_epoch())
      .count();
}

bool bytes_of(const fs::path& path, std::vector<uint8_t>& out) {
  std::error_code ec;
  if (!fs::is_regular_file(path, ec)) return false;
  std::ifstream in(path, std::ios::binary);
  if (!in) return false;
  out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
  return !in.bad();
}

bool put(const fs::path& path, const std::string& text) {
  const auto* p = reinterpret_cast<const uint8_t*>(text.data());
  return core::replace_file(path, {p, text.size()});
}

std::string clock(int64_t ms) {
  char s[32];
  std::snprintf(s, sizeof s, "%lld:%02lld", static_cast<long long>(ms / 60000),
                static_cast<long long>(ms / 1000 % 60));
  return s;
}

// A demo in a few lines: what a person looks for first.
std::string told(const md::Demo& d) {
  std::string o = d.filename + "  " + d.game.value_or("game unknown");
  o += "  " + d.start.value_or("no date");
  if (d.duration_ms) o += "  " + clock(*d.duration_ms);
  o += "\n";
  if (d.matches)
    for (const md::Match& m : *d.matches) {
      o += "  " + m.map;
      if (m.mode) o += "  " + *m.mode;
      if (m.start_ms && m.end_ms) o += "  " + clock(*m.start_ms) + " to " + clock(*m.end_ms);
      const auto side = [&o](const std::string& name, const md::Whole& score) {
        o += "  " + name + " " + (score ? std::to_string(*score) : "?");
      };
      if (m.teams && !m.teams->empty()) {
        for (const md::Team& t : *m.teams) side(t.name, t.score);
      } else if (m.players) {
        for (const md::MatchPlayer& p : *m.players) {
          const md::Player* who = d.player(p.player);
          side(who ? who->name : "player " + std::to_string(p.player), p.score);
        }
      }
      o += "\n";
    }
  if (d.problems)
    for (const std::string& p : *d.problems) o += "  problem: " + p + "\n";
  return o;
}

}  // namespace

// Whether `name` ends as one of `endings`, in any case: a packed file's does not.
bool ends_as(std::string_view name, std::span<const std::string_view> endings) {
  const auto low = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; };
  return std::any_of(endings.begin(), endings.end(), [&](std::string_view e) {
    return name.size() > e.size() &&
           std::equal(e.begin(), e.end(), name.end() - static_cast<std::ptrdiff_t>(e.size()),
                      [&](char a, char b) { return low(a) == low(b); });
  });
}

// The description written into the demo itself. The file keeps its time: a demo without a date is
// listed by it.
void embed(const fs::path& path, const md::Demo& d, std::span<const md::DemoReader> readers,
           Outcome& o) {
  const std::string file = path.generic_string();
  const std::string name = path.filename().string();
  const auto left = [&](const std::string& why) {
    o.findings.push_back({Severity::warn, file + " is left as it is: " + why, file,
                          "--write keeps it in a file beside the demo"});
  };
  std::vector<uint8_t> bytes;
  if (!bytes_of(path, bytes)) return left("it could not be read");
  const bool ours = replay::is_stream(bytes);
  // Asked of the file as it lies: one that is packed is no game's own bytes.
  const auto game = std::find_if(readers.begin(), readers.end(), [&](const md::DemoReader& r) {
    return r.mine && ends_as(name, r.endings) && r.mine(bytes, name);
  });
  if (!ours && game == readers.end())
    return left("it is packed, and only an unpacked demo is written into");
  if (!ours && !game->embed) return left("a demo of its format cannot hold it");
  const auto bare = [](md::Demo x) {
    x.generator.reset();
    x.generated.reset();
    x.size.reset();
    x.modified.reset();
    x.filename.clear();
    x.sha256.reset();
    x.maps.reset();  // follows from the matches
    return md::write_metadata(x);
  };
  md::Demo had;
  std::string why;
  if ((ours ? md::own_of_file(path, had) : md::take_block(bytes, had, why)) && bare(had) == bare(d))
    return;
  std::error_code ec;
  const auto time = fs::last_write_time(path, ec);
  why.clear();
  if (!ours && !game->embed(bytes, name, d, why)) return left(why);
  if (ours && !md::write_own(bytes, d, why)) {
    o.findings.push_back({Severity::error, "nothing written into " + file + ": " + why, file,
                          "use the program version that wrote it, or a newer one"});
    return;
  }
  if (!core::replace_file(path, bytes, &why)) {
    o.findings.push_back({Severity::error, "cannot write " + file + ": " + why, file,
                          "make the demo and its folder writable"});
    return;
  }
  if (!ec) fs::last_write_time(path, time, ec);
  o.written.push_back(file);
}

Outcome run_metadata(const Call& call) {
  Outcome o;
  const std::vector<md::DemoReader> readers = readers_of(call);
  const bool write = has_flag(call, "write");
  o.result = "[";
  size_t good = 0;
  for (const std::string& file : call.words) {
    std::vector<uint8_t> bytes;
    if (!bytes_of(file, bytes)) {
      o.findings.push_back({Severity::error, "cannot read " + file, file, "check the path"});
      continue;
    }
    const fs::path path(file);
    md::Demo d;
    d.size = static_cast<int64_t>(bytes.size());
    const std::string sha = assets::sha256_hex(bytes);
    const std::string name = path.filename().string();
    const md::Told how = md::read_demo(std::move(bytes), name, readers, d);
    if (how == md::Told::unknown) {
      o.findings.push_back({Severity::error, file + " is no demo this program reads", file,
                            call.demo_readers.empty()
                                ? "run the game's own CLI: <game>_cli replay metadata " + file
                                : "give a demo of one of this program's games"});
      continue;
    }
    d.filename = name;
    d.sha256 = sha;
    std::error_code ec;
    const auto t = fs::last_write_time(path, ec);
    if (!ec) d.modified = md::date_text(core::unix_seconds(t));
    d.generator = program();
    d.generated = md::date_text(now_s());
    const std::string text = md::write_metadata(d);
    o.result += (good ? "," : "") + text.substr(0, text.size() - 1);
    good++;
    o.text += told(d);
    if (how == md::Told::problem)
      o.findings.push_back(
          {Severity::warn,
           file + " could not be read whole: " + (d.problems ? d.problems->front() : ""), file,
           "what was read of it is there"});
    if (has_flag(call, "embed")) embed(path, d, readers, o);
    if (!write) continue;
    const fs::path to = md::metadata_beside(path);
    if (put(to, text))
      o.written.push_back(to.generic_string());
    else
      o.findings.push_back({Severity::error, "cannot write " + to.generic_string(),
                            to.generic_string(), "make the demo's folder writable"});
  }
  o.result += "]";
  o.summary = std::to_string(good) + (good == 1 ? " demo read" : " demos read");
  if (!write && good != 0)
    o.next = "--write keeps it beside the demo, --embed inside the demo, --json prints all of it";
  return o;
}

Outcome run_find(const Call& call) {
  Outcome o;
  const fs::path where(call.words[0]);
  const std::string name = where.generic_string();
  const std::vector<md::DemoReader> readers = readers_of(call);
  std::error_code ec;
  const bool folder = fs::is_directory(where, ec);
  md::Metadata all;
  std::string error = "it is one demo's metadata";
  std::vector<uint8_t> old;
  const bool had =
      bytes_of(folder ? where / md::kIndexName : where, old) &&
      md::read_metadata({reinterpret_cast<const char*>(old.data()), old.size()}, all, error) &&
      all.index;
  if (folder) {
    md::IndexAsk ask;
    ask.folder = where;
    ask.readers = readers;
    ask.program = program();
    ask.quick = true;
    md::IndexTally n;
    if (!md::index_folder(ask, had ? &all : nullptr, all, n, error)) {
      o.findings.push_back({Severity::error, name + ": " + error, name, "name a folder of demos"});
      return o;
    }
  } else if (!had) {
    o.findings.push_back({Severity::error, name + " is no folder and no index of demos: " + error,
                          name, "name a folder of demos, or the index replay index made of one"});
    return o;
  }
  std::string words;
  for (size_t i = 1; i < call.words.size(); i++) words += (i > 1 ? " " : "") + call.words[i];
  // A row for each match: a demo is found by any of those in it.
  std::vector<replay::RecordingRef> list;
  std::vector<size_t> demo_of;
  const auto row = [&](size_t i, const md::Demo& d) {
    replay::RecordingFacts f = md::facts_of(d);
    // Found by the server's word for the mode and by the standard's.
    if (const md::Match* m = md::shown_match(d); m && m->mode && f.mode != *m->mode)
      f.mode += " " + *m->mode;
    f.path = f.name = d.filename;
    f.bytes = static_cast<uint64_t>(d.size.value_or(0));
    f.written_s = d.modified ? md::date_seconds(*d.modified).value_or(0) : 0;
    list.push_back(replay::make_recording(std::move(f), {}, 0));
    demo_of.push_back(i);
  };
  for (size_t i = 0; i < all.demos.size(); i++) {
    if (md::known(all.demos[i].matches).size() < 2) {
      row(i, all.demos[i]);
      continue;
    }
    md::Demo one = all.demos[i];
    one.matches.reset();
    for (const md::Match& m : md::known(all.demos[i].matches)) {
      one.matches = std::vector<md::Match>{m};
      row(i, one);
    }
  }
  const auto rows = replay::make_rows(std::move(list), 1);
  const auto hits = replay::search_recordings(*rows, words, -replay::kByDate, now_s() / 86400);
  o.result = "[";
  size_t found = 0;
  std::vector<bool> told_of(all.demos.size());
  for (const replay::RecordingHit& h : hits) {
    if (told_of[demo_of[h.row]]) continue;
    told_of[demo_of[h.row]] = true;
    found++;
    const md::Demo& d = all.demos[demo_of[h.row]];
    o.text += told(d);
    const std::string text = md::write_metadata(d);
    o.result += (o.result.size() > 1 ? "," : "") + text.substr(0, text.size() - 1);
  }
  o.result += "]";
  o.summary = std::to_string(found) + " of " + std::to_string(all.demos.size()) +
              (all.demos.size() == 1 ? " demo" : " demos");
  if (hits.empty() && !words.empty())
    o.next = "words match a name, map, player, team, server, mode or date; map:dm3 looks in one";
  return o;
}

Outcome run_index(const Call& call) {
  Outcome o;
  const fs::path folder(call.words[0]);
  const std::string to_flag = flag_value(call, "out");
  const fs::path to = to_flag.empty() ? folder / md::kIndexName : fs::path(to_flag);
  const std::string to_name = to.generic_string();

  md::Metadata before;
  bool had = false;
  std::vector<uint8_t> old;
  if (bytes_of(to, old)) {
    std::string why;
    had = md::read_metadata({reinterpret_cast<const char*>(old.data()), old.size()}, before, why);
    if (had && !before.index) {
      had = false;
      why = "it is one demo's metadata";
    }
    if (!had) {  // somebody's file: never written over
      o.findings.push_back({Severity::error, to_name + " is there and is no index: " + why, to_name,
                            "move it away, or name another file with --out=<file.json>"});
      return o;
    }
  }
  const std::vector<md::DemoReader> readers = readers_of(call);
  md::IndexAsk ask;
  ask.folder = folder;
  ask.readers = readers;
  ask.program = program();
  ask.summary = has_flag(call, "summary");
  ask.again = has_flag(call, "again");
  ask.now_s = now_s();
  md::Metadata made;
  md::IndexTally n;
  std::string error;
  if (!md::index_folder(ask, had ? &before : nullptr, made, n, error)) {
    o.findings.push_back({Severity::error, folder.generic_string() + ": " + error,
                          folder.generic_string(), "name a folder that holds demos"});
    return o;
  }
  if (!put(to, md::write_index(made))) {
    o.findings.push_back({Severity::error, "cannot write " + to_name, to_name,
                          "name a file in a folder that can be written: --out=<file.json>"});
    return o;
  }
  o.written.push_back(to_name);
  size_t shown = 0;
  for (const md::Demo& d : made.demos)
    if (d.problems && !d.problems->empty() && shown++ < 20)
      o.findings.push_back(
          {Severity::warn, d.filename + ": " + d.problems->front(), d.filename, ""});
  if (shown > 20)
    o.findings.push_back({Severity::note, std::to_string(shown - 20) + " more demos have problems",
                          to_name, "each says so under its \"problems\" in the index"});
  if (n.passed_over != 0)
    o.findings.push_back({Severity::note,
                          std::to_string(n.passed_over) + " files are no demos this program reads",
                          folder.generic_string(),
                          call.demo_readers.empty() ? "a game's own CLI reads its demos" : ""});
  const auto num = [](size_t v) { return core::json_num(static_cast<long long>(v)); };
  o.result = core::json_obj({{"index", core::json_str(to_name)},
                             {"demos", num(made.demos.size())},
                             {"kept", num(n.kept)},
                             {"read", num(n.read)},
                             {"beside", num(n.beside)},
                             {"problems", num(n.problems)},
                             {"gone", num(n.gone)},
                             {"passed_over", num(n.passed_over)}});
  o.summary = std::to_string(made.demos.size()) +
              (made.demos.size() == 1 ? " demo in " : " demos in ") + to_name + ": " +
              std::to_string(n.read) + " read, " + std::to_string(n.beside) +
              " from the file beside them, " + std::to_string(n.kept) + " kept, " +
              std::to_string(n.gone) + " gone";
  return o;
}

}  // namespace ge::toolkit
