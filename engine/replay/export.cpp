// The export's walk (export.hpp): entries, levels, players, names.
//
// ge:summary Replay export's walk: a series' entries, a file's levels, the chosen players, names
// ge:keywords replay-export export_demos export_name export_word series level player skipped
// ge:skill replay
// ge:test tests/replay_export_test.cpp
#include "replay/export.hpp"

#include <algorithm>
#include <cstdlib>
#include <initializer_list>
#include <set>

#include "replay/series.hpp"
#include "replay/stream.hpp"

namespace ge::replay {

namespace {

std::string lower(std::string_view s) {
  std::string o(s);
  for (char& c : o)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return o;
}

// Whether `ask` names this player: by name in any case, or by id written as a whole number.
bool asked(const std::string& ask, const ExportPlayer& p) {
  if (lower(ask) == lower(p.name)) return true;
  char* end = nullptr;
  const long id = std::strtol(ask.c_str(), &end, 10);
  return end != ask.c_str() && *end == '\0' && id == p.id;
}

// The parts as one string (one allocation, for the lines built inside loops).
std::string cat(std::initializer_list<std::string_view> parts) {
  size_t n = 0;
  for (const std::string_view p : parts) n += p.size();
  std::string o;
  o.reserve(n);
  for (const std::string_view p : parts) o += p;
  return o;
}

struct Source {
  std::string entry;  // "" for a lone file
  int place = 0;      // 1-based in a series, 0 for a lone file
  std::span<const uint8_t> ged;
};

std::string where(const Source& s) {
  return s.place == 0 ? std::string("the file")
                      : "entry " + std::to_string(s.place) + " (" + s.entry + ")";
}

}  // namespace

std::string export_word(std::string_view text) {
  std::string o;
  bool gap = false;
  for (const char raw : text) {
    const char c = raw >= 'A' && raw <= 'Z' ? static_cast<char>(raw - 'A' + 'a') : raw;
    if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
      if (gap && !o.empty()) o += '_';
      gap = false;
      o += c;
    } else {
      gap = true;
    }
  }
  return o;
}

std::string export_name(std::string_view stem, int entry, int level, std::string_view map,
                        const ExportPlayer& player, std::string_view extension) {
  const auto two = [](int n) { return (n < 10 ? "0" : "") + std::to_string(n); };
  std::string o(stem);
  if (entry > 0) o += "-" + two(entry);
  if (level > 0) o += "-" + two(level);
  const std::string m = export_word(map);
  o += "-" + (m.empty() ? std::string("level") : m);
  const std::string p = export_word(player.name);
  o += "-" + (p.empty() ? "player" + std::to_string(player.id) : p);
  if (!extension.empty()) o += "." + std::string(extension);
  return o;
}

bool export_demos(std::span<const uint8_t> file, const ExportAsk& ask,
                  std::span<const DemoFormat> formats, ExportResult& out, std::string& error) {
  out = {};
  std::vector<Source> sources;
  SeriesView series;
  if (is_series(file)) {
    if (!read_series(file, series, error)) return false;
    if (!series.cut.empty()) out.skipped.push_back("the series ends early: " + series.cut);
    int place = 0;
    for (const SeriesEntry& e : series.entries) sources.push_back({e.name, ++place, e.bytes});
    if (sources.empty()) {
      error = "the series holds no whole entry";
      return false;
    }
  } else if (is_stream(file)) {
    sources.push_back({"", 0, file});
  } else {
    error = "neither a replay file (.ged) nor a demo series (.geds)";
    return false;
  }

  std::set<std::string> taken;  // names given so far
  std::set<std::string> seen;   // every player met, for the error that names them
  for (const Source& s : sources) {
    std::string why;
    const DemoFormat* f = nullptr;
    for (const DemoFormat& c : formats)
      if (c.mine && c.extensions && c.levels && c.players && c.write && c.mine(s.ged)) {
        f = &c;
        break;
      }
    if (!f) {
      StreamReader r;
      const bool read = read_stream_header(s.ged, r, why);
      out.skipped.push_back(
          where(s) + ": " +
          (read ? "no linked game writes demos for it (its game: '" + r.header.game + "')" : why));
      continue;
    }
    std::vector<std::string> extensions;
    if (!f->extensions(s.ged, extensions, why) || extensions.empty()) {
      out.skipped.push_back(where(s) + ": " +
                            (why.empty() ? "the game names no demo format for it" : why));
      continue;
    }
    std::string extension = extensions.front();
    if (!ask.extension.empty()) {
      if (std::find(extensions.begin(), extensions.end(), ask.extension) == extensions.end()) {
        std::string line =
            where(s) + ": it cannot be written as ." + ask.extension + "; its formats:";
        for (const std::string& e : extensions) line += " ." + e;
        out.skipped.push_back(line);
        continue;
      }
      extension = ask.extension;
    }
    std::vector<ExportLevel> levels;
    if (!f->levels(s.ged, levels, why)) {
      out.skipped.push_back(where(s) + ": " + why);
      continue;
    }
    for (size_t i = 0; i < levels.size(); i++) {
      out.levels++;
      const int at = static_cast<int>(i);
      const int level = levels.size() > 1 ? at + 1 : 0;
      const std::string place =
          where(s) + (level ? ", level " + std::to_string(level) : "") + " on " + levels[i].map;
      std::vector<ExportPlayer> players;
      if (!f->players(s.ged, at, players, why)) {
        out.skipped.push_back(cat({place, ": ", why}));
        continue;
      }
      bool any = false;
      for (const ExportPlayer& p : players) {
        seen.insert(p.name.empty() ? std::to_string(p.id) : p.name);
        if (!ask.player.empty() && !asked(ask.player, p)) continue;
        any = true;
        ExportFile x;
        x.entry = s.entry;
        x.map = levels[i].map;
        x.level = at;
        x.player = p;
        if (!ask.plan) {
          ExportedDemo d;
          if (!f->write(s.ged, at, p.id, extension, d, why)) {
            out.skipped.push_back(
                cat({place, ", ", p.name.empty() ? "player " + std::to_string(p.id) : p.name, ": ",
                     why}));
            continue;
          }
          x.bytes = std::move(d.bytes);
          x.approximated = std::move(d.approximated);
        }
        const std::string base = export_name(ask.stem, s.place, level, x.map, p, "");
        x.name = cat({base, ".", extension});
        for (int n = 2; !taken.insert(x.name).second; n++)
          x.name = cat({base, "-", std::to_string(n), ".", extension});
        out.files.push_back(std::move(x));
      }
      if (!any && !ask.player.empty())
        out.skipped.push_back(cat({place, ": '", ask.player, "' is not in it"}));
    }
  }
  if (!out.files.empty()) return true;
  if (!ask.player.empty() && !seen.empty()) {
    error = "no level holds a player '" + ask.player + "'; the players are:";
    for (const std::string& n : seen) error += " " + n;
  } else if (!out.skipped.empty()) {
    error = out.skipped.front();
  } else {
    error = "the file holds no level to export";
  }
  return false;
}

}  // namespace ge::replay
