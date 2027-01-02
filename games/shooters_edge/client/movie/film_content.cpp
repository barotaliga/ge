// What a film is drawn from, named (film_content.hpp).
//
// ge:summary A film's recordings, level, figures and sounds turned into its game's content paths
// ge:keywords film_needs film content figures shots effects recordings level hub-film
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
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_content.hpp"
#include "shooters_edge/client/demos/video_save.hpp"
#include "shooters_edge/client/hud/page_files.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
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

// The film's figures, each as its game has it, with everything they may hold, fire and show: a few
// small files the script may come to in any line.
void cast_files(const gm::Script& script, const ReadCast& cast, const GameAdapter& game,
                const SearchPath& files, Names& out) {
  for (const gm::ActorLine& who : script.actors) {
    const FilmFigure* f = cast.cast.figure(who.figure);
    if (f == nullptr) continue;
    out.model(f->model);
    out.sound(f->torn);
    // What he may hold, where his game keeps it beside his body ("#w_...").
    const std::string beside = f->model.substr(0, f->model.rfind('/') + 1);
    for (const FilmShot& shot : cast.cast.shots) {
      if (!f->player || !shot.carried.starts_with('#')) continue;
      const std::string file = beside + shot.carried.substr(1);
      if (ge::vfs::find(files.vfs, file) != nullptr) out.model(file);
    }
    if (cast.cast.pieces == nullptr) continue;
    for (uint32_t seed = 0; seed < kTornWays; seed++)
      for (const FilmPiece& piece : cast.cast.pieces(*f, seed)) out.model(piece.model);
  }
  for (const FilmShot& s : cast.cast.shots) {
    out.model(s.carried), out.model(s.missile);
    out.sound(s.sound), out.sound(s.lands_sound);
  }
  for (const FilmEffect& e : cast.cast.effects) out.model(e.missile), out.sound(e.sound);
  // A player's own voice and steps are named by nobody's list.
  if (game.page_files != nullptr)
    for (const std::string_view folder : game.page_files->heard) out.file(folder);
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
  for (const std::string& file : gm::files_of(script))
    if (!film.has(file)) names.model(file);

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
    cast_files(script, cast, game, *from->files, names);
  }
  out.names = names.sorted();
  return true;
}

}  // namespace shooters_edge::client
