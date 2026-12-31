// Return to Castle Wolfenstein's surface words: the two releases' tables, the campaign's own words.
//
// ge:summary Tests of Return to Castle Wolfenstein's surface words
// ge:keywords rtcw surfaceparm surface-words test
// ge:skill classic
#include <string_view>

#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_surface_words.hpp"

namespace {

namespace gc = ge::classic;

const ge::bsp::SurfaceWord* find(gc::RtcwRelease release, std::string_view word) {
  for (const ge::bsp::SurfaceWord& w : gc::rtcw_surface_words(release))
    if (w.word == word) return &w;
  return nullptr;
}

}  // namespace

TEST(rtcw_surface_words_multiplayer_lacks_the_campaigns_two) {
  const auto sp = gc::rtcw_surface_words(gc::RtcwRelease::kSingle);
  const auto mp = gc::rtcw_surface_words(gc::RtcwRelease::kMulti);
  CHECK(sp.size() == mp.size() + 2);
  CHECK(find(gc::RtcwRelease::kSingle, "clipshot")->contents == uint32_t(gc::kRtcwClipShot));
  CHECK(find(gc::RtcwRelease::kSingle, "ai_nosight")->contents == uint32_t(gc::kRtcwAiNoSight));
  CHECK(find(gc::RtcwRelease::kMulti, "clipshot") == nullptr);
}

TEST(rtcw_surface_words_name_the_game_s_own_steps_and_liquids) {
  CHECK(find(gc::RtcwRelease::kMulti, "water")->contents == uint32_t(gc::kRtcwWater));
  CHECK(find(gc::RtcwRelease::kMulti, "slag")->contents == uint32_t(gc::kRtcwSlime));
  CHECK(find(gc::RtcwRelease::kMulti, "slime") == nullptr);
  CHECK(find(gc::RtcwRelease::kMulti, "metalsteps")->surface ==
        find(gc::RtcwRelease::kMulti, "metal")->surface);
  CHECK(find(gc::RtcwRelease::kMulti, "monsterslick") != nullptr);
}
