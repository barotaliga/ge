// What a film is drawn from, named (film_content.hpp).
//
// ge:summary A film's recordings, level, figures and sounds turned into its game's content paths
// ge:keywords film_needs film content guests figures shots effects recordings level hub-film
// ge:skill movie net shooter
// ge:test tests/shooters_edge_film_content_test.cpp
#include "shooters_edge/client/movie/film_content.hpp"

#include <algorithm>
#include <atomic>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <system_error>

#include "movie/script.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_content.hpp"
#include "shooters_edge/client/demos/video_save.hpp"
#include "shooters_edge/client/hud/page_files.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/movie/film_guests.hpp"
#include "shooters_edge/client/movie/movie_set.hpp"

namespace shooters_edge::client {
namespace {

namespace gm = ge::movie;
namespace fs = std::filesystem;

constexpr uint32_t kTornWays = 16;  // the draws of a figure's pieces looked through for models

// The module of a game by its own id or by one of the standard's names for it.
const ClientModule* module_named(std::string_view word) {
  if (const ClientModule* m = client_module(word); m != nullptr) return m;
  return module_of_recordings(word);
}

bool has_map(const SearchPath& files, const std::string& map) {
  return ge::vfs::find(files.vfs, "maps/" + map + ".bsp") != nullptr;
}

class Names {
 public:
  explicit Names(const GameAdapter& game) : game_(game) {}
  void file(std::string_view name) {
    if (!name.empty() && name[0] != '*' && name[0] != '#') add(std::string(name));
  }
  void model(std::string_view name) {
    if (!name.empty() && name[0] != '*' && name[0] != '#') add(page_model(game_.page_files, name));
  }
  void sound(const char* name) {  // under the sounds' folder
    if (name != nullptr && *name != 0) add("sound/" + std::string(name));
  }
  void all(const std::vector<std::string>& names) {
    for (const std::string& n : names) add(n);
  }
  std::vector<std::string> sorted() const { return {names_.begin(), names_.end()}; }

 private:
  void add(std::string name) {
    for (char& c : name)
      if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    names_.insert(std::move(name));
  }
  const GameAdapter& game_;
  std::set<std::string> names_;
};

// The film's figures of the game `home` ("": its own), each as that game has it, with everything
// they may hold, fire and show: a few small files the script may come to in any line.
void cast_files(const gm::Script& script, const FilmCast& cast, std::string_view home,
                const GameAdapter& game, const SearchPath& files, Names& out) {
  for (const gm::ActorLine& who : script.actors) {
    const FilmFigure* f = cast.figure(who.figure);
    if (f == nullptr || f->home != home) continue;
    out.model(f->model);
    out.sound(f->torn);
    // What he may hold, where his game keeps it beside his body ("#w_..."), or what that is made
    // from in a pack that has none ("g_...").
    const std::string beside = f->model.substr(0, f->model.rfind('/') + 1);
    // Another of his game's bodies, worn as a skin ("female/athena").
    if (const size_t cut = who.skin.find('/'); f->player && cut != std::string::npos)
      out.model(beside.substr(0, beside.rfind('/', beside.size() - 2) + 1) +
                who.skin.substr(0, cut) + f->model.substr(beside.size() - 1));
    for (const FilmShot& shot : cast.shots) {
      if (!f->player || shot.home != home || !shot.carried.starts_with('#')) continue;
      const std::string file = beside + shot.carried.substr(1);
      if (ge::vfs::find(files.vfs, file) != nullptr)
        out.model(file);
      else if (shot.carried.starts_with("#w_"))
        out.model(beside + "g_" + shot.carried.substr(3));
    }
    for (uint32_t seed = 0; seed < kTornWays; seed++)
      for (const FilmPiece& piece : cast.blown(*f, seed)) out.model(piece.model);
  }
  for (const FilmShot& s : cast.shots) {
    if (s.home != home) continue;
    out.model(s.carried), out.model(s.missile);
    out.sound(s.sound), out.sound(s.lands_sound);
  }
  for (const FilmEffect& e : cast.effects)
    if (e.home == home) out.model(e.missile), out.sound(e.sound);
  // A player's own voice and steps are named by nobody's list.
  if (home.empty() && game.page_files != nullptr)
    for (const std::string_view folder : game.page_files->heard) out.file(folder);
}

// What a film calls by name of a game's cast.
struct Called {
  std::vector<std::string> figures, shots, effects;

  explicit Called(const gm::Script& script) {
    for (const gm::ActorLine& who : script.actors) {
      if (!who.figure.empty()) figures.push_back(who.figure);
      if (!who.holds.empty()) shots.push_back(who.holds);
    }
    for (const gm::SceneLines& s : script.scenes) add(s.directions);
  }
  // The homes of what `cast` has of it. False when it lacks something.
  bool homes(const FilmCast& cast, std::set<std::string>& out) const {
    bool all = true;
    const auto take = [&](const auto* one) {
      if (one == nullptr)
        all = false;
      else if (!one->home.empty())
        out.insert(one->home);
    };
    for (const std::string& n : figures) take(cast.figure(n));
    for (const std::string& n : effects) take(cast.effect(n));
    for (const std::string& n : shots)
      if (n != "nothing") take(cast.shot(n, ""));
    return all;
  }

 private:
  void add(const std::vector<gm::Direction>& lines) {
    for (const gm::Direction& d : lines) {
      if (d.verb == gm::Verb::effect) effects.push_back(d.text);
      if (d.verb == gm::Verb::hold && !d.text.empty()) shots.push_back(d.text);
      add(d.inside);
    }
  }
};

// The other games' part of the film: of each game a name leads to, its files. `cast`: the film's
// own game's. `files`: what the film names and its own game has not.
void guest_files(const gm::Script& script, const ClientModule& own, ReadCast& cast,
                 const std::vector<std::string>& files,
                 const std::function<const FilmSource*(std::string_view game)>& source,
                 std::vector<FilmNeeds::Guest>& out) {
  const Called called(script);
  std::set<std::string> homes;
  if (called.homes(cast.cast, homes) && files.empty()) return;
  struct Game {
    const ClientModule* module;
    const SearchPath* files;
  };
  std::vector<Game> games;  // in the order a film's reel has them (movie_reel.cpp)
  for (const ge::classic::content::Profile& p : ge::classic::content::kProfiles) {
    const ClientModule* const m = client_module(p.id);
    if (m == nullptr || std::string_view(m->id) == own.id || !lends_cast(m)) continue;
    const FilmSource* const from = source(p.id);
    if (from == nullptr || from->files == nullptr) continue;
    add_guest_cast(*m, *from->files, cast);
    games.push_back({m, from->files});
  }
  called.homes(cast.cast, homes);
  std::set<std::string> found;
  for (const Game& g : games) {
    const GameAdapter& game = g.module->adapter();
    Names names(game);
    bool used = homes.contains(std::string(g.module->id));
    for (const std::string& file : files)
      if (!found.contains(file) && ge::vfs::find(g.files->vfs, file) != nullptr)
        names.model(file), found.insert(file), used = true;
    if (!used) continue;
    std::vector<std::string> some;
    game_basics(game, some);
    names.all(some);
    cast_files(script, cast.cast, g.module->id, game, *g.files, names);
    out.push_back({std::string(g.module->id), names.sorted()});
  }
}

// `map` set up empty and its recording read back.
bool set_up(const ClientModule& game, const FilmSource& from, const std::string& map,
            decltype(&record_set) set, std::vector<uint8_t>& bytes, std::string& error) {
  static std::atomic<int> made{0};
  std::error_code ec;
  const fs::path file =
      fs::temp_directory_path(ec) /
      ("se-film-set-" + std::to_string(this_process()) + "-" + std::to_string(made++) + ".ged");
  const bool ok = set(game.id, from.basedir, "", map, file.string(), error);
  if (ok) {
    std::ifstream f(file, std::ios::binary);
    bytes.assign(std::istreambuf_iterator<char>(f), {});
  }
  fs::remove(file, ec);
  return ok && !bytes.empty();
}

}  // namespace

bool film_needs(const gm::FilmFiles& film,
                const std::function<const FilmSource*(std::string_view game)>& source,
                FilmNeeds& out, std::string& error, decltype(&record_set) set) {
  out = {};
  gm::Script script;
  std::vector<gm::Problem> problems;
  if (!gm::read_script(film.text(), script, problems)) {
    error = "The film cannot play yet:\n" + gm::problem_text(problems);
    return false;
  }
  // The recordings it brings; one it only names is among the game's own.
  std::vector<std::pair<std::string, std::vector<uint8_t>>> demos;
  for (const gm::DemoLine& d : script.demos) {
    demos.emplace_back(d.file, std::vector<uint8_t>());
    film.read(d.file, demos.back().second);
  }

  const ClientModule* module = nullptr;
  if (!script.game.empty()) {
    module = module_named(script.game);
    if (module == nullptr) {
      error = "This hub does not play the film's game, " + script.game + ".";
      return false;
    }
  }
  for (const auto& [name, bytes] : demos) {
    if (module != nullptr) break;
    Demo d;
    std::string why;
    if (!bytes.empty() && open_demo(bytes, d, why)) module = d.state.module;
  }
  if (module == nullptr && !script.map.empty())
    for (const ClientModule* m : client_modules()) {
      const FilmSource* const s = source(m->id);
      if (s != nullptr && s->files != nullptr && has_map(*s->files, script.map)) {
        module = m;
        break;
      }
    }
  if (module == nullptr || module->adapter == nullptr) {
    error = "The film does not say which game it is made in.";
    return false;
  }
  out.game = module->id;
  const FilmSource* const from = source(module->id);
  if (from == nullptr || from->files == nullptr) {
    error = "This hub does not have the files of the film's game.";
    return false;
  }
  const GameAdapter& game = module->adapter();

  Names names(game);
  std::vector<std::string> some;
  game_basics(game, some);
  names.all(some);
  std::string first_map;  // of its recordings
  for (auto& [name, bytes] : demos) {
    if (bytes.empty()) {
      std::vector<uint8_t> store;
      const auto own = find_file(*from->files, name, store);
      bytes.assign(own.begin(), own.end());
      names.file(name);
    }
    std::string why;
    if (bytes.empty() || !demo_files(bytes, some, why)) {
      error = "The film's recording " + name + " cannot be read" + (why.empty() ? "." : ": " + why);
      return false;
    }
    names.all(some);
    Demo d;
    if (first_map.empty() && open_demo(bytes, d, why))
      while (d.state.map.empty() && next_frame(d, why) == DemoRead::frame) {
      }
    if (first_map.empty()) first_map = d.state.map;
  }
  std::vector<std::string> elsewhere;  // named and not its game's: another's, or nobody's
  for (const std::string& file : gm::files_of(script)) {
    if (film.has(file)) continue;
    names.model(file);
    if (ge::vfs::find(from->files->vfs, file) == nullptr) elsewhere.push_back(file);
  }

  // Scenes of the film's own, on its map; and pages somebody stands on, in the game as it is on
  // any map (MovieReel::page takes the same one).
  const bool own = std::any_of(script.scenes.begin(), script.scenes.end(),
                               [](const gm::SceneLines& s) { return s.demo.empty() && !s.page; });
  const bool pages = !script.actors.empty() &&
                     std::any_of(script.scenes.begin(), script.scenes.end(),
                                 [](const gm::SceneLines& s) { return s.page.has_value(); });
  if (own || pages) {
    std::string map = script.map.empty() ? first_map : script.map;
    if (map.empty())
      if (const std::vector<std::string> all = game.list_maps(game, *from->files); !all.empty())
        map = all.front();
    if (!has_map(*from->files, map)) {
      names.file("maps/" + map + ".bsp");  // asked for all the same: the hub may fetch it
    } else {
      std::vector<uint8_t> bytes;
      if (!set_up(*module, *from, map, set, bytes, error) || !demo_files(bytes, some, error))
        return false;
      names.all(some);
      out.made.emplace_back(set_file(map), std::move(bytes));
    }
    ReadCast cast;
    read_cast(module, game, *from->files, cast);
    cast_files(script, cast.cast, "", game, *from->files, names);
    guest_files(script, *module, cast, elsewhere, source, out.guests);
  }
  out.names = names.sorted();
  return true;
}

}  // namespace shooters_edge::client
