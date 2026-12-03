// Quake III Arena in the window: its game row, its adapter and what the window does with a map of
// its family.
//
// ge:summary Tests of Quake III Arena's game row and adapter: played, its recordings, no shared art
// ge:keywords test q3 q3_adapter game-row plays demo-extensions open-demo
// ge:skill testing shooter
// ge:test tests/shooters_edge_q3_adapter_test.cpp
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/demo.hpp"
#include "shooters_edge/client/game_adapter.hpp"
#include "shooters_edge/client/game_folder.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "shooters_edge/q3/client/q3_adapter.hpp"

namespace cl = shooters_edge::client;
namespace pf = shooters_edge::profiles;

namespace {

TEST(the_game_has_a_row_and_the_window_plays_it) {
  const pf::GameProfile* row = pf::find_game("q3");
  CHECK(row != nullptr);
  if (row == nullptr) return;
  const ge::classic::content::Profile* content = ge::classic::content::find_profile("q3");
  CHECK(content != nullptr);
  if (content != nullptr) {
    CHECK(cl::plays(*content));
    CHECK(!cl::remixes(*content));  // its matches are its own server's: nothing to remix yet
  }
  CHECK(cl::remixes(ge::classic::content::q1_profile()));
  // Its rules are the module's own, its matches its own server's: no program, no first map.
  CHECK(row->multiplayer_programs.empty());
  CHECK(row->fallback_map.empty());
  CHECK(!row->palette_look);
  CHECK(row->demo_folder == "demos/");
  bool newest = false, ours = false;
  for (const std::string_view ext : row->demo_extensions) {
    newest = newest || ext == ".dm_68";
    ours = ours || ext == ".ged";
  }
  CHECK(newest && ours);
}

TEST(the_adapter_of_the_game_is_its_own) {
  const cl::GameAdapter& a = cl::adapter_of("q3");
  CHECK(&a == &cl::q3_adapter());
  CHECK(a.game == pf::find_game("q3"));
  CHECK(a.find_demo != nullptr && a.open_demo != nullptr && a.list_maps != nullptr);
  // Quake's stays Quake's.
  CHECK(&cl::adapter_of("q1") != &a);
}

TEST(the_shared_hud_gets_no_pictures_and_says_why) {
  const cl::GameAdapter& a = cl::q3_adapter();
  const cl::SearchPath none;
  const cl::ClassicPictures p = a.pictures(a, none, false, {});
  CHECK(!p.hud_why.empty());
  CHECK(p.hud_why.find('`') == std::string::npos);
  std::vector<ge::viewmodel::HeldModel> held(1);
  std::string why = "x";
  CHECK(!a.held_weapons(a, none, held, why));
  CHECK(held.empty() && why.empty());
}

TEST(bytes_that_are_no_recording_are_refused_in_words) {
  const cl::GameAdapter& a = cl::q3_adapter();
  cl::Demo d;
  std::string error;
  CHECK(!a.open_demo(a, std::vector<uint8_t>{1, 2, 3}, d, error));
  CHECK(!error.empty());
}

}  // namespace
