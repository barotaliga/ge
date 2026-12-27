// The library's setting and commands: folders as quoted words, and the lines a player reads.
//
// ge:summary The demo_folders setting split and joined, and the library's console commands
// ge:keywords demo_folders demo_find demo_index folder words quotes console-lines
// ge:skill replay console
// ge:test tests/replay_library_settings_test.cpp
#include "replay/library_settings.hpp"

#include <algorithm>
#include <charconv>
#include <optional>

#include "replay/demo_name.hpp"
#include "replay/library_search.hpp"

namespace ge::replay {

namespace {

constexpr std::string_view kSetting = "demo_folders";
constexpr size_t kLines = 30;

void set_folders(console::Cvars& cvars, std::span<const std::string> folders) {
  cvars.set(kSetting, folder_setting(folders), console::Source::local);
}

std::vector<std::string> folders_now(const console::Cvars& cvars) {
  const console::Cvar* c = cvars.find(kSetting);
  return c == nullptr ? std::vector<std::string>{} : folder_words(c->value);
}

std::string two(int n) { return (n < 10 ? "0" : "") + std::to_string(n); }

std::string without_quotes(std::string_view s) {
  while (s.size() > 1 && (s.front() == '"' || s.front() == '\'') && s.back() == s.front())
    s = s.substr(1, s.size() - 2);
  return std::string(s);
}

void list_folders(console::Console& c, const LibrarySettings& s) {
  for (const std::string& f : s.own) c.print("   " + f + " (the game's own)");
  const std::vector<std::string> mine = folders_now(c.cvars());
  for (size_t i = 0; i < mine.size(); i++) c.print(std::to_string(i + 1) + ". " + mine[i]);
  if (mine.empty()) c.print("You have added no folders. Type \"demo_folder_add <folder>\".");
}

void remove_typed(console::Console& c, const LibrarySettings& s, const std::string& what) {
  const std::vector<std::string> mine = folders_now(c.cvars());
  size_t at = static_cast<size_t>(std::find(mine.begin(), mine.end(), what) - mine.begin());
  if (at == mine.size()) {
    size_t n = 0;
    const auto [end, bad] = std::from_chars(what.data(), what.data() + what.size(), n);
    if (bad == std::errc() && end == what.data() + what.size() && n > 0) at = n - 1;
  }
  if (remove_recording_folder(c.cvars(), at)) {
    c.print("Demos in " + mine[at] + " are no longer listed.");
  } else {
    c.print("There is no such folder in the list.");
    list_folders(c, s);
  }
}

void find_typed(console::Console& c, RecordingLibrary& library, const std::string& words) {
  const auto rows = library.rows();
  const std::vector<RecordingHit> hits = search_recordings(*rows, words, -kByDate, player_today());
  const PlainName plain = library.plain_name();
  for (size_t i = 0; i < hits.size() && i < kLines; i++)
    c.print(recording_line((*rows)[hits[i].row], plain));
  if (hits.empty())
    c.print("No demos found.");
  else
    c.print(std::to_string(hits.size()) + (hits.size() == 1 ? " demo" : " demos") +
            (hits.size() > kLines ? ", the newest " + std::to_string(kLines) + " shown." : "."));
  if (library.state().at_work) c.print("Your folders are still being read, so there may be more.");
}

void tell_index(console::Console& c, RecordingLibrary& library) {
  const LibraryState s = library.state();
  std::string line =
      std::to_string(s.read + s.refused) + " of " + std::to_string(s.found) + " demos read";
  if (s.refused > 0) line += ", " + std::to_string(s.refused) + " could not be";
  c.print(line + (s.paused ? ". Waiting until the match is over." : s.at_work ? "..." : "."));
}

}  // namespace

std::vector<std::string> folder_words(std::string_view setting) {
  std::vector<std::string> out;
  for (size_t i = 0; i < setting.size();) {
    const char c = setting[i];
    if (c == ' ') {
      i++;
      continue;
    }
    size_t end = std::string_view::npos;
    if (c == '\'') {
      // The quote that ends it is the one a space or the end follows: names have apostrophes.
      for (end = setting.find('\'', i + 1); end != std::string_view::npos;
           end = setting.find('\'', end + 1))
        if (end + 1 == setting.size() || setting[end + 1] == ' ') break;
    }
    if (end != std::string_view::npos) {
      i++;
    } else {
      end = std::min(setting.find(' ', i), setting.size());
    }
    if (end > i) out.emplace_back(setting.substr(i, end - i));
    i = end + 1;
  }
  return out;
}

std::string folder_setting(std::span<const std::string> folders) {
  std::string out;
  for (const std::string& f : folders) {
    if (f.empty()) continue;
    if (!out.empty()) out += ' ';
    const bool plain = f.find(' ') == std::string::npos && f.front() != '\'';
    out += plain ? f : '\'' + f + '\'';
  }
  return out;
}

bool add_recording_folder(console::Cvars& cvars, const std::string& path) {
  std::vector<std::string> all = folders_now(cvars);
  if (path.empty() || std::find(all.begin(), all.end(), path) != all.end()) return false;
  all.push_back(path);
  set_folders(cvars, all);
  return true;
}

bool change_recording_folder(console::Cvars& cvars, size_t index, const std::string& path) {
  std::vector<std::string> all = folders_now(cvars);
  if (path.empty() || index >= all.size() || std::find(all.begin(), all.end(), path) != all.end())
    return false;
  all[index] = path;
  set_folders(cvars, all);
  return true;
}

bool remove_recording_folder(console::Cvars& cvars, size_t index) {
  std::vector<std::string> all = folders_now(cvars);
  if (index >= all.size()) return false;
  all.erase(all.begin() + static_cast<std::ptrdiff_t>(index));
  set_folders(cvars, all);
  return true;
}

std::string recording_line(const RecordingFacts& f, const PlainName& plain) {
  const DemoClock at = demo_clock(f.when_s(), local_utc_offset(f.when_s()));
  std::string out = std::to_string(at.year) + '-' + two(at.month) + '-' + two(at.day);
  if (!f.map.empty()) out += "  " + f.map;
  std::string sides;
  const auto side = [&](const std::string& name, int32_t score) {
    if (!sides.empty()) sides += ", ";
    sides += plain ? plain(name) : name;
    if (score != kNoFigure) sides += ' ' + std::to_string(score);
  };
  for (const RecordedTeam& t : f.teams) side(t.name, t.score);
  if (f.teams.empty())
    for (const RecordedPlayer& p : f.players)
      if (!p.spectator) side(p.name, p.score);
  if (!sides.empty()) out += "  " + sides;
  return out + "  " + f.path;
}

void apply_folders(LibrarySettings& s) {
  std::vector<std::string> all = s.own;
  for (std::string& f : folder_words(s.folders)) all.push_back(std::move(f));
  if (s.library != nullptr) s.library->set_folders(std::move(all));
}

void add_library_settings(console::Console& con, LibrarySettings& s) {
  con.cvars().bind({.name = kSetting,
                    .fallback = "",
                    .flags = console::kArchive,
                    .help = "The folders DEMOS lists and searches, beside the game's own.",
                    .kind = console::CvarKind::text,
                    .values = "\"\": the game's own alone (the default); TEXT: these too, a space "
                              "between two, and single quotes round one with a space in it",
                    .related = "demo_folder_add demo_folder_remove demo_find demo_index"},
                   &s.folders);
  con.cvars().on_change(kSetting, [&s](const console::Cvar&) { apply_folders(s); });
  con.add_command("demo_folder_add",
                  "demo_folder_add <folder>: Lists and searches the demos in one more folder.",
                  [&s](console::Console& c, const console::Args& a) {
                    const std::string path = a.size() > 1 ? without_quotes(a.rest(0)) : "";
                    if (path.empty())
                      list_folders(c, s);
                    else if (add_recording_folder(c.cvars(), path))
                      c.print("Demos in " + path + " are listed from now on.");
                    else
                      c.print(path + " is in the list already.");
                  });
  con.add_command("demo_folder_remove",
                  "demo_folder_remove <folder or number>: Lists a folder's demos no longer.",
                  [&s](console::Console& c, const console::Args& a) {
                    if (a.size() < 2)
                      list_folders(c, s);
                    else
                      remove_typed(c, s, without_quotes(a.rest(0)));
                  });
  con.add_command("demo_find",
                  "demo_find <words>: Finds demos by map, player, team, date or score, as in "
                  "demo_find dm3 player:anna 2004.",
                  [&s](console::Console& c, const console::Args& a) {
                    if (s.library != nullptr)
                      find_typed(c, *s.library, a.size() > 1 ? a.rest(0) : "");
                  });
  con.add_command("demo_index",
                  "demo_index [again]: Tells how many demos have been read; again reads them all "
                  "once more.",
                  [&s](console::Console& c, const console::Args& a) {
                    if (s.library == nullptr) return;
                    if (a.size() > 1 && a[1] == "again") {
                      s.library->refresh(true);
                      c.print("Reading every demo again.");
                      return;
                    }
                    tell_index(c, *s.library);
                  });
  apply_folders(s);
}

}  // namespace ge::replay
