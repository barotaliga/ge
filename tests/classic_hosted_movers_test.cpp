// Tests: a classic map's movers said in the hosting game's keys
// (games/shooters_edge/classic/hosted_movers.hpp). Quake's doors that touch share a team, a name
// and their health; one kept apart, one across a gap and one with another name stay alone; the
// key and apart bits go; a button and a plat are given the times Quake leaves out; a trigger no
// touch fires is a relay. A map of the host's own family is left as it is.
//
// ge:summary Tests: Quake's doors, buttons and plats rewritten for the game that hosts the map
// ge:keywords test hosted_movers door-link door-team touching-doors func_button trigger_relay
// ge:skill classic testing
#include <string>
#include <vector>

#include "brush/map.hpp"
#include "brush/read.hpp"
#include "check.hpp"
#include "shooters_edge/classic/hosted_movers.hpp"

namespace gb = ge::brush;

namespace {

void box(gb::Map& m, float x0, float x1) {
  gb::Model b;
  b.mins[0] = x0;
  b.maxs[0] = x1;
  b.maxs[1] = b.maxs[2] = 64;
  m.models.push_back(b);
}

// The text's entities after the rewrite.
std::vector<gb::Entity> hosted(const std::string& text, const gb::Map& m, const char* host) {
  std::string out, error;
  CHECK_MSG(ge::classic::hosted_movers(text, m, "q1", host, out, error), error);
  std::vector<gb::Entity> e;
  CHECK_MSG(gb::parse_entities(out, &e, &error), error);
  return e;
}

gb::Map five_doors() {
  gb::Map m;
  box(m, -1000, 1000);  // the world
  box(m, 0, 64);
  box(m, 64, 128);   // touches the first
  box(m, 128, 192);  // touches the second, kept apart
  box(m, 300, 364);  // across a gap
  box(m, 364, 428);  // touches it, under another name
  return m;
}

const char* const kDoors =
    "{ \"classname\" \"worldspawn\" }\n"
    "{ \"classname\" \"func_door\" \"model\" \"*1\" }\n"
    "{ \"classname\" \"func_door\" \"model\" \"*2\" \"targetname\" \"t1\" \"spawnflags\" \"17\""
    " \"health\" \"5\" }\n"
    "{ \"classname\" \"func_door\" \"model\" \"*3\" \"spawnflags\" \"4\" }\n"
    "{ \"classname\" \"func_door\" \"model\" \"*4\" \"targetname\" \"a\" }\n"
    "{ \"classname\" \"func_door\" \"model\" \"*5\" \"targetname\" \"b\" }\n";

}  // namespace

TEST(quakes_touching_doors_open_as_one_team_by_the_name_one_of_them_has) {
  const std::vector<gb::Entity> e = hosted(kDoors, five_doors(), "q2");
  CHECK(e.size() == 6);
  CHECK(!e[1].get("team").empty() && e[1].get("team") == e[2].get("team"));
  CHECK(e[1].get("targetname") == "t1" && e[2].get("targetname") == "t1");
  CHECK(e[1].get("health") == "5" && e[2].get("health") == "5");
  CHECK(e[2].get("spawnflags") == "1");  // starts open; the key's bit is gone
  CHECK(e[3].get("team").empty() && e[3].get("targetname").empty());
  CHECK(e[3].get("spawnflags") == "0");  // Quake II's crusher bit is not set
  CHECK(e[4].get("team").empty() && e[5].get("team").empty());
  CHECK(e[4].get("targetname") == "a" && e[5].get("targetname") == "b");
}

TEST(quakes_unset_times_and_untouched_triggers_are_said_to_the_host) {
  const char* text =
      "{ \"classname\" \"func_button\" }\n"
      "{ \"classname\" \"func_button\" \"wait\" \"-1\" }\n"
      "{ \"classname\" \"func_plat\" }\n"
      "{ \"classname\" \"trigger_multiple\" \"spawnflags\" \"1\" }\n"
      "{ \"classname\" \"trigger_multiple\" }\n";
  const std::vector<gb::Entity> e = hosted(text, five_doors(), "q2");
  CHECK(e[0].get("wait") == "1" && e[1].get("wait") == "-1");
  CHECK(e[2].get("speed") == "150");
  CHECK(e[3].get("classname") == "trigger_relay" && e[4].get("classname") == "trigger_multiple");
  CHECK(hosted(text, five_doors(), "q3")[3].get("classname") == "target_relay");
}

TEST(quakes_secret_doors_say_their_bits_in_the_hosts_words) {
  const char* text =
      "{ \"classname\" \"func_door_secret\" \"spawnflags\" \"4\" }\n"
      "{ \"classname\" \"func_door_secret\" \"spawnflags\" \"3\" \"wait\" \"2\" }\n"
      "{ \"classname\" \"func_door_secret\" \"spawnflags\" \"8\" }\n"
      "{ \"classname\" \"func_door_secret\" \"spawnflags\" \"16\" \"targetname\" \"t\" }\n";
  for (const char* host : {"q2", "q3"}) {
    const std::vector<gb::Entity> e = hosted(text, five_doors(), host);
    CHECK(e[0].get("spawnflags") == "4" && e[0].get("targetname").empty());
    CHECK(e[1].get("spawnflags") == "2" && e[1].get("wait") == "-1");
    CHECK(e[2].get("spawnflags") == "0" && !e[2].get("targetname").empty());
    CHECK(e[3].get("spawnflags") == "1" && e[3].get("targetname") == "t");
  }
}

TEST(a_door_left_out_of_a_match_stays_left_out) {
  const char* text = "{ \"classname\" \"func_door\" \"model\" \"*1\" \"spawnflags\" \"2052\" }\n";
  CHECK(hosted(text, five_doors(), "q2")[0].get("spawnflags") == "2048");
}

TEST(a_map_on_its_own_game_is_left_as_it_is) {
  std::string out, error;
  CHECK(ge::classic::hosted_movers(kDoors, five_doors(), "q1", "q1", out, error) && out == kDoors);
  CHECK(ge::classic::hosted_movers(kDoors, five_doors(), "q2", "q3", out, error) && out == kDoors);
}

TEST(quakes_walls_stand_as_drawn_and_the_ones_walked_through_are_walls_to_the_host) {
  const char* text =
      "{ \"classname\" \"func_wall\" \"model\" \"*1\" \"angle\" \"90\" \"spawnflags\" \"3\" }\n"
      "{ \"classname\" \"func_illusionary\" \"model\" \"*2\" \"spawnflags\" \"2048\" }\n";
  for (const char* host : {"q2", "q3"}) {
    const std::vector<gb::Entity> e = hosted(text, five_doors(), host);
    CHECK(e[0].get("classname") == "func_wall" && e[1].get("classname") == "func_wall");
    CHECK(e[0].get("angle") == "0" && e[0].get("spawnflags") == "0");
    CHECK(e[1].get("model") == "*2" && e[1].get("spawnflags") == "2048");
  }
}
