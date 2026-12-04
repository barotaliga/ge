// Tests: a Quake III Arena server's console line run (games/shooters_edge/q3/server/q3_lines.hpp).
// A line's commands are those between its semicolons, a quoted run never cut; `vstr` runs a
// setting's text in its place, read when it is reached; a chain that names itself is cut off.
//
// ge:summary Test: a Quake III Arena console line's commands, vstr chains and the runaway cut
// ge:keywords test q3 vstr q3_run_line q3_split_commands semicolon rotation runaway
// ge:skill shooter testing
#include <map>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/q3/server/q3_lines.hpp"

namespace {

namespace sv = shooters_edge::server;

using Lines = std::vector<std::string>;

TEST(a_lines_commands_are_those_between_its_semicolons) {
  CHECK(sv::q3_split_commands("map q3dm1") == Lines{"map q3dm1"});
  CHECK(sv::q3_split_commands("  map q3dm1 ;timelimit 10;; ") ==
        (Lines{"map q3dm1", "timelimit 10"}));
  // A quoted run is one word of its command, semicolons and all.
  CHECK(sv::q3_split_commands("set d1 \"map q3dm1 ; set nextmap vstr d2\"; fraglimit 20") ==
        (Lines{"set d1 \"map q3dm1 ; set nextmap vstr d2\"", "fraglimit 20"}));
  CHECK(sv::q3_split_commands("one\ntwo") == (Lines{"one", "two"}));
  CHECK(sv::q3_split_commands(" ; ").empty());
}

TEST(vstr_runs_a_settings_text_where_it_stands) {
  std::map<std::string, std::string, std::less<>> held = {
      {"d1", "map q3dm1 ; set nextmap vstr d2"},
      {"d2", "map q3dm2 ; set nextmap vstr d1"},
      {"both", "vstr d1; VSTR d2"},
  };
  Lines ran;
  const auto value_of = [&held](std::string_view name) {
    const auto it = held.find(name);
    return it != held.end() ? it->second : std::string();
  };
  const auto run = [&ran](std::string_view one) { ran.emplace_back(one); };
  CHECK(sv::q3_run_line("say hi; vstr d1; say bye", value_of, run));
  CHECK(ran == (Lines{"say hi", "map q3dm1", "set nextmap vstr d2", "say bye"}));
  ran.clear();
  CHECK(sv::q3_run_line("vstr both", value_of, run));
  CHECK(ran == (Lines{"map q3dm1", "set nextmap vstr d2", "map q3dm2", "set nextmap vstr d1"}));
  // A setting nobody made runs nothing; `vstr` alone is a command like any other.
  ran.clear();
  CHECK(sv::q3_run_line("vstr nosuch; vstr", value_of, run));
  CHECK(ran == Lines{"vstr"});
}

TEST(a_setting_is_read_when_its_vstr_is_reached) {
  std::map<std::string, std::string, std::less<>> held = {{"next", "map old"}};
  Lines ran;
  CHECK(sv::q3_run_line(
      "set next map new; vstr next",
      [&held](std::string_view name) {
        const auto it = held.find(name);
        return it != held.end() ? it->second : std::string();
      },
      [&](std::string_view one) {
        ran.emplace_back(one);
        if (one.starts_with("set next ")) held["next"] = std::string(one.substr(9));
      }));
  CHECK(ran == (Lines{"set next map new", "map new"}));
}

TEST(a_chain_that_names_itself_is_cut_off) {
  int ran = 0;
  CHECK(!sv::q3_run_line(
      "vstr loop", [](std::string_view) { return std::string("say again; vstr loop"); },
      [&ran](std::string_view) { ++ran; }));
  CHECK(ran > 0 && ran <= sv::kQ3MostCommands);
}

}  // namespace
