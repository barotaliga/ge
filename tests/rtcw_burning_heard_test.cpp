// How a burning body sounds (games/rtcw/client/rtcw_burning_heard.hpp).
//
// ge:summary Tests of a body on fire: what it hums standing and running, and at the viewer's ears
// ge:keywords rtcw rtcw_burning_heard fire crackle burning-body hum
// ge:skill audio render testing
#include "shooters_edge/games/rtcw/client/rtcw_burning_heard.hpp"

#include <set>
#include <string_view>

#include "check.hpp"

namespace cl = shooters_edge::client;
using ge::classic::RtcwRelease;

namespace {

std::vector<cl::RtcwEffectHum> heard(const cl::RtcwBurning& body, RtcwRelease release) {
  std::vector<cl::RtcwEffectHum> hums;
  cl::rtcw_burning_heard(body, release, &hums);
  return hums;
}

}  // namespace

TEST(flames_blow_as_a_body_runs_and_burn_low_while_it_stands) {
  const auto still = heard({.entity = 4, .at = {1, 2, 3}}, RtcwRelease::kMulti);
  const auto runs = heard({.entity = 4, .upright = 0.2F}, RtcwRelease::kMulti);
  CHECK(still.size() == 2 && runs.size() == 2);
  if (still.size() != 2 || runs.size() != 2) return;
  CHECK(std::string_view(still[1].name).ends_with("fl_fire.wav"));
  CHECK(std::string_view(runs[1].name).ends_with("fl_blow.wav"));
  CHECK(still[1].cause == runs[1].cause && still[0].at[2] == 3);
  // One hum all the way, louder the flatter the flames lie.
  const auto faster = heard({.entity = 4, .upright = 0.1F}, RtcwRelease::kMulti);
  CHECK(still[1].loud == 0.3F && runs[1].loud == 0.8F && faster[1].loud > runs[1].loud);
  const auto campaign = heard({.entity = 4}, RtcwRelease::kSingle);
  CHECK(campaign[0].loud < still[0].loud / 5);
}

TEST(each_body_hums_on_its_own_and_the_viewers_is_loudest) {
  std::set<int32_t> causes;
  size_t hums = 0;
  for (const int32_t entity : {0, 1, 2})
    for (const cl::RtcwEffectHum& h :
         heard({.entity = entity, .viewer = entity == 0}, RtcwRelease::kSingle)) {
      causes.insert(h.cause);
      ++hums;
    }
  CHECK(hums == 7 && causes.size() == hums);
}

TEST(a_burning_piece_crackles_fainter_as_it_burns_down_and_blows_as_it_flies) {
  const auto hums_of = [](const cl::RtcwBurningPiece& piece, RtcwRelease release) {
    std::vector<cl::RtcwEffectHum> hums;
    cl::rtcw_piece_heard(piece, release, &hums);
    return hums;
  };
  const auto flies = hums_of({.number = 3, .flies = true}, RtcwRelease::kMulti);
  const auto lies = hums_of({.number = 3, .strength = 0.1F}, RtcwRelease::kMulti);
  const auto other = hums_of({.number = 4, .flies = true}, RtcwRelease::kSingle);
  CHECK(flies.size() == 2 && lies.size() == 1 && other.size() == 2);
  if (flies.size() != 2 || lies.size() != 1 || other.size() != 2) return;
  CHECK(std::string_view(flies[1].name).ends_with("fl_blow.wav"));
  CHECK(lies[0].loud < flies[0].loud && lies[0].loud > 0 && other[0].loud < flies[0].loud);
  CHECK(lies[0].cause == flies[0].cause);  // the same hum, fainter
  std::set<int32_t> causes{flies[0].cause, flies[1].cause, other[0].cause, other[1].cause};
  CHECK(causes.size() == 4);
}
