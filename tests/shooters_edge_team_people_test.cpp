// EIGHT BOTS FOR TEN MINUTES (bot/q1/match.hpp): a 4on4 of experts on the fixture halls, held to
// its bits and to what a person's hand does (labs/people_bands.hpp). The bits are recorded at two
// lengths (tests/golden/shooters_edge_team_people.txt, a row "<frames> <digest>" each): half a
// minute, which every build plays, and the ten, which a build without the debug checks plays (they
// make it several minutes long). The bands are read over the ten minutes: a shorter match is too
// few turns. Four measures have a range of their own (kOwn): the bots turn oftener than people,
// which is open (docs/goals/M18r.md), and the halls are one flat floor, where an enemy stands at
// the eye's own height and a turn onto him is level; on dm2 and e1m2 those two are within people's.
// GE_GOLDEN_WRITE=1 on a release build rewrites both rows; the PR says why.
//
// ge:summary Tests: a ten-minute 4on4 of bots matches its golden and turns its view as people do
// ge:keywords test team-game 4on4 ten-minutes golden people bands hand sweep level humanness mouse
// ge:skill shooter bots testing
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "bot/brain/fighter.hpp"
#include "bot/q1/match.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "golden.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/labs/people_bands.hpp"

namespace cn = shooters_edge::net;
namespace la = shooters_edge::labs;
namespace sb = ge::shooterbots;

namespace {

constexpr const char* kGolden = "tests/golden/shooters_edge_team_people.txt";
constexpr int kHalfMinute = 2308, kTenMinutes = 46154;  // server frames of 13 ms
#ifdef NDEBUG
constexpr bool kFull = true;
#else
constexpr bool kFull = false;
#endif
struct Own {
  std::string_view metric;
  double lo, hi;
};
constexpr std::array<Own, 4> kOwn{{{"sweeps-per-min", 55, 105},
                                   {"lifts-per-min", 5, 15},
                                   {"sweep-level", 0.02, 0.085},
                                   {"flat-pitch", 0.01, 0.12}}};

struct Hands {
  std::array<la::HandState, 8> hand;
  std::array<double, 8> at{};
  la::HandRead read;
};

void take_view(void* ctx, int k, const shooters_edge::bots::Fighter& f, const sb::BotView& w,
               const ge::shooter::MoveCmd& cmd) {
  Hands& h = *static_cast<Hands*>(ctx);
  if (k < 0 || k >= 8) return;
  const auto i = static_cast<size_t>(k);
  if (w.world.entities[static_cast<size_t>(f.slot) + 1].health <= 0) {
    h.hand[i] = {};
    return;
  }
  const double dt = w.sv.time - h.at[i];
  if (h.hand[i].live && dt < la::kHandEvery - 1e-6) return;
  if (dt > 4 * la::kHandEvery) h.hand[i] = {};
  la::hand_tick(h.hand[i], h.read, cmd.angles.y, cmd.angles.x, dt);
  h.at[i] = w.sv.time;
}

uint64_t play(const std::vector<uint8_t>& bsp, const ge::quakec::Progs& progs, int frames,
              Hands& hands) {
  cn::TeamMatchOptions o;
  o.map = bsp;
  o.entities = cn::kTeamHallsEntities;
  o.progs = &progs;
  o.frames = frames;
  o.seed = 7;
  o.record = false;
  for (cn::TeamSide& side : o.teams) side.skills.assign(4, sb::AimSkill::expert);
  o.on_command = take_view;
  o.on_command_ctx = &hands;
  const cn::TeamMatchReport r = cn::run_team_match(o);
  CHECK_MSG(r.ok, r.error);
  CHECK_MSG(r.faults == 0, "the baseline mod faulted");
  CHECK_MSG(r.teams[0].frags > 0 && r.teams[1].frags > 0, "a team never scored");
  return r.digest;
}

}  // namespace

TEST(eight_bots_play_ten_minutes_to_the_bit_and_turn_as_people_do) {
  std::vector<uint8_t> bsp;
  ge::quakec::Progs progs;
  std::string error;
  const bool ok =
      ge::bsp::write_bsp(ge::bsp::sample_fixture(), ge::bsp::Family::v29, &bsp, &error) &&
      shooters_edge::client::baseline_progs(progs, error);
  CHECK_MSG(ok, error);
  if (!ok) return;

  std::map<int, uint64_t> got;
  Hands ten;
  {
    Hands half;
    got[kHalfMinute] = play(bsp, progs, kHalfMinute, half);
  }
  if (kFull) got[kTenMinutes] = play(bsp, progs, kTenMinutes, ten);

  const char* write = std::getenv("GE_GOLDEN_WRITE");
  if (write != nullptr && write[0] != '\0' && write[0] != '0') {
    CHECK_MSG(kFull, "GE_GOLDEN_WRITE needs a release build here: a debug one has no ten minutes");
    if (!kFull) return;
    std::ofstream out(ge::test::root_path(kGolden));
    out << "# bot/q1/match.hpp: 4on4 of experts on the fixture halls, seed 7: server frames "
           "played, "
           "the match's digest (tests/shooters_edge_team_people_test.cpp)\n";
    for (const auto& [frames, digest] : got) {
      char line[64];
      std::snprintf(line, sizeof line, "%016llx %016llx\n", static_cast<unsigned long long>(frames),
                    static_cast<unsigned long long>(digest));
      out << line;
    }
    std::printf("wrote %s\n", kGolden);
  } else {
    const auto rows = ge::test::golden_rows(kGolden);
    CHECK_MSG(rows.size() == 2, std::string(kGolden) +
                                    " is missing or malformed: write it with "
                                    "GE_GOLDEN_WRITE=1 on a release build");
    for (const auto& row : rows) {
      if (row.size() != 2) continue;
      const auto at = got.find(static_cast<int>(row[0]));
      if (at == got.end()) continue;  // the ten minutes, on a debug build
      CHECK_MSG(at->second == row[1],
                "the match moved off its golden bits at " + std::to_string(at->first) +
                    " frames: if the bots, the mod or the server changed on purpose, rewrite with "
                    "GE_GOLDEN_WRITE=1 on a release build and say why in the PR");
    }
  }

  if (!kFull) return;
  for (const la::PeopleMiss& m : la::out_of_people(ten.read)) {
    const std::string_view name = m.band->metric;
    bool own = false;
    for (const Own& o : kOwn) own |= name == o.metric && m.value >= o.lo && m.value <= o.hi;
    CHECK_MSG(own,
              "the bots' hand is not a person's: " + std::string(name) + " " +
                  std::to_string(m.value) + ", people " + std::to_string(m.band->lo) + " to " +
                  std::to_string(m.band->hi) + " (" + m.band->because +
                  "); read it by who turns the view: labs se-team --minutes=10, team.hand.by.*");
  }
}
