// The replay group's rows and bodies (replay.hpp).
//
// ge:summary The replay export row: the file read, the export run, the demos written and listed
// ge:keywords toolkit replay export run_export replay_rows written approximated skipped
// ge:skill agent-interface replay
// ge:test tests/toolkit_replay_test.cpp
#include "toolkit/replay.hpp"

#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <string>
#include <vector>

#include "replay/export.hpp"

namespace ge::toolkit {

namespace {

namespace fs = std::filesystem;

// The parts as one string (one allocation, for the lines built inside loops).
std::string cat(std::initializer_list<std::string_view> parts) {
  size_t n = 0;
  for (const std::string_view p : parts) n += p.size();
  std::string o;
  o.reserve(n);
  for (const std::string_view p : parts) o += p;
  return o;
}

std::string json_text(std::string_view s) {
  std::string o = "\"";
  for (const char c : s) {
    if (c == '"' || c == '\\') {
      o += '\\';
      o += c;
    } else if (static_cast<unsigned char>(c) < 0x20) {
      o += ' ';
    } else {
      o += c;
    }
  }
  return o + "\"";
}

Outcome run_export(const Call& call) {
  Outcome o;
  const std::string& file = call.words[0];
  if (call.demo_formats.empty()) {
    o.exit = 2;
    o.findings.push_back(
        {Severity::error, call.program + " links no game's demo writer, so it can export no demo",
         file, "run the game's own CLI instead: <game>_cli replay export " + file});
    return o;
  }
  std::vector<uint8_t> bytes;
  {
    std::ifstream in(file, std::ios::binary);
    if (!in) {
      o.findings.push_back({Severity::error, "cannot read " + file, file, "check the path"});
      return o;
    }
    bytes.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
  }
  const bool list = has_flag(call, "list");
  replay::ExportAsk ask;
  ask.stem = fs::path(file).stem().string();
  ask.player = flag_value(call, "player");
  ask.extension = flag_value(call, "as");
  if (!ask.extension.empty() && ask.extension[0] == '.') ask.extension.erase(0, 1);
  ask.plan = list;
  replay::ExportResult r;
  std::string error;
  const std::string self = call.program + " replay export " + file;
  if (!replay::export_demos(bytes, ask, call.demo_formats, r, error)) {
    o.findings.push_back(
        {Severity::error, error, file, self + " --list (the levels and players the file holds)"});
    return o;
  }
  const fs::path dir =
      has_flag(call, "out") ? fs::path(flag_value(call, "out")) : fs::path(file).parent_path();
  size_t total = 0;
  o.result = "{\"levels\":" + std::to_string(r.levels) + ",\"files\":[";
  for (size_t i = 0; i < r.files.size(); i++) {
    const replay::ExportFile& x = r.files[i];
    const std::string path = (dir / x.name).generic_string();
    if (!list) {
      std::error_code ec;
      if (!dir.empty()) fs::create_directories(dir, ec);
      std::ofstream out(path, std::ios::binary | std::ios::trunc);
      out.write(reinterpret_cast<const char*>(x.bytes.data()),
                static_cast<std::streamsize>(x.bytes.size()));
      if (!out) {
        o.findings.push_back({Severity::error, "cannot write " + path, path,
                              "name a folder that can be written: " + self + " --out=<dir>"});
        continue;
      }
      o.written.push_back(path);
      total += x.bytes.size();
    }
    const std::string who =
        x.player.name.empty() ? "player " + std::to_string(x.player.id) : x.player.name;
    o.text += cat({path, "  ", x.map, "  ", who});
    if (!list) o.text += cat({"  ", std::to_string(x.bytes.size()), " bytes"});
    o.text += "\n";
    o.result += std::string(i ? "," : "") + "{\"file\":" + json_text(path) +
                ",\"entry\":" + json_text(x.entry) + ",\"map\":" + json_text(x.map) +
                ",\"level\":" + std::to_string(x.level) +
                ",\"player\":" + json_text(x.player.name) +
                ",\"id\":" + std::to_string(x.player.id) +
                ",\"bytes\":" + std::to_string(x.bytes.size()) + ",\"approximated\":[";
    for (size_t k = 0; k < x.approximated.size(); k++) {
      o.result += (k ? "," : "") + json_text(x.approximated[k]);
      o.findings.push_back({Severity::note, x.name + ": " + x.approximated[k], path, ""});
    }
    o.result += "]}";
  }
  o.result += "],\"skipped\":[";
  for (size_t i = 0; i < r.skipped.size(); i++) {
    o.result += (i ? "," : "") + json_text(r.skipped[i]);
    o.findings.push_back({Severity::warn, "left out: " + r.skipped[i], file, ""});
  }
  o.result += "]}";
  const std::string n = std::to_string(r.files.size()) + (r.files.size() == 1 ? " demo" : " demos");
  const std::string of = " of " + std::to_string(r.levels) + (r.levels == 1 ? " level" : " levels");
  o.summary = list ? n + of + " would be written"
                   : n + of + " written, " + std::to_string(total) + " bytes";
  if (list) o.next = self + (ask.player.empty() ? "" : " --player=" + ask.player);
  return o;
}

bool read_file(const std::string& file, std::vector<uint8_t>& bytes) {
  std::ifstream in(file, std::ios::binary);
  if (!in) return false;
  bytes.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
  return true;
}

std::string_view method_word(replay::SyncMethod m) {
  switch (m) {
    case replay::SyncMethod::clock:
      return "the server's clock";
    case replay::SyncMethod::events:
      return "shared events";
    case replay::SyncMethod::paths:
      return "players seen in two views";
    case replay::SyncMethod::none:
      break;
  }
  return "its own time";
}

// The floor of confidence an eye switches at, as the row reports coverage.
constexpr float kSwitchFloor = 0.5F;

Outcome run_merge(const Call& call) {
  Outcome o;
  const std::string& series = call.words[0];
  const std::string self = call.program + " replay merge";
  if (call.view_readers.empty()) {
    o.exit = 2;
    o.findings.push_back(
        {Severity::error, call.program + " links no game's demo reader, so it can merge no demo",
         series,
         "run the game's own CLI instead: <game>_cli replay merge " + series + " <demo>..."});
    return o;
  }
  std::vector<std::vector<uint8_t>> files(call.words.size() - 1);
  std::vector<replay::MergeInput> inputs;
  for (size_t i = 1; i < call.words.size(); i++) {
    if (!read_file(call.words[i], files[i - 1])) {
      o.findings.push_back(
          {Severity::error, "cannot read " + call.words[i], call.words[i], "check the path"});
      return o;
    }
    inputs.push_back({fs::path(call.words[i]).stem().string(), files[i - 1]});
  }
  std::vector<uint8_t> out;
  replay::MergedViews m;
  std::string error;
  if (!replay::merge_views(inputs, call.view_readers, {}, flag_value(call, "title"), out, m,
                           error)) {
    o.findings.push_back(
        {Severity::error, error, series,
         "give " + self + " only single-view demos of this game, a file a player a level"});
    return o;
  }
  {
    std::error_code ec;
    const fs::path path(series);
    if (path.has_parent_path()) fs::create_directories(path.parent_path(), ec);
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file.write(reinterpret_cast<const char*>(out.data()), static_cast<std::streamsize>(out.size()));
    if (!file) {
      o.findings.push_back({Severity::error, "cannot write " + series, series,
                            "name a file in a folder that can be written"});
      return o;
    }
  }
  o.written.push_back(series);
  int placed = 0;
  o.result = "{\"levels\":" + std::to_string(m.levels.size()) + ",\"views\":[";
  for (size_t i = 0; i < m.views.size(); i++) {
    const replay::ViewEntry& v = m.views[i];
    const replay::ViewSync& s = v.sync;
    int64_t sure = 0;
    for (const replay::SyncSpan& p : s.spans)
      if (p.confidence >= kSwitchFloor) sure += p.to_ms - p.from_ms;
    const std::string level = m.levels[static_cast<size_t>(v.level)];
    if (s.placed) {
      placed++;
      o.text +=
          cat({v.name, "  ", level, "  player ", std::to_string(v.player), "  offset ",
               std::to_string(s.offset_ms), " ms (within ", std::to_string(s.error_ms), " ms) by ",
               method_word(s.method), "  ", std::to_string(sure / 1000), " s confirmed\n"});
    } else {
      o.text += cat({v.name, "  ", level, "  player ", std::to_string(v.player), "  not placed\n"});
      o.findings.push_back(
          {Severity::warn, cat({v.name, " is in the series but on no timeline: ", s.note}), series,
           "its eye cannot be switched to; a view with more of the match in common places it"});
    }
    o.result += cat({i ? "," : "",
                     "{\"name\":",
                     json_text(v.name),
                     ",\"level\":",
                     json_text(level),
                     ",\"player\":",
                     std::to_string(v.player),
                     ",\"placed\":",
                     s.placed ? "true" : "false",
                     ",\"offset_ms\":",
                     std::to_string(s.offset_ms),
                     ",\"error_ms\":",
                     std::to_string(s.error_ms),
                     ",\"drift_ppm\":",
                     std::to_string(static_cast<int64_t>(s.drift_ppm)),
                     ",\"method\":",
                     std::to_string(static_cast<int>(s.method)),
                     ",\"evidence\":",
                     std::to_string(s.evidence),
                     ",\"confirmed_ms\":",
                     std::to_string(sure),
                     "}"});
  }
  o.result += "]}";
  o.summary = cat({std::to_string(m.views.size()), " views of ", std::to_string(m.levels.size()),
                   m.levels.size() == 1 ? " level" : " levels", " written as one series, ",
                   std::to_string(placed), " on a timeline"});
  return o;
}

constexpr Flag kMergeFlags[] = {{"title", "<text>", "the series' title, for a list"}};

constexpr Flag kExportFlags[] = {
    {"player", "<name|id>",
     "one player's eye, by name (any case) or number (default: every player's)"},
    {"as", "<extension>",
     "another of the game's demo formats than the file's default (dm_68, dem)"},
    {"out", "<dir>", "the folder the demos are written to (default: beside the file)"},
    {"list", "", "name the demos (level, map, player) and write none"}};

constexpr Row kRows[] = {
    {"replay export", "<file>", 1, 1, "see",
     "a replay file (.ged) or a demo series (.geds) written as single-view demos in the game's own "
     "format, one a level a player; a series' entries and a file's levels each their own set",
     kExportFlags, "replay export clanfight.geds --player=razor --out=demos", "game-cli",
     run_export, "", "demo-export"},
    {"replay merge", "<series> <demo>...", 2, -1, "see",
     "single-view demos of one match (a file a player a level) written as one series of views, a "
     "level's views placed on one timeline; a line a view says how it was placed",
     kMergeFlags, "replay merge final.geds razor.qwd sly.qwd fox.qwd", "game-cli", run_merge, "",
     "demo-merge"},
};

}  // namespace

std::span<const Row> replay_rows() { return kRows; }

}  // namespace ge::toolkit
