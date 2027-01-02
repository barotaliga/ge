// `path`: the game's folders and files, and which exist (commands.hpp). The engine's rows are
// every game's (the install, the settings and their files, the logs, the CLI's state, the
// programs); the game adds its own after the settings (`Places::more`: the screenshots, the
// recordings, the saves, the caches). `path <name>` prints that one row and, for a folder, lists
// its files newest first (with the game's `also` folders and `endings` filter). A series' CLI
// scopes it to one of its games by a first word (`Spec::game_words`: `path quake3 screenshots`),
// read as the flag that word stands for. `--path-only` prints the bare path for a script
// (`cd "$(secli path q3 screenshots --path-only)"`), `--files` with it the files' paths; with no
// name, each row as `<name>\t<path>`.
//
// ge:summary The game CLI's path command: every folder and file of the game, one listed by name
// ge:keywords gamecli path where folders files screenshots recordings saves places game-word
// ge:keywords list-files newest-first scope-game
// ge:skill agent-interface
// ge:test tests/gamecli_cli_test.cpp
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <filesystem>

#include "cli/game/commands.hpp"
#include "core/json_write.hpp"
#include "server/process.hpp"

namespace ge::gamecli {

namespace fs = std::filesystem;
using core::json_arr;
using core::json_bool;
using core::json_num;
using core::json_obj;
using core::json_str;

namespace {

std::string lower(std::string_view s) {
  std::string out(s);
  for (char& c : out) c = (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
  return out;
}

bool exists(const std::string& p) {
  std::error_code ec;
  return !p.empty() && fs::exists(p, ec);
}

// Every row `path` shows, in order: the engine's, the game's after the settings, the programs last.
std::vector<Place> rows(const Ctx& ctx) {
  const Places& p = ctx.places;
  const std::string bin = ctx.flag("bin", ctx.self_dir);
  std::vector<Place> out = {
      {"install", p.install, "the game's install: its content", {}, {}},
      {"settings", p.settings, "the player's config.cfg and the settings' catalog", {}, {".cfg"}},
      {"config", (fs::path(p.settings) / "config.cfg").string(), "the player's settings", {}, {}},
      {"catalog",
       (fs::path(p.settings) / "cvars.txt").string(),
       "every setting the game has, written by the game when it starts",
       {},
       {}},
  };
  // A film's text, its stills and the videos saved (engine/movie), made by the first film.
  if (!p.settings.empty())
    out.push_back({"movies",
                   (fs::path(p.settings).parent_path() / "movies").string(),
                   "the films (.ges), their pictures and the videos saved",
                   {},
                   {".ges", ".mp4", ".mov"}});
  if (!p.keep.empty())
    out.insert(out.begin() + 1,
               {"keep", p.keep, "what the game's servers write, beside the install", {}, {}});
  if (!p.series.empty())
    out.push_back({"series", p.series, "the series' config, read before config.cfg", {}, {}});
  for (const Place& m : p.more) out.push_back(m);
  out.push_back({"logs", p.logs, "the output of the programs this CLI starts", {}, {".log"}});
  out.push_back(
      {"state", p.state, "the servers this CLI hosts and the account it signed in", {}, {}});
  if (ctx.spec.window[0])
    out.push_back({"window", server::program_path(bin, ctx.spec.window), "the game", {}, {}});
  if (ctx.spec.server[0])
    out.push_back(
        {"server", server::program_path(bin, ctx.spec.server), "the dedicated server", {}, {}});
  out.push_back({"cli", server::program_path(ctx.self_dir, ctx.spec.cli), "this CLI", {}, {}});
  return out;
}

struct Listed {
  std::string path;
  uintmax_t size = 0;
  std::time_t modified = 0;
};

std::time_t to_time(fs::file_time_type t) {
  const auto sys = std::chrono::time_point_cast<std::chrono::system_clock::duration>(
      t - fs::file_time_type::clock::now() + std::chrono::system_clock::now());
  return std::chrono::system_clock::to_time_t(sys);
}

std::string local_time(std::time_t t) {
  std::tm tm{};
#if defined(_WIN32)
  localtime_s(&tm, &t);
#else
  localtime_r(&t, &tm);
#endif
  char buf[32];
  std::strftime(buf, sizeof buf, "%Y-%m-%d %H:%M", &tm);
  return buf;
}

std::string size_words(uintmax_t n) {
  char buf[32];
  if (n < 1024)
    std::snprintf(buf, sizeof buf, "%u B", static_cast<unsigned>(n));
  else if (n < uintmax_t{1024} * 1024)
    std::snprintf(buf, sizeof buf, "%.1f KB", static_cast<double>(n) / 1024.0);
  else
    std::snprintf(buf, sizeof buf, "%.1f MB", static_cast<double>(n) / (1024.0 * 1024.0));
  return buf;
}

// The files of `place`'s folders (not their subfolders), those with one of its endings, newest
// first; a file found in two folders once.
std::vector<Listed> files_of(const Place& place) {
  std::vector<Listed> out;
  std::vector<std::string> dirs = {place.path};
  dirs.insert(dirs.end(), place.also.begin(), place.also.end());
  std::vector<fs::path> seen;
  for (const std::string& dir : dirs) {
    std::error_code ec;
    const fs::path canon = fs::weakly_canonical(dir, ec);
    if (ec || std::find(seen.begin(), seen.end(), canon) != seen.end()) continue;
    seen.push_back(canon);
    for (const auto& e : fs::directory_iterator(dir, ec)) {
      std::error_code fe;
      if (!e.is_regular_file(fe)) continue;
      const std::string name = lower(e.path().filename().string());
      if (name.starts_with(".")) continue;
      const bool ends = place.endings.empty() ||
                        std::any_of(place.endings.begin(), place.endings.end(),
                                    [&](const std::string& x) { return name.ends_with(lower(x)); });
      if (!ends) continue;
      out.push_back({e.path().string(), e.file_size(fe), to_time(e.last_write_time(fe))});
    }
  }
  std::stable_sort(out.begin(), out.end(), [](const Listed& a, const Listed& b) {
    return a.modified != b.modified ? a.modified > b.modified : a.path < b.path;
  });
  return out;
}

std::string padded(const std::string& s, size_t width) {
  return s.size() >= width ? s + " " : s + std::string(width - s.size(), ' ');
}

// The game named by `word` among the CLI's game words, or null.
const GameWord* game_word(const Spec& spec, std::string_view word) {
  const std::string w = lower(word);
  for (const GameWord& g : spec.game_words)
    if (w == g.word) return &g;
  return nullptr;
}

std::string game_names(const Spec& spec) {
  std::string out;
  for (const GameWord& g : spec.game_words) out += (out.empty() ? "" : ", ") + std::string(g.word);
  return out;
}

// `--path-only`: the bare lines and nothing else, even with --json (a script reads them as they
// are); the exit code says whether the place is there.
int bare(Ctx& ctx, const std::string& lines, bool ok) {
  ctx.out += lines;
  return ok ? 0 : 1;
}

int one_place(Ctx& ctx, const Place& place) {
  const bool there = exists(place.path);
  if (ctx.has("path-only")) {
    if (!ctx.has("files")) return bare(ctx, place.path + "\n", there);
    std::string lines;
    for (const Listed& f : files_of(place)) lines += f.path + "\n";
    return bare(ctx, lines, there);
  }
  std::error_code ec;
  const bool folder = there && fs::is_directory(place.path, ec);
  std::vector<std::string> rows_json;
  std::string text = place.path + (there ? "" : "  (missing)") + "\n";
  size_t count = 0;
  if (folder || !place.also.empty()) {
    for (const Listed& f : files_of(place)) {
      rows_json.push_back(json_obj({{"file", json_str(f.path)},
                                    {"name", json_str(fs::path(f.path).filename().string())},
                                    {"size", json_num(static_cast<long long>(f.size))},
                                    {"modified", json_str(local_time(f.modified))}}));
      text += "  " + local_time(f.modified) + "  " + padded(size_words(f.size), 9) + " " +
              fs::path(f.path).filename().string() + "\n";
      count++;
    }
  }
  const std::string game = ctx.places.game.empty() ? std::string(ctx.spec.title) : ctx.places.game;
  std::string summary = game + "'s " + place.name;
  if (!there)
    summary += " is not there yet";
  else if (folder)
    summary += ": " + std::to_string(count) + (count == 1 ? " file" : " files");
  return answer(ctx,
                json_obj({{"game", json_str(game)},
                          {"name", json_str(place.name)},
                          {"path", json_str(place.path)},
                          {"what", json_str(place.what)},
                          {"exists", json_bool(there)},
                          {"folder", json_bool(folder)},
                          {"files", json_arr(rows_json)}}),
                text, summary);
}

}  // namespace

int cmd_path(Ctx& ctx) {
  std::vector<std::string> words = ctx.words;
  if (!words.empty()) {
    if (const GameWord* g = game_word(ctx.spec, words.front())) {
      ctx.flags[g->flag] = g->value;
      ctx.located = false;
      ctx.locate_error.clear();
      words.erase(words.begin());
    }
  }
  if (words.size() > 1)
    return refuse(ctx, 2, "path takes at most a game and one name",
                  std::string(ctx.spec.cli) + " path " +
                      (ctx.spec.game_words.empty() ? "" : "[<game>] ") + "<name>");
  if (!need_places(ctx)) return 1;
  const std::vector<Place> all = rows(ctx);
  std::string names;
  for (const Place& p : all) names += (names.empty() ? "" : ", ") + p.name;
  if (!words.empty()) {
    const std::string want = lower(words.front());
    for (const Place& p : all)
      if (p.name == want) return one_place(ctx, p);
    std::string error = "no place named \"" + words.front() + "\"; the places: " + names;
    if (!ctx.spec.game_words.empty()) error += "; the games: " + game_names(ctx.spec);
    return refuse(ctx, 2, error, std::string(ctx.spec.cli) + " path");
  }
  if (ctx.has("path-only")) {
    std::string lines;
    for (const Place& r : all) lines += r.name + "\t" + r.path + "\n";
    return bare(ctx, lines, true);
  }
  const Places& p = ctx.places;
  const std::string game = p.game.empty() ? std::string(ctx.spec.title) : p.game;
  size_t width = 0;
  for (const Place& r : all) width = std::max(width, r.name.size());
  std::string text = padded("game", width + 2) + game + "\n";
  std::vector<std::string> places;
  for (const Place& r : all) {
    const bool there = exists(r.path);
    text += padded(r.name, width + 2) + r.path + (there ? "" : "  (missing)") + "\n";
    places.push_back(json_obj({{"name", json_str(r.name)},
                               {"path", json_str(r.path)},
                               {"what", json_str(r.what)},
                               {"exists", json_bool(there)}}));
  }
  const std::string window = ctx.spec.window[0] ? window_path(ctx) : "";
  const std::string server =
      ctx.spec.server[0] ? server::program_path(ctx.flag("bin", ctx.self_dir), ctx.spec.server)
                         : "";
  const std::string catalog = (fs::path(p.settings) / "cvars.txt").string();
  std::string next;
  // A machine that only serves has no window to start: nothing there is missing for it.
  const bool serves_only = !exists(window) && exists(server);
  if (!exists(catalog) && !serves_only)
    next = "start " + std::string(ctx.spec.title) +
           " once and quit it: it writes the settings' catalog the CLI checks names and ranges by";
  else
    next = std::string(ctx.spec.cli) + " path <name> lists one folder's files";
  return answer(
      ctx,
      json_obj({{"game", json_str(game)},
                {"install", json_str(p.install)},
                {"install_exists", json_bool(exists(p.install))},
                {"settings", json_str(p.settings)},
                {"config", json_bool(exists((fs::path(p.settings) / "config.cfg").string()))},
                {"catalog", json_bool(exists(catalog))},
                {"logs", json_str(p.logs)},
                {"state", json_str(p.state)},
                {"window", json_str(window)},
                {"window_exists", json_bool(exists(window))},
                {"server", json_str(server)},
                {"server_exists", json_bool(exists(server))},
                {"masters", core::json_strs(p.masters)},
                {"places", json_arr(places)}}),
      text, game + ": " + std::to_string(all.size()) + " places", next);
}

}  // namespace ge::gamecli
