// The library's setting and commands: folders as quoted words, and the lines a player reads.
//
// ge:summary The demo_folders setting split and joined, and the library's console commands
// ge:keywords demo_folders demo_find demo_index folder words quotes console-lines
// ge:skill replay console
// ge:test tests/replay_library_settings_test.cpp
#include "replay/library_settings.hpp"

#include <algorithm>
#include <charconv>
#include <functional>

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

// "  (favourite, final, cup)", or "".
std::string mark_words(const RecordingMark* m) {
  std::string out;
  if (m == nullptr) return out;
  if (m->favourite) out = "favourite";
  for (const std::string& t : m->tags) out += (out.empty() ? "" : ", ") + t;
  return out.empty() ? out : "  (" + out + ")";
}

void find_typed(console::Console& c, const LibrarySettings& s, const std::string& words) {
  RecordingLibrary& library = *s.library;
  const auto rows = library.rows();
  const std::vector<RecordingHit> hits =
      search_recordings(*rows, words, -kByDate, player_today(), s.marks, s.mine);
  const PlainName plain = library.plain_name();
  for (size_t i = 0; i < hits.size() && i < kLines; i++) {
    const RecordingFacts& f = (*rows)[hits[i].row];
    c.print(recording_line(f, plain) + mark_words(s.marks != nullptr ? s.marks->find(f) : nullptr));
  }
  if (hits.empty())
    c.print("No demos found.");
  else
    c.print(std::to_string(hits.size()) + (hits.size() == 1 ? " demo" : " demos") +
            (hits.size() > kLines
                 ? std::string(", the ") + (hits[0].how != 0 ? "best " : "newest ") +
                       std::to_string(kLines) + " shown."
                 : "."));
  if (library.state().at_work) c.print("Your folders are still being read, so there may be more.");
}

// The one demo a player means by `said`; none or several: said so, null.
const RecordingFacts* one_demo(console::Console& c, const RecordingRows& rows,
                               const LibrarySettings& s, const std::string& said) {
  const std::string plain = plain_letters(said);
  std::vector<const RecordingFacts*> named;
  for (size_t i = 0; i < rows.size(); i++) {
    const RecordingFacts& f = rows[i];
    if (f.path == said) return &f;
    const std::string name = plain_letters(f.name);
    if (name == plain || name.starts_with(plain + '.')) named.push_back(&f);
  }
  if (named.empty())
    for (const RecordingHit& h :
         search_recordings(rows, said, -kByDate, player_today(), s.marks, s.mine))
      named.push_back(&rows[h.row]);
  if (named.size() == 1) return named[0];
  c.print(named.empty() ? "There is no demo \"" + said + "\"."
                        : std::to_string(named.size()) + " demos are found by \"" + said +
                              "\". Give the file's name.");
  return nullptr;
}

void mark_demo(console::Console& c, const RecordingFacts& f, LibrarySettings& s,
               const std::function<void(RecordingMark&)>& how) {
  if (!s.marks->change(f, how)) c.print(s.marks->trouble());
}

void favourite_typed(console::Console& c, const RecordingFacts& f, LibrarySettings& s) {
  bool now = false;
  mark_demo(c, f, s, [&](RecordingMark& m) { now = m.favourite = !m.favourite; });
  c.print(f.name + (now ? " is a favourite." : " is no longer a favourite."));
}

void tag_typed(console::Console& c, const RecordingFacts& f, LibrarySettings& s,
               const console::Args& a) {
  if (a.size() > 2)
    mark_demo(c, f, s,
              [&](RecordingMark& m) { change_tags(m.tags, {a.words.begin() + 2, a.words.end()}); });
  const RecordingMark* m = s.marks->find(f);
  std::string tags;
  if (m != nullptr)
    for (const std::string& t : m->tags) tags += ' ' + t;
  c.print(tags.empty() ? f.name + " has no tags." : f.name + ":" + tags);
}

void note_typed(console::Console& c, const RecordingFacts& f, LibrarySettings& s,
                const console::Args& a) {
  if (a.size() > 2) {
    const std::string text = a.size() == 3 ? a[2] : a.rest(1);
    mark_demo(c, f, s, [&](RecordingMark& m) { m.note = text; });
  }
  const RecordingMark* m = s.marks->find(f);
  c.print(m == nullptr || m->note.empty() ? f.name + " has no note." : f.name + ": " + m->note);
}

void add_mark_commands(console::Console& con, LibrarySettings& s) {
  using Typed = std::function<void(console::Console&, const RecordingFacts&, const console::Args&)>;
  const auto add = [&](const char* name, const char* help, const Typed& run) {
    con.add_command(name, help, [&s, help, run](console::Console& c, const console::Args& a) {
      if (s.library == nullptr || s.marks == nullptr) return;
      if (a.size() < 2 || a[1].empty()) return c.print(help);
      const auto rows = s.library->rows();
      if (const RecordingFacts* f = one_demo(c, *rows, s, a[1])) run(c, *f, a);
    });
  };
  add("demo_favourite",
      "demo_favourite <demo>: Makes a demo a favourite, or no longer one. demo_find is:favourite "
      "lists them.",
      [&s](console::Console& c, const RecordingFacts& f, const console::Args&) {
        favourite_typed(c, f, s);
      });
  add("demo_tag",
      "demo_tag <demo> [tags]: Puts your own words on a demo, and takes one off with a minus "
      "before "
      "it, as in demo_tag cup-1 final -group. demo_find tag:final finds them.",
      [&s](console::Console& c, const RecordingFacts& f, const console::Args& a) {
        tag_typed(c, f, s, a);
      });
  add("demo_note",
      "demo_note <demo> [text]: Writes a note about a demo; \"\" takes it off. demo_find searches "
      "the notes too.",
      [&s](console::Console& c, const RecordingFacts& f, const console::Args& a) {
        note_typed(c, f, s, a);
      });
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
                    .flags = console::kArchive | console::kPerGame,
                    .help = "The folders DEMOS lists and searches, beside the game's own. Each "
                            "game keeps its own list.",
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
                  "demo_find dm3 player:anna march 2004.",
                  [&s](console::Console& c, const console::Args& a) {
                    if (s.library != nullptr) find_typed(c, s, a.size() > 1 ? a.rest(0) : "");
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
  add_mark_commands(con, s);
  if (s.marks != nullptr && !s.marks->trouble().empty()) con.print(s.marks->trouble());
  apply_folders(s);
}

}  // namespace ge::replay
