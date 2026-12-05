// Every match recorded by itself (autorecord.hpp).
//
// ge:summary Every match recorded by itself, defined
// ge:keywords autorecord sv_autorecord match_record_frame
// ge:skill replay net
// ge:test tests/server_autorecord_test.cpp
#include "server/autorecord.hpp"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <vector>

#include "replay/series.hpp"

namespace ge::server {

namespace {

// Days since 1970-01-01 to a civil date (proleptic Gregorian).
void civil(int64_t days, int64_t& y, int& m, int& d) {
  days += 719468;
  const int64_t era = (days >= 0 ? days : days - 146096) / 146097;
  const auto doe = static_cast<int64_t>(days - era * 146097);
  const int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const int64_t mp = (5 * doy + 2) / 153;
  d = static_cast<int>(doy - (153 * mp + 2) / 5 + 1);
  m = static_cast<int>(mp < 10 ? mp + 3 : mp - 9);
  y = yoe + era * 400 + (m <= 2 ? 1 : 0);
}

}  // namespace

MatchRecord match_record_frame(MatchRecorder& m, const Server& s, std::string& error) {
  // `last` starts as warmup, so a server in its match when first looked at (a game with no
  // phases, a lobby off) records from the frame after.
  const LobbyPhase now = s.phase;
  const LobbyPhase was = m.last;
  m.last = now;
  if (m.on) {
    if (now != LobbyPhase::match) {
      record_finish(m.rec, s);
      m.on = false;
      m.matches++;
      return MatchRecord::finished;
    }
    record_frame(m.rec, s);
    return MatchRecord::recording;
  }
  // The phase read after a frame is what the game decided at that frame's end (a countdown run
  // out, the map restarted for the match): its viewers see it from the next frame on, so the
  // recording begins one frame after the phase turned.
  if (now != LobbyPhase::match) {
    m.due = false;
    return MatchRecord::none;
  }
  if (was != LobbyPhase::match) {
    m.due = true;
    return MatchRecord::none;
  }
  if (!m.due) return MatchRecord::none;
  m.due = false;
  m.rec = Recording{};
  m.rec.keyframe_seconds = m.keyframe_seconds;
  if (!record_begin(m.rec, s, error)) return MatchRecord::failed;
  m.on = true;
  m.started_us = s.now_us;
  return MatchRecord::started;
}

bool match_record_stop(MatchRecorder& m, const Server& s) {
  if (!m.on) return false;
  record_finish(m.rec, s);
  m.on = false;
  m.matches++;
  return true;
}

std::string match_record_name(const std::string& map, int64_t unix_s) {
  const int64_t days = (unix_s >= 0 ? unix_s : unix_s - 86399) / 86400;
  const int64_t secs = unix_s - days * 86400;
  int64_t y = 0;
  int mo = 0, d = 0;
  civil(days, y, mo, d);
  char when[40];
  std::snprintf(when, sizeof when, "%04lld%02d%02d-%02d%02d%02d", static_cast<long long>(y), mo, d,
                static_cast<int>(secs / 3600), static_cast<int>(secs / 60 % 60),
                static_cast<int>(secs % 60));
  std::string name;
  for (const char c : map)  // a map's name as a file's: letters, digits, '-', '_'
    name += (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                    c == '-' || c == '_'
                ? c
                : '_';
  if (name.empty()) name = "match";
  return name + "-" + when + ".ged";
}

namespace {

std::map<std::string, std::vector<std::string>> sides(const net::MatchReport& r) {
  std::map<std::string, std::vector<std::string>> out;
  for (const net::ReportPlayer& p : r.players) out[p.team].push_back(p.name);
  for (auto& [team, names] : out) std::sort(names.begin(), names.end());
  return out;
}

std::string joined(const std::vector<std::string>& v, const char* sep) {
  std::string out;
  for (const std::string& w : v) out += (out.empty() ? "" : sep) + w;
  return out;
}

bool read_all(const std::filesystem::path& f, std::vector<uint8_t>& out) {
  std::ifstream in(f, std::ios::binary);
  if (!in) return false;
  out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
  return true;
}

bool write_all(const std::filesystem::path& f, const std::vector<uint8_t>& b, bool append) {
  std::ofstream o(f, std::ios::binary | (append ? std::ios::app : std::ios::trunc));
  o.write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
  o.close();
  return static_cast<bool>(o);
}

std::string stem_of(const std::filesystem::path& f) { return f.stem().string(); }

}  // namespace

std::string match_lineup(const net::MatchReport& r) {
  std::vector<std::string> parts;
  for (const auto& [team, names] : sides(r))
    parts.push_back(team.empty() ? joined(names, ", ") : team + ": " + joined(names, ", "));
  return joined(parts, " | ");
}

std::string match_lineup_title(const net::MatchReport& r) {
  std::vector<std::string> words;
  for (const auto& [team, names] : sides(r)) {
    if (!team.empty())
      words.push_back(team);
    else
      words.insert(words.end(), names.begin(), names.end());
  }
  return joined(words, " vs ");
}

replay::DemoNameFacts match_name_facts(const net::MatchReport* r, const std::string& map,
                                       int64_t unix_s, const std::string& game,
                                       const std::string& server) {
  replay::DemoNameFacts f;
  f.unix_s = unix_s;
  f.utc_offset_s = replay::local_utc_offset(unix_s);
  f.map = r != nullptr && !r->map.empty() ? r->map : map;
  f.game = r != nullptr && !r->game.empty() ? r->game : game;
  f.server = r != nullptr && !r->server.empty() ? r->server : server;
  if (r == nullptr) return f;
  f.mode = r->mode;
  for (const auto& [team, names] : sides(*r)) {
    if (team.empty()) {
      for (const std::string& n : names) f.sides.push_back({n, {n}});
    } else {
      f.teams = true;
      f.sides.push_back({team, names});
    }
  }
  return f;
}

bool match_name_file(std::string& path, std::string_view tmpl, const DemoFolder& folder,
                     const replay::DemoNameFacts& facts, std::string& error) {
  namespace fs = std::filesystem;
  const fs::path from(path);
  const std::string stem = demo_name(folder, replay::fill_demo_name(tmpl, facts));
  if (from.filename().string() == stem + ".ged") return true;
  constexpr std::string_view kExts[] = {".ged", ".geds"};
  const fs::path to =
      from.parent_path() /
      (replay::free_demo_name(from.parent_path(), stem, kExts) + from.extension().string());
  std::error_code ec;
  fs::rename(from, to, ec);
  if (ec) {
    error = "cannot rename " + path + " to " + to.string() + " (" + ec.message() +
            "); the match keeps its first name";
    return false;
  }
  path = to.string();
  return true;
}

bool series_keep(SeriesKeeper& k, const std::string& ged_path, const std::string& lineup,
                 const std::string& title, int64_t now_us, std::string& said, std::string& error) {
  namespace fs = std::filesystem;
  said.clear();
  const bool same = !lineup.empty() && lineup == k.lineup && now_us - k.ended_us <= kSeriesGapUs &&
                    (!k.series.empty() || !k.loose.empty());
  if (!same) {  // the first of a line-up: kept loose until a second joins it
    k = SeriesKeeper{};
    if (!lineup.empty()) {
      k.lineup = lineup;
      k.title = title;
      k.loose = ged_path;
      k.entries = 1;
    }
    k.ended_us = now_us;
    return true;
  }
  std::vector<uint8_t> ged;
  if (!read_all(ged_path, ged)) {
    error = "cannot read the match's recording " + ged_path + " to add it to the series";
    return false;
  }
  std::vector<uint8_t> out;
  if (k.series.empty()) {
    std::vector<uint8_t> first;
    if (!read_all(k.loose, first)) {
      error = "cannot read the last match's recording " + k.loose + " to start the series";
      return false;
    }
    replay::series_begin(out, {{std::string(replay::kSeriesKind), "matches"},
                               {std::string(replay::kSeriesTitle), k.title},
                               {std::string(replay::kSeriesLineup), k.lineup}});
    if (!replay::series_add(out, stem_of(k.loose), first, error) ||
        !replay::series_add(out, stem_of(ged_path), ged, error))
      return false;
    const fs::path series = fs::path(k.loose).replace_extension(".geds");
    if (!write_all(series, out, false)) {
      error = "cannot write the series " + series.string() + ": check the disk";
      return false;
    }
    std::error_code ec;
    fs::remove(k.loose, ec);
    fs::remove(ged_path, ec);
    k.series = series.string();
    k.loose.clear();
  } else {
    if (!replay::series_entry(stem_of(ged_path), ged, out, error)) return false;
    if (!write_all(k.series, out, true)) {
      error = "cannot add to the series " + k.series + ": check the disk";
      return false;
    }
    std::error_code ec;
    fs::remove(ged_path, ec);
  }
  k.entries++;
  k.ended_us = now_us;
  said = "autorecord: the same line-up again, so the match joins " + k.series + " (" +
         std::to_string(k.entries) + " matches)";
  return true;
}

}  // namespace ge::server
