// games/shooters_edge/client/movie/film_content.hpp: the game a film is made in told from its
// `game` line by either of its names, and refused when nothing tells it or its files are not here;
// the sounds it names; a page nobody stands on sets no level up; a map that is not here is asked
// for by name; another game's figure is asked of that game, and no game is asked for one nobody
// names.
//
// ge:summary Test: the files a .ges film needs of its game, and the level made for it
// ge:keywords test film_needs film content hub-film gesz set_file game-of-film record_set
// ge:skill movie testing
#include "shooters_edge/client/movie/film_content.hpp"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "check.hpp"
#include "morph/write.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "vfs/pak.hpp"

namespace cl = shooters_edge::client;
namespace fs = std::filesystem;

namespace {

int sets = 0;
std::string set_game, set_map;

// The game's server stood in for: no packs here.
bool no_set(const std::string& game, const std::string&, const std::string&, const std::string& map,
            const std::string&, std::string& error) {
  sets++;
  set_game = game, set_map = map;
  error = "no server";
  return false;
}

fs::path folder() {
  const fs::path f = fs::temp_directory_path() / "ge-film-content-test";
  fs::create_directories(f / "id1" / "maps");
  return f;
}

bool film_of(const std::string& text, ge::movie::FilmFiles& film) {
  const fs::path file = folder() / "film.ges";
  std::ofstream(file, std::ios::binary) << text;
  std::string error;
  return film.open(file, error);
}

struct Asked {
  cl::SearchPath files;
  cl::FilmSource source;
  bool here = true;
  cl::FilmNeeds needs;
  std::string error;

  bool ask(const std::string& text) {
    source.files = &files;
    ge::movie::FilmFiles film;
    CHECK_MSG(film_of(text, film), text);
    sets = 0;
    return cl::film_needs(
        film, [&](std::string_view) { return here ? &source : nullptr; }, needs, error, no_set);
  }
  bool has(std::string_view name) const {
    return std::find(needs.names.begin(), needs.names.end(), name) != needs.names.end();
  }
};

const char* const kPage =
    "page \"Hello\"\n  title \"Hello\" at 0.5 0.5 for 3\n  sound sound/misc/Talk.wav\n";

TEST(a_films_game_is_told_from_its_words_or_its_map) {
  const cl::ClientModule* const first = cl::client_modules().front();
  Asked a;
  CHECK_MSG(a.ask("game " + std::string(first->id) + "\n" + kPage), a.error);
  CHECK(a.needs.game == first->id);
  CHECK_MSG(a.ask("game " + std::string(first->metadata_games.front()) + "\n" + kPage), a.error);
  CHECK(a.needs.game == first->id);
  CHECK(a.has("sound/misc/talk.wav"));
  CHECK(sets == 0 && a.needs.made.empty());  // a page nobody stands on needs no level

  CHECK(!a.ask("game checkers\n" + std::string(kPage)));
  CHECK_MSG(a.error.find("checkers") != std::string::npos, a.error);
  CHECK(!a.ask(kPage));
  CHECK_MSG(a.error.find("which game") != std::string::npos, a.error);
  a.here = false;
  CHECK(!a.ask("game " + std::string(first->id) + "\n" + kPage));
  CHECK_MSG(a.error.find("does not have the files") != std::string::npos, a.error);
}

TEST(a_films_own_scene_sends_its_level_made_and_what_it_draws_from) {
  const std::string text =
      "game " + std::string(cl::client_modules().front()->id) +
      "\nmap Halls\ncamera c at 0 0 60 facing 0\nscene \"s\"\n  cut to c\n  wait 2\n";
  Asked a;
  // A map that is not here is named all the same: the hub may fetch it, and asks again then.
  CHECK_MSG(a.ask(text), a.error);
  CHECK(a.has("maps/halls.bsp") && a.needs.made.empty() && sets == 0);
}

TEST(another_games_figure_is_that_games_files) {
  const cl::ClientModule* const lender = cl::client_module("q1");
  const cl::ClientModule* own = nullptr;
  for (const cl::ClientModule* m : cl::client_modules())
    if (m != lender) own = m;
  if (lender == nullptr || own == nullptr) return;  // built with one game
  std::string error;
  cl::SearchPath theirs, none;
  std::vector<uint8_t> pack;
  CHECK_MSG(
      ge::vfs::write_pak({{"progs/ogre.mdl", ge::morph::write_model(ge::morph::sample_model())}},
                         &pack, &error),
      error);
  CHECK_MSG(cl::add_archive(theirs, "pak0.pak", std::move(pack), error), error);
  const cl::FilmSource with{.files = &theirs}, without{.files = &none};
  int asked = 0;
  const auto source = [&](std::string_view id) {
    asked += id != own->id;
    return id == "q1" ? &with : &without;
  };
  const auto needs_of = [&](const std::string& actor, cl::FilmNeeds& needs) {
    ge::movie::FilmFiles film;
    CHECK(film_of("game " + std::string(own->id) + "\n" + actor +
                      "page \"Hello\"\n  title \"Hello\" at 0.5 0.5 for 3\n",
                  film));
    CHECK_MSG(cl::film_needs(film, source, needs, error, no_set), error);
  };
  cl::FilmNeeds needs;
  needs_of("", needs);
  CHECK(needs.guests.empty() && asked == 0);
  for (const char* const name : {"quake:ogre", "ogre"}) {
    needs_of(std::string("actor big figure ") + name + "\n", needs);
    CHECK(needs.game == own->id && needs.guests.size() == 1 && needs.guests[0].game == "q1");
    const std::vector<std::string>& files = needs.guests[0].names;
    CHECK(std::ranges::find(files, "progs/ogre.mdl") != files.end());
    CHECK(std::ranges::find(needs.names, "progs/ogre.mdl") == needs.names.end());
  }
}

}  // namespace
