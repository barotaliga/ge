// A character in danger (rtcw_campaign_danger.hpp), in five rooms with a wall no look passes: it
// runs from a flamethrower pointed at it to behind the wall, stays away while the danger lasts and
// comes back to its fight; its script can say no, and its waits and gotos hold meanwhile; a
// grenade near it sends it off, one far off does not; on fire it never stops running.
//
// ge:summary Test: a campaign character runs from a flamethrower, a grenade and its own burning
// ge:keywords test rtcw cast avoid-danger avoiddanger missile grenade on-fire campaign-frame
// ge:skill shooter testing
#include "check.hpp"
#include "rtcw_campaign_rooms.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"

namespace gc = ge::classic;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;
using rtcw_rooms::A;
using rtcw_rooms::F;
using rtcw_rooms::middle;
using rtcw_rooms::Rooms;

namespace {

// The rooms with a sentry wary enough, looking the player's way as the player looks at it.
struct Wary : Rooms {
  explicit Wary(const char* script = "") : Rooms(script) {
    attribute(A::kTactical) = 0.7F;
    attribute(A::kAggression) = 0.5F;
    game.clients[0].view_angles[1] = 180;
  }
  void flamethrower(bool out) {
    game.clients[0].weapon = out ? gc::kRtcwWeaponFlamethrower : gc::kRtcwWeaponMp40;
  }
  bool moves() const {
    const gc::RtcwCommand& cmd = c.cast_commands[1];
    return cmd.forward_move != 0 || cmd.right_move != 0;
  }
};

constexpr int32_t kGrenade = 200;

}  // namespace

TEST(it_runs_from_a_flamethrower_behind_the_wall) {
  Wary w;
  CHECK_MSG(w.until(F::kBattle, 2000), w.now());
  w.flamethrower(true);
  CHECK_MSG(w.until(F::kAvoidDanger, 200), w.now());
  CHECK(w.c.dangers[1].entity == 0 && w.c.dangers[1].keep_away == 2100);
  CHECK(w.c.covers[1].place.x == middle(2));
  w.run(100);
  CHECK(w.moves());
  w.place(1, {middle(2), 0, 0});
  w.run(200);
  CHECK_MSG(w.func() == F::kAvoidDanger, w.now());
  CHECK(!w.moves());
  // put away, the danger is over within a second and it goes on with the enemy it still has in mind
  w.flamethrower(false);
  w.run(1300);
  CHECK_MSG(w.func() != F::kAvoidDanger, w.now());
  CHECK(!w.c.dangers[1].on(w.game.level_time));
}

TEST(its_script_says_no) {
  Wary w("guard\n{\navoiddanger player\n{\ndeny\n}\n}\n");
  CHECK_MSG(w.until(F::kBattle, 2000), w.now());
  w.flamethrower(true);
  CHECK_MSG(!w.until(F::kAvoidDanger, 1000), w.now());
  CHECK(w.c.dangers[1].entity == -1);
}

TEST(its_wait_lets_it_go_and_goes_on_after) {
  Wary w("guard\n{\nspawn\n{\nwait 60000 0\n}\n}\n");
  CHECK_MSG(w.until(F::kBattle, 2000), w.now());
  CHECK(w.c.holds[1].still_until > w.game.level_time);
  w.flamethrower(true);
  CHECK_MSG(w.until(F::kAvoidDanger, 200), w.now());
  w.run(200);
  CHECK(w.c.holds[1].still_until <= w.game.level_time && w.moves());
  w.flamethrower(false);
  w.run(1500);
  CHECK(w.c.holds[1].still_until > w.game.level_time);
}

TEST(a_grenade_near_it_sends_it_off) {
  Wary w;
  sv::RtcwEnt& e = w.game.ents[kGrenade];
  e.r.linked = true;
  sv::RtcwMissile m;
  m.entity = kGrenade;
  m.range = 300;
  m.name = "grenade";
  m.bursts_ms = w.game.level_time + 2000;
  m.at = m.bursts_at = {middle(3) + 400, 0, 0};
  sv::rtcw_campaign_missile(w.game, w.c, m);
  CHECK(!w.c.dangers[1].on(w.game.level_time));
  m.at = m.bursts_at = {middle(3) + 100, 0, 0};
  sv::rtcw_campaign_missile(w.game, w.c, m);
  CHECK(w.c.dangers[1].entity == kGrenade && w.c.dangers[1].until == m.bursts_ms + 50);
  CHECK_MSG(w.until(F::kAvoidDanger, 100), w.now());
  w.run(100);
  CHECK(w.moves());
  // further than it needs to be, it waits there
  w.place(1, {middle(3) - 700, 0, 0});
  w.run(100);
  CHECK(w.func() == F::kAvoidDanger && !w.moves());
  // gone before it burst, it is nothing to run from
  e.r.linked = false;
  w.run(50);
  CHECK_MSG(w.func() != F::kAvoidDanger, w.now());
}

TEST(on_fire_it_never_stops) {
  Wary w;
  CHECK_MSG(w.until(F::kBattle, 2000), w.now());
  w.game.ents[1].s.fire_end = w.game.level_time + 3000;
  CHECK_MSG(w.until(F::kAvoidDanger, 200), w.now());
  CHECK(w.c.dangers[1].entity == 0);
  w.place(1, w.c.covers[1].place);
  w.run(100);
  // there, it runs from where it is for as long as it burns
  CHECK_MSG(w.func() == F::kAvoidDanger, w.now());
  CHECK(w.c.dangers[1].at.x == middle(2) && w.c.dangers[1].until > w.game.level_time + 9000);
}
