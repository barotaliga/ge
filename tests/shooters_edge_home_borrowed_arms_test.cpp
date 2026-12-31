// A WEAPON AT HOME AGAINST THE SAME WEAPON BORROWED: each of Quake II's and Quake's weapons is
// played by its own game's hand and by the hand Quake III Arena's window holds it in
// (client/held/worn_hand.hpp), the same pulls of the trigger given to both, and the frames of its
// view model compared tenth by tenth: raised, resting, fired, let go and put away. The times Quake
// III Arena's rules keep for it (between shots, up, down) are the home hand's own. The classic
// rules' hand on Quake II's weapons is held to the same by shooters_edge_remix_q2_arms_test.cpp.
//
// ge:summary Tests a weapon at home against itself borrowed: the frames of its hand and its times
// ge:keywords test remix one-path home-borrowed worn-hand q2-hand view-model cr_items raise
// ge:skill classic shooter testing
#include <algorithm>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/classic/weapon_predict.hpp"
#include "shooters_edge/client/world/item_motion.hpp"
#include "shooters_edge/games/q1/defs/q1_arms.hpp"
#include "shooters_edge/games/q2/defs/q2_arms.hpp"
#include "shooters_edge/games/q2/server/q2_combat.hpp"
#include "shooters_edge/games/q3/client/q3_worn_arm_of.hpp"
#include "shooters_edge/games/q3/server/q3_worn_arms.hpp"

namespace cl = shooters_edge::client;
namespace gc = ge::classic;
namespace pf = shooters_edge::profiles;
namespace sv = shooters_edge::server;

namespace {

constexpr int kModelFrames = 100;  // more than any view model has

std::string text(const std::vector<int>& frames) {
  std::string out;
  for (const int f : frames) out += std::to_string(f) + " ";
  return out;
}

// Quake II's own hand holding `id`, with ammunition for the whole test, just taken up.
struct Home {
  sv::SqBody body = sv::sq_new_body();
  sv::SqHand hand;
};
Home home_of(gc::Q2ArmId id) {
  Home h;
  h.hand.weapon = static_cast<int>(id);
  const sv::SqWeaponRow& r = sv::kSqWeapons[h.hand.weapon];
  if (r.item != nullptr) h.body.counts[sv::sq_item(r.item)] = 1;
  if (r.ammo != sv::SqAmmo::none) h.body.ammo[static_cast<int>(r.ammo)] = 10000;
  return h;
}

// The slot of Quake III Arena that holds Quake II's `id`; 0 none.
int slot_of(const sv::Q3Wear& wear, gc::Q2ArmId id) {
  for (int w = gc::kQ3Gauntlet; w <= gc::kQ3Bfg; ++w)
    if (wear.arm[w] != nullptr && sv::q3_worn_q2_id(*wear.arm[w]) == id) return w;
  return 0;
}

// The first step of `h` that fires with attack held, and the steps from there to the next one that
// starts its run again.
int home_period(Home h) {
  while (h.hand.state != sv::SqHandState::ready) sv::sq_hand_step(h.hand, h.body, false, 0);
  sv::sq_hand_step(h.hand, h.body, true, 0);
  for (int n = 1; n < 100; ++n) {
    const bool was_ready = h.hand.state == sv::SqHandState::ready;
    sv::sq_hand_step(h.hand, h.body, true, 0);
    if (was_ready) return n;
  }
  return 0;
}

}  // namespace

TEST(quake_ii_s_weapons_take_their_own_time_in_quake_iii_arena) {
  const sv::Q3Wear* wear = sv::q3_wear("q2");
  if (wear == nullptr) return;
  for (int a = 0; a < gc::kQ2ArmCount; ++a) {
    const auto id = static_cast<gc::Q2ArmId>(a);
    const int slot = slot_of(*wear, id);
    if (slot == 0) continue;
    const std::string name = gc::q2_arm(id).name;
    Home h = home_of(id);
    int up = 0;
    for (; h.hand.state != sv::SqHandState::ready; ++up) sv::sq_hand_step(h.hand, h.body, false, 0);
    CHECK_MSG(wear->clock.raise_ms[slot] == up * 100, name + " up");
    h.hand.pending = a == 0 ? 1 : 0;
    // From the step its first put-away frame shows to the one that brings the next weapon up.
    int down = -1;
    for (; h.hand.weapon == a; ++down) sv::sq_hand_step(h.hand, h.body, false, 0);
    CHECK_MSG(wear->clock.drop_ms[slot] == down * 100,
              name + " down " + std::to_string(wear->clock.drop_ms[slot]) + " home " +
                  std::to_string(down * 100));
    if (gc::q2_arm(id).held == gc::Q2Held::once)
      CHECK_MSG(wear->clock.refire_ms[slot] == home_period(home_of(id)) * 100,
                name + " refire " + std::to_string(wear->clock.refire_ms[slot]));
  }
}

// Taken up, rested, fired for a second and a half, let go, put away: the frames are the home
// hand's at every tenth.
TEST(quake_ii_s_weapons_show_their_own_frames_in_quake_iii_arena) {
  const sv::Q3Wear* wear = sv::q3_wear("q2");
  if (wear == nullptr) return;
  for (int a = 0; a < gc::kQ2ArmCount; ++a) {
    const auto id = static_cast<gc::Q2ArmId>(a);
    const int slot = slot_of(*wear, id);
    if (slot == 0) continue;
    const bool held = gc::q2_arm(id).held != gc::Q2Held::once;
    Home h = home_of(id);
    cl::WornHand hand;
    cl::WornHandIn in{.weapon = slot == 1 ? 2 : 1, .now_ms = 9900, .who = 3};
    cl::worn_hand_step(hand, cl::q3_worn_arm_of("q2", *wear->arm[in.weapon]), in, kModelFrames);
    in.weapon = slot;
    std::vector<int> at_home, borrowed;
    int since_shot = -1;
    int tail = 0;  // the steps the home hand has been put away for
    const int rise = wear->clock.raise_ms[slot] / 100;
    const int pull = rise + 12, release = pull + 15;
    for (int step = 0; step < 90 && tail == 0; ++step) {
      in.now_ms = 10000 + step * 100;
      // The home hand steps first: the frame it ends the step on is the one shown from then.
      const bool attack = step >= pull && step < release;
      const bool lower = step >= release + 20 && h.hand.state != sv::SqHandState::firing;
      const bool was_ready = h.hand.state == sv::SqHandState::ready;
      if (step > 0) {
        if (lower) h.hand.pending = a == 0 ? 1 : 0;
        const uint32_t draw = gc::q2_pause_draw(static_cast<uint32_t>(in.now_ms / 100 - 1), in.who);
        const sv::SqStep s = sv::sq_hand_step(h.hand, h.body, attack, 0, false, 1, draw);
        if (h.hand.weapon != a) {
          tail = 1;
          break;
        }
        const bool began = was_ready && h.hand.state == sv::SqHandState::firing;
        if (began || (held && s.shots > 0))
          since_shot = 0;
        else if (since_shot >= 0)
          since_shot += 100;
      }
      in.flash_ms = since_shot;
      in.firing = attack;
      in.lowering = lower;
      const cl::WornHandFrame f =
          cl::worn_hand_step(hand, cl::q3_worn_arm_of("q2", *wear->arm[slot]), in, kModelFrames);
      at_home.push_back(h.hand.frame);
      borrowed.push_back(f.frame);
    }
    CHECK(tail == 1);
    CHECK_MSG(at_home == borrowed, std::string(gc::q2_arm(id).name) + "\n  home     " +
                                       text(at_home) + "\n  borrowed " + text(borrowed));
  }
}

// Quake's: its own window's prediction against Quake III Arena's, a second held and let go.
TEST(quake_s_weapons_show_their_own_frames_in_quake_iii_arena) {
  const sv::Q3Wear* wear = sv::q3_wear("q1");
  if (wear == nullptr) return;
  constexpr int kItems[gc::kQ1ArmCount] = {
      gc::kItAxe,          gc::kItShotgun,         gc::kItSuperShotgun,   gc::kItNailgun,
      gc::kItSuperNailgun, gc::kItGrenadeLauncher, gc::kItRocketLauncher, gc::kItLightning};
  for (int w = gc::kQ3Gauntlet; w <= gc::kQ3Bfg; ++w) {
    const pf::WeaponRow* row = wear->arm[w];
    if (row == nullptr) continue;
    const int a = row->slot - 1;
    gc::WeaponState s;
    s.known = true;
    s.weapon = kItems[a];
    s.clock = 10;
    for (int& n : s.ammo) n = 200;
    int all = 0;
    for (const int i : kItems) all |= i;
    const gc::WeaponWorld world{all, ""};
    cl::WornHand hand;
    std::vector<int> at_home, borrowed;
    int since_shot = -1, shots = 0, first = -1, last = -1;
    for (int ms = 0; ms < 2200; ms += 10) {
      gc::WeaponCmd c;
      c.msec = 10;
      c.attack = ms < 1200;
      gc::WeaponEvent ev[8];
      const int n = gc::weapon_command(s, c, world, ev, 8);
      const bool shot = std::any_of(ev, ev + n, [](const gc::WeaponEvent& e) {
        return e.sound != gc::WeaponSound::lightning_start;
      });
      if (shot) {
        since_shot = 0;
        first = first < 0 ? ms : first;
        last = ms;
        ++shots;
      } else if (since_shot >= 0) {
        since_shot += 10;
      }
      const cl::WornHandIn in{
          .weapon = w, .now_ms = 10010 + ms, .flash_ms = since_shot, .firing = c.attack};
      const cl::WornHandFrame f =
          cl::worn_hand_step(hand, cl::q3_worn_arm_of("q1", *row), in, kModelFrames);
      if (ms % 100 != 50) continue;  // the middle of each tenth
      at_home.push_back(s.frame);
      borrowed.push_back(f.frame);
    }
    CHECK_MSG(at_home == borrowed, row->view.data() + std::string("\n  home     ") + text(at_home) +
                                       "\n  borrowed " + text(borrowed));
    if (shots > 1 && !gc::kQ1ArmFrames[a].loops)
      CHECK_MSG(wear->clock.refire_ms[w] == (last - first) / (shots - 1),
                std::string(row->view) + " refire " + std::to_string(wear->clock.refire_ms[w]));
  }
}

// An item moves as its own game's items do, whoever lays it down: Quake II's weapon turns and
// glows, its ammunition only glows, Quake's by its file's flag; a turn is a hundred degrees a
// second.
TEST(an_item_moves_as_in_its_own_game) {
  const cl::ItemMotion rail = cl::item_motion("models/weapons/g_rail/tris.md2", 0);
  CHECK(rail.turns() && rail.glows);
  const cl::ItemMotion slugs = cl::item_motion("models/items/ammo/slugs/medium/tris.md2", 0);
  CHECK(!slugs.turns() && slugs.glows);
  const cl::ItemMotion rocket = cl::item_motion("progs/g_rock2.mdl", 8);
  CHECK(rocket.turns() && !rocket.glows);
  CHECK(!cl::item_motion("progs/armor.mdl", 0).turns());
  CHECK(cl::item_turn(0.9) == 90 && cl::item_turn(3.6 * 4 + 1.8) == 180);
}

// A weapon first seen is at rest, as is one after a clock that jumped.
TEST(a_weapon_first_seen_is_at_rest) {
  const sv::Q3Wear* wear = sv::q3_wear("q2");
  if (wear == nullptr) return;
  const cl::WornArm rail = cl::q3_worn_arm_of("q2", *wear->arm[gc::kQ3Railgun]);
  const int rest = gc::q2_arm(gc::Q2ArmId::railgun).frames.last_fire + 1;
  cl::WornHand hand;
  cl::WornHandIn in{.weapon = gc::kQ3Railgun, .now_ms = 5000};
  CHECK(cl::worn_hand_step(hand, rail, in, kModelFrames).frame == rest);
  in.now_ms = 90000;
  in.flash_ms = 80000;
  CHECK(cl::worn_hand_step(hand, rail, in, kModelFrames).frame == rest);
  CHECK(cl::worn_hand_step(hand, rail, in, 4).frame == 0);  // a frame the model lacks
}

// A weapon of a game with no hand here: every frame in turn from a shot, and one whose shots run
// on goes round them until the trigger is let go.
TEST(any_other_game_s_weapon_plays_its_frames_from_a_shot) {
  const auto played = [](bool runs_on) {
    cl::WornHand hand;
    const cl::WornArm arm{.game = "rtcw", .runs_on = runs_on};
    cl::WornHandIn in{.weapon = 40, .now_ms = 1000};
    cl::worn_hand_step(hand, arm, in, 4);
    std::vector<int> shown;
    for (int ms = 50; ms < 1050; ms += 100) {
      const int last = runs_on && ms > 600 ? 600 : runs_on ? ms : 0;  // the last shot's time
      in.now_ms = 1000 + ms;
      in.flash_ms = ms - last;
      in.firing = ms < 600;
      shown.push_back(cl::worn_hand_step(hand, arm, in, 4).frame);
    }
    return shown;
  };
  const std::vector<int> once = played(false), round = played(true);
  CHECK_MSG((once == std::vector<int>{1, 2, 3, 0, 0, 0, 0, 0, 0, 0}), text(once));
  CHECK_MSG((round == std::vector<int>{1, 2, 3, 1, 2, 3, 1, 0, 0, 0}), text(round));
}
