// How things act (kits/gen1/cast.hpp), how monsters think (monster.hpp) and what they throw
// (missile.hpp), on the two rooms of write.hpp: the west one 256 wide at 0, the east one at 16. The
// draws are checked by where the list of chance stands afterwards, since a draw too many parts a
// recording from its game.
//
// ge:summary Tests states and their actions, a monster's look, chase and ways, a missile thrown
// ge:keywords test gen1 monster state action look wake chase way strike shoot odds missile throw
// ge:skill gen1 testing
#include <array>
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "gen1/missile.hpp"
#include "gen1/monster.hpp"
#include "gen1/write.hpp"

namespace g1 = ge::gen1;
using g1::Body;
using g1::Cast;
using g1::Fixed;
using g1::from_units;
using g1::kNone;
using g1::Way;

namespace {

constexpr g1::Turn kEastward{0}, kWestward = ge::core::kHalfTurn;
constexpr uint32_t kEighth = ge::core::kQuarterTurn.raw / 2;

enum Kinds : uint8_t { kPlayer, kHound, kGunner, kBall };
enum States : uint8_t { kStand, kWalk, kBite, kShoot, kFly, kBurst, kBlink, kAfterBlink, kTurned };
enum Sounds : uint8_t {
  kNoSound,
  kGrowl,
  kGrowls = 3,
  kSnap = kGrowl + kGrowls,
  kPant,
  kThrow,
  kBang
};

void become_turned(Cast& cast, Body& body) { g1::enter_state(cast, body, kTurned); }

const std::array<g1::State, 9> kStates{{
    {.ticks = 10, .next = kStand, .act = g1::look},
    {.ticks = 4, .next = kWalk, .act = g1::chase},
    {.ticks = 8, .next = kWalk, .act = g1::face_target},
    {.ticks = 9, .next = kWalk, .act = g1::face_target},
    {.ticks = 4, .next = kFly},
    {.ticks = 6, .next = kNone},
    {.ticks = 0, .next = kAfterBlink},
    {.ticks = 0, .next = kStand, .act = become_turned},
    {.ticks = 7, .next = kNone},
}};

std::vector<g1::Kind> kinds() {
  constexpr uint32_t kAlive = g1::kSolid | g1::kShootable;
  std::vector<g1::Kind> all(4);
  for (g1::Kind& k : all) {
    k.health = 100;
    k.radius = from_units(16);
    k.height = from_units(56);
    k.flags = kAlive;
    k.first = kStand;
    k.walk = kWalk;
    k.speed = 8;
  }
  all[kPlayer].first = kNone;
  all[kHound].strike = kBite;
  all[kHound].strike_sound = kSnap;
  all[kGunner].shoot = kShoot;
  all[kGunner].wake_sound = kGrowl;
  all[kGunner].wake_sounds = kGrowls;
  all[kBall].flags = g1::kMissile | g1::kOffGrid | g1::kFallsOff | g1::kWeightless;
  all[kBall].radius = from_units(6);
  all[kBall].height = from_units(8);
  all[kBall].speed = 10;
  all[kBall].first = kFly;
  all[kBall].die = kBurst;
  all[kBall].wake_sound = kThrow;
  all[kBall].burst_sound = kBang;
  return all;
}

struct Scene {
  g1::Level level;
  g1::Chance chance;
  g1::Noise noise;
  std::vector<g1::Actor> turns;
  std::vector<g1::Kind> all = kinds();
  Cast cast;
  std::vector<int> sounds, used;
  bool line_opens = false;

  Scene() {
    g1::Map map;
    std::string error;
    CHECK_MSG(
        g1::read_map(g1::map_lumps(g1::write_map(g1::sample_map())), "TEST", "SKY", &map, &error),
        error);
    for (uint8_t& bits : map.sight) bits = 0;
    level = g1::make_level(std::move(map));
    cast.level = &level;
    cast.chance = &chance;
    cast.noise = &noise;
    cast.turns = &turns;
    cast.kinds = all;
    cast.states = kStates;
    cast.game = this;
    cast.sound = [](void* game, const Body&, int sound, bool) {
      self(game).sounds.push_back(sound);
    };
    cast.use_line = [](void* game, int line, Body&) {
      self(game).used.push_back(line);
      return self(game).line_opens;
    };
    level.hooks.game = this;
    level.hooks.burst = [](void* game, g1::Level&, Body& b) {
      g1::burst_missile(self(game).cast, b);
    };
  }
  Scene(const Scene&) = delete;  // the hooks point here
  static Scene& self(void* game) { return *static_cast<Scene*>(game); }

  Body& put(int kind, int x, int y, g1::Turn facing = kEastward) {
    Body& b = g1::make_body(cast, kind, from_units(x), from_units(y));
    b.facing = facing;
    b.last_looked = 0;
    return b;
  }
  Body& put_player(int x, int y) {
    Body& b = put(kPlayer, x, y);
    b.player = 0;
    cast.players[0] = b.self;
    return b;
  }
  // Draws made since last asked.
  int draws() { return (chance.play_place() - std::exchange(asked_, chance.play_place())) & 255; }

 private:
  int asked_ = 0;
};

}  // namespace

TEST(a_thing_is_made_in_its_first_state_with_one_draw_and_no_action) {
  Scene s;
  Body& b = s.put(kHound, 64, 64);
  CHECK(s.draws() == 1 && b.state == kStand && b.ticks == 10 && b.way == Way::east);
  CHECK(b.reaction == 8 && b.health == 100 && b.target == kNone);
  CHECK(s.turns.size() == 1 && s.turns[0].kind == g1::kBodyTurn && s.turns[0].index == b.self);
  s.cast.no_reaction = true;
  CHECK(s.put(kHound, 128, 64).reaction == 0);
}

TEST(states_of_no_tics_are_passed_and_an_action_may_lead_elsewhere) {
  Scene s;
  Body& b = s.put(kHound, 64, 64);
  CHECK(g1::enter_state(s.cast, b, kBlink));
  CHECK(b.state == kTurned && b.ticks == 7);  // not on to the standing state the second one names
  for (int i = 0; i < 6; ++i) CHECK(g1::count_down(s.cast, b));
  CHECK(!g1::count_down(s.cast, b) && !b.live);
}

TEST(a_first_look_sees_ahead_and_near_and_not_behind) {
  struct Case {
    int x;
    g1::Turn facing;
    int last_looked;
    bool wakes;
  };
  // The player is at 128. Asked by the slot after his own, the round ends before it reaches him.
  for (const Case& c : {Case{40, kEastward, 0, true}, Case{40, kWestward, 0, false},
                        Case{64, kWestward, 0, true}, Case{63, kWestward, 0, false},
                        Case{40, kEastward, 1, false}, Case{40, kEastward, 2, true}}) {
    Scene s;
    Body& player = s.put_player(128, 64);
    Body& b = s.put(kHound, c.x, 64, c.facing);
    b.last_looked = c.last_looked;
    g1::look(s.cast, b);
    CHECK_MSG((b.state == kWalk) == c.wakes, std::to_string(c.x));
    CHECK(!c.wakes || b.target == player.self);
    CHECK(b.last_looked == 0);
  }
}

TEST(a_noise_wakes_all_but_one_in_ambush_who_does_not_see) {
  for (const bool ambush : {false, true}) {
    Scene s;
    Body& player = s.put_player(128, 64);
    Body& b = s.put(kGunner, 40, 64, kWestward);
    if (ambush) b.flags |= g1::kAmbush;
    for (uint8_t& bits : s.level.map.sight) bits = 255;  // nobody sees anybody
    g1::look(s.cast, b);
    CHECK(b.state == kStand && b.target == kNone);
    g1::spread_noise(s.level, s.noise, player.room, player.self);
    s.draws();
    g1::look(s.cast, b);
    CHECK((b.state == kWalk) == !ambush && b.target == player.self);
    CHECK(ambush ? s.sounds.empty() && s.draws() == 0
                 : !s.sounds.empty() && s.sounds[0] >= kGrowl && s.sounds[0] < kGrowl + kGrowls);
  }
}

TEST(a_walk_turns_an_eighth_a_step_and_goes_its_way) {
  Scene s;
  Body& player = s.put_player(200, 200);
  Body& b = s.put(kGunner, 64, 64, kWestward);
  b.target = player.self;
  b.way = Way::north_east;
  b.steps = 5;
  s.draws();
  g1::chase(s.cast, b);
  CHECK(b.facing.raw == kWestward.raw - kEighth && b.steps == 4 && b.reaction == 7);
  CHECK(b.x == from_units(64) + Fixed{8 * 47000} && b.y == b.x);
  CHECK(s.draws() == 0);  // no idle sound, and a shot is asked for only with no steps left
  b.way = Way::south;
  b.facing = kEastward + ge::core::kQuarterTurn;  // right round: the way less than half goes
  g1::chase(s.cast, b);
  CHECK(b.facing.raw == ge::core::kQuarterTurn.raw + kEighth);
}

TEST(a_new_way_goes_straight_for_the_target_but_never_right_back) {
  Scene s;
  Body& player = s.put_player(200, 200);
  Body& b = s.put(kGunner, 100, 100);
  b.target = player.self;
  s.draws();
  g1::new_way(s.cast, b);
  CHECK(b.way == Way::north_east && s.draws() == 1);  // the steps alone
  b.way = Way::south_west;
  g1::new_way(s.cast, b);
  CHECK((b.way == Way::north || b.way == Way::east) && s.draws() == 2);  // and who goes first
  b.target = kNone;
  const Way way = b.way;
  g1::new_way(s.cast, b);
  CHECK(b.way == way && s.draws() == 0);
}

TEST(a_blocked_step_uses_the_line_and_stands_when_it_opens) {
  Scene s;
  s.level.map.form.lines[6].kind = 1;
  s.level.map.form.rooms[1].floor.height = from_units(64);  // the east is out of reach
  Body& b = s.put(kGunner, 236, 100);
  b.way = Way::east;
  CHECK(!g1::take_step(s.cast, b) && s.used == std::vector<int>{6} && b.way == Way::none);
  s.line_opens = true;
  b.way = Way::east;
  CHECK(g1::take_step(s.cast, b) && b.x == from_units(236) && b.way == Way::none);
  CHECK(!g1::take_step(s.cast, b));
}

TEST(it_strikes_within_reach_and_shoots_by_the_odds) {
  Scene s;
  Body& player = s.put_player(128, 64);
  Body& hound = s.put(kHound, 69, 64);  // 59 off: within 44 and his 16
  hound.target = player.self;
  CHECK(g1::near_enough(s.cast, hound));
  g1::chase(s.cast, hound);
  CHECK(hound.state == kBite && s.sounds == std::vector<int>{kSnap});
  Body& far = s.put(kHound, 68, 200);
  far.target = player.self;
  CHECK(!g1::near_enough(s.cast, far));

  Body& gunner = s.put(kGunner, 128, 200);
  gunner.target = player.self;
  s.draws();
  CHECK(!g1::wants_to_shoot(s.cast, gunner) && s.draws() == 0);  // not awake long enough
  gunner.flags |= g1::kJustHit;
  CHECK(g1::wants_to_shoot(s.cast, gunner) && s.draws() == 0 && !gunner.is(g1::kJustHit));
  gunner.reaction = 0;
  CHECK(g1::wants_to_shoot(s.cast, gunner) && s.draws() == 1);  // nearer than 192: always
  s.all[kGunner].counts_as = [](int) { return g1::kNever; };
  CHECK(!g1::wants_to_shoot(s.cast, gunner) && s.draws() == 0);
  s.all[kGunner].counts_as = nullptr;
  gunner.steps = 0;
  g1::chase(s.cast, gunner);
  CHECK(gunner.state == kShoot && gunner.is(g1::kJustShot));
  const Body before = gunner;
  g1::chase(s.cast, gunner);  // walks before the next
  CHECK(!gunner.is(g1::kJustShot) && (gunner.x != before.x || gunner.y != before.y));
}

TEST(with_its_target_dead_it_goes_back_to_waiting) {
  Scene s;
  Body& player = s.put_player(128, 64);
  Body& b = s.put(kGunner, 40, 64);
  b.target = player.self;
  b.threshold = 50;
  player.health = 0;
  player.flags &= ~g1::kShootable;
  g1::enter_state(s.cast, b, kWalk);
  CHECK(b.state == kStand && b.threshold == 0);
}

TEST(an_aim_at_one_half_unseen_strays) {
  Scene s;
  Body& player = s.put_player(128, 64);
  Body& b = s.put(kGunner, 40, 64, kWestward);
  b.target = player.self;
  b.flags |= g1::kAmbush;
  s.draws();
  g1::face_target(s.cast, b);
  CHECK(b.facing.raw == g1::angle_to(from_units(88), {}).raw && s.draws() == 0);
  CHECK(!b.is(g1::kAmbush));
  player.flags |= g1::kShadow;
  const g1::Turn straight = b.facing;
  g1::face_target(s.cast, b);
  CHECK(b.facing.raw != straight.raw && s.draws() == 2);
}

TEST(a_missile_starts_half_a_step_out_and_bursts_where_it_cannot) {
  Scene s;
  Body& player = s.put_player(200, 64);
  Body& b = s.put(kGunner, 40, 64);
  player.z = from_units(32);
  s.draws();
  Body& ball = g1::throw_missile(s.cast, b, player, kBall);
  CHECK(s.draws() == 2 && ball.target == b.self && ball.is(g1::kMissile));
  CHECK(ball.vx > from_units(9) && ball.vx <= from_units(10));
  CHECK(ball.vz == Fixed{from_units(32).raw / 16});  // 160 off at 10 a tic
  CHECK(ball.x == b.x + Fixed{ball.vx.raw >> 1} && ball.z == from_units(32) + from_units(1));
  CHECK(ball.ticks >= 1 && ball.ticks <= 4 && s.sounds == std::vector<int>{kThrow});

  Body& close = s.put(kGunner, 18, 128, kWestward);
  close.x = from_units(8);
  Body& wall = s.put(kPlayer, 64, 200);
  wall.x = from_units(-100);
  wall.y = close.y;
  Body& burst = g1::throw_missile(s.cast, close, wall, kBall);
  CHECK(burst.state == kBurst && !burst.is(g1::kMissile) && burst.vx.raw == 0);
  CHECK(s.sounds.back() == kBang);
}
