// Quake III Arena's rules over their recorded matches (games/q3/server/q3_scenarios.hpp), played
// once: every scenario runs to its end without a fault and does what it is there for (kills,
// pickups, a restart after the warm-up, a match ended at its limit and the next begun, flags
// captured, the idle put out, a drowning, a crushing), and the lines are the golden table's
// (tests/golden/shooters_edge_q3_game.txt, written from a run held step by step to the game's own
// compiled rules while the working area lasts: `make golden-q3-game`).
//
// ge:summary Test: Quake III Arena's rules over their recorded matches, held to the golden table
// ge:keywords test q3 q3-game q3-rules scenarios recording golden restart next-map capture
// ge:skill shooter classic testing
#include <cstdlib>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include "check.hpp"
#include "golden.hpp"
#include "shooters_edge/games/q3/net/q3_brush_collide.hpp"
#include "shooters_edge/games/q3/server/q3_scenarios.hpp"

namespace {

namespace sv = shooters_edge::server;

constexpr const char* kGolden = "tests/golden/shooters_edge_q3_game.txt";

int count(const std::string& text, std::string_view word) {
  int n = 0;
  for (size_t at = text.find(word); at != text.npos; at = text.find(word, at + 1)) ++n;
  return n;
}

// What each scenario is there for, read off how it ended.
void check_played(std::string_view name, const sv::Q3Played& p) {
  CHECK_MSG(p.fault.empty(), std::string(name) + ": " + p.fault);
  const auto logged = [&](std::string_view word) { return count(p.log, word); };
  if (name == "free-for-all") {
    CHECK(logged("Kill: ") >= 10);
    CHECK(logged("Item: ") >= 20);
    CHECK(logged("ClientDisconnect: 4") == 1);
  } else if (name == "limit") {
    CHECK(logged("Exit: Fraglimit hit.") >= 1);
    CHECK(p.starts >= 2);  // the next map begun
  } else if (name == "duel") {
    CHECK(logged("Warmup:") >= 1);
    CHECK(p.restarts >= 2);  // the warm-up's end, and the loser stepping out
    CHECK(logged("Exit: Fraglimit hit.") >= 1);
    CHECK(logged("ClientDisconnect: ") >= 2);  // one walks out of a match under way
  } else if (name == "teams") {
    CHECK(logged("Exit: Timelimit hit.") == 1);
    CHECK(logged("sayteam: Anna: hold the middle") == 1);
  } else if (name == "flags") {
    CHECK(logged("Item: 0 team_CTF_blueflag") >= 1);
    CHECK(logged("Exit: Capturelimit hit.") >= 1);
    CHECK(logged("MOD_LAVA") >= 1);  // a carrier lost with his flag
  } else if (name == "words") {
    CHECK(p.drops >= 1);  // the idle put out
  } else if (name == "tricks") {
    CHECK(logged("MOD_WATER") >= 1);
    CHECK(logged("MOD_CRUSH") >= 1);
    CHECK(logged("MOD_GAUNTLET") >= 1);
  } else {
    CHECK_MSG(false, "the scenario " + std::string(name) + " has no check: add one here");
  }
}

void check_golden(const std::vector<std::string>& lines) {
  if (std::getenv("GE_GOLDEN_WRITE") != nullptr) {
    std::ofstream out(ge::test::root_path(kGolden));
    out << "# Quake III Arena's rules over their recorded matches (games/q3/server/q3_scenarios):\n"
           "# scenario, frame, the hash of every step's outcome so far, the level's clock, the\n"
           "# entity slots used, the players playing, the commands sent to clients, the log's "
           "size.\n";
    for (const std::string& l : lines) out << l << "\n";
    return;
  }
  std::ifstream in(ge::test::root_path(kGolden));
  CHECK_MSG(in.good(), std::string("no ") + kGolden);
  std::vector<std::string> golden;
  for (std::string l; std::getline(in, l);)
    if (!l.empty() && l[0] != '#') golden.push_back(l);
  CHECK_MSG(golden.size() == lines.size(),
            "lines: " + std::to_string(lines.size()) + " golden: " + std::to_string(golden.size()));
  int shown = 0;
  for (size_t i = 0; i < lines.size() && i < golden.size() && shown < 5; ++i) {
    if (lines[i] == golden[i]) continue;
    ++shown;
    CHECK_MSG(false, "line " + std::to_string(i + 1) + "\n  ours   " + lines[i] + "\n  golden " +
                         golden[i]);
  }
}

}  // namespace

TEST(every_scenario_does_what_it_is_there_for_and_holds_golden) {
  std::string error;
  const auto hall = sv::q3_scenario_hall(&error);
  CHECK_MSG(hall != nullptr, error);
  if (!hall) return;
  std::vector<sv::Q3Played> played;
  const std::vector<std::string> lines =
      sv::q3_game_recording(sv::q3_brush_collide(*hall->tracer), 20, &played);
  const std::vector<sv::Q3Scenario>& scenarios = sv::q3_scenarios();
  CHECK(played.size() == scenarios.size());
  for (size_t i = 0; i < played.size() && i < scenarios.size(); ++i)
    check_played(scenarios[i].name, played[i]);
  check_golden(lines);
}
