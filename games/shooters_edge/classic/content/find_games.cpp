// The games put together from the packs a search brought back (find_games.hpp): each folder's packs
// sorted into games, checked, the same data named once, and a game spread over places noticed.
//
// ge:summary The game finder: packs sorted into games, checked in parallel, copies and mods told
// ge:keywords find_games sort-packs copies combined mods duplicate-data parallel-check
// ge:skill classic
// ge:test tests/classic_content_find_games_test.cpp
#include "shooters_edge/classic/content/find_games.hpp"

#include <algorithm>
#include <map>
#include <set>

#include "core/parallel.hpp"
#include "shooters_edge/classic/content/find_games_internal.hpp"
#include "shooters_edge/classic/content/import_internal.hpp"
#include "shooters_edge/classic/content/named_archive.hpp"

namespace ge::classic::content {

using namespace detail::content_import;
using namespace detail::find;

namespace detail::find {

std::string dir_source(const std::string& dir) { return dir.substr(0, dir.find('\n')); }
std::string dir_inside(const std::string& dir) {
  const size_t nl = dir.find('\n');
  return nl == std::string::npos ? "" : dir.substr(nl + 1);
}
std::string folder_words(const std::string& dir) {
  const std::string in = dir_inside(dir);
  return dir_source(dir) + (in.empty() ? "" : " (" + in + ")");
}

}  // namespace detail::find

namespace {

// Every loose file's `work` on the pool, then those in archives one after the other (an archive is
// held in memory whole).
template <class T, class Work>
void each(std::vector<T*>& items, const Work& work) {
  const auto mid = std::stable_partition(items.begin(), items.end(), [](const T* t) {
    if constexpr (requires { t->file; })
      return t->file.inside.empty();
    else
      return t->inside.empty();
  });
  const size_t loose = static_cast<size_t>(mid - items.begin());
  core::parallel_bands(loose, loose, [&](size_t lo, size_t hi) {
    Sources own;
    for (size_t i = lo; i < hi; i++) work(items[i], &own);
  });
  Sources shared;
  for (size_t i = loose; i < items.size(); i++) work(items[i], &shared);
}

const MissionPack* pack_in(const Profile& p, std::string_view folder) {
  return folder == p.base_dir ? nullptr : find_pack(p, folder);
}

int rank(PackState s) { return static_cast<int>(s); }

// A pack's place in `g`, unless a better one holds it.
void place_file(FoundGame* g, DataFile f) {
  for (DataFile& o : g->files) {
    if (o.name != f.name) continue;
    if (o.problem.empty() != f.problem.empty() ? f.problem.empty() : rank(f.state) < rank(o.state))
      o = std::move(f);
    return;
  }
  g->files.push_back(std::move(f));
}

// The name a pack goes by in its game: the release's, else its own when the game has such a pack,
// else the name of the part it is.
std::string name_in(const RawPack& r, const Profile& p) {
  if (r.file.known != nullptr) return std::string(r.file.known->name);
  if (game_pack(p, r.name)) return r.name;
  return r.file.parts.empty() ? r.name : std::string(r.file.parts[0]->name);
}

// Where an unreadable pack, or one of no part, belongs by its name and its folder's.
std::pair<const Profile*, std::string> by_folder(const RawPack& r, const std::string& dir) {
  const std::string in = dir_inside(dir);
  const std::string folder = lower(last_part(in.empty() ? dir_source(dir) : in));
  std::pair<const Profile*, std::string> found{nullptr, ""};
  for (const Profile& p : kProfiles) {
    if (!game_pack(p, r.name)) continue;
    if (folder == p.base_dir) return {&p, folder};
    if (find_pack(p, folder) == nullptr) continue;
    if (found.first != nullptr) return {nullptr, ""};  // two games name a pack's folder alike
    found = {&p, folder};
  }
  return found;
}

// The games in one folder's packs; what belongs to none is left in `*rest`.
std::vector<FoundGame> sort_folder(const std::string& dir, std::vector<RawPack*>& packs,
                                   std::vector<RawPack*>* rest) {
  std::vector<FoundGame> out;
  const auto game_of = [&](const Profile* p, const std::string& folder) -> FoundGame& {
    const MissionPack* m = pack_in(*p, folder);
    for (FoundGame& g : out)
      if (g.game == p && g.pack == m) return g;
    FoundGame g;
    g.game = p;
    g.pack = m;
    g.source = dir_source(dir);
    g.inside = dir_inside(dir);
    g.place = folder_words(dir);
    out.push_back(std::move(g));
    return out.back();
  };
  const auto take = [&](RawPack* r, const Profile* p, const std::string& folder) {
    r->file.game = p;
    r->file.folder = folder;
    r->file.name = name_in(*r, *p);
    if (r->file.archive == nullptr) r->file.archive = archive_of(*p, r->file.name);
    place_file(&game_of(p, folder), r->file);
  };
  std::vector<RawPack*> left;
  for (RawPack* r : packs) {
    if (r->file.known != nullptr) {
      // The demo's own folder holds the base game's pack.
      const Profile* p = find_profile(r->file.known->game);
      const bool pack = find_pack(*p, r->file.known->folder) != nullptr;
      take(r, p, std::string(pack ? r->file.known->folder : p->base_dir));
    } else if (!r->file.parts.empty()) {
      const DataPart* part = r->file.parts[0];
      const Profile* p = find_profile(part->game);
      const bool pack = find_pack(*p, part->folder) != nullptr;
      take(r, p, std::string(pack ? part->folder : p->base_dir));
    } else if (const Profile* p = archive_game(r->name); p != nullptr) {
      take(r, p, std::string(p->base_dir));
    } else {
      left.push_back(r);
    }
  }
  for (RawPack* r : left) {
    auto [p, folder] = by_folder(*r, dir);
    // Beside the packs of one game: a numbered pack of its kind whose place is free is its too.
    if (p == nullptr && out.size() == 1 && game_pack(*out[0].game, r->name) &&
        std::ranges::none_of(out[0].files, [&](const DataFile& f) { return f.name == r->name; })) {
      p = out[0].game;
      folder = out[0].pack != nullptr ? out[0].pack->folder : p->base_dir;
    }
    if (p == nullptr) {
      rest->push_back(r);
      continue;
    }
    // A pack that should hold a part of the game and cannot be read: that part's.
    if (!r->reads)
      if (const DataPart* part = part_named(p->id, folder, r->name)) r->file.parts = {part};
    take(r, p, folder);
  }
  for (FoundGame& g : out) std::ranges::sort(g.files, {}, &DataFile::name);
  return out;
}

std::string signature(const FoundGame& g) {
  std::string s;
  for (const DataFile& f : g.files)
    s += f.name + " " + std::to_string(f.size) + (f.problem.empty() ? "" : " bad") + "\n";
  return s;
}

bool same_game(const FoundGame& a, const FoundGame& b) {
  return a.game == b.game && a.pack == b.pack;
}

// Better first: a whole one, then one that lacks less, then the released bytes.
std::tuple<bool, int, int, size_t> order(const FoundGame& g) {
  const bool released = std::ranges::all_of(
      g.files, [](const DataFile& f) { return f.state == PackState::good || f.parts.empty(); });
  return {!g.sound(), static_cast<int>(g.edition), released ? 0 : 1, g.missing.size()};
}

// Where no place holds all of a game, its good packs from every place together, when that is more
// than any of them.
void combine(std::vector<FoundGame>* games) {
  std::vector<FoundGame> more;
  std::vector<std::pair<const Profile*, const MissionPack*>> done;
  for (const FoundGame& g : *games) {
    const std::pair<const Profile*, const MissionPack*> key{g.game, g.pack};
    if (std::ranges::find(done, key) != done.end()) continue;
    done.push_back(key);
    FoundGame all = g;
    for (FoundGame& o : *games)
      if (same_game(o, g) && &o != &g)
        for (const DataFile& f : o.files)
          if (!f.parts.empty() && f.problem.empty() && f.known != nullptr) place_file(&all, f);
    std::ranges::sort(all.files, {}, &DataFile::name);
    weigh(&all, "");
    const bool gains = std::ranges::all_of(
        *games, [&](const FoundGame& o) { return !same_game(o, g) || order(all) < order(o); });
    if (!all.sound() || all.edition == Edition::incomplete || !gains ||
        (all.edition == g.edition && g.sound()))
      continue;
    all.combined = true;
    all.copies.clear();
    std::set<std::string> places;
    for (const DataFile& f : all.files)
      places.insert(f.source + (f.inside.empty() ? "" : " (" + f.inside + ")"));
    all.place.clear();
    for (const std::string& p : places) all.place += (all.place.empty() ? "" : " + ") + p;
    more.push_back(std::move(all));
  }
  games->insert(games->end(), more.begin(), more.end());
}

}  // namespace

bool FoundGame::needs(const DataFile& f) {
  return std::ranges::any_of(f.parts, [](const DataPart* p) { return p->use != PartUse::update; });
}

bool FoundGame::sound() const {
  return edition != Edition::incomplete &&
         !(edition == Edition::demo && !files.empty() && game->id == "q3") &&
         std::ranges::all_of(files,
                             [](const DataFile& f) { return f.problem.empty() || !needs(f); });
}

uint64_t FoundGame::bytes() const {
  uint64_t n = 0;
  for (const DataFile& f : files)
    if (f.problem.empty() || needs(f)) n += f.size;
  return n;
}

FindReport find_games(const std::vector<std::string>& roots, const FindOptions& opts) {
  FindReport report;
  Walked w = walk(roots, opts, &report);
  const auto say = [&](const std::string& s) {
    if (opts.progress) opts.progress(s);
  };
  say("reading " + std::to_string(w.packs.size()) + (w.packs.size() == 1 ? " pack" : " packs"));
  std::vector<RawPack*> all;
  all.reserve(w.packs.size());
  for (RawPack& r : w.packs) all.push_back(&r);
  each(all, [&](RawPack* r, Sources* s) { identify(r, s, opts.quick); });

  std::vector<std::string> dirs;  // in the order they were found
  std::map<std::string, std::vector<RawPack*>> by_dir;
  for (RawPack& r : w.packs) {
    if (!by_dir.contains(r.dir)) dirs.push_back(r.dir);
    by_dir[r.dir].push_back(&r);
  }
  std::vector<RawPack*> rest;
  std::vector<std::pair<std::string, const Profile*>> homes;  // folders holding a game itself
  for (const std::string& d : dirs)
    for (FoundGame& g : sort_folder(d, by_dir[d], &rest)) {
      if (g.pack == nullptr) homes.emplace_back(d, g.game);
      report.games.push_back(std::move(g));
    }

  std::vector<DataFile*> check;
  for (FoundGame& g : report.games)
    for (DataFile& f : g.files)
      if (f.problem.empty() && !opts.quick)
        check.push_back(&f);
      else if (!f.problem.empty())
        f.state = PackState::damaged;
  if (!check.empty())
    say("checking " + std::to_string(check.size()) + (check.size() == 1 ? " pack" : " packs"));
  each(check, [](DataFile* f, Sources* s) { check_pack(f, s); });

  for (FoundGame& g : report.games) {
    // The re-release keeps its words beside its base folders.
    std::string told;
    if (g.inside.empty())
      for (const std::string& at : {g.source, parent_of(g.source)})
        if (const auto r = w.releases.find(at); r != w.releases.end()) told = r->second;
    const bool repacked = std::ranges::any_of(
        g.files, [](const DataFile& f) { return f.known == nullptr && !f.parts.empty(); });
    weigh(&g, repacked ? told : "");
  }
  combine(&report.games);
  // A game after the other as the content rows have them, a game before its packs, the best first.
  std::ranges::stable_sort(report.games, [](const FoundGame& a, const FoundGame& b) {
    const auto key = [](const FoundGame& g) {
      const auto m = g.pack == nullptr ? 0 : 1 + (g.pack - g.game->packs.data());
      return std::tuple(g.game - &kProfiles[0], m, order(g));
    };
    return key(a) < key(b);
  });
  std::vector<FoundGame> rows;
  for (FoundGame& g : report.games) {
    const auto first = std::ranges::find_if(rows, [&](const FoundGame& o) {
      return same_game(o, g) && !o.combined && !g.combined && signature(o) == signature(g);
    });
    if (first == rows.end())
      rows.push_back(std::move(g));
    else
      first->copies.push_back(g.place);
  }
  report.games = std::move(rows);

  // What lies beside a game's base folder, or under the folder of its packs, is a mod of it.
  const auto folder_of = [](const std::string& d) {
    return dir_inside(d).empty() ? dir_source(d) : dir_inside(d);
  };
  const auto game_near = [&](const std::string& dir) -> const Profile* {
    const auto up = [](const std::string& d) {
      return dir_inside(d).empty() ? parent_of(d) : dir_source(d) + "\n" + parent_of(dir_inside(d));
    };
    for (const auto& [home, game] : homes)
      if (dir.starts_with(home + "/") || (up(dir) == up(home) && dir != home &&
                                          lower(last_part(folder_of(home))) == game->base_dir))
        return game;
    return nullptr;
  };
  const auto known_dir = [&](const std::string& dir) {
    const std::string place = folder_words(dir);
    return std::ranges::any_of(report.mods, [&](const auto& m) { return m.folder == place; }) ||
           std::ranges::any_of(report.games, [&](const FoundGame& g) {
             return g.place == place || std::ranges::find(g.copies, place) != g.copies.end();
           });
  };
  const auto add_mod = [&](const std::string& dir) {
    const Profile* p = game_near(dir);
    const std::string folder = lower(last_part(folder_of(dir)));
    if (p == nullptr || folder == p->multiplayer_dir) return p != nullptr;
    if (!known_dir(dir)) report.mods.push_back({folder_words(dir), p});
    return true;
  };
  for (const RawPack* r : rest)
    if (!add_mod(r->dir))
      report.other_packs.push_back(r->file.source +
                                   (r->file.inside.empty() ? "" : " (" + r->file.inside + ")"));
  for (const std::string& d : w.programs) add_mod(d);
  return report;
}

}  // namespace ge::classic::content
