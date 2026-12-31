// Return to Castle Wolfenstein's sounds heard as an older game's, and how its match stands for
// another game's announcer (games/rtcw/client/rtcw_heard_as.hpp).
//
// ge:summary Tests of cr_sounds and cr_announcer over Return to Castle Wolfenstein's match
// ge:keywords rtcw remix cr_sounds rtcw_heard_as cr_announcer rtcw_voice_standing count-down test
// ge:skill audio classic
#include <memory>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/remix/remix_voice.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo_play.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_heard_as.hpp"
#if SE_BUILT_Q3
#include "shooters_edge/client/remix/remix_voice_q3.hpp"
#endif

namespace shooters_edge::client {
extern const ClientModule rtcw_client_module;  // rtcw_module.cpp
}

namespace cl = shooters_edge::client;
namespace gc = ge::classic;
namespace hud = shooters_edge::hud;

TEST(what_a_match_sounds_like_is_heard_as_each_older_games) {
  struct Row {
    std::string_view ours, q1, q2, q3;
  };
  for (const Row& r :
       {Row{"misc/am_pkup.wav", "weapons/lock4.wav", "misc/am_pkup.wav", "misc/am_pkup.wav"},
        Row{"pickup/armor/body_pickup.wav", "items/armor1.wav", "misc/ar1_pkup.wav",
            "misc/ar2_pkup.wav"},
        Row{"player/multi_axis/pain25_1.wav", "player/pain1.wav", "player/male/pain25_1.wav",
            "player/sarge/pain25_1.wav"},
        Row{"*jump1.wav", "player/plyrjmp8.wav", "player/male/jump1.wav", "player/sarge/jump1.wav"},
        Row{"player/footsteps/wood3.wav", "", "player/step3.wav", "player/footsteps/step3.wav"},
        Row{"player/footsteps/splash2.wav", "misc/water2.wav", "player/wade2.wav",
            "player/footsteps/splash2.wav"}}) {
    CHECK(cl::rtcw_heard_as(r.ours, "q1") == r.q1);
    CHECK(cl::rtcw_heard_as(r.ours, "q2") == r.q2);
    CHECK(cl::rtcw_heard_as(r.ours, "q3") == r.q3);
  }
}

TEST(a_weapon_an_announcer_and_the_map_sound_as_they_do) {
  for (const std::string_view stays :
       {"weapons/mp40/mp40f1.wav", "multiplayer/axis/g-twominutes1.wav", "world/ocean1.wav",
        "player/bj2/taunt.wav"})
    for (const std::string_view game : {"q1", "q2", "q3", "", "rtcw"})
      CHECK(cl::rtcw_heard_as(stays, game) == stays);
}

TEST(a_match_tells_another_games_announcer_how_it_stands) {
  auto view = std::make_shared<cl::RtcwDemoView>();
  cl::DemoState s;
  s.levels = 2;
  s.module = &cl::rtcw_client_module;
  cl::VoiceStanding now;
  CHECK(!cl::rtcw_voice_standing(s, now));  // no frame of this game's
  s.module_view = view;
  CHECK(cl::rtcw_voice_standing(s, now) && now.seen && !now.in_game);  // the campaign's
  auto texts = std::make_shared<hud::RtcwMatchTexts>();
  view->release = gc::RtcwRelease::kMulti;
  view->match.texts = texts;
  view->time_ms = 61000;
  view->player.client = 1;
  view->player.stats[gc::kRtcwStatHealth] = 80;
  texts->begun = 1000;
  texts->limit_minutes = 10;
  view->match.rows = {{.client = 0, .score = 7}, {.client = 1, .score = 4}};
  view->fight.kills = 2;
  CHECK(cl::rtcw_voice_standing(s, now));
  CHECK(now.in_game && now.seen && now.teams && !now.warm_up && !now.ending && !now.dead);
  CHECK(now.level == 2 && now.time_ms == 61000 && now.played_ms == 60000);
  CHECK(now.time_limit == 10 && now.frag_limit == 0 && now.starts_ms == 0);
  CHECK(now.score == 2);  // a medal is given by the kill, not by the point
  texts->stage = hud::RtcwMatchStage::counting;
  texts->counts_to = 65000;
  CHECK(cl::rtcw_voice_standing(s, now) && now.warm_up && now.starts_ms == 65000);
  texts->stage = hud::RtcwMatchStage::shown;
  CHECK(cl::rtcw_voice_standing(s, now) && now.ending && !now.warm_up);
}

#if SE_BUILT_Q3
TEST(another_games_announcer_counts_a_match_down_and_warns_of_its_end) {
  auto view = std::make_shared<cl::RtcwDemoView>();
  auto texts = std::make_shared<hud::RtcwMatchTexts>();
  view->release = gc::RtcwRelease::kMulti;
  view->match.texts = texts;
  view->player.client = 1;
  view->match.rows = {{.client = 0, .score = 7}, {.client = 1, .score = 4}};
  texts->limit_minutes = 10;
  cl::DemoState s;
  s.levels = 1;
  s.module = &cl::rtcw_client_module;
  s.module_view = view;
  cl::RemixVoice voice;
  std::vector<gc::Q3Word> words;
  const auto at = [&](hud::RtcwMatchStage stage, int32_t time_ms) {
    texts->stage = stage;
    view->time_ms = time_ms;
    cl::VoiceStanding now;
    CHECK(s.module->voice_standing(s, now));
    cl::remix_voice_frame(voice, now, false, words);
  };
  using Stage = hud::RtcwMatchStage;
  at(Stage::warmup, 1000);
  CHECK(words.empty());
  texts->counts_to = 12000;
  for (int32_t t = 2000; t < 12000; t += 500) at(Stage::counting, t);
  texts->counts_to = 0;
  texts->begun = 12000;
  at(Stage::fought, 12000);
  for (int32_t t = 13000; t < 12000 + 9 * 60000 + 5000; t += 1000) at(Stage::fought, t);
  std::vector<std::string_view> said;
  said.reserve(words.size());
  for (const gc::Q3Word& w : words) said.push_back(w.file);
  CHECK((said == std::vector<std::string_view>{"feedback/prepare.wav", "feedback/three.wav",
                                               "feedback/two.wav", "feedback/one.wav",
                                               "feedback/fight.wav", "feedback/5_minute.wav",
                                               "feedback/1_minute.wav"}));
}
#endif  // SE_BUILT_Q3
