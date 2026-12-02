// Quake III Arena's rules over their recorded matches (q3/server/q3_scenarios.hpp): every
// scenario runs to its end without a fault and does what it is there for (kills, pickups, a
// restart after the warm-up, a match ended at its limit and the next begun, flags captured, the
// idle put out), the same run twice gives the same lines, and the lines are the golden table's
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
#include "shooters_edge/q3/server/q3_brush_collide.hpp"
#include "shooters_edge/q3/server/q3_scenarios.hpp"

namespace {

namespace gc = ge::classic;
namespace sv = shooters_edge::server;

constexpr const char* kGolden = "tests/golden/shooters_edge_q3_game.txt";

std::unique_ptr<sv::Q3ScenarioHall> hall() {
  std::string error;
  auto h = sv::q3_scenario_hall(&error);
  CHECK_MSG(h != nullptr, error);
  return h;
}

int count(const std::string& text, std::string_view word) {
  int n = 0;
  for (size_t at = text.find(word); at != text.npos; at = text.find(word, at + 1)) ++n;
  return n;
}

// One scenario played to its end: what its log and its console saw.
struct Played {
  std::string log;
  std::vector<std::string> console;
  std::string fault;
  int starts = 0, restarts = 0, kicks = 0;
  int32_t red = 0, blue = 0;
};

Played play(const sv::Q3ScenarioHall& h, const char* name) {
  Played out;
  for (const sv::Q3Scenario& scenario : sv::q3_scenarios()) {
    if (std::string_view(scenario.name) != name) continue;
    sv::Q3ScenarioRun run(scenario, sv::q3_brush_collide(*h.tracer));
    sv::Q3HostAction done;
    while (run.next(done)) {
      if (done.kind == sv::Q3HostAction::start) ++(done.flag ? out.restarts : out.starts);
    }
    const sv::Q3Game& g = run.game();
    out.log = g.log;
    out.console = g.console;
    out.fault = g.fault;
    out.kicks = static_cast<int>(g.drops.size());
    out.red = g.level.team_scores[gc::kQ3TeamRed];
    out.blue = g.level.team_scores[gc::kQ3TeamBlue];
  }
  return out;
}

}  // namespace

TEST(every_scenario_does_what_it_is_there_for) {
  const auto h = hall();
  if (!h) return;
  const Played ffa = play(*h, "free-for-all");
  CHECK_MSG(ffa.fault.empty(), ffa.fault);
  CHECK(count(ffa.log, "Kill: ") >= 10);
  CHECK(count(ffa.log, "Item: ") >= 20);
  CHECK(count(ffa.log, "ClientDisconnect: 4") == 1);

  const Played limit = play(*h, "limit");
  CHECK_MSG(limit.fault.empty(), limit.fault);
  CHECK(count(limit.log, "Exit: Fraglimit hit.") >= 1);
  CHECK(limit.starts >= 2);  // the next map begun

  const Played duel = play(*h, "duel");
  CHECK_MSG(duel.fault.empty(), duel.fault);
  CHECK(count(duel.log, "Warmup:") >= 1);
  CHECK(duel.restarts >= 2);  // the warm-up's end, and the loser stepping out
  CHECK(count(duel.log, "Exit: Fraglimit hit.") >= 1);

  const Played teams = play(*h, "teams");
  CHECK_MSG(teams.fault.empty(), teams.fault);
  CHECK(count(teams.log, "Exit: Timelimit hit.") == 1);
  CHECK(count(teams.log, "sayteam: Anna: hold the middle") == 1);

  const Played flags = play(*h, "flags");
  CHECK_MSG(flags.fault.empty(), flags.fault);
  CHECK(count(flags.log, "Item: 0 team_CTF_blueflag") >= 1);
  CHECK(count(flags.log, "Exit: Capturelimit hit.") >= 1);

  const Played words = play(*h, "words");
  CHECK_MSG(words.fault.empty(), words.fault);
  CHECK(words.kicks >= 1);  // the idle put out
}

TEST(the_recording_repeats_and_holds_golden) {
  const auto h = hall();
  if (!h) return;
  const sv::Q3Collide map = sv::q3_brush_collide(*h->tracer);
  const std::vector<std::string> lines = sv::q3_game_recording(map);
  CHECK(lines == sv::q3_game_recording(map));
  if (std::getenv("GE_GOLDEN_WRITE") != nullptr) {
    std::ofstream out(ge::test::root_path(kGolden));
    out << "# Quake III Arena's rules over their recorded matches (q3/server/q3_scenarios):\n"
           "# scenario, frame, the hash of every step's outcome so far, the level's clock, the\n"
           "# entity slots used, the players playing, the commands sent to clients, the log's size.\n";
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
