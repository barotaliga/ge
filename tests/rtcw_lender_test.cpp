// Which models Return to Castle Wolfenstein asks another game's own drawer for.
//
// ge:summary Tests: the models a lending game's drawer is asked for cover all that is worn
// ge:keywords rtcw classic-remix cr_items rtcwlender rtcw_lent_names lend_things test
// ge:skill render classic
#include "shooters_edge/rtcw/client/gpu_rtcw_lender.hpp"

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "shooters_edge/rtcw/client/rtcw_worn_looks.hpp"

namespace cl = shooters_edge::client;

TEST(a_lending_game_is_asked_for_all_that_is_worn_of_it) {
  for (const std::string_view id : cl::rtcw_worn_games()) {
    const std::vector<std::string> names = cl::rtcw_lent_names(id);
    CHECK_MSG(!names.empty() && names.front().empty(), std::string(id));
    const auto has = [&](const std::string& name) {
      return name.empty() || std::ranges::find(names, name) != names.end();
    };
    for (const cl::RtcwWornLook& look : cl::rtcw_worn_looks(id))
      CHECK_MSG(has(look.held) && has(look.missile), std::string(look.arm));
    std::vector<std::string> once = names;
    std::ranges::sort(once);
    CHECK_MSG(std::ranges::adjacent_find(once) == once.end(), std::string(id));
  }
}

TEST(this_game_lends_itself_nothing) { CHECK(cl::rtcw_lent_names("rtcw").size() <= 1); }
