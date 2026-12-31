// The replay group's rows and bodies (replay.hpp).
//
// ge:summary The replay export row: the file read, the export run, the demos written and listed
// ge:keywords toolkit replay export run_export replay_rows written approximated skipped
// ge:skill agent-interface replay
// ge:test tests/toolkit_replay_test.cpp
#include "cli/toolkit/replay.hpp"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <map>
#include <string>
#include <vector>

#include "cli/toolkit/replay_metadata.hpp"
#include "replay/commands.hpp"
#include "replay/export.hpp"
#include "replay/series.hpp"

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

// Seconds to a tenth.
std::string seconds(int64_t ms) {
  const int64_t tenths = (ms + 50) / 100;
  return std::to_string(tenths / 10) + "." + std::to_string(tenths % 10);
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
  const bool trim = has_flag(call, "trim");
  if (!replay::merge_views(inputs, call.view_readers, {}, flag_value(call, "title"), out, m, error,
                           trim)) {
    o.findings.push_back(
        {Severity::error, error, series,
         trim && error.starts_with("nothing to keep on ")
             ? "leave one of the two out, or merge them whole without --trim"
         : trim && error.ends_with("cannot be cut")
             ? "merge them whole, without --trim"
             : "give " + self + " only single-view demos of this game, a file a player a level"});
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
               method_word(s.method), "  ", std::to_string(sure / 1000), " s confirmed"});
      if (trim)
        o.text += cat({"  ", seconds(m.cuts[i].start_ms), " s cut from its start, ",
                       seconds(m.cuts[i].end_ms), " s from its end"});
      o.text += "\n";
    } else {
      o.text += cat({v.name, "  ", level, "  player ", std::to_string(v.player), "  not placed\n"});
      o.findings.push_back(
          {Severity::warn, cat({v.name, " is in the series but on no timeline: ", s.note}), series,
           cat({"its eye cannot be switched to; a view with more of the match in common places it",
                trim ? "; it was kept whole" : ""})});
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
                     std::to_string(sure)});
    if (trim)
      o.result += cat({",\"cut_start_ms\":", std::to_string(m.cuts[i].start_ms),
                       ",\"cut_end_ms\":", std::to_string(m.cuts[i].end_ms)});
    o.result += "}";
  }
  o.result += "]}";
  o.summary = cat({std::to_string(m.views.size()), " views of ", std::to_string(m.levels.size()),
                   m.levels.size() == 1 ? " level" : " levels", " written as one series, ",
                   std::to_string(placed), " on a timeline"});
  return o;
}

// One player's commands in a file, summed for the table.
struct InputSum {
  int64_t commands = 0, msec = 0, first_ms = -1, last_ms = 0;
  double turned = 0.0;                // degrees of yaw and pitch, every change added up
  int64_t held[32] = {};              // commands with each button held
  std::map<uint32_t, int64_t> shots;  // commands that fired, by weapon
  float yaw = 0.0F, pitch = 0.0F;
};

Outcome run_inputs(const Call& call) {
  Outcome o;
  const std::string& file = call.words[0];
  const std::string self = call.program + " replay inputs " + file;
  std::vector<uint8_t> bytes;
  if (!read_file(file, bytes)) {
    o.findings.push_back({Severity::error, "cannot read " + file, file, "check the path"});
    return o;
  }
  // A series' entries one after another, a replay file as the one entry.
  struct Entry {
    std::string name;
    std::span<const uint8_t> bytes;
  };
  std::vector<Entry> entries;
  replay::SeriesView series;
  std::string error;
  if (replay::is_series(bytes)) {
    if (!replay::read_series(bytes, series, error)) {
      o.findings.push_back({Severity::error, error, file, "give a .ged or a .geds the game wrote"});
      return o;
    }
    for (const replay::SeriesEntry& e : series.entries) entries.push_back({e.name, e.bytes});
  } else {
    entries.push_back({fs::path(file).stem().string(), bytes});
  }
  const std::string only = flag_value(call, "player");
  const std::string out_path = flag_value(call, "out");
  std::string tsv =
      "entry\ttime_ms\tplayer\tmsec\tbuttons\tpitch\tyaw\troll\tforward\tright\tup\t"
      "select\tmouse_x\tmouse_y\tweapon\tfired\n";
  int with = 0;
  int64_t total = 0;
  o.result = "{\"entries\":[";
  for (size_t e = 0; e < entries.size(); e++) {
    replay::CommandLayout layout;
    std::vector<replay::TimedCommand> commands;
    const bool has = replay::stream_commands(entries[e].bytes, layout, commands, error);
    if (!has) o.findings.push_back({Severity::note, entries[e].name + ": " + error, file, ""});
    std::map<uint32_t, InputSum> players;
    for (const replay::TimedCommand& t : commands) {
      const replay::PlayerCommand& c = t.command;
      if (!only.empty() && std::to_string(c.player) != only) continue;
      InputSum& p = players[c.player];
      if (p.first_ms < 0) {
        p.first_ms = t.time_ms;
      } else {
        p.turned += std::fabs(static_cast<double>(c.view[1]) - static_cast<double>(p.yaw)) +
                    std::fabs(static_cast<double>(c.view[0]) - static_cast<double>(p.pitch));
      }
      p.yaw = c.view[1];
      p.pitch = c.view[0];
      p.last_ms = t.time_ms;
      p.commands++;
      p.msec += c.msec;
      for (int b = 0; b < 32; b++) p.held[b] += (c.buttons >> b) & 1U;
      if (c.fired != 0) p.shots[c.fired]++;
      if (!out_path.empty()) {
        char line[320];
        std::snprintf(
            line, sizeof line,
            "%s\t%lld\t%u\t%u\t%u\t%.9g\t%.9g\t%.9g\t%.9g\t%.9g\t%.9g\t%d\t%d\t%d\t%u\t%u\n",
            entries[e].name.c_str(), static_cast<long long>(t.time_ms), c.player, c.msec, c.buttons,
            static_cast<double>(c.view[0]), static_cast<double>(c.view[1]),
            static_cast<double>(c.view[2]), static_cast<double>(c.move[0]),
            static_cast<double>(c.move[1]), static_cast<double>(c.move[2]), c.select, c.mouse[0],
            c.mouse[1], c.weapon, c.fired);
        tsv += line;
      }
    }
    with += has ? 1 : 0;
    o.result += cat({e ? "," : "", "{\"entry\":", json_text(entries[e].name),
                     ",\"by\":", json_text(layout.by), ",\"buttons\":", json_text(layout.buttons),
                     ",\"weapons\":", json_text(layout.weapons), ",\"players\":["});
    if (has)
      o.text += cat({entries[e].name, "  recorded by the ", layout.by,
                     "  buttons: ", layout.buttons.empty() ? "(unnamed)" : layout.buttons, "\n"});
    bool first = true;
    for (const auto& [slot, p] : players) {
      total += p.commands;
      const double seconds = static_cast<double>(p.last_ms - p.first_ms) / 1000.0;
      char line[160];
      std::snprintf(line, sizeof line,
                    "  player %-3u %7lld commands  %6.1f s  %5.1f a second  "
                    "turned %.0f degrees ",
                    slot, static_cast<long long>(p.commands), seconds,
                    seconds > 0.0 ? static_cast<double>(p.commands) / seconds : 0.0, p.turned);
      o.text += line;
      std::string held_json;
      for (int b = 0; b < 32; b++) {
        if (p.held[b] == 0) continue;
        std::string name = replay::button_name(layout, b);
        if (name.empty()) name = "bit" + std::to_string(b);
        const int share = static_cast<int>(100 * p.held[b] / p.commands);
        o.text += cat({" ", name, " ", std::to_string(share), "%"});
        held_json +=
            cat({held_json.empty() ? "" : ",", json_text(name), ":", std::to_string(p.held[b])});
      }
      std::string shots_json;
      for (const auto& [weapon, n] : p.shots) {
        std::string name = replay::weapon_name(layout, weapon);
        if (name.empty()) name = "weapon" + std::to_string(weapon);
        o.text += cat({shots_json.empty() ? "  fired" : ",", " ", name, " ", std::to_string(n)});
        shots_json += cat({shots_json.empty() ? "" : ",", json_text(name), ":", std::to_string(n)});
      }
      o.text += "\n";
      o.result += cat(
          {first ? "" : ",", "{\"player\":", std::to_string(slot),
           ",\"commands\":", std::to_string(p.commands), ",\"msec\":", std::to_string(p.msec),
           ",\"from_ms\":", std::to_string(p.first_ms), ",\"to_ms\":", std::to_string(p.last_ms),
           ",\"turned_degrees\":", std::to_string(static_cast<int64_t>(p.turned)), ",\"held\":{",
           held_json, "},\"fired\":{", shots_json, "}}"});
      first = false;
    }
    o.result += "]}";
  }
  o.result += "],\"commands\":" + std::to_string(total) + "}";
  if (with == 0) {
    o.findings.push_back(
        {Severity::error, "no recording in " + file + " holds players' input", file,
         "record on a server with sv_demo_inputs 1 (the default) whose game hands its commands "
         "over; older recordings and other formats hold none"});
    return o;
  }
  if (!out_path.empty()) {
    std::error_code ec;
    const fs::path path(out_path);
    if (path.has_parent_path()) fs::create_directories(path.parent_path(), ec);
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out.write(tsv.data(), static_cast<std::streamsize>(tsv.size()));
    if (!out) {
      o.findings.push_back(
          {Severity::error, "cannot write " + out_path, out_path,
           "name a file in a folder that can be written: " + self + " --out=<file.tsv>"});
      return o;
    }
    o.written.push_back(out_path);
  }
  o.summary = cat({std::to_string(total), " commands in ", std::to_string(with),
                   with == 1 ? " recording" : " recordings",
                   out_path.empty() ? "" : ", every one a line of " + out_path});
  if (out_path.empty()) o.next = self + " --out=inputs.tsv (every command as a line)";
  return o;
}

constexpr Flag kInputsFlags[] = {
    {"player", "<slot>", "one player's commands, by slot number (default: every player's)"},
    {"out", "<file.tsv>",
     "every command written as a line of tab-separated text: entry, time, player, msec, buttons, "
     "pitch, yaw, roll, forward, right, up, select, mouse x and y, the weapon in hand and the "
     "weapon fired (0: none)"}};

constexpr Flag kMergeFlags[] = {
    {"title", "<text>", "the series' title, for a list"},
    {"trim", "", "only the part of each level that every placed demo covers, the rest cut"}};

constexpr Flag kExportFlags[] = {
    {"player", "<name|id>",
     "one player's eye, by name (any case) or number (default: every player's)"},
    {"as", "<extension>",
     "another of the game's demo formats than the file's default (dm_68, dem)"},
    {"out", "<dir>", "the folder the demos are written to (default: beside the file)"},
    {"list", "", "name the demos (level, map, player) and write none"}};

constexpr Flag kMetadataFlags[] = {
    {"write", "", "keep each demo's metadata in a file beside it, <demo>.json"},
    {"embed", "", "write it into the demo itself, where its format can hold it (a .ged can)"}};

constexpr Flag kIndexFlags[] = {
    {"out", "<file.json>", "the index's file (default: demos.json in the folder)"},
    {"summary", "", "leave the statistics out, for a small index"},
    {"again", "", "read every demo, those the index already has too"}};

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
    {"replay inputs", "<file>", 1, 1, "see",
     "what every player pressed in a replay file (.ged) or a demo series (.geds): a line a player "
     "with its commands, their rate, how far the view turned, how often each button was held and "
     "the shots by weapon; "
     "--out writes every command as a line for another program",
     kInputsFlags, "replay inputs clanfight.geds --player=3 --out=razor.tsv", "game-cli",
     run_inputs},
    {"replay metadata", "<demo>...", 1, -1, "see",
     "what demos say about themselves: date, players, matches, scores and statistics, in the JSON "
     "format every game shares (docs/demo-metadata); --json prints all of it",
     kMetadataFlags, "replay metadata duel_dm6.mvd --write", "game-cli", run_metadata},
    {"replay index", "<folder>", 1, 1, "see",
     "every demo in a folder and its sub-folders read into one index, demos.json; run again, it "
     "reads only what is new or changed",
     kIndexFlags, "replay index demos --summary", "game-cli", run_index},
    {"replay find",
     "<folder|demos.json> [<word>...]",
     1,
     -1,
     "see",
     "the demos every word is found in, newest first: a player, map, team, server, mode, score "
     "(30-12, score:>50) or date (2004-03, 2004..2006); map:dm3 looks in one place, '-bots' leaves "
     "out. A .ged is told by the metadata in it, without reading the rest",
     {},
     "replay find demos razor map:dm2 2004",
     "game-cli",
     run_find},
};

}  // namespace

std::span<const Row> replay_rows() { return kRows; }

}  // namespace ge::toolkit
