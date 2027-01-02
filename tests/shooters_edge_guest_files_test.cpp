// games/shooters_edge/client/movie/guest_files.hpp: a film's pack with two other games' files in
// it read as a computer with the three games has them: each by its own name, the film's own game's
// first, then the first guest's; and the pack of a film of one game left as it came.
//
// ge:summary Test: a film's pack of several games' files laid out as one search path
// ge:keywords test guest-files mix_guests film web page mixed-games
// ge:skill movie testing
#include "shooters_edge/client/movie/guest_files.hpp"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "vfs/write_archive.hpp"
#include "web/viewer_args.hpp"

namespace cl = shooters_edge::client;

namespace {

using Files = std::vector<std::pair<std::string, std::vector<uint8_t>>>;

std::vector<uint8_t> bytes(const std::string& s) { return {s.begin(), s.end()}; }

cl::SearchPath page_of(const Files& files) {
  std::vector<uint8_t> pack;
  std::string error;
  cl::SearchPath out;
  CHECK_MSG(ge::vfs::write_archive(files, &pack, &error), error);
  CHECK_MSG(cl::add_archive(out, "film.pak", std::move(pack), error), error);
  return out;
}

std::string text(const cl::SearchPath& files, const std::string& name) {
  std::vector<uint8_t> store;
  const auto read = cl::find_file(files, name, store);
  return {read.begin(), read.end()};
}

TEST(a_guests_files_are_found_by_their_own_names_under_the_films_game) {
  const cl::SearchPath page = page_of({{"sound/hit.wav", bytes("own")},
                                       {"guests/q1/progs/player.mdl", bytes("ranger")},
                                       {"guests/q1/sound/hit.wav", bytes("q1")},
                                       {"guests/q1/sound/step.wav", bytes("q1")},
                                       {"guests/q2/players/male/tris.md2", bytes("marine")},
                                       {"guests/q2/sound/step.wav", bytes("q2")}});
  cl::SearchPath mixed;
  std::vector<cl::KnownGame> guests;
  std::string error;
  CHECK_MSG(cl::mix_guests(page, "q3", ge::web::guest_prefix, mixed, guests, error), error);
  CHECK(guests.size() == 2 && guests[0].id == "q1" && guests[1].id == "q2");
  CHECK(text(mixed, "progs/player.mdl") == "ranger");
  CHECK(text(mixed, "players/male/tris.md2") == "marine");
  CHECK(text(mixed, "sound/hit.wav") == "own");
  CHECK(text(mixed, "sound/step.wav") == "q1");
  CHECK(mixed.guest_sources == 2);
}

TEST(a_film_of_one_game_is_read_as_it_came) {
  const cl::SearchPath page = page_of({{"sound/hit.wav", bytes("own")}});
  cl::SearchPath mixed;
  std::vector<cl::KnownGame> guests;
  std::string error;
  CHECK_MSG(cl::mix_guests(page, "q3", ge::web::guest_prefix, mixed, guests, error), error);
  CHECK(guests.empty() && mixed.guest_sources == 0);
  CHECK(text(mixed, "sound/hit.wav") == "own");
}

}  // namespace
