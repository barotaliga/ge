// The kit's run ahead (gen3/run_ahead.hpp) over a toy game that walks a line: its move keeps a
// count beside the state and raises an event a move, so a replay from the wrong place, a copy
// started from the wrong move and an event told twice each show in a number.
//
// ge:summary Test: the kit's run ahead over a toy game: replay, beside state, misses, puts, lifts
// ge:keywords test run-ahead prediction replay beside-state miss glide put lift-carries events
// ge:skill gen3 net testing
#include <array>
#include <cstdint>
#include <vector>

#include "check.hpp"
#include "gen3/run_ahead.hpp"

namespace gn = ge::gen3;
namespace sh = ge::shooter;

namespace {

struct ToyPlayer {
  int32_t command_time = 0, client = 0, ground_entity = -1, entity_flags = 0, event_sequence = 0;
  float origin[3] = {};
  int32_t events[4] = {}, event_parms[4] = {};
  bool watching = false;
};
struct ToyEntity {
  int32_t number = 0, solid = 0, model = 0;
  sh::Vec3f at, rate;
};
struct ToyCommand {
  int32_t server_time = 0;
  float walk = 0;
};
struct ToyTrace {
  bool all_solid = false, start_solid = false;
  float fraction = 1;
  int32_t entity = -1;
};
struct ToySnap {
  bool valid = true;
  int32_t message = 1, server_time = 1000;
  int entity_count = 0;
  ToyPlayer player;
};
struct ToyStream {
  ToySnap newest;
  std::array<ToyEntity, 4> entities;
  const ToyEntity& entity(const ToySnap&, int i) const { return entities[size_t(i)]; }
};
struct ToyEnd {
  gn::ClientStage stage = gn::ClientStage::active;
  ToyStream stream;
  std::array<ToyCommand, gn::kMovesHeld> moves = {};
  int32_t move_number = 0;
};
struct ToyAhead;

struct ToyGame {
  using PlayerState = ToyPlayer;
  struct Beside {
    int32_t moves = 0;
  };
  using Trace = ToyTrace;
  [[maybe_unused]] static constexpr int32_t kEntityNone = -1, kEntityWorld = 1022,
                                            kSolidBrushModel = 0xffffff, kPutMark = 4;
  static gn::Path place_path(const ToyEntity& e) {
    return {e.rate == sh::Vec3f{} ? gn::PathKind::still : gn::PathKind::linear, 1000, 0, e.at,
            e.rate};
  }
  static gn::Path turn_path(const ToyEntity&) { return {}; }
  static bool ready(const ToyAhead&) { return true; }
  static bool runs_on(const ToyPlayer& ps) { return !ps.watching; }
  static void move(ToyAhead&, const ToyEnd&, const ToySnap&, ToyPlayer& ps, Beside& beside,
                   const ToyCommand& cmd) {
    ps.command_time = cmd.server_time;
    ps.origin[0] += cmd.walk;
    beside.moves++;
    ps.events[ps.event_sequence & 3] = 7;
    ps.event_parms[ps.event_sequence & 3] = cmd.server_time;
    ps.event_sequence++;
  }
};
struct ToyAhead : gn::RunAhead<ToyGame> {};

struct Play {
  ToyEnd end;
  ToyAhead p;
  sh::Vec3f drawn;
  void walk(float by) {
    end.move_number++;
    end.moves[size_t(end.move_number & (gn::kMovesHeld - 1))] = {1000 + 10 * end.move_number, by};
  }
  // The server's answer: the player after its first `n` moves, `off` from where they lead.
  void answer(int32_t n, float walked, float off = 0) {
    ToySnap& s = end.stream.newest;
    s.message++;
    s.player.command_time = 1000 + 10 * n;
    s.player.origin[0] = walked + off;
    s.player.event_sequence = n;
  }
  bool step(double dt = 0.01) { return gn::run_ahead_step<ToyGame>(p, end, dt, drawn); }
};

}  // namespace

TEST(unanswered_moves_are_replayed_from_the_answer_with_what_the_move_keeps_beside) {
  Play g;
  for (int i = 0; i < 5; i++) g.walk(2);
  CHECK(g.step() && g.p.predicted && g.p.replayed == 5);
  CHECK(g.drawn.x == 10 && g.p.beside.moves == 5);
  // The same moves again: the count starts over from the snapshot's own, never from the last run.
  CHECK(g.step() && g.p.beside.moves == 5);
  g.answer(3, 6);
  g.walk(2);
  CHECK(g.step() && g.p.replayed == 3 && g.drawn.x == 12);
  CHECK_MSG(g.p.beside.moves == 6, std::to_string(g.p.beside.moves));
  CHECK(g.p.answers == 1 && g.p.misses == 0);
}

TEST(each_event_is_told_once_and_as_many_as_the_state_holds) {
  Play g;
  for (int i = 0; i < 3; i++) g.walk(1);
  CHECK(g.step() && g.p.events.size() == 3 && g.p.events[2].parm == 1030);
  CHECK(g.step() && g.p.events.empty());
  g.walk(1);
  CHECK(g.step() && g.p.events.size() == 1 && g.p.events[0].parm == 1040);
  // Six at once: the state holds the last four.
  for (int i = 0; i < 6; i++) g.walk(1);
  CHECK(g.step() && g.p.events.size() == 4 && g.p.events[0].parm == 1070);
}

TEST(a_miss_glides_to_the_answer_and_one_inside_the_glide_adds_to_what_is_left) {
  Play g;
  for (int i = 0; i < 4; i++) g.walk(1);
  g.step();
  g.answer(1, 1, -8);
  g.step();
  CHECK(g.p.misses == 1 && g.p.miss_units == 8);
  CHECK(g.p.state.origin[0] == -4 && g.drawn.x == 4);  // drawn where the guess was
  g.step(0.05);
  CHECK_MSG(g.drawn.x > -0.01f && g.drawn.x < 0.01f, std::to_string(g.drawn.x));
  g.answer(2, 2, -10);  // two further back, half the glide still to go
  g.step(0);
  CHECK_MSG(g.p.misses == 2 && g.drawn.x > -0.01f && g.drawn.x < 0.01f, std::to_string(g.drawn.x));
  g.step(0.2);
  CHECK(g.drawn.x == -6);
}

// A round's end: the player's clock stops while snapshots go on, and moves him to where the scores
// are read. The guess of the last move he ran is held against the first answer only.
TEST(a_player_whose_clock_stands_still_is_weighed_once) {
  Play g;
  for (int i = 0; i < 4; i++) g.walk(1);
  g.step();
  g.answer(2, 2);
  g.step();
  CHECK(g.p.answers == 1 && g.p.misses == 0);
  g.end.stream.newest.player.watching = true;
  for (int i = 0; i < 5; i++) {
    g.answer(2, 2, 300);
    g.step();
    CHECK(g.drawn.x == 302);  // there at once, nothing glided
  }
  CHECK_MSG(g.p.answers == 1 && g.p.misses == 0, std::to_string(g.p.misses));
  // The clock on again: the next answer is weighed as ever.
  g.end.stream.newest.player.watching = false;
  g.answer(2, 2);
  g.step();
  g.answer(3, 3, -8);
  g.step();
  CHECK(g.p.answers == 2 && g.p.misses == 1);
}

TEST(a_player_the_server_put_elsewhere_is_there_at_once) {
  Play g;
  for (int i = 0; i < 4; i++) g.walk(1);
  g.step();
  g.answer(2, 2, 500);
  g.end.stream.newest.player.entity_flags = ToyGame::kPutMark;
  g.step();
  CHECK(g.p.puts == 1 && g.p.misses == 0 && g.drawn.x == 504);
}

TEST(a_lift_stood_on_carries_and_its_answer_is_no_miss) {
  Play g;
  gn::SolidWorld<ToyGame> solids;
  g.p.solids = &solids;
  ToySnap& s = g.end.stream.newest;
  g.end.stream.entities[0] = {60, ToyGame::kSolidBrushModel, 3, {0, 0, 0}, {0, 0, 100}};
  g.end.stream.entities[1] = {5, 15 | 24 << 8 | 64 << 16, 0, {40, 0, 0}, {}};
  s.entity_count = 2;
  s.player.ground_entity = 60;
  for (int i = 0; i < 5; i++) g.walk(1);
  g.step();
  CHECK(g.drawn.z > 4.99f && g.drawn.z < 5.01f);  // 50 ms up at 100 a second
  CHECK(solids.solids.size() == 2 && solids.solids[1].mins.z == -24 &&
        solids.solids[1].maxs.z == 32);
  g.answer(1, 1, 3);
  g.step();
  CHECK(g.p.misses == 0 && g.drawn.x == 8);
}

TEST(a_watched_player_the_switch_off_and_a_lost_oldest_move_draw_the_snapshot) {
  Play g;
  g.walk(3);
  g.end.stream.newest.player.watching = true;
  CHECK(g.step() && !g.p.predicted && g.drawn.x == 0);
  g.end.stream.newest.player.watching = false;
  g.p.off = true;
  CHECK(g.step() && !g.p.predicted && g.drawn.x == 0);
  g.p.off = false;
  CHECK(g.step() && g.p.predicted && g.drawn.x == 3);
  for (int i = 0; i < gn::kMovesHeld; i++) g.walk(3);
  CHECK(g.step() && !g.p.predicted && g.drawn.x == 0);
}
