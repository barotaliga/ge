// Rocket Arena 3's door as a bot's client meets it (bot/q3/arena_q3.hpp).
//
// ge:summary Tests for Rocket Arena 3's door: the scramble, the refusal's version, the joins
// ge:keywords q3 rocket-arena ra3 scramble moveto jointeam test
// ge:skill bots
#include <string>

#include "bot/q3/arena_q3.hpp"
#include "check.hpp"

namespace {

using shooters_edge::net::ra3_arena_of;
using shooters_edge::net::ra3_scramble;
using shooters_edge::net::ra3_version_of_refusal;
using shooters_edge::net::Ra3Door;

TEST(the_scramble_matches_what_the_mods_own_client_sent) {
  // Measured off the mod's client: key 1971 scrambles the arena join so.
  CHECK(ra3_scramble("moveto", 1971) == "TXKOIETRBHSW");
  CHECK(ra3_scramble("jointeam", 1971).size() == 16);
  CHECK(ra3_scramble("", 1971).empty());
}

TEST(the_version_comes_out_of_the_refusal) {
  CHECK(ra3_version_of_refusal("Version mismatch C-999.-999-999/S1.76.") == "1.7 6");
  CHECK(ra3_version_of_refusal("Version mismatch C1.76-999/S2.10.\n") == "2.1 0");
  CHECK(ra3_version_of_refusal("Server is full.").empty());
  CHECK(ra3_version_of_refusal("Version mismatch C1/Sx.yz.").empty());
}

TEST(the_first_one_on_one_arena_is_chosen) {
  CHECK(ra3_arena_of("arenas 2 \"Theatre Of Pain\" 1 0 0 \"Evolution\" 0 3 1") == 1);
  CHECK(ra3_arena_of("arenas 1 \"Big Room\" 1 0 0") == 0);
  CHECK(ra3_arena_of("arenas 0") == -1);
  CHECK(ra3_arena_of("teams 1 \"Create a Team\" 0 0 0") == -1);
}

TEST(the_door_starts_then_joins_an_arena_then_a_team) {
  Ra3Door d;
  CHECK(d.next(0).empty());  // not a Rocket Arena server
  d.on = true;
  CHECK(d.next(0) == "start");
  CHECK(d.next(10).empty());  // no key and no arenas yet
  d.hear("arenas 1 \"Evolution\" 0 0 0");
  d.key = 1971;
  CHECK(d.next(20) == "TXKOIETRBHSW 0");
  CHECK(d.next(1000).empty());              // waits for the server's answer
  CHECK(d.next(3100) == "TXKOIETRBHSW 0");  // and asks again when none came
  d.hear("teams 1 \"Create a Team\" 0 0 0");
  CHECK(d.next(7000) == ra3_scramble("jointeam", 1971) + " 0");
  CHECK(d.next(20000).empty());
  d.level();
  CHECK(d.on);
  CHECK(d.next(0) == "start");
}

}  // namespace
