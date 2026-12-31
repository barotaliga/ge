// Surfaces a map changes as it is played (shooters_edge/games/rtcw/server/rtcw_game_swaps.cpp).
//
// ge:summary Tests: a Wolfenstein map's material swaps kept in the server's text, changed in place
// ge:keywords rtcw rtcw_swap_surfaces targetshadername material-swap test
// ge:skill testing
#include <string>

#include "check.hpp"
#include "rtcw_match_field.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_numbers.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_breaks.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_swaps.hpp"

namespace {

namespace gc = ge::classic;
namespace sv = shooters_edge::server;

}  // namespace

TEST(a_swap_is_added_once_and_changed_where_it_stands) {
  const std::string one = sv::rtcw_swapped("", "walls/a", "walls/b", 1500);
  CHECK_MSG(one == "walls/a=walls/b: 1.50@", one);
  const std::string two = sv::rtcw_swapped(one, "walls/c", "walls/d", 12000);
  CHECK_MSG(two == one + "walls/c=walls/d:12.00@", two);
  const std::string three = sv::rtcw_swapped(two, "WALLS/A", "walls/e", 13000);
  CHECK_MSG(three == "WALLS/A=walls/e:13.00@walls/c=walls/d:12.00@", three);
}

TEST(no_more_than_a_hundred_and_twenty_eight_stand) {
  std::string text;
  for (int n = 0; n < 128; ++n)
    text = sv::rtcw_swapped(text, std::string("w").append(std::to_string(n)), "x", 0);
  CHECK(sv::rtcw_swapped(text, "one-more", "x", 0) == text);
  CHECK(sv::rtcw_swapped(text, "w5", "y", 0) != text);
}

TEST(what_a_map_names_is_swapped_as_it_uses_its_targets) {
  rtcw_test::RtcwMatchField f(
      R"({ "classname" "worldspawn"}
         { "classname" "team_CTF_redspawn" "origin" "0 0 24"}
         { "classname" "team_CTF_bluespawn" "origin" "0 100 24"}
         { "classname" "target_relay" "targetname" "go" "targetShaderName" "walls/lamp_on"
          "targetShaderNewName" "walls/lamp_off"})",
      "red", "blue");
  const auto text = [&] { return f.rules->texts[size_t(gc::rtcw_mp_text(24))]; };
  CHECK(text().empty());
  f.frames(500);
  sv::rtcw_use_named(*f.rules, "go", -1, 0);
  f.frames(100);
  CHECK_MSG(text().starts_with("walls/lamp_on=walls/lamp_off:"), text());
}
