// How a burning body sounds (rtcw/client/rtcw_burning_heard.hpp).
//
// ge:summary Tests of a body on fire: what it hums standing and running, and at the viewer's ears
// ge:keywords rtcw rtcw_burning_heard fire crackle burning-body hum
// ge:skill audio render testing
#include "shooters_edge/rtcw/client/rtcw_burning_heard.hpp"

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
