// The monster's mind (monster.hpp): looking and chasing, its ways, and its choice to attack.
//
// ge:summary The look, the chase, the eight ways tried in order, and the odds of a shot
// ge:keywords monster look chase new_way odds distance diagonal reaction threshold
// ge:skill gen1
// ge:test tests/gen1_monster_test.cpp
#include "gen1/monster.hpp"

#include <algorithm>
#include <utility>

#include "gen1/fit.hpp"
#include "gen1/sight.hpp"

namespace ge::gen1 {

namespace {

constexpr Fixed kNear = from_units(64);       // seen though behind
constexpr Fixed kAlongside = from_units(10);  // as good as straight north or east of it
constexpr int kStrikeReach = 44;              // past the target's half width
constexpr int kAlwaysShootsWithin = 64;
constexpr int kOnlyShootsBonus = 128;  // for one that cannot strike
constexpr int kLongestOdds = 200;      // of 256 against, however far
constexpr int kSwapOdds = 200;
constexpr int kIdleOdds = 3;
constexpr int kDiagonal = 47000;  // of 65536 along each axis
constexpr int kStray = 21;        // bits a difference of two draws is shifted
constexpr uint32_t kEighth = core::kHalfTurn.raw / 4;

constexpr int number(Way w) { return static_cast<int>(w); }
constexpr Way opposite(Way w) { return w == Way::none ? w : static_cast<Way>((number(w) + 4) % 8); }

bool can_be_shot(const Body* b) { return b != nullptr && b->is(kShootable); }

void wake(Cast& cast, Body& body) {
  const Kind& kind = cast.kind_of(body);
  if (kind.wake_sound != 0) {
    const int which = kind.wake_sounds > 1 ? cast.chance->play() % kind.wake_sounds : 0;
    cast.play(body, kind.wake_sound + which, kind.wakes_everywhere);
  }
  enter_state(cast, body, kind.walk);
}

bool is_behind(const Body& body, const Body& other) {
  const Turn aside = angle_to(other.x - body.x, other.y - body.y) - body.facing;
  return aside.raw > core::kQuarterTurn.raw && aside.raw < (-core::kQuarterTurn).raw;
}

// An eighth of a turn a step toward the way it walks.
void turn_to_way(Body& body) {
  if (body.way == Way::none) return;
  body.facing.raw -= body.facing.raw % kEighth;
  const uint32_t ahead = body.facing.raw - static_cast<uint32_t>(number(body.way)) * kEighth;
  if (ahead == 0) return;
  // Half a turn off goes the same way round as less than half does.
  body.facing.raw += ahead < core::kHalfTurn.raw ? 0 - kEighth : kEighth;
}

// A blocked step uses the lines it touched, the last one first.
bool opens_a_line(Cast& cast, Body& body) {
  const std::vector<int>& lines = cast.level->tried.lines;
  if (lines.empty()) return false;
  body.way = Way::none;
  bool used = false;
  for (size_t i = lines.size(); i-- > 0;) {
    if (cast.use_line != nullptr && cast.use_line(cast.game, lines[i], body)) used = true;
  }
  return used;
}

bool try_way(Cast& cast, Body& body, Way way) {
  body.way = way;
  if (!take_step(cast, body)) return false;
  body.steps = cast.chance->play() & 15;
  return true;
}

}  // namespace

void face_target(Cast& cast, Body& body) {
  const Body* target = cast.target_of(body);
  if (target == nullptr) return;
  body.flags &= ~kAmbush;
  body.facing = angle_to(target->x - body.x, target->y - body.y);
  if (!target->is(kShadow)) return;
  const int first = cast.chance->play();
  const int second = cast.chance->play();
  body.facing.raw += static_cast<uint32_t>(first - second) << kStray;
}

bool look_for_players(Cast& cast, Body& body, bool all_round) {
  constexpr int kTries = 2;
  const auto next = [](int slot) { return (slot + 1) % kMostPlayers; };
  if (std::ranges::count(cast.players, kNone) == kMostPlayers) return false;
  const int stop = (body.last_looked + kMostPlayers - 1) % kMostPlayers;
  for (int tries = 0;; body.last_looked = next(body.last_looked)) {
    const int player = cast.players[size_t(body.last_looked)];
    if (player == kNone) continue;
    // The slot before the first ends the round without being asked, even when it is the only one.
    if (tries++ == kTries || body.last_looked == stop) return false;
    const Body& seen = cast.level->bodies[size_t(player)];
    if (seen.health <= 0 || !sees(*cast.level, body, seen)) continue;
    if (!all_round && is_behind(body, seen) &&
        rough_distance(seen.x - body.x, seen.y - body.y) > kNear) {
      continue;
    }
    body.target = player;
    return true;
  }
}

void look(Cast& cast, Body& body) {
  body.threshold = 0;
  const int maker = cast.noise->heard_in(body.room);
  if (maker != kNone && cast.level->bodies[size_t(maker)].is(kShootable)) {
    const Body& heard = cast.level->bodies[size_t(maker)];
    body.target = maker;
    if (!body.is(kAmbush) || sees(*cast.level, body, heard)) return wake(cast, body);
  }
  if (look_for_players(cast, body, false)) wake(cast, body);
}

bool near_enough(Cast& cast, const Body& body) {
  const Body* target = cast.target_of(body);
  if (target == nullptr) return false;
  const Fixed reach = from_units(kStrikeReach) + cast.kind_of(*target).radius;
  return rough_distance(target->x - body.x, target->y - body.y) < reach &&
         sees(*cast.level, body, *target);
}

bool wants_to_shoot(Cast& cast, Body& body) {
  const Body* target = cast.target_of(body);
  if (target == nullptr || !sees(*cast.level, body, *target)) return false;
  if (body.is(kJustHit)) {
    body.flags &= ~kJustHit;
    return true;
  }
  if (body.reaction != 0) return false;
  const Kind& kind = cast.kind_of(body);
  Fixed away = rough_distance(body.x - target->x, body.y - target->y);
  away -= from_units(kAlwaysShootsWithin);
  if (kind.strike == kNone) away -= from_units(kOnlyShootsBonus);
  int distance = core::floor_of(away);
  if (kind.counts_as != nullptr) {
    distance = kind.counts_as(distance);
    if (distance == kNever) return false;
  }
  return cast.chance->play() >= std::min(distance, kLongestOdds);
}

bool take_step(Cast& cast, Body& body) {
  if (body.way == Way::none) return false;
  constexpr int kAlongX[] = {1, 1, 0, -1, -1, -1, 0, 1};
  constexpr int kAlongY[] = {0, 1, 1, 1, 0, -1, -1, -1};
  const int way = number(body.way);
  const int length = cast.kind_of(body).speed * (way % 2 == 0 ? core::kFixedOne.raw : kDiagonal);
  Level& level = *cast.level;
  if (move_to(level, body, body.x + Fixed{kAlongX[way] * length},
              body.y + Fixed{kAlongY[way] * length})) {
    body.flags &= ~kSteering;
    if (!body.is(kFloats)) body.z = body.floor;
    return true;
  }
  if (body.is(kFloats) && level.tried.height_fits) {
    constexpr Fixed kClimb = from_units(4);
    body.z += body.z < level.tried.floor ? kClimb : -kClimb;
    body.flags |= kSteering;
    return true;
  }
  return opens_a_line(cast, body);
}

void new_way(Cast& cast, Body& body) {
  const Body* target = cast.target_of(body);
  if (target == nullptr) return;
  const Way old = body.way, back = opposite(old);
  const Fixed dx = target->x - body.x, dy = target->y - body.y;
  Way first = dx > kAlongside ? Way::east : dx < -kAlongside ? Way::west : Way::none;
  Way second = dy < -kAlongside ? Way::south : dy > kAlongside ? Way::north : Way::none;

  if (first != Way::none && second != Way::none) {
    const Way between = dy.raw < 0 ? (dx.raw > 0 ? Way::south_east : Way::south_west)
                                   : (dx.raw > 0 ? Way::north_east : Way::north_west);
    if (between != back && try_way(cast, body, between)) return;
  }
  if (cast.chance->play() > kSwapOdds || size_of(dy) > size_of(dx)) std::swap(first, second);
  if (first == back) first = Way::none;
  if (second == back) second = Way::none;
  for (const Way way : {first, second, old}) {
    if (way != Way::none && try_way(cast, body, way)) return;
  }
  const bool rising = (cast.chance->play() & 1) != 0;
  for (int i = 0; i < 8; ++i) {
    const Way way = static_cast<Way>(rising ? i : 7 - i);
    if (way != back && try_way(cast, body, way)) return;
  }
  if (back != Way::none && try_way(cast, body, back)) return;
  body.way = Way::none;
}

void chase(Cast& cast, Body& body) {
  const Kind& kind = cast.kind_of(body);
  const Body* target = cast.target_of(body);
  if (body.reaction != 0) --body.reaction;
  if (body.threshold != 0) {
    body.threshold = target == nullptr || target->health <= 0 ? 0 : body.threshold - 1;
  }
  turn_to_way(body);
  if (!can_be_shot(target)) {
    if (!look_for_players(cast, body, true)) enter_state(cast, body, kind.first);
    return;
  }
  if (body.is(kJustShot)) {
    body.flags &= ~kJustShot;
    if (!cast.no_wait) new_way(cast, body);
    return;
  }
  if (kind.strike != kNone && near_enough(cast, body)) {
    cast.play(body, kind.strike_sound);
    enter_state(cast, body, kind.strike);
    return;
  }
  if (kind.shoot != kNone && (cast.no_wait || body.steps == 0) && wants_to_shoot(cast, body)) {
    enter_state(cast, body, kind.shoot);
    body.flags |= kJustShot;
    return;
  }
  if (cast.net_game && body.threshold == 0 && !sees(*cast.level, body, *target) &&
      look_for_players(cast, body, true)) {
    return;
  }
  if (--body.steps < 0 || !take_step(cast, body)) new_way(cast, body);
  if (kind.idle_sound != 0 && cast.chance->play() < kIdleOdds) cast.play(body, kind.idle_sound);
}

}  // namespace ge::gen1
