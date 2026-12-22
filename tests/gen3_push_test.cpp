// The kit's mover push (gen3/push.hpp) over a toy game of boxes in an empty world: a rider
// carried up with its view turned, a rider a wall meets stopping the lift or, when the game asks,
// found a spot round its landing, a rider on a tilting deck kept by its capsule, a shove stopped by
// a wall and put back, a crushing pusher that never stops, a pusher that carries only its riders,
// and a team whose stopped part costs every part the frame.
//
// ge:summary Test: the mover push over a toy game: carried, left, searched, stopped, crushed, teams
// ge:keywords test mover-push push_part push_team carry put-back crush mover-stop push-search
// ge:keywords tilting-floor
// ge:skill gen3 shooter testing
#include <cstdint>
#include <vector>

#include "check.hpp"
#include "gen3/push.hpp"
#include "gen3/space_impl.hpp"

namespace gn = ge::gen3;
namespace sh = ge::shooter;

namespace {

struct ToyEnt {
  struct {
    bool linked = false, brush_model = false;
    int32_t link_count = 0, contents = 0, owner = -1;
    sh::Vec3f mins{}, maxs{}, absmin{}, absmax{}, origin{}, angles{};
  } r;
  struct {
    int32_t number = 0, model = 0, solid = 0;
  } s;
};

struct ToyTrace {
  bool all_solid = false, start_solid = false;
  float fraction = 1;
  sh::Vec3f end{}, normal{};
  int32_t contents = 0, entity = -1;
};

struct ToyGame {
  using Ent = ToyEnt;
  using Trace = ToyTrace;
  static constexpr int kMaxEntities = 8;
  static constexpr int kEntityNone = -1;
  static constexpr int kEntityWorld = 7;
  static constexpr int32_t kBody = 2, kSolid = 1, kSolidBrushModel = 0xffffff;
  static sh::Vec3f sent_origin(const ToyEnt& e) { return e.r.origin; }
  static sh::Vec3f sent_angles(const ToyEnt& e) { return e.r.angles; }
};

gn::Collide<ToyTrace> empty_world() {
  gn::Collide<ToyTrace> c;
  c.bounds = [](void*, int32_t, sh::Vec3f& mins, sh::Vec3f& maxs) {
    mins = {-1024, -1024, -1024};
    maxs = {1024, 1024, 1024};
  };
  c.sweep = [](void*, sh::Vec3f, sh::Vec3f end, sh::Vec3f, sh::Vec3f, int32_t, sh::Vec3f, sh::Vec3f,
               int32_t) {
    ToyTrace t;
    t.end = end;
    return t;
  };
  c.sweep_box = gn::sweep_box<ToyGame>;
  c.contents = [](void*, sh::Vec3f, int32_t, sh::Vec3f, sh::Vec3f) { return int32_t{0}; };
  c.box_contents = gn::box_contents<ToyGame>;
  return c;
}

// The game's half: every entity a client (a view to turn), bodies pushable, the rest not.
struct ToyPushes {
  sh::Vec3f at[ToyGame::kMaxEntities] = {};
  int32_t ground[ToyGame::kMaxEntities] = {-1, -1, -1, -1, -1, -1, -1, -1};
  int32_t view[ToyGame::kMaxEntities] = {};
  bool body[ToyGame::kMaxEntities] = {};
  bool stop = false, crushing = false, search = false, round = false;
  std::vector<int32_t> crushed, lost;
  int32_t in_the_way = -1;
  int32_t chain[ToyGame::kMaxEntities] = {-1, -1, -1, -1, -1, -1, -1, -1};
  sh::Vec3f part_moves[ToyGame::kMaxEntities] = {};

  bool pushable(ToyEnt& check, const ToyEnt&, sh::Vec3f) const { return body[check.s.number]; }
  sh::Vec3f body_at(const ToyEnt& e) const { return at[e.s.number]; }
  void body_push(ToyEnt& e, sh::Vec3f move, sh::Vec3f shift) {
    at[e.s.number] = at[e.s.number] + move + shift;
  }
  void body_put(ToyEnt& e, sh::Vec3f to) { at[e.s.number] = to; }
  int32_t turn_view(ToyEnt& e, float yaw) {
    const int32_t was = view[e.s.number];
    view[e.s.number] += static_cast<int32_t>(yaw);
    return was;
  }
  void set_view_turn(ToyEnt& e, int32_t turn) { view[e.s.number] = turn; }
  static int32_t clip_mask(const ToyEnt&) { return ToyGame::kBody; }
  int32_t ground_of(const ToyEnt& e) const { return ground[e.s.number]; }
  void lose_ground(ToyEnt& e) { ground[e.s.number] = -1; }
  bool stops(const ToyEnt&) const { return stop; }
  bool crushes(const ToyEnt&) const { return crushing; }
  void crush(ToyEnt& victim, ToyEnt&) { crushed.push_back(victim.s.number); }
  static void fault(const char*) {}
  bool push_search() const { return search; }
  bool capsule(const ToyEnt&) const { return round; }
  int32_t next_part(const ToyEnt& e) const { return chain[e.s.number]; }
  void part_move(const ToyEnt& e, sh::Vec3f& move, sh::Vec3f& amove) const {
    move = part_moves[e.s.number];
    amove = {};
  }
  void lose_frame(ToyEnt& e) { lost.push_back(e.s.number); }
  void blocked(ToyEnt&, ToyEnt& obstacle) { in_the_way = obstacle.s.number; }
};

struct World {
  gn::Space<ToyGame> space;
  ToyEnt ents[ToyGame::kMaxEntities];
  ToyPushes game;
  World() {
    gn::space_clear(space, empty_world());
    for (int n = 0; n < ToyGame::kMaxEntities; ++n) ents[n].s.number = n;
  }
  ToyEnt& box(int n, sh::Vec3f origin, sh::Vec3f mins, sh::Vec3f maxs) {
    ToyEnt& e = ents[n];
    e.r.origin = origin;
    e.r.mins = mins;
    e.r.maxs = maxs;
    e.r.contents = ToyGame::kBody;
    game.at[n] = origin;
    gn::space_link(space, e);
    return e;
  }
  // A body 32 across and 56 high, standing 1 unit clear of what is below it.
  ToyEnt& body(int n, sh::Vec3f origin) {
    game.body[n] = true;
    return box(n, origin, {-16, -16, -24}, {16, 16, 32});
  }
  // A lift 128 across with its top at its origin.
  ToyEnt& lift(int n) { return box(n, {0, 0, 0}, {-64, -64, -8}, {64, 64, 0}); }
  gn::Push<ToyGame, ToyPushes> push() { return {space, ents, game}; }
};

}  // namespace

TEST(a_rider_is_carried_up_and_its_view_turns_with_the_lift) {
  World w;
  ToyEnt& lift = w.lift(1);
  w.body(2, {0, 0, 25});
  w.game.ground[2] = 1;
  auto push = w.push();
  CHECK(gn::push_part(push, lift, {0, 0, 8}, {0, 90, 0}));
  CHECK(w.game.at[2].x == 0 && w.game.at[2].y == 0 && w.game.at[2].z == 33);
  CHECK(w.game.view[2] == 90);
  CHECK(w.ents[2].r.origin.z == 33);
  CHECK(w.game.ground[2] == 1);
  CHECK(lift.r.origin.z == 8);
  CHECK(push.count == 1);
}

TEST(a_rider_a_wall_meets_stops_the_lift_unless_the_game_searches_round_it) {
  for (const bool search : {false, true}) {
    World w;
    w.game.search = search;
    ToyEnt& lift = w.lift(1);
    w.body(2, {0, 0, 25});
    w.game.ground[2] = 1;
    w.box(3, {0, 0, 0}, {14, -100, 58}, {100, 100, 100});  // 2 units into the rider's new place
    auto push = w.push();
    const bool moved = gn::push_part(push, lift, {0, 0, 8}, {0, 0, 0});
    CHECK(moved == search);
    if (!search) {
      // Its old place is inside the risen lift: it cannot stay either.
      CHECK(push.obstacle == 2);
      CHECK(w.game.at[2].x == 0 && w.game.at[2].y == 0 && w.game.at[2].z == 25);
    } else {
      // The first spot tried: level, 4 back in x, 4 back in y.
      CHECK(w.game.at[2].x == -4 && w.game.at[2].y == -4 && w.game.at[2].z == 33);
      CHECK(w.game.ground[2] == 1);
      CHECK(push.count == 1);
    }
  }
}

namespace {

// A deck without an edge, its top through its origin, rolled by `angles.z`: how far a body's
// lowest point along the deck's up is above it.
float above_deck(sh::Vec3f at, sh::Vec3f origin, sh::Vec3f angles, bool round) {
  const float turn[3] = {angles.x, angles.y, angles.z};
  const sh::Vec3f up = gn::view_axes(turn).up;
  const auto part = [](float v) { return v < 0 ? -v : v; };
  const float reach = round ? 16 + 8 * part(up.z) : 16 * part(up.x) + 16 * part(up.y) + 24 * up.z;
  return sh::dot(at - origin, up) - reach;
}

template <bool kRound>
ToyTrace meet_deck(void*, sh::Vec3f start, sh::Vec3f end, sh::Vec3f, sh::Vec3f, int32_t model,
                   sh::Vec3f origin, sh::Vec3f angles, int32_t) {
  ToyTrace t;
  t.end = end;
  t.start_solid = model != 0 && above_deck(start, origin, angles, kRound) < 0;
  if (t.start_solid) t.fraction = 0;
  return t;
}

}  // namespace

TEST(a_rider_stays_on_a_deck_that_tilts_when_it_is_tested_by_its_capsule) {
  for (const bool round : {false, true}) {
    World w;
    gn::Collide<ToyTrace> c = empty_world();
    c.sweep = meet_deck<false>;
    c.sweep_capsule = meet_deck<true>;
    gn::space_clear(w.space, c);
    w.game.round = round;
    ToyEnt& deck = w.ents[1];
    deck.r.brush_model = true;
    deck.s.model = 1;
    w.lift(1);
    w.body(2, {20, 30, 24.125f});
    w.game.ground[2] = 1;
    int carried = 0;
    const int frames = 60;  // three seconds: a ride along x, rolling 2 degrees each way
    for (int i = 0; i < frames; ++i) {
      const float roll = i % 40 < 10 || i % 40 >= 30 ? 0.2f : -0.2f;
      auto push = w.push();
      if (gn::push_part(push, deck, {5, 0, 0.5f}, {0, 0, roll}) && push.count == 1) ++carried;
    }
    if (round) {
      CHECK(carried == frames);
      CHECK(w.game.ground[2] == 1);
      const sh::Vec3f arm = w.game.at[2] - deck.r.origin;
      CHECK(arm.x > 19.9f && arm.x < 20.1f && arm.y > 29.5f && arm.y < 30.5f);
    } else {
      CHECK(carried < frames);
    }
  }
}

TEST(a_shove_into_a_wall_stops_the_part_and_puts_everything_back) {
  World w;
  ToyEnt& door = w.box(1, {0, 0, 0}, {-16, -64, -64}, {16, 64, 64});
  w.body(2, {36, 0, 0});                                   // 4 clear of the door's face
  w.box(3, {0, 0, 0}, {58, -100, -100}, {100, 100, 100});  // 6 clear of the body
  auto push = w.push();
  CHECK(!gn::push_part(push, door, {8, 0, 0}, {0, 0, 0}));
  CHECK(push.obstacle == 2);
  CHECK(w.game.at[2].x == 36);
  CHECK(w.game.view[2] == 0);
}

TEST(a_crushing_part_crushes_what_blocks_it_and_moves_on) {
  World w;
  w.game.crushing = true;
  ToyEnt& door = w.box(1, {0, 0, 0}, {-16, -64, -64}, {16, 64, 64});
  w.body(2, {36, 0, 0});
  w.box(3, {0, 0, 0}, {58, -100, -100}, {100, 100, 100});
  auto push = w.push();
  CHECK(gn::push_part(push, door, {8, 0, 0}, {0, 0, 0}));
  CHECK(w.game.crushed.size() == 1 && w.game.crushed[0] == 2);
  CHECK(door.r.origin.x == 8);
}

TEST(a_part_that_stops_at_what_it_meets_shoves_nothing) {
  World w;
  w.game.stop = true;
  ToyEnt& door = w.box(1, {0, 0, 0}, {-16, -64, -64}, {16, 64, 64});
  w.body(2, {36, 0, 0});
  auto push = w.push();
  CHECK(!gn::push_part(push, door, {8, 0, 0}, {0, 0, 0}));
  CHECK(push.obstacle == 2);
  CHECK(w.game.at[2].x == 36);
}

TEST(a_stopped_part_costs_its_whole_team_the_frame) {
  World w;
  ToyEnt& lead = w.lift(1);
  w.body(2, {0, 0, 25});
  w.game.ground[2] = 1;
  w.box(3, {300, 0, 0}, {-16, -64, -64}, {16, 64, 64});  // the second part, a door
  w.body(4, {336, 0, 0});
  w.box(5, {0, 0, 0}, {358, -100, -100}, {400, 100, 100});
  w.game.chain[1] = 3;
  w.game.part_moves[1] = {0, 0, 8};
  w.game.part_moves[3] = {8, 0, 0};
  auto push = w.push();
  CHECK(!gn::push_team(push, lead));
  CHECK(w.game.in_the_way == 4);
  CHECK(w.game.lost.size() == 2 && w.game.lost[0] == 1 && w.game.lost[1] == 3);
  CHECK(w.game.at[2].z == 25);  // the lead's rider put back too
}
