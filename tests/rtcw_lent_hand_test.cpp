// Return to Castle Wolfenstein's weapon in a hand of another game's: the clips its hands play, its
// flash and its step, off what those rules say of it.
//
// ge:summary Tests: a lent weapon is raised, fires, comes to rest and swings as at home
// ge:keywords rtcw classic-remix cr_items rtcwlenthand lent-hand hands-clips test
// ge:skill render classic
#include "shooters_edge/games/rtcw/client/rtcw_lent_hand.hpp"

#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"

namespace cl = shooters_edge::client;
namespace gc = ge::classic;

namespace {

constexpr int32_t kMp40 = gc::kRtcwWeaponMp40, kLuger = gc::kRtcwWeaponLuger;
constexpr int32_t kClip = 0xff;

struct Held {
  cl::RtcwLentHand hand;
  cl::RtcwLentSays lent;
  int32_t now = 0;

  explicit Held(int32_t weapon) {
    lent.weapon = weapon;
    lent.shown = true;
  }
  cl::RtcwHeldTold after(int32_t ms) {
    now += ms;
    if (lent.shot_ms >= 0) lent.shot_ms += ms;
    constexpr float kFeet[3] = {1, 2, 3};
    return hand.step(lent, kFeet, 90, now);
  }
  void shoot() { lent.shot_ms = 0, ++lent.shot; }
};

}  // namespace

TEST(a_lent_weapon_rests_from_the_start_and_is_raised_when_taken) {
  Held held(kMp40);
  const cl::RtcwHeldTold first = held.after(0);
  CHECK(first.weapon == gc::kRtcwWeaponMp40);
  CHECK(first.shown);
  CHECK((first.anim & kClip) == gc::kRtcwHandsIdle1);
  held.after(100);
  held.lent.weapon = kLuger;
  CHECK((held.after(10).anim & kClip) == gc::kRtcwHandsRaise);
  CHECK((held.after(400).anim & kClip) == gc::kRtcwHandsIdle1);
}

TEST(each_shot_of_a_pistol_starts_its_clip_again_and_flashes) {
  Held held(kLuger);
  held.after(0);
  held.after(50);
  held.shoot();
  const cl::RtcwHeldTold one = held.after(0);
  CHECK((one.anim & kClip) == gc::kRtcwHandsAttack1);
  CHECK(one.shot_at_ms == held.now);
  CHECK(one.firing);
  held.after(100);
  held.shoot();
  const cl::RtcwHeldTold two = held.after(0);
  CHECK((two.anim & kClip) == gc::kRtcwHandsAttack1);
  CHECK(two.anim != one.anim);
  const cl::RtcwHeldTold rest = held.after(3000);
  CHECK((rest.anim & kClip) == gc::kRtcwHandsIdle1);
  CHECK(!rest.firing);
}

TEST(a_submachine_gun_runs_one_clip_from_shot_to_shot) {
  Held held(kMp40);
  held.after(0);
  held.shoot();
  const int32_t clip = held.after(0).anim;
  held.after(100);
  held.shoot();
  CHECK(held.after(0).anim == clip);
}

TEST(a_weapon_taken_up_does_not_flash_for_the_last_ones_shot) {
  Held held(kMp40);
  held.after(100);
  held.shoot();
  held.after(20);
  held.lent.weapon = kLuger;
  CHECK(held.after(5).shot_at_ms == 0);
}

TEST(a_lent_weapon_swings_with_the_step_and_dips_as_he_lands) {
  Held held(kMp40);
  held.lent.velocity[0] = 300;
  held.after(0);
  CHECK(held.after(100).sway.bob > 0.5F);
  held.lent.on_ground = false;
  held.lent.velocity[2] = -500;
  held.after(50);
  held.lent.on_ground = true;
  held.lent.velocity[0] = held.lent.velocity[2] = 0;
  const cl::RtcwHeldTold down = held.after(50);
  CHECK(down.sway.landing < 0);
  CHECK(down.sway.landed_ms == 0);
  CHECK(down.sway.bob == 0);
}
