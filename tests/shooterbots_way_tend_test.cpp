// The breather between fights on the way through a map (bot/brain/way_tend.hpp): what an item is
// worth to him in seconds of walking. A health box is worth a long way to a man nearly dead, a few
// steps to one scratched and none to one whole; a gun he carries and ammunition he has are none.
//
// ge:summary Tests what health, guns and ammunition are worth fetching between fights
// ge:keywords test way_tend way_tend_worth breather heal campaign pickup
// ge:skill shooterbots bots testing
#include "bot/brain/way_tend.hpp"

#include "check.hpp"

namespace sb = ge::shooterbots;

namespace {

constexpr sb::BotWeapon kGuns[] = {
    {.bit = 1, .number = 2, .name = "sg", .ammo = 0, .cost = 1},
    {.bit = 2, .number = 4, .name = "ng", .ammo = 1, .cost = 1},
};

int ammo_of(sb::ItemKind kind) {
  return kind == sb::ItemKind::shells ? 0 : kind == sb::ItemKind::nails ? 1 : -1;
}

struct Man {
  sb::BotArsenal arsenal;
  sb::Stats now;
  Man() {
    arsenal.weapons = kGuns;
    arsenal.ammo_count = 2;
    arsenal.item_ammo = ammo_of;
    arsenal.short_of[0] = arsenal.short_of[1] = 20;
    now.arsenal = &arsenal;
    now.health = 100;
    now.items = 1;
    now.ammo[0] = 50;
  }
  double worth(sb::ItemKind kind, float amount = 25, int32_t weapon = 0) const {
    sb::ItemSpot it;
    it.kind = kind;
    it.amount = amount;
    it.weapon = weapon;
    return sb::way_tend_worth(it, now);
  }
};

}  // namespace

TEST(a_health_box_is_worth_more_of_a_walk_the_weaker_he_is) {
  Man m;
  CHECK(m.worth(sb::ItemKind::health) == 0);
  m.now.health = 90;
  CHECK(m.worth(sb::ItemKind::health) == 0);  // most of it wasted
  m.now.health = 70;
  const double hurt = m.worth(sb::ItemKind::health);
  m.now.health = 50;
  const double weak = m.worth(sb::ItemKind::health);
  m.now.health = 20;
  const double dying = m.worth(sb::ItemKind::health);
  CHECK(m.worth(sb::ItemKind::health, 2) < dying / 5);  // a vial: a few steps
  CHECK(hurt > 0);
  CHECK(weak > hurt);
  CHECK(dying > weak);
  m.now.armor = 150;
  m.now.armortype = 0.6f;
  CHECK(m.worth(sb::ItemKind::health) >= weak);  // armour over little health: weak all the same
}

TEST(a_gun_he_lacks_and_ammunition_he_is_short_of_are_worth_a_detour) {
  Man m;
  CHECK(m.worth(sb::ItemKind::weapon, 0, 2) > 0);
  CHECK(m.worth(sb::ItemKind::weapon, 0, 1) == 0);  // carried
  CHECK(m.worth(sb::ItemKind::shells) == 0);        // enough
  m.now.ammo[0] = 5;
  CHECK(m.worth(sb::ItemKind::shells) > 0);
  CHECK(m.worth(sb::ItemKind::nails) == 0);  // no gun fires them
}

TEST(an_item_he_sets_out_for_again_and_again_is_left) {
  sb::WayThrough w;
  w.tend_starts.assign(8, 0);
  int starts = 0;
  while (starts < 100 && sb::way_tend_start(w, 5)) starts++;
  CHECK(starts >= 4 && starts <= 12);
  CHECK(sb::way_tend_start(w, 3));  // another one's count is its own
}

TEST(an_item_he_falls_off_the_way_to_twice_is_left) {
  sb::WayThrough w;
  w.tend_falls.assign(8, 0);
  w.arm_left.assign(8, 0);
  const auto fall = [&](double t) {
    w.tend_last = 5;
    w.tend_last_at = t;
    sb::way_tend_fall(w, -200, t + 0.2);  // a step down is no fall
    sb::way_tend_fall(w, -600, t + 0.7);
    sb::way_tend_fall(w, -800, t + 1.2);  // the same one
  };
  fall(10);
  CHECK(w.arm_left[5] == 0);
  fall(40);
  CHECK(w.arm_left[5] == 1);
  // Long after he last went to one, a fall is not its way's.
  w.tend_last = 3;
  w.tend_last_at = 50;
  sb::way_tend_fall(w, -600, 60);
  CHECK(w.tend_falls[3] == 0);
}

TEST(a_walk_through_places_he_has_not_been_counts_for_more) {
  sb::WayThrough w;
  w.search.reset(4);
  w.search.seed(0);
  for (int32_t n = 1; n < 4; n++) w.search.reach(n, n, n - 1);
  w.seen.assign(4, 1);
  CHECK(sb::way_tend_walk(w, 3) == 3);  // all of it known: as long as it is
  w.seen[2] = 0;
  const double part = sb::way_tend_walk(w, 3);
  CHECK(part > 3);
  CHECK(sb::way_tend_walk(w, 1) == 1);  // what lies past the box does not matter
  w.seen[3] = 0;
  CHECK(sb::way_tend_walk(w, 3) > part);
}
