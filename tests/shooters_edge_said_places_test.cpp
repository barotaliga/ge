// Places players named where they stood: team lines read off a written multiview recording with
// each speaker's place, built into a place-name file's points, and the names a known file lacks
// matched to its nearest places (games/shooters_edge/client/chat/said_places.hpp).
//
// ge:summary Tests: team lines read with where their speaker stood, place-name files built of them
// ge:keywords said-places build_locs names_in_known fold_place bare_place
// ge:skill shooterbots bots
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/bots/talk.hpp"
#include "shooters_edge/classic/locs.hpp"
#include "shooters_edge/client/chat/said_places.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"

namespace cl = shooters_edge::client;
namespace sh = ge::shooter;

namespace {

std::vector<cl::SaidPlace> read_match() {
  cl::MatchScript m;
  m.frames = 80;
  const auto player = [](const std::string& name, const std::string& team, sh::Vec3f at) {
    cl::MatchPlayer p;
    p.name = name;
    p.team = team;
    p.origins = {at};
    return p;
  };
  m.players = {player("alice", "red", {100, 100, 24}), player("bob", "red", {900, 0, 24}),
               player("carl", "blue", {-500, 0, 24})};
  m.printed = {{10, "(alice): water safe\n"},
               {10, "(alice): water safe\n"},  // the same line to another mate: one line
               {30, "(bob): {&cf00lost} [0-1] water\n"},
               {40, "(bob): took ra\n"},
               {45, "(bob): took pack\n"},         // a pack is anywhere
               {50, "(carl): enemy at bridge\n"},  // where the enemy is, not where carl stands
               {60, "(alice): [water] 0/100 rl:5\n"},
               {70, "(dave): water safe\n"}};  // nobody of that name is in the recording
  cl::Demo d;
  std::string error;
  CHECK_MSG(cl::open_demo(cl::write_multiview_match(m), d, error), error.c_str());
  std::vector<cl::SaidPlace> said;
  CHECK_MSG(cl::said_places(d, said, error), error.c_str());
  return said;
}

}  // namespace

TEST(a_bare_place_is_the_lines_words_less_its_kind_status_and_score) {
  CHECK(shooters_edge::bots::bare_place("water lost [0-1]") == "water");
  CHECK(shooters_edge::bots::bare_place("safe tele rl:19") == "tele");
  CHECK(shooters_edge::bots::bare_place("HELP YArox 0") == "yarox");
  CHECK(shooters_edge::bots::bare_place("safe + rl:5").empty());
  CHECK(cl::fold_place("RA-water") == "rawater");
  CHECK(cl::clean_place("200.mega") == "mega");
  CHECK(cl::clean_place("low.rl/stairs 1v0") == "low rl stairs");
  CHECK(shooters_edge::bots::parse_say("lost [0-1] water").loc == "water");
}

TEST(team_lines_that_say_where_the_speaker_is_give_the_speakers_place) {
  const std::vector<cl::SaidPlace> said = read_match();
  CHECK(said.size() == 4);
  if (said.size() != 4) return;
  CHECK(said[0].speaker == "alice" && said[0].name == "water" && said[0].map == "halls");
  CHECK(said[0].at.x == 100 && said[0].at.y == 100);
  CHECK(said[1].speaker == "bob" && cl::fold_place(said[1].name) == "water");
  CHECK(said[1].at.x == 900);
  CHECK(said[2].speaker == "bob" && said[2].name == "ra");
  CHECK(said[3].speaker == "alice" && said[3].name == "water");
}

TEST(points_of_one_name_near_together_are_one_place_and_a_known_one_stays) {
  std::vector<cl::SaidPlace> said = read_match();
  said.push_back({"halls", "bob", "Water", {140, 100, 24}, 9, ""});
  said.push_back({"other", "bob", "water", {140, 100, 24}, 9, ""});  // another map
  sh::Locs known;
  const std::vector<cl::BuiltPlace> built = cl::build_locs(said, "halls", known);
  // alice's two lines and bob's third at (140, 100) are one place; bob's at 900 is one line.
  CHECK(built.size() == 1);
  if (built.size() != 1) return;
  CHECK(built[0].loc.name == "water" && built[0].lines == 3 && built[0].speakers == 2);
  CHECK(built[0].loc.at.x > 105 && built[0].loc.at.x < 120);
  ge::classic::parse_locs("880 800 192 water\n", known);  // (110, 100, 24): already named
  CHECK(cl::build_locs(said, "halls", known).empty());
}

TEST(a_name_the_known_file_lacks_is_matched_to_its_nearest_places) {
  const std::vector<cl::SaidPlace> said = read_match();
  sh::Locs known;
  ge::classic::parse_locs("800 800 192 lower bridge\n7200 0 192 red armour\n", known);
  const std::vector<cl::NameInKnown> names = cl::names_in_known(said, "halls", known);
  CHECK(names.size() == 2);
  if (names.size() != 2) return;
  CHECK(names[0].name == "water" && names[0].lines == 3);
  CHECK(names[0].known.size() == 2 && names[0].known[0].first == "lower bridge" &&
        names[0].known[0].second == 2);
  CHECK(names[1].name == "ra" && names[1].known[0].first == "red armour");
}
