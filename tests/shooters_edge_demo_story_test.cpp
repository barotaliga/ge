// What happens in a recording, for DEMOS (games/shooters_edge/client/demos/demo_story.hpp): the
// moments and players of a written match, every game's own recording read, and the thread behind
// the menu.
//
// ge:summary Tests: a recording's moments and players, and the stories read off-thread
// ge:keywords test demo-story moments highlights players eyes read_demo_story demo_stories
// ge:skill shooter replay testing
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/client/demos/demo_story.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"

namespace cl = shooters_edge::client;
namespace menu = shooters_edge::menu;

namespace {

ge::shooter::MatchStory story_of(std::vector<uint8_t> bytes) {
  cl::Demo d;
  ge::shooter::MatchStory s;
  std::string error;
  CHECK_MSG(cl::open_demo(std::move(bytes), d, error), error);
  CHECK_MSG(cl::read_demo_story(d, s, error), error);
  return s;
}

}  // namespace

TEST(a_match_tells_its_moments_and_players) {
  const ge::shooter::MatchStory s = story_of(cl::write_multiview_match(cl::highlight_match()));
  CHECK(s.state == ge::shooter::MatchStory::State::ready);
  CHECK(s.length_s > 0);
  CHECK_MSG(s.players.size() == 4, std::to_string(s.players.size()));
  CHECK(
      std::ranges::is_sorted(s.players, std::ranges::greater{}, &ge::shooter::StoryPlayer::score));
  CHECK(!s.moments.empty());
  CHECK(std::ranges::is_sorted(s.moments, {}, &ge::shooter::StoryMoment::at_s));
  CHECK(!s.sides.empty() && s.sides.size() <= 4);
  for (const ge::shooter::StorySide& side : s.sides) {
    CHECK(!side.name.empty() && !side.scores.empty());
    CHECK(std::ranges::is_sorted(side.scores, std::ranges::less_equal{},
                                 &ge::shooter::StoryScore::at_s));
    CHECK(side.scores.back().score <= s.sides.front().scores.back().score);
  }
  for (const ge::shooter::StoryPower& p : s.powers)
    CHECK(p.from_s <= p.to_s && p.side < static_cast<int>(s.sides.size()) && !p.what.empty());
  for (const ge::shooter::StoryMoment& m : s.moments) {
    CHECK(m.from_s >= 0 && m.from_s <= m.at_s && m.at_s <= s.length_s);
    CHECK(!m.what.empty());
    if (m.slot >= 0)
      CHECK(std::ranges::find(s.players, m.slot, &ge::shooter::StoryPlayer::slot) !=
            s.players.end());
  }
}

TEST(every_games_recording_is_read) {
  for (const cl::ClientModule* m : cl::client_modules())
    if (m->sample_recording != nullptr)
      CHECK_MSG(story_of(m->sample_recording()).length_s > 0, std::string(m->id));
}

TEST(a_story_given_up_says_nothing) {
  cl::Demo d;
  ge::shooter::MatchStory s;
  std::string error;
  CHECK(cl::open_demo(cl::write_multiview_match(cl::highlight_match()), d, error));
  ge::core::SideJob job;
  job.give_up();
  CHECK(!cl::read_demo_story(d, s, error, &job));
  CHECK(error.empty());
}

TEST(stories_are_read_behind_the_menu_and_kept) {
  const std::filesystem::path file =
      std::filesystem::temp_directory_path() / "se_demo_story_test.mvd";
  const std::vector<uint8_t> bytes = cl::write_multiview_match(cl::highlight_match());
  std::ofstream(file, std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()),
             static_cast<std::streamsize>(bytes.size()));
  cl::SearchPath files;
  cl::DemoStories stories;
  stories.show_game(cl::adapter_of("qw"), files.vfs);
  CHECK(stories.of(file.string(), false).state == ge::shooter::MatchStory::State::reading);
  CHECK(stories.now(file.string(), false).state == ge::shooter::MatchStory::State::ready);
  std::filesystem::remove(file);
  stories.stop();  // a match begins: what is known stays known
  CHECK(!stories.of(file.string(), false).moments.empty());
  CHECK(stories.now("/no/such/demo.mvd", false).state == ge::shooter::MatchStory::State::failed);
}
