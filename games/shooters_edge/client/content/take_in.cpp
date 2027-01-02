// Games taken into the data folder (take_in.hpp).
//
// ge:summary The data folder's place, and a pointed-at game copied into it
// ge:keywords import take-in data-folder copy
// ge:skill shooter
// ge:test tests/shooters_edge_take_in_test.cpp
#include "shooters_edge/client/content/take_in.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <utility>

#include "audio/sound_file.hpp"
#include "core/output.hpp"
#include "shooters_edge/classic/content/game_homes.hpp"
#include "shooters_edge/classic/content/import.hpp"
#include "shooters_edge/classic/content/named_archive.hpp"
#include "shooters_edge/classic/content/sound_files.hpp"
#include "shooters_edge/classic/content/soundtrack.hpp"
#include "shooters_edge/client/content/game_folder.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/window/args.hpp"
#include "shooters_edge/client/window/settings.hpp"

namespace shooters_edge::client {

namespace fs = std::filesystem;
namespace content = ge::classic::content;

namespace {

bool writable(const fs::path& dir) {
  std::error_code ec;
  fs::create_directories(dir, ec);
  if (!fs::is_directory(dir, ec)) return false;
  const fs::path probe = dir / ".write-check";
  { std::ofstream(probe) << "ok"; }
  const bool ok = fs::exists(probe, ec);
  fs::remove(probe, ec);
  return ok;
}

// The game whose own folder, or folder in the shared one, holds `path`; null when none does.
const content::Profile* game_at(const DataFolders& folders, const std::string& path) {
  for (const content::Profile& p : content::kProfiles)
    if (const std::string dir = folders.of(p.id); !dir.empty() && inside(path, dir)) return &p;
  return nullptr;
}

}  // namespace

void place_games(content::ImportOptions& opts, const DataFolders& folders) {
  opts.place = [&folders](const content::Profile& p, std::string* why) {
    *why = folders.out_of_reach(p.id);
    return why->empty() ? folders.of(p.id) : std::string();
  };
}

std::string data_root(const std::string& placed, const std::string& prefs,
                      const std::string& home) {
  if (!home.empty() && writable(fs::path(home))) return fs::path(home).string();
  if (!prefs.empty() && writable(fs::path(prefs) / "data"))
    return (fs::path(prefs) / "data").string();
  if (!placed.empty() && writable(fs::path(placed) / "data"))
    return (fs::path(placed) / "data").string();
  return "";
}

bool inside(const std::string& path, const std::string& root) {
  std::error_code ec;
  const std::string p = fs::weakly_canonical(path, ec).generic_string();
  const std::string r = fs::weakly_canonical(root, ec).generic_string();
  return !r.empty() && (p == r || p.starts_with(r + "/"));
}

namespace {

std::string pack_words(const std::vector<const ge::classic::content::MissionPack*>& packs) {
  std::string out;
  for (size_t i = 0; i < packs.size(); i++) {
    if (i > 0) out += i + 1 == packs.size() ? " and " : ", ";
    out += std::string(packs[i]->name);
  }
  return out;
}

bool has_game(const content::ImportReport& r) {
  std::error_code ec;
  return r.base || !ge::classic::content::find_archives(*r.game, r.game_dir).empty() ||
         std::filesystem::is_regular_file(
             std::filesystem::path(r.game_dir) / ge::classic::content::first_pack_path(*r.game),
             ec);
}

}  // namespace

std::string take_in_words(const content::ImportReport& r, const std::string& from) {
  const std::string game(r.game->what);
  const std::string packs = pack_words(r.packs);
  // What was taken: the game, the game with its packs, or the packs alone.
  const std::string what = !r.base ? packs : r.packs.empty() ? game : game + " with " + packs;
  // How a pack is played: over the game, from its own folder.
  std::string play;
  if (!r.packs.empty()) {
    play = " Start ";
    for (size_t i = 0; i < r.packs.size(); i++)
      play += (i > 0 ? (i + 1 == r.packs.size() ? " or " : ", ") : "") + std::string("-game ") +
              std::string(r.packs[i]->folder);
    play += " to play " + std::string(r.packs.size() == 1 ? "it" : "a mission pack") + ".";
  }
  const bool have_game = has_game(r);
  const std::string needs =
      have_game ? ""
                : " " + std::string(r.packs.size() == 1 ? "It plays" : "They play") + " over " +
                      game + ", which is not here yet: add " + game + " too.";
  if (r.unchanged)
    return what + " was taken in from " + from +
           " before and nothing there has changed: it plays from " + r.game_dir + "." + play +
           needs;
  int kept = 0;
  for (const content::StoredTrack& t : r.tracks) kept += t.kept ? 1 : 0;
  const auto count = [](size_t n, const char* one, const char* many) {
    return std::to_string(n) + " " + (n == 1 ? one : many);
  };
  return "Took " + what + " in from " + from + ": " + count(r.copied.size(), "file", "files") +
         " copied, " + count(r.same.size(), "was", "were") + " already there, " +
         count(r.tracks.size(), "music track", "music tracks") + " (" + std::to_string(kept) +
         " new). It plays from " + r.game_dir + "." + play + needs;
}

std::string offer_words(const content::Offer& o) {
  return "Found " + std::string(o.pack->name) + ", a mission pack for " +
         std::string(o.game->what) + ", in " + o.source + ". Type import \"" + o.source +
         "\" to take it in.";
}

void offer_packs(ge::console::Console& con, const DataFolders& folders) {
  if (folders.root.empty()) return;
  for (const content::Offer& o :
       content::find_offers(content::store_folders(), folders.root,
                            [&folders](const content::Profile& p) { return folders.of(p.id); }))
    con.print(offer_words(o));
}

bool take_in(const std::string& from, const DataFolders& folders, std::string* basedir,
             std::string* summary, std::string* error,
             const std::function<void(const std::string&)>& progress,
             const std::function<void(const std::string&, double)>& share) {
  if (folders.holds(from)) {
    content::take_missed_files(from, game_at(folders, from));
    *basedir = from;
    summary->clear();
    return true;
  }
  if (folders.root.empty()) {
    *error =
        "There is no folder this game can write its data in. Move the game to a folder you "
        "can write to.";
    return false;
  }
  content::ImportReport r;
  content::ImportOptions opts;
  opts.progress = progress;
  opts.share = share;
  opts.takes = plays;
  place_games(opts, folders);
  std::string why;
  if (!content::import_game(from, folders.root, &r, &why, opts)) {
    // The reason first: a menu page has room for its first words only.
    *error = "Could not take the game in: " + why;
    if (why.find(from) == std::string::npos) *error += " (" + from + ")";
    return false;
  }
  *summary = take_in_words(r, from);
  if (!has_game(r)) {  // the packs are kept; the game playing stays until its game is added
    *error = *summary;
    summary->clear();
    return false;
  }
  *basedir = r.game_dir;
  return true;
}

std::string take_in_basedir(BaseGame* base, const DataFolders& folders, bool later) {
  namespace out = ge::core::output;
  const auto at = base->dirs.find(base->game);
  if (at == base->dirs.end()) return "";
  std::string* basedir = &at->second;
  *basedir = base->dir(base->game);  // a relative folder from the program's (installs.hpp)
  if (basedir->empty() || folders.root.empty()) return "";
  if (folders.holds(*basedir)) {
    for (const std::string& f :
         content::take_missed_files(*basedir, content::find_profile(base->game)))
      out::info("shooters_edge: copied " + f + " from the install the game was taken in from");
    return "";
  }
  content::ImportReport r;
  content::ImportOptions opts;
  opts.taken_only = later;
  opts.takes = plays;
  place_games(opts, folders);
  opts.progress = [](const std::string& line) { out::info("shooters_edge: " + line); };
  std::string why;
  if (!content::import_game(expand_home(*basedir), folders.root, &r, &why, opts) || !has_game(r)) {
    if (later) return *basedir;
    out::error("shooters_edge: the install " + *basedir + " was not copied into the data folder " +
               folders.of(base->game) + ": " + why +
               "; next: give your game's folder, its disc or its disc image");
    return "";
  }
  *basedir = r.game_dir;
  return "";
}

void add_take_in_commands(ge::console::Console& con, std::string* ask, const std::string* basedir,
                          ge::audio::MusicConsole* music, const std::string* game,
                          const bool* remap, const SearchPath* files) {
  if (music != nullptr)  // its cvar and `cd` are the window's own, bound before the game's
    music->track_of = [basedir, game, remap, files](int track) {
      // The player's own (`files add`) before every other, kept beside his other files; then the
      // tracks that lie in the game's own folder.
      const auto in = [&](std::string_view folder) {
        const std::string at = (std::filesystem::path(*basedir) / folder).string();
        std::string own = content::track_path(content::kept_path(at), track);
        if (own.empty()) own = content::track_path(at, track);
        if (!own.empty() || files == nullptr) return own;
        // ... then the ones in that folder's packs.
        std::string why;
        return content::music_kept(*files, "music/" + content::track_file(track), {}, &why, folder);
      };
      // A mission pack's own tracks (taken off its disc) first, by the numbers its levels give.
      if (game != nullptr && !game->empty() && game->find('/') == std::string::npos) {
        const std::string own = in(*game);
        if (!own.empty()) return own;
      }
      if (game != nullptr && remap != nullptr && *remap)
        track = content::q2_remap_track(*game, track);
      for (const content::Profile& p : content::kProfiles)
        if (const std::string own = in(p.base_dir); !own.empty()) return own;
      return content::track_path(*basedir, track);
    };
  if (music != nullptr)  // a track named: `ogg play <name>`, a server's music by text
    music->file_of = [basedir, files](const std::string& name) {
      std::string own = content::music_file(*basedir, name);
      if (!own.empty() || files == nullptr || name.empty()) return own;
      std::string why;
      const std::string asked = ge::audio::is_sound_name(name) ? name : name + ".flac";
      return content::music_kept(*files, "music/" + asked, {}, &why);
    };
  using Con = ge::console::Console;
  using CArgs = ge::console::Args;
  con.add_command("import",
                  "import <folder or disc image>: Copies your game from a folder or a disc image "
                  "into this game's data folder and loads it.",
                  [ask](Con& c, const CArgs& a) {
                    if (a.size() < 2)
                      c.print("import: give your game's folder, its disc or its disc image");
                    else
                      *ask = expand_home(a.size() == 2 ? a[1] : a.rest(0));
                  });
  con.set_command_related("import", "games");
}

bool take_in_ask(std::string* ask, const DataFolders& folders, std::string* error,
                 const std::function<void(const std::string&)>& print,
                 const std::function<void(const std::string&, double)>& share) {
  std::string taken, said;
  if (!take_in(*ask, folders, &taken, &said, error, print, share)) {
    print(*error);
    return false;
  }
  if (!said.empty()) print(said);
  *ask = taken;
  return true;
}

TakeIn::~TakeIn() {
  if (thread_.joinable()) thread_.join();
}

bool TakeIn::start(std::string* ask, const DataFolders& folders, bool from_menu) {
  if (thread_.joinable() || ask->empty()) return false;
  const std::string from = std::exchange(*ask, {});
  done_ = ok_ = false;
  share_ = -1;
  what_.clear();
  from_menu_ = from_menu;
  thread_ = std::thread([this, from, folders] {
    std::string folder = from, error;
    const bool ok = take_in_ask(
        &folder, folders, &error,
        [this](const std::string& line) {
          const std::lock_guard<std::mutex> lock(mu_);
          lines_.push_back(line);
        },
        [this](const std::string& what, double share) {
          const std::lock_guard<std::mutex> lock(mu_);
          what_ = what;
          share_ = share;
        });
    const std::lock_guard<std::mutex> lock(mu_);
    folder_ = ok ? folder : std::string();
    error_ = ok ? std::string() : error;
    ok_ = ok;
    done_ = true;
  });
  return true;
}

bool TakeIn::finished(ge::console::Console& con, std::string* folder, std::string* error) {
  if (!thread_.joinable()) return false;
  std::vector<std::string> lines;
  bool done = false;
  {
    const std::lock_guard<std::mutex> lock(mu_);
    lines.swap(lines_);
    done = done_;
  }
  for (const std::string& line : lines) con.print(line);
  if (!done) return false;
  thread_.join();
  *folder = folder_;
  *error = error_;
  return true;
}

void TakeIn::show(ge::console::ConsoleView& view) {
  const bool copying = thread_.joinable();
  if (copying) {
    const std::lock_guard<std::mutex> lock(mu_);
    if (!what_.empty())
      view.set_foot(what_, share_);  // once the copy has begun: a source taken in before has none
  }
  if (copying != held_) {
    held_ = copying;
    view.set_full(copying);
    if (!copying) view.set_foot("");
  }
}

namespace {

bool same_name(std::string_view a, std::string_view b) {
  return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
           return std::tolower(static_cast<unsigned char>(x)) ==
                  std::tolower(static_cast<unsigned char>(y));
         });
}

}  // namespace

MusicNames music_names(std::string_view line) {
  MusicNames n;
  size_t at = 0;
  const auto word = [&]() {
    while (at < line.size() && std::isspace(static_cast<unsigned char>(line[at]))) at++;
    const size_t from = at;
    while (at < line.size() && !std::isspace(static_cast<unsigned char>(line[at]))) at++;
    return std::string(line.substr(from, at - from));
  };
  n.intro = word();
  n.loop = word();
  if (n.loop.empty()) n.loop = n.intro;
  if (n.intro.empty()) n.loop.clear();
  return n;
}

void play_music_line(ge::audio::MusicConsole& m, std::string_view line) {
  const MusicNames n = music_names(line);
  // The whole line is the level's name: the same line asked again plays on (play_level_named).
  const bool one = same_name(n.intro, n.loop);
  const std::string whole = one ? n.intro : n.intro + " " + n.loop;
  if (same_name(whole, m.named) && !whole.empty()) return;
  ge::audio::play_level_named(m, whole);  // the loop, looping (or the music stopped)
  if (whole.empty() || one || !m.enabled || m.manual != 0) return;
  const std::string intro = m.file_of ? m.file_of(n.intro) : std::string();
  if (intro.empty()) return;  // no intro: the loop from its start
  m.manual = -1;  // the intro once by hand; when it ends the level's track (the loop) again
  m.manual_name = n.intro;
  m.player.play(intro, false);
}

void demo_music(ge::audio::MusicConsole& music, const DemoState& s) {
  if (!s.cdname.empty())
    play_music_line(music, s.cdname);
  else if (s.cdtrack >= 0)
    ge::audio::play_level_music(music, s.cdtrack);
}

void level_music(ge::audio::MusicConsole& music, std::string_view entities) {
  ge::audio::play_level_music(music, content::level_track(entities));
}

}  // namespace shooters_edge::client
