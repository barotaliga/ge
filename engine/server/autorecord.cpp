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

#include "replay/demo_name.hpp"
#include "replay/series.hpp"

namespace ge::server {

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
  const replay::DemoClock at = replay::demo_clock(unix_s, 0);
  char when[40];
  std::snprintf(when, sizeof when, "%04lld%02d%02d-%02d%02d%02d", static_cast<long long>(at.year),
                at.month, at.day, at.hour, at.minute, at.second);
  std::string name;
  for (const char c : map)  // a map's name as a file's: letters, digits, '-', '_'
    name += (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                    c == '-' || c == '_'
                ? c
                : '_';
  if (name.empty()) name = "match";
  return name + "-" + when + ".ged";
}

replay::DemoNameFacts match_name_facts(const Server& s, int64_t unix_s, int64_t utc_offset_s) {
  const net::Status st = server_public_status(s);
  replay::DemoNameFacts f;
  f.unix_s = unix_s;
  f.utc_offset_s = utc_offset_s;
  f.map = server_map(s);
  f.mode = st.mode;
  f.server = s.config.hostname;
  if (s.game != nullptr && s.game->base_dir != nullptr) f.game = s.game->base_dir;
  // The match's players (not its spectators or a broadcast's viewers): by team when any has one,
  // in the order the game lists its teams, a team with no player left out; else one side each.
  const auto playing = [](const net::StatusPlayer& p) {
    return (p.flags & (net::kPlayerSpectator | net::kPlayerViewer)) == 0;
  };
  f.teams = std::any_of(st.players.begin(), st.players.end(),
                        [&](const net::StatusPlayer& p) { return playing(p) && !p.team.empty(); });
  if (f.teams)
    for (const net::StatusTeam& t : st.teams) f.sides.push_back({t.name, {}});
  for (const net::StatusPlayer& p : st.players) {
    if (!playing(p) || (f.teams && p.team.empty())) continue;
    if (!f.teams) {
      f.sides.push_back({p.name, {p.name}});
      continue;
    }
    auto side = std::find_if(f.sides.begin(), f.sides.end(),
                             [&](const replay::DemoSide& d) { return d.name == p.team; });
    if (side == f.sides.end()) side = f.sides.insert(f.sides.end(), {p.team, {}});
    side->players.push_back(p.name);
  }
  std::erase_if(f.sides, [](const replay::DemoSide& d) { return d.players.empty(); });
  return f;
}

std::string match_record_stem(const Server& s, int64_t unix_s, int64_t utc_offset_s) {
  return replay::fill_demo_name(s.config.demo_name_multiview,
                                match_name_facts(s, unix_s, utc_offset_s));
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
    std::error_code sized;
    const auto was = fs::file_size(k.series, sized);
    if (!write_all(k.series, out, true)) {
      // Half an entry at the end would spoil every match added after it.
      std::error_code ec;
      if (!sized) fs::resize_file(k.series, was, ec);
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
