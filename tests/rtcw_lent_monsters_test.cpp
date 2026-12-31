// The enemies Return to Castle Wolfenstein lends the other classic games
// (games/rtcw/server/rtcw_lent_monsters.hpp): its row of the module table hands over every name the
// monsters' table asks for, each row is whole, its numbers are its own tables', and each mind
// (rtcw_lent_minds.hpp) does what its kind does: waits, fires in bursts, reloads, hides, holds up
// its shield, leaps.
//
// ge:summary Tests the enemies this game lends against its own tables, and how each one decides
// ge:keywords test rtcw rtcw_lent_monsters lent-monsters lends_monsters cr_monsters lent-minds
// ge:skill shooter classic testing
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "check.hpp"
#include "core/prng.hpp"
#include "shooters_edge/classic/lent_monsters.hpp"
#include "shooters_edge/classic/lent_monsters_play.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_cast_table.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_charges.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_shots.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_lent_minds.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_lent_monsters.hpp"
#include "shooters_edge/profiles/remix_monsters.hpp"
#include "shooters_edge/server/game_module.hpp"

namespace gc = ge::classic;
namespace pf = shooters_edge::profiles;
namespace sv = shooters_edge::server;

namespace {

const gc::LentMonster& kind(std::string_view name) {
  static const gc::LentMonster kNone;
  const gc::LentMonster* k = gc::lent_monster(sv::rtcw_lent_monsters(), name);
  CHECK_MSG(k != nullptr, std::string(name));
  return k != nullptr ? *k : kNone;
}

float half(void*) { return 0.5f; }
float low(void*) { return 0.01f; }
constexpr gc::LentRoll kHalf{half}, kLow{low};

// He stands in the open, in its sights, `dist` off, and it has been awake a while.
gc::LentSense in_view(const gc::LentMonster& k, float dist) {
  gc::LentSense s;
  s.time = 10;
  s.awake_s = 5;
  s.health = s.full = k.health[1];
  s.dist = dist;
  s.rested_s = 1;
  s.sees = s.clear = true;
  return s;
}
gc::LentChoice asks(const gc::LentMonster& k, const gc::LentSense& s, gc::LentMemory& m,
                    const gc::LentRoll& roll = kHalf) {
  return gc::lent_decides(k, s, m, roll);
}
bool fires(const gc::LentChoice& c, int attack) {
  return c.what == gc::LentDo::attack && c.attack == attack;
}

// A flat field with him standing still in it, for one monster's own think.
struct Field {
  const gc::LentMonster& k;
  float dist, clock = 1;
  ge::core::Rng rng{7};
  std::array<int, 4> struck{};
  bool out_of_reach = false;

  static float draw(void* of) { return float(ge::core::next(static_cast<Field*>(of)->rng)); }
  float now() const { return clock; }
  gc::LentRoll roll() { return {draw, this}; }
  bool sense(gc::LentSense& s) const {
    s.health = s.full = k.health[1];
    s.dist = dist;
    s.sees = s.clear = true;
    return true;
  }
  void face(float) {}
  bool go(float step) {
    dist = std::max(33.0f, dist - step);
    return true;
  }
  bool aside(float, int) { return true; }
  bool back(float step) {
    dist += step;
    return true;
  }
  gc::LentCover hide(float) { return gc::LentCover::none; }
  void show(int) {}
  void say(std::string_view) {}
  void strike(const gc::LentAttack& a, int, float, float) {
    const auto at = static_cast<size_t>(&a - k.attacks.data());
    ++struck[at];
    if (a.moves <= 0 && a.reach > 0 && dist > a.reach + 1) out_of_reach = true;
  }
};

}  // namespace

TEST(rtcw_lent_monsters_name_every_part_and_are_whole) {
  const sv::GameModule* m = sv::game_module("rtcw");
  CHECK(m != nullptr && m->lends_monsters == &sv::rtcw_lent_monsters());
  for (const gc::PlaysPart& row : pf::kRtcwMonsterParts) kind(row.classname);
  for (const gc::LentMonster& k : sv::rtcw_lent_monsters().kinds) {
    const std::string name(k.name);
    CHECK_MSG(gc::lent_fault(k).empty(), name + ": " + std::string(gc::lent_fault(k)));
    CHECK_MSG(sv::rtcw_lent_way(k.name) != nullptr, name);
    CHECK_MSG(k.mind != nullptr && k.notices == &sv::rtcw_lent_notices &&
                  k.struck == &sv::rtcw_lent_struck,
              name);
    for (const gc::LentAttack& a : k.attacks)
      CHECK_MSG(!a.death.empty() || (a.damage <= 0 && a.splash <= 0), name);
  }
  CHECK(sv::rtcw_lent_way("ai_helga") == nullptr);
}

TEST(rtcw_lent_monsters_carry_their_own_games_numbers) {
  using A = gc::RtcwCastAttribute;
  for (const gc::LentMonster& k : sv::rtcw_lent_monsters().kinds) {
    const sv::RtcwLentWay& w = *sv::rtcw_lent_way(k.name);
    const gc::RtcwCastRow& row = gc::rtcw_cast_row(w.character);
    const auto trait = [&](A a) { return row.attributes[static_cast<size_t>(a)]; };
    CHECK(k.run_speed == trait(A::kRunningSpeed));
    CHECK(k.walk_speed == trait(A::kWalkingSpeed));
    CHECK(k.turn == trait(A::kYawSpeed));
    CHECK((k.maxs[0] > 16) == row.large);
    if (w.weapon == 0) continue;
    const gc::LentAttack& a = k.attacks[0];
    CHECK(a.damage == float(gc::rtcw_sp_round_damage(*gc::rtcw_sp_gun(w.weapon), true)));
    CHECK(a.strike == gc::LentStrike::rounds);
  }
  const auto load = gc::rtcw_sp_load(*gc::rtcw_sp_charge(gc::kRtcwWeaponPanzerfaust), true);
  for (const std::string_view name : {"ai_protosoldier", "ai_supersoldier"}) {
    CHECK(kind(name).attacks[1].splash == float(load.blast));
    CHECK(kind(name).attacks[1].speed == load.speed);
  }
}

TEST(rtcw_lent_gunman_waits_fires_reloads_and_hides) {
  const gc::LentMonster& k = kind("ai_soldier");
  gc::LentMemory m;
  gc::LentSense s = in_view(k, 500);
  s.awake_s = 0.2f;
  CHECK(asks(k, s, m).what == gc::LentDo::hold);  // it has only just seen him
  s.awake_s = 1;
  const gc::LentChoice first = asks(k, s, m);
  CHECK(fires(first, 0) && first.shots >= 4);
  s.time += 5;
  const gc::LentChoice later = asks(k, s, m);
  CHECK(later.spread < first.spread);  // its aim steadied

  int rounds = first.shots + later.shots, bursts = 0;
  gc::LentChoice c = later;
  while (bursts++ < 20 && c.what == gc::LentDo::attack) {
    s.time += 1;
    c = asks(k, s, m);
    if (fires(c, 0)) rounds += c.shots;
  }
  CHECK(rounds == gc::rtcw_sp_weapon(gc::kRtcwWeaponMp40).clip_most);  // no round it did not have
  CHECK(c.what == gc::LentDo::hide);
  s.time += 5;
  CHECK(fires(asks(k, s, m), 0));

  s.health = 10;
  s.hurt = 20;
  CHECK(asks(k, s, m).what == gc::LentDo::hide);
  s.blocked = true;
  CHECK(asks(k, s, m).what != gc::LentDo::hide);  // no cover: it fights on
}

TEST(rtcw_lent_gunmen_throw_and_kick_now_and_then) {
  for (const std::string_view name : {"ai_soldier", "ai_eliteguard"}) {
    const gc::LentMonster& k = kind(name);
    gc::LentMemory m;
    gc::LentSense s = in_view(k, 400);
    const gc::LentChoice c = asks(k, s, m, kLow);
    CHECK(fires(c, 1) && c.harm < 1);
    s.time += 1;
    CHECK(!fires(asks(k, s, m, kLow), 1));  // not so soon again
    s.time += 6;
    CHECK(fires(asks(k, s, m, kLow), 1));
  }
  const gc::LentMonster& guard = kind("ai_blackguard");
  gc::LentMemory m;
  CHECK(fires(asks(guard, in_view(guard, 70), m, kLow), 1));
  CHECK(!fires(asks(guard, in_view(guard, 400), m, kLow), 1));
  const gc::LentMonster& sniper = kind("ai_sniper");
  CHECK(asks(sniper, in_view(sniper, 200), m).what == gc::LentDo::back);
}

TEST(rtcw_lent_giants_and_burners_walk_on) {
  const gc::LentMonster& giant = kind("ai_supersoldier");
  gc::LentMemory m;
  gc::LentSense s = in_view(giant, 1500);
  CHECK(fires(asks(giant, s, m, kLow), 1));  // his rocket
  s.time += 1;
  CHECK(fires(asks(giant, s, m, kLow), 0));
  s.dist = 400;
  CHECK(fires(asks(giant, s, m, kLow), 2));  // near enough for his tesla
  const gc::LentMonster& burner = kind("ai_venom");
  gc::LentMemory n;
  CHECK(asks(burner, in_view(burner, 900), n).what == gc::LentDo::hunt);
  CHECK(fires(asks(burner, in_view(burner, 300), n), 0));
}

TEST(rtcw_lent_dead_claw_near_and_call_from_afar) {
  const gc::LentMonster& zombie = kind("ai_zombie");
  CHECK(zombie.side == 1);  // the dead leave each other be, and turn on the living
  CHECK(kind("ai_warzombie").side == 1);
  CHECK(kind("ai_soldier").side == 0);
  gc::LentMemory m;
  const gc::LentChoice far = asks(zombie, in_view(zombie, 900), m);
  CHECK(fires(far, 3) && far.shots == 3);
  CHECK(asks(zombie, in_view(zombie, 900), m).what == gc::LentDo::hunt);  // not again at once
  const gc::LentChoice near = asks(zombie, in_view(zombie, 60), m);
  CHECK(near.what == gc::LentDo::attack && near.attack < 3);
  CHECK(zombie.rises == 1);
}

TEST(rtcw_lent_loper_leaps_far_and_shocks_near) {
  const gc::LentMonster& k = kind("ai_loper");
  gc::LentMemory m;
  gc::LentSense s = in_view(k, 400);
  CHECK(fires(asks(k, s, m), 0));
  s.dist = 100;
  CHECK(fires(asks(k, s, m), 1));
  CHECK(!fires(asks(k, s, m), 1));
  s.dist = 400;
  CHECK(!fires(asks(k, s, m), 0));
  s.time += 5;
  CHECK(fires(asks(k, s, m), 0));
}

TEST(rtcw_lent_blows_are_taken_as_in_their_own_game) {
  using H = gc::LentHarm;
  struct Case {
    std::string_view name;
    H harm;
    float turned;
    int16_t doing;
    float share;
  };
  constexpr Case kCases[] = {
      {"ai_soldier", H::fire, 0, -1, 1},       {"ai_venom", H::fire, 0, -1, 0},
      {"ai_venom", H::arc, 0, -1, 1},          {"ai_supersoldier", H::arc, 0, -1, 0},
      {"ai_supersoldier", H::blade, 0, -1, 0}, {"ai_supersoldier", H::shot, 0, -1, 1},
      {"ai_warzombie", H::shot, 10, 3, 0},     {"ai_warzombie", H::shot, 120, 3, 1},
      {"ai_warzombie", H::shot, 10, 0, 1},     {"ai_warzombie", H::blast, 10, 3, 1},
  };
  for (const Case& c : kCases) {
    gc::LentMemory m;
    const gc::LentBlow b{
        .harm = c.harm, .points = 10, .turned = c.turned, .health = 100, .doing_attack = c.doing};
    const gc::LentMonster& k = kind(c.name);
    CHECK_MSG(sv::rtcw_lent_struck(k, b, m, kHalf).share == c.share, std::string(c.name));
  }
  // Small hits add up to a flinch, and are worked off while it is left alone.
  const gc::LentMonster& k = kind("ai_soldier");
  const gc::LentBlow hit{.harm = H::shot, .points = 10, .health = 40};
  gc::LentMemory m;
  CHECK(!sv::rtcw_lent_struck(k, hit, m, kHalf).flinches);
  CHECK(!sv::rtcw_lent_struck(k, hit, m, kHalf).flinches);
  CHECK(sv::rtcw_lent_struck(k, hit, m, kHalf).flinches);
  gc::LentMemory rested;
  gc::LentSense s = in_view(k, 500);
  asks(k, s, rested);
  sv::rtcw_lent_struck(k, hit, rested, kHalf);
  sv::rtcw_lent_struck(k, hit, rested, kHalf);
  s.time += 5;
  asks(k, s, rested);
  CHECK(!sv::rtcw_lent_struck(k, hit, rested, kHalf).flinches);
}

TEST(rtcw_lent_monsters_notice_by_sight_and_by_sound) {
  const gc::LentMonster& k = kind("ai_soldier");
  const auto notices = [&](float dist, float turned, bool clear, bool fired) {
    return sv::rtcw_lent_notices(
        k, {.dist = dist, .turned = turned, .clear = clear, .fired = fired}, kHalf);
  };
  CHECK(notices(1500, 30, true, false));
  CHECK(!notices(1500, 90, true, false));
  CHECK(!notices(300, 0, false, false));
  CHECK(notices(300, 180, false, true));
  CHECK(!notices(1500, 180, false, true));
}

TEST(rtcw_lent_monsters_fight_whoever_stands_there) {
  for (const gc::LentMonster& k : sv::rtcw_lent_monsters().kinds) {
    for (const float from : {60.0f, 350.0f, 1500.0f}) {
      Field f{k, from};
      gc::LentLife l;
      gc::lent_wakes(l, f.clock, k.health[1]);
      for (int i = 0; i < 400; ++i) {
        gc::lent_think(k, l, f);
        f.clock += gc::kLentThink;
      }
      const std::string where = std::string(k.name) + " from " + std::to_string(int(from));
      int all = 0;
      for (const int n : f.struck) all += n;
      CHECK_MSG(all >= 5, where + " struck " + std::to_string(all) + " times in 40 s");
      CHECK_MSG(!f.out_of_reach, where + " struck past its reach");
    }
  }
}
