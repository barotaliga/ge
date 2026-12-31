// A BORROWED WEAPON'S HAND IN RETURN TO CASTLE WOLFENSTEIN AGAINST THE SAME WEAPON AT HOME: this
// game's rules change to each of Quake II's weapons, pull its trigger, let go and change away; what
// they tell of it moves the view model, and its frames are held tenth by tenth to Quake II's own
// hand given the same pulls.
//
// ge:summary Tests a borrowed weapon's view frames, by this game's rules, against its hand at home
// ge:keywords test rtcw remix one-path home-borrowed worn-hand rtcw_worn_hand_frames view-model
// ge:skill classic shooter testing
#include "shooters_edge/games/rtcw/client/rtcw_worn_hand.hpp"

#include <algorithm>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_worn_looks.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move_scenarios.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/profiles/built_games.hpp"

namespace cl = shooters_edge::client;
namespace gc = ge::classic;

namespace {

constexpr int kModelFrames = 100;  // more than any view model has
constexpr int32_t kTickMs = 50, kFrameMs = 100;

[[maybe_unused]] std::string text(const std::vector<int>& frames) {
  std::string out;
  for (const int f : frames) out += std::to_string(f) + " ";
  return out;
}

// A match's player with every weapon and ammunition for the whole test, and what is told of them.
struct Here {
  gc::RtcwPlayerState ps;
  gc::RtcwMoveKeep keep;
  gc::RtcwMove m;
  gc::RtcwMoveRules rules = gc::rtcw_move_rules(gc::RtcwRelease::kMulti);
  cl::RtcwHeldTold told;
  int32_t now_ms = 10050;

  Here(std::string_view wear, int32_t weapon) {
    ps.weapon = weapon;
    ps.stats[gc::kRtcwStatHealth] = 100;
    std::fill(std::begin(ps.ammo), std::end(ps.ammo), 900);
    std::fill(std::begin(ps.weapons), std::end(ps.weapons), -1);
    m.worn = gc::rtcw_worn(wear, gc::RtcwRelease::kMulti);
    m.cmd.weapon = static_cast<uint8_t>(weapon);
    m.cmd.server_time = now_ms;
  }
  void step(bool attack) {
    const int32_t events = ps.event_sequence, state = ps.weapon_state;
    now_ms += kTickMs;
    m.cmd.server_time = now_ms;
    m.cmd.buttons = attack ? gc::kRtcwButtonAttack : 0;
    gc::rtcw_hands_step(ps, keep, m, rules, gc::RtcwBodyAnim{}, kTickMs, 0);
    for (int32_t n = events; n < ps.event_sequence; ++n)
      if ((ps.events[static_cast<size_t>(n % gc::kRtcwMaxEvents)] & 0xff) == gc::kRtcwMpEventFire)
        told.shot_at_ms = now_ms;
    told.weapon = ps.weapon;
    told.firing = attack;
    told.raising = ps.weapon_state == gc::kRtcwMpHandsRaising;
    const bool changes = told.raising || ps.weapon_state == gc::kRtcwMpHandsDropping;
    if (state != ps.weapon_state) told.change_from_ms = now_ms;
    told.change_for_ms = changes ? std::max(told.change_for_ms, ps.weapon_time) : 0;
  }
};

}  // namespace

#if SE_BUILT_Q2
TEST(quake_twos_weapons_show_their_own_frames_here) {
  constexpr int32_t kGuns[] = {
      gc::kRtcwMpWeaponKnife,           gc::kRtcwMpWeaponLuger,      gc::kRtcwMpWeaponMp40,
      gc::kRtcwMpWeaponMauser,          gc::kRtcwMpWeaponVenom,      gc::kRtcwMpWeaponFlamethrower,
      gc::kRtcwMpWeaponGrenadeLauncher, gc::kRtcwMpWeaponPanzerfaust};
  for (const int32_t gun : kGuns) {
    const int32_t other =
        gun == gc::kRtcwMpWeaponLuger ? gc::kRtcwMpWeaponMp40 : gc::kRtcwMpWeaponLuger;
    Here here("q2", other);
    const cl::RtcwWornLook* look = cl::rtcw_worn_look(here.m.worn, gun);
    CHECK_MSG(look != nullptr && look->hand.game == "q2", std::to_string(gun));
    const auto id = static_cast<gc::Q2ArmId>(look->hand.id);
    const gc::Q2Arm& own = gc::q2_arm(id);
    const gc::Q2ArmPauses& pauses = gc::kQ2ArmPauses[look->hand.id];
    const cl::WornArm before = cl::rtcw_worn_look(here.m.worn, other)->hand;
    cl::WornHand hand;
    const auto shown = [&] {
      return cl::rtcw_worn_hand_frames(here.ps.weapon == gun ? look->hand : before, here.told,
                                       here.now_ms, kModelFrames, hand);
    };
    here.step(false);
    shown();
    here.m.cmd.weapon = static_cast<uint8_t>(gun);
    for (int n = 0; n < 40 && here.ps.weapon != gun; ++n) {
      here.step(false);
      shown();
    }
    CHECK(here.ps.weapon == gun);
    // Taken up half way through a tenth, the hand draws its idle rests by the same whole tenths as
    // the one at home, before a shot starts its steps anew and after.
    CHECK(here.now_ms % kFrameMs == kTickMs);
    gc::Q2Hand home;
    gc::q2_hand_take(home);
    std::vector<int> at_home, borrowed;
    // Up, a rest, a second and a half of the trigger, a rest, and away.
    const int pull = own.frames.last_activate + 13, release = pull + 15, away = release + 25;
    for (int step = 1; step < away + 20; ++step) {
      const bool attack = step >= pull && step < release;
      if (step == away) here.m.cmd.weapon = static_cast<uint8_t>(other);
      for (int32_t ms = 0; ms < kFrameMs; ms += kTickMs) {
        here.step(attack);
        if (here.ps.weapon != gun) break;
        const int frame = shown().to;
        if (ms + kTickMs == kFrameMs) borrowed.push_back(frame);
      }
      const gc::Q2HandAsk ask{
          .attack = attack,
          .lower = step >= away,
          .draw = gc::q2_pause_draw(static_cast<uint32_t>(here.now_ms / kFrameMs - 1), 0)};
      const gc::Q2HandTurn turn = gc::q2_hand_turn(own.frames, pauses, home, ask);
      if (turn == gc::Q2HandTurn::lowered) break;
      if (turn == gc::Q2HandTurn::fires &&
          gc::q2_firing_step(own.frames, own.held, home.frame, home.held_shots, attack, 900, attack)
              .done)
        home.state = gc::Q2HandState::ready;
      at_home.push_back(home.frame);
      if (here.ps.weapon != gun) break;
    }
    CHECK_MSG(at_home == borrowed, std::string(own.name) + "\n  home     " + text(at_home) +
                                       "\n  borrowed " + text(borrowed));
  }
}
#endif

// The time of a shot is the drawn one, and a frame is eased into over its tenth of a second.
TEST(a_shot_and_a_change_are_told_to_the_shared_hand) {
  cl::RtcwHeldTold told;
  told.weapon = gc::kRtcwWeaponMp40;
  const cl::WornArm any{.game = "none"};
  cl::WornHand hand;
  CHECK(cl::rtcw_worn_hand_frames(any, told, 1000, 4, hand).to == 0);
  told.shot_at_ms = 1100;
  const ge::morph::FramePair shot = cl::rtcw_worn_hand_frames(any, told, 1125, 4, hand);
  CHECK(shot.from == 0 && shot.to == 1 && shot.part == 0.25f);
  CHECK(cl::rtcw_worn_hand_frames(any, told, 1150, 4, hand).part == 0.5f);
  // Not drawn between its frames, it shows the one it is on.
  const ge::morph::FramePair whole = cl::rtcw_worn_hand_frames(any, told, 1160, 4, hand, false);
  CHECK(whole.from == whole.to && whole.to == 1 && whole.part == 0);
}
