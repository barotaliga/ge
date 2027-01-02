// The player CLI's games commands (games.hpp).
//
// ge:summary secli games, games find and games add: what was found as text and JSON, the plan,
// ge:summary adding
// ge:keywords secli games find add plan yes only anyway quick free-space set_game_folder status
// ge:skill shooter agent-interface
// ge:test tests/shooters_edge_cli_games_test.cpp
#include "shooters_edge/cli/games.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <string>

#include "core/json_write.hpp"
#include "shooters_edge/classic/content/find_games.hpp"
#include "shooters_edge/cli/spec_internal.hpp"
#include "shooters_edge/client/content/game_folder.hpp"
#include "shooters_edge/client/content/kept_games.hpp"
#include "shooters_edge/client/content/take_in.hpp"

namespace shooters_edge::cli {

namespace {

namespace fs = std::filesystem;
namespace gc = ge::gamecli;
namespace cl = shooters_edge::client;
namespace content = ge::classic::content;
using ge::core::json_arr;
using ge::core::json_bool;
using ge::core::json_num;
using ge::core::json_obj;
using ge::core::json_str;
using namespace detail::spec;

std::string strings(const std::vector<std::string>& words) {
  std::vector<std::string> out;
  out.reserve(words.size());
  for (const std::string& w : words) out.push_back(json_str(w));
  return json_arr(out);
}

std::string size_words(uint64_t bytes) {
  char t[32];
  const double mb = static_cast<double>(bytes) / 1e6;
  std::snprintf(t, sizeof t,
                mb >= 1000 ? "%.1f GB"
                : mb >= 10 ? "%.0f MB"
                           : "%.1f MB",
                mb >= 1000 ? mb / 1000 : mb);
  return t;
}

// THE GAMES ALREADY THERE.

struct Added {
  const content::Profile* game = nullptr;
  std::string folder;   // "" none
  bool listed = false;  // SELECT GAME has it (its `fs_basedir_<id>` is set)
  cl::Edition edition = cl::Edition::unknown;
  std::vector<const content::MissionPack*> packs;
};

std::vector<Added> added_games(const gc::Ctx& ctx) {
  const cl::BaseGame base = base_game(ctx);
  std::vector<Added> out;
  for (const content::Profile& p : content::kProfiles) {
    Added a;
    a.game = &p;
    std::string why;
    const std::string set = base.dir(p.id);
    a.listed = !set.empty() && cl::check_game_folder(set, &a.folder, &why, p);
    if (!a.listed) a.folder = taken_copy(ctx, p);  // copied in and not listed
    if (!a.folder.empty()) {
      a.edition = cl::edition_of(a.folder, p);
      a.packs = cl::packs_of(a.folder, p);
    }
    out.push_back(std::move(a));
  }
  return out;
}

const Added& added_of(const std::vector<Added>& all, const content::Profile* p) {
  return *std::ranges::find(all, p, &Added::game);
}

int cmd_games(gc::Ctx& ctx) {
  if (!ctx.words.empty())
    return gc::refuse(ctx, 2, "games takes no words, only 'find' or 'add' after it",
                      "secli games find <folder>");
  std::vector<std::string> rows;
  std::string text;
  size_t n = 0;
  for (const Added& a : added_games(ctx)) {
    if (a.folder.empty()) continue;
    n++;
    std::vector<std::string> packs;
    std::string names;
    for (const content::MissionPack* m : a.packs) {
      packs.push_back(json_obj({{"folder", json_str(m->folder)}, {"name", json_str(m->name)}}));
      names += ", " + std::string(m->name);
    }
    const std::string edition = cl::edition_line(a.folder, *a.game);
    rows.push_back(json_obj({{"game", json_str(a.game->id)},
                             {"name", json_str(a.game->what)},
                             {"edition", json_str(edition)},
                             {"folder", json_str(a.folder)},
                             {"listed", json_bool(a.listed)},
                             {"packs", json_arr(packs)},
                             {"mods", strings(cl::mods_of(a.folder, *a.game))}}));
    text.append(a.game->what).append(" (").append(edition).append(names).append("): ");
    text.append(a.folder).append(a.listed ? "" : "  (copied in, not in SELECT GAME)").append("\n");
  }
  return gc::answer(ctx, json_obj({{"games", json_arr(rows)}}), text,
                    std::to_string(n) + (n == 1 ? " game" : " games") + " added",
                    "secli games find <folder>");
}

// FINDING.

std::string title(const content::FoundGame& g) {
  return g.pack != nullptr
             ? std::string(g.pack->name) + " (" + std::string(g.game->what) + " mission pack)"
             : std::string(g.game->what);
}

// The word `--only` takes: the game's id or its pack's folder.
std::string word_of(const content::FoundGame& g) {
  return g.pack != nullptr ? std::string(g.game->id) + "/" + std::string(g.pack->folder)
                           : std::string(g.game->id);
}

const char* edition_word(const content::FoundGame& g) {
  switch (g.edition) {
    case content::Edition::full:
      return "full";
    case content::Edition::half:
      return "half";
    case content::Edition::demo:
      return g.game->id == "q1" ? "shareware" : "demo";
    case content::Edition::incomplete:
      break;
  }
  return "incomplete";
}

const char* state_word(content::PackState s) {
  switch (s) {
    case content::PackState::good:
      return "good";
    case content::PackState::reads:
      return "reads";
    case content::PackState::unchecked:
      return "unchecked";
    case content::PackState::altered:
      return "altered";
    case content::PackState::damaged:
      break;
  }
  return "damaged";
}

// Whether the player has `g` already, at least as much of it.
bool have(const content::FoundGame& g, const Added& a) {
  if (a.folder.empty()) return false;
  if (g.pack != nullptr) return std::ranges::find(a.packs, g.pack) != a.packs.end();
  if (!a.listed) return false;
  bool there = true, same = true;  // the packs it needs: by name, and of the same size
  for (const content::DataFile& f : g.files) {
    if (!content::FoundGame::needs(f)) continue;
    std::error_code ec;
    const uint64_t size = fs::file_size(fs::path(a.folder) / f.folder / f.name, ec);
    there = there && !ec;
    same = same && !ec && size == f.size;
  }
  // A full game stands for any other, but for one of two halves the other may still be added.
  return same || (a.edition == cl::Edition::full && (there || g.game->more_stems.empty()));
}

// A pack with something wrong that the game needs: one it plays without is left out instead.
bool in_the_way(const content::DataFile& f) {
  return !f.problem.empty() && content::FoundGame::needs(f);
}

bool damaged(const content::FoundGame& g) { return std::ranges::any_of(g.files, in_the_way); }

// ready, added, damaged, incomplete, or not_played (a game or a demo this build does not play).
const char* status(const content::FoundGame& g, const Added& a) {
  if (damaged(g)) return "damaged";
  if (g.edition == content::Edition::incomplete) return "incomplete";
  if (!cl::plays(*g.game) || !g.sound()) return "not_played";
  return have(g, a) ? "added" : "ready";
}

std::string found_json(const content::FoundGame& g, const Added& a) {
  std::vector<std::string> files;
  files.reserve(g.files.size());
  for (const content::DataFile& f : g.files)
    files.push_back(json_obj({{"pack", json_str(f.folder + "/" + f.name)},
                              {"source", json_str(f.source)},
                              {"inside", json_str(f.inside)},
                              {"size", json_num(static_cast<long long>(f.size))},
                              {"release", json_str(f.known != nullptr ? f.known->release : "")},
                              {"state", json_str(state_word(f.state))},
                              {"problem", json_str(f.problem)},
                              {"bad", strings(f.bad)}}));
  return json_obj({{"game", json_str(g.game->id)},
                   {"only", json_str(word_of(g))},
                   {"name", json_str(title(g))},
                   {"status", json_str(status(g, a))},
                   {"edition", json_str(edition_word(g))},
                   {"release", json_str(g.release)},
                   {"place", json_str(g.place)},
                   {"combined", json_bool(g.combined)},
                   {"bytes", json_num(static_cast<long long>(g.bytes()))},
                   {"packs", json_arr(files)},
                   {"missing", strings(g.missing)},
                   {"notes", strings(g.notes)},
                   {"copies", strings(g.copies)}});
}

std::string found_text(const content::FoundGame& g, const Added& a) {
  const std::string s = status(g, a);
  std::string what = edition_word(g);
  if (g.edition == content::Edition::full) what = "full game";
  if (g.pack != nullptr && g.edition == content::Edition::full) what = "complete";
  std::string out = title(g) + ": " + what;
  if (s == "ready") out += ", can be added";
  if (s == "added") out += ", you have it already";
  if (s == "damaged") out += ", DAMAGED";
  if (s == "not_played") out += ", not played by this version";
  out += "\n  in " + g.place + "\n";
  if (g.combined) out += "  no one of these places has all of it; together they do\n";
  size_t good = 0, reads = 0, unchecked = 0;
  for (const content::DataFile& f : g.files) {
    good += f.state == content::PackState::good ? 1 : 0;
    reads += f.state == content::PackState::reads ? 1 : 0;
    unchecked += f.state == content::PackState::unchecked ? 1 : 0;
    if (f.problem.empty()) continue;
    out += "  " + f.folder + "/" + f.name + ": " + f.problem + "\n";
    for (size_t i = 0; i < f.bad.size() && i < 8; i++) out += "    " + f.bad[i] + "\n";
    if (f.bad.size() > 8) out += "    and " + std::to_string(f.bad.size() - 8) + " more\n";
  }
  const auto packs = [](size_t n) { return std::to_string(n) + (n == 1 ? " pack" : " packs"); };
  if (good > 0) out += "  " + packs(good) + " exactly as released\n";
  if (reads > 0)
    out += "  " + packs(reads) + " of a release not known here; every file in " +
           (reads == 1 ? "it" : "them") + " reads\n";
  if (unchecked > 0) out += "  " + packs(unchecked) + " not checked through (--quick)\n";
  if (!g.release.empty() && g.release.find("re-release") != std::string::npos)
    out += "  from " + g.release + "\n";
  for (const std::string& m : g.missing) out += "  " + m + "\n";
  for (const std::string& n : g.notes) out += "  " + n + "\n";
  for (const std::string& c : g.copies) out += "  the same again in " + c + "\n";
  return out;
}

void list_lines(std::string* text, const std::string& head, const std::vector<std::string>& lines) {
  if (lines.empty()) return;
  *text += head + "\n";
  for (size_t i = 0; i < lines.size() && i < 10; i++) *text += "  " + lines[i] + "\n";
  if (lines.size() > 10) *text += "  and " + std::to_string(lines.size() - 10) + " more\n";
}

// The search the words name; false when it was refused (`*exit`).
bool search(gc::Ctx& ctx, std::vector<std::string> roots, bool quick, const std::vector<Added>& all,
            content::FindReport* out, int* exit) {
  std::error_code ec;
  for (const std::string& r : roots)
    if (!fs::exists(r, ec)) {
      *exit = gc::refuse(ctx, 1, "there is no folder at " + r, "secli games find <folder>");
      return false;
    }
  content::FindOptions o;
  o.quick = quick;
  const cl::DataFolders folders = data_folders(ctx);
  std::vector<std::string> kept = {folders.root};
  for (const auto& [id, dir] : folders.games) kept.push_back(dir);
  for (const Added& a : all) kept.push_back(a.folder);
  // The games already added are passed over, unless the search is pointed into them (to check
  // one).
  for (const std::string& k : kept)
    if (!k.empty() && std::ranges::none_of(roots, [&](const auto& r) { return cl::inside(r, k); }))
      o.skip.push_back(k);
  if (!ctx.json) o.progress = [](const std::string& s) { std::fprintf(stderr, "%s\n", s.c_str()); };
  *out = content::find_games(roots, o);
  return true;
}

// What was looked through and left, for both commands.
std::vector<std::pair<std::string, std::string>> rest_json(const content::FindReport& r) {
  std::vector<std::string> mods;
  mods.reserve(r.mods.size());
  for (const auto& m : r.mods)
    mods.push_back(json_obj({{"game", json_str(m.game->id)}, {"folder", json_str(m.folder)}}));
  return {{"mods", json_arr(mods)},
          {"other_packs", strings(r.other_packs)},
          {"unreadable", strings(r.unreadable)},
          {"not_looked_in", strings(r.not_looked)},
          {"folders", json_num(static_cast<long long>(r.folders))},
          {"stopped_early", json_bool(r.stopped)}};
}

std::string rest_text(const content::FindReport& r) {
  std::string text;
  std::vector<std::string> mods;
  mods.reserve(r.mods.size());
  for (const auto& m : r.mods) mods.push_back(m.folder + " (" + std::string(m.game->what) + ")");
  list_lines(&text, "Mods beside them (not copied by games add):", mods);
  list_lines(&text, "Packs of no game known here:", r.other_packs);
  list_lines(&text, "Folders that could not be opened:", r.unreadable);
  list_lines(&text, "7z archives, not looked in (secli import takes one):", r.not_looked);
  if (r.stopped)
    text += "Stopped after " + std::to_string(r.folders) +
            " folders with more left: search a folder further in.\n";
  return text;
}

int cmd_find(gc::Ctx& ctx) {
  std::vector<std::string> roots = ctx.words;
  if (roots.empty()) roots = content::store_folders();
  if (roots.empty())
    return gc::refuse(ctx, 2, "no store's game folder or other drive is on this computer",
                      "secli games find <folder>");
  const std::vector<Added> all = added_games(ctx);
  content::FindReport r;
  int exit = 0;
  if (!search(ctx, roots, ctx.has("quick"), all, &r, &exit)) return exit;
  std::vector<std::string> rows;
  std::string text;
  size_t ready = 0;
  for (const content::FoundGame& g : r.games) {
    const Added& a = added_of(all, g.game);
    rows.push_back(found_json(g, a));
    text += found_text(g, a);
    ready += std::string_view(status(g, a)) == "ready" ? 1 : 0;
  }
  text += rest_text(r);
  std::vector<std::pair<std::string, std::string>> fields = {{"games", json_arr(rows)}};
  for (auto& f : rest_json(r)) fields.push_back(std::move(f));
  const std::string where = ctx.words.empty() ? "<folder>" : "\"" + ctx.words[0] + "\"";
  return gc::answer(ctx, json_obj(fields), text,
                    std::to_string(r.games.size()) + " found in " + std::to_string(r.folders) +
                        " folders, " + std::to_string(ready) + " can be added",
                    ready > 0 ? "secli games add " + where : "");
}

// ADDING.

// The ids, packs and game names `--only` lists ("q1,quake2,hipnotic,q2/rogue"); false with the
// word nobody knows.
bool wanted(const std::string& list, const content::FoundGame& g) {
  for (size_t at = 0; at <= list.size();) {
    const size_t c = std::min(list.find(',', at), list.size());
    std::string w = list.substr(at, c - at);
    std::ranges::transform(w, w.begin(), [](unsigned char ch) { return char(std::tolower(ch)); });
    at = c + 1;
    if (w == word_of(g) || (g.pack != nullptr && w == g.pack->folder)) return true;
    if (g.pack != nullptr) continue;
    if ((w == "quake" && g.game->id == "q1") || (w == "quake2" && g.game->id == "q2") ||
        (w == "quake3" && g.game->id == "q3") || (w == "wolfenstein" && g.game->id == "rtcw") ||
        (w == "doom2" && g.game->id == "doom"))
      return true;
  }
  return false;
}

// Why `g` cannot be added as it is; "" when it can. `anyway`: packs whose bytes are not the
// release's but which read are taken.
std::string stands_in_way(const content::FoundGame& g, bool anyway) {
  const auto bad = std::ranges::find_if(g.files, in_the_way);
  if (bad == g.files.end() && g.edition == content::Edition::incomplete)
    return g.missing.empty() ? "it is incomplete" : g.missing[0];
  if (bad != g.files.end()) {
    const bool only_altered = std::ranges::all_of(g.files, [](const content::DataFile& f) {
      return !in_the_way(f) || f.state == content::PackState::altered;
    });
    if (!anyway || !only_altered || g.edition == content::Edition::incomplete)
      return bad->folder + "/" + bad->name + ": " + bad->problem +
             (only_altered ? " (--anyway adds it all the same)" : "");
  } else if (!g.sound()) {
    return "this version does not play the demo";
  }
  if (!cl::plays(*g.game)) return "this version does not play it";
  return "";
}

int cmd_add(gc::Ctx& ctx) {
  if (ctx.words.empty())
    return gc::refuse(ctx, 2, "games add needs the folder to look in",
                      "secli games add <folder> [--only=q1,hipnotic] [--yes]");
  const std::vector<Added> all = added_games(ctx);
  content::FindReport r;
  int exit = 0;
  if (!search(ctx, ctx.words, false, all, &r, &exit)) return exit;
  const std::string only = ctx.flag("only");
  const cl::DataFolders folders = data_folders(ctx);

  std::vector<const content::FoundGame*> plan;
  std::vector<std::pair<std::string, std::string>> skipped;  // what, why
  std::vector<std::pair<const content::Profile*, const content::MissionPack*>> seen;
  for (const content::FoundGame& g : r.games) {  // the best copy of each comes first
    const std::pair key{g.game, g.pack};
    if (std::ranges::find(seen, key) != seen.end()) continue;
    seen.push_back(key);
    if (!only.empty() && !wanted(only, g)) continue;
    const Added& a = added_of(all, g.game);
    std::string why = have(g, a) ? "you have it already" : stands_in_way(g, ctx.has("anyway"));
    if (why.empty()) why = folders.out_of_reach(g.game->id);
    if (why.empty() && g.pack != nullptr) {
      const bool with_game =
          std::ranges::any_of(plan, [&](const auto* p) { return p->game == g.game; });
      if (a.folder.empty() && !with_game)
        why = "it plays over " + std::string(g.game->what) + ", which is not added";
      else if (!with_game && !folders.holds(a.folder))
        // The game plays from the player's own install, which nothing is copied into.
        why = std::string(g.game->what) + " plays from your own folder " + a.folder +
              "; copy the pack's folder there as " + std::string(g.pack->folder);
    }
    if (why.empty())
      plan.push_back(&g);
    else
      skipped.emplace_back(title(g), why);
  }

  std::vector<std::string> plan_rows, skipped_rows;
  std::string text;
  uint64_t bytes = 0;
  for (const content::FoundGame* g : plan) {
    const std::string to = folders.of(g->game->id);
    std::vector<std::string> files;
    text += (ctx.has("yes") ? "" : "Would add ") + title(*g) + " (" + edition_word(*g) + ", " +
            size_words(g->bytes()) + ") to " + to + "\n";
    for (const content::DataFile& f : g->files) {
      if (!f.problem.empty() && !content::FoundGame::needs(f)) continue;  // left out
      const std::string from = f.source + (f.inside.empty() ? "" : " (" + f.inside + ")");
      files.push_back(
          json_obj({{"from", json_str(from)}, {"to", json_str(f.folder + "/" + f.name)}}));
      text += "  " + from + " -> " + f.folder + "/" + f.name + "\n";
    }
    for (const std::string& m : g->missing) text += "  " + m + "\n";
    for (const std::string& n : g->notes) text += "  " + n + "\n";
    bytes += g->bytes();
    plan_rows.push_back(json_obj({{"only", json_str(word_of(*g))},
                                  {"name", json_str(title(*g))},
                                  {"edition", json_str(edition_word(*g))},
                                  {"to", json_str(to)},
                                  {"bytes", json_num(static_cast<long long>(g->bytes()))},
                                  {"files", json_arr(files)},
                                  {"missing", strings(g->missing)},
                                  {"notes", strings(g->notes)}}));
  }
  for (const auto& [what, why] : skipped) {
    text.append("Not ").append(what).append(": ").append(why).append("\n");
    skipped_rows.push_back(json_obj({{"name", json_str(what)}, {"why", json_str(why)}}));
  }
  const auto fields = [&](bool done, const std::vector<std::string>& added) {
    return json_obj({{"done", json_bool(done)},
                     {"plan", json_arr(plan_rows)},
                     {"added", strings(added)},
                     {"skipped", json_arr(skipped_rows)},
                     {"bytes", json_num(static_cast<long long>(bytes))}});
  };
  if (plan.empty()) {
    std::string why = "nothing to add in " + ctx.words[0];
    for (const auto& [what, reason] : skipped)
      why.append("; ").append(what).append(": ").append(reason);
    // All of it there already is no failure.
    if (!skipped.empty() && std::ranges::all_of(skipped, [](const auto& s) {
          return s.second == "you have it already";
        }))
      return gc::answer(ctx, fields(true, {}), text, "nothing new to add", "secli games");
    return gc::refuse(ctx, 1, why, "secli games find \"" + ctx.words[0] + "\"");
  }
  if (!ctx.has("yes")) {
    std::string again = "secli games add";
    for (const std::string& w : ctx.words) again += " \"" + w + "\"";
    if (!only.empty()) again += " --only=" + only;
    if (ctx.has("anyway")) again += " --anyway";
    return gc::answer(ctx, fields(false, {}), text,
                      size_words(bytes) + " would be copied; nothing was yet", again + " --yes");
  }
  for (const content::FoundGame* g : plan) {
    fs::path at = folders.of(g->game->id);
    std::error_code ec;
    while (!fs::exists(at, ec) && at.has_relative_path()) at = at.parent_path();
    const fs::space_info room = fs::space(at, ec);
    if (!ec && room.available < bytes + bytes / 20)
      return gc::refuse(ctx, 1,
                        "the disk of " + at.string() + " has " + size_words(room.available) +
                            " free and the games need " + size_words(bytes),
                        "free some room, or add fewer with --only=" + word_of(*plan[0]));
  }
  content::ImportOptions opts;
  cl::place_games(opts, folders);
  if (!ctx.json)
    opts.progress = [](const std::string& s) { std::fprintf(stderr, "%s\n", s.c_str()); };
  std::vector<std::string> added;
  const std::vector<fs::path> series = series_files(ctx);
  for (const content::FoundGame* g : plan) {
    content::ImportReport done;
    std::string why;
    if (!content::import_found(*g, folders.root, &done, &why, opts)) {
      for (const std::string& a : added) why += "; " + a + " was added before it";
      return gc::refuse(ctx, 1, title(*g) + " was not added: " + why,
                        "secli games find \"" + ctx.words[0] + "\"");
    }
    fs::path failed;
    if (g->pack == nullptr && !series.empty() &&
        !cl::set_game_folder(series.front(), g->game->id, done.game_dir, &failed))
      return gc::refuse(
          ctx, 1,
          title(*g) + " is copied to " + done.game_dir + ", but " + failed.string() +
              " could not be written, so SELECT GAME does not list it",
          "secli settings set " + cl::basedir_setting(g->game->id) + " \"" + done.game_dir + "\"");
    added.push_back(title(*g));
  }
  // A game copied in before and never listed is listed with its packs.
  for (const content::FoundGame* g : plan) {
    const Added& a = added_of(all, g->game);
    fs::path failed;
    if (g->pack != nullptr && !a.listed && !a.folder.empty() && !series.empty())
      cl::set_game_folder(series.front(), g->game->id, a.folder, &failed);
  }
  text += "Restart the game if it is open: it lists them under SELECT GAME from its next start.\n";
  return gc::answer(ctx, fields(true, added), text,
                    std::to_string(added.size()) + " added, " + size_words(bytes) + " copied",
                    "secli games");
}

}  // namespace

std::vector<gc::Command> games_commands() {
  return {{"games", "", "the games added: edition, folder, mission packs and mods", "games --json",
           "shooters_edge", cmd_games},
          {"games find", "[folder]...",
           "a folder and everything under it searched for games, mission packs and mods by what "
           "their files hold, each one's data checked: what is missing, damaged or there twice; "
           "only reads (none: the stores' libraries and the other drives)",
           "games find ~/old-disk", "shooters_edge", cmd_find},
          {"games add", "<folder>...",
           "the games a search of the folder finds whole, copied in and listed in SELECT GAME; "
           "says what it would copy until --yes, and leaves the games already added alone",
           "games add ~/old-disk --only=q1,hipnotic --yes", "shooters_edge", cmd_add}};
}

std::vector<gc::CommandFlags> games_command_flags() {
  return {{"games find", {{"quick", "", "sizes and lists of files alone, no pack read through"}}},
          {"games add",
           {{"yes", "", "copy them (without it: only what would be copied)"},
            {"only", "<games>",
             "these alone: q1, q2, q3, rtcw, doom, a pack's folder (hipnotic, "
             "q2/rogue), commas between"},
            {"anyway", "", "a pack that reads but is not the release's bytes is added too"}}}};
}

const char* games_notes() {
  return " To set up a player's games, run `games find <folder> --json` on the folder or drive "
         "they "
         "name: it only reads, looks at any depth, in zips and disc images too, and knows a game "
         "by "
         "what its files hold, so the folders' names do not matter. Each row's `status` is "
         "`ready`, "
         "`added`, `damaged`, `incomplete` or `not_played`; tell the player what `missing` and "
         "each "
         "pack's `problem` name, since only their own disc or store can replace it. `games add "
         "<folder>` then shows what it would copy; show the player that, and add `--yes` once they "
         "agree (`--only=` takes some of them). The player's own files are never changed. The "
         "window must be closed while games are added.";
}

}  // namespace shooters_edge::cli
