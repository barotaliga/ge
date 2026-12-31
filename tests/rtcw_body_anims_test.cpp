// Tests: the bodies' animations on Return to Castle Wolfenstein's server
// (games/shooters_edge/games/rtcw/server/rtcw_body_anims.hpp).
//
// ge:summary Tests of figures worn by clients and what their animation scripts play on them
// ge:keywords rtcw body-anims figure animation-event condition move-hook
// ge:skill shooter testing
#include <string>

#include "check.hpp"
#include "rtcw_test_figure.hpp"

namespace {

using namespace rtcw_figure;

struct Stage {
  sv::RtcwBodyAnims anims;
  gc::RtcwPlayerState ps;
  explicit Stage(std::string_view figure = "guard") {
    anims.files = files();
    ps.client = 3;
    sv::rtcw_anims_wear(anims, 3, figure);
  }
  int32_t play(int32_t event) { return sv::rtcw_anims_event(anims, ps, event, false, true); }
};

}  // namespace

TEST(a_figure_is_read_once_and_shared) {
  Stage s;
  CHECK_MSG(s.anims.faults.empty(), s.anims.faults.empty() ? "" : s.anims.faults.front());
  CHECK(sv::rtcw_anims_reads(s.anims, 3) && !sv::rtcw_anims_reads(s.anims, 4));
  CHECK(sv::rtcw_anims_wear(s.anims, 4, "GUARD") && s.anims.figures.size() == 1);
  CHECK(s.anims.worn[3] == s.anims.worn[4]);
  for (const int32_t slot : {5, 6}) CHECK(!sv::rtcw_anims_wear(s.anims, slot, "nobody"));
  CHECK(s.anims.faults.size() == 1);
  CHECK(sv::rtcw_skin_figure("guard/worn") == "guard" && sv::rtcw_skin_figure("bj2") == "bj2");
  CHECK(sv::rtcw_anims_knows(s.anims, 3, gc::kRtcwEventDeath) &&
        !sv::rtcw_anims_knows(s.anims, 3, gc::kRtcwEventRoll) &&
        !sv::rtcw_anims_knows(s.anims, 5, gc::kRtcwEventDeath));
}

TEST(an_event_plays_by_its_conditions) {
  Stage s;
  const int32_t ms = s.play(gc::kRtcwEventPain);
  CHECK(ms > 300 && s.ps.legs_timer > ms && s.ps.torso_timer == s.ps.legs_timer);
  CHECK(clip(s.ps.legs_anim) == kFlinch && clip(s.ps.torso_anim) == kFlinch);
  CHECK(s.anims.sounds.size() == 1 && s.anims.sounds[0].slot == 3 &&
        s.anims.sounds[0].sound == "ouch");
  sv::rtcw_anims_tell(s.anims, 3, gc::kRtcwCondStunned, 1);
  CHECK(s.play(gc::kRtcwEventPain) > ms && clip(s.ps.legs_anim) == kStagger);
  sv::rtcw_anims_forget(s.anims, 3, gc::kRtcwCondStunned);
  s.ps.legs_timer = s.ps.torso_timer = 0;
  sv::rtcw_anims_tell(s.anims, 3, gc::kRtcwCondImpactPoint, 1);
  CHECK(s.play(gc::kRtcwEventPain) == -1);  // on the torso alone
  CHECK(s.ps.torso_timer > 0 && s.ps.legs_timer == 0);
  CHECK(s.play(gc::kRtcwEventRoll) == -1);  // no such event in its script
}

TEST(a_condition_of_bits_holds_one) {
  Stage s;
  const auto held = [&](int32_t cond) { return s.anims.now[3].value[static_cast<size_t>(cond)]; };
  sv::rtcw_anims_tell(s.anims, 3, gc::kRtcwCondWeapons, 3);
  sv::rtcw_anims_tell(s.anims, 3, gc::kRtcwCondWeapons, 35);
  CHECK(held(gc::kRtcwCondWeapons)[0] == 0 && held(gc::kRtcwCondWeapons)[1] == 8);
  sv::rtcw_anims_tell(s.anims, 3, gc::kRtcwCondHealthLevel, 2);
  CHECK(held(gc::kRtcwCondHealthLevel)[0] == 2);
  int cond = 0, value = 0;
  CHECK(gc::rtcw_anim_condition_named(gc::RtcwRelease::kSingle, "Special_Condition", "vill1_karl",
                                      &cond, &value));
  CHECK(cond == gc::kRtcwCondSpecialCondition && value == 2);
  CHECK(!gc::rtcw_anim_condition_named(gc::RtcwRelease::kSingle, "stunned", "1", &cond, &value));
}

TEST(the_move_s_hook) {
  Stage s;
  const gc::RtcwBodyAnim hook = sv::rtcw_anims_for_move(s.anims);
  CHECK(sv::rtcw_anims_movetype(s.anims, s.ps) == 0);
  CHECK(hook.move(hook.ctx, s.ps, gc::kRtcwMoveWalk) == 1 && clip(s.ps.legs_anim) == kStroll);
  CHECK(hook.move(hook.ctx, s.ps, gc::kRtcwMoveWalk) == 0);   // goes on
  CHECK(hook.move(hook.ctx, s.ps, gc::kRtcwMoveSwim) == -1);  // no such way
  CHECK(sv::rtcw_anims_movetype(s.anims, s.ps) == gc::kRtcwMoveWalk);
  hook.condition(hook.ctx, 3, gc::kRtcwCondStunned, 1);
  hook.event(hook.ctx, s.ps, gc::kRtcwEventPain, false, true);
  CHECK(clip(s.ps.legs_anim) == kStagger);
  s.ps.entity_flags |= gc::kRtcwFlagDead;
  CHECK(hook.move(hook.ctx, s.ps, gc::kRtcwMoveWalk) == -1);
  s.play(gc::kRtcwEventDeath);
  CHECK(clip(s.ps.legs_anim) == kFallBack);
}

TEST(a_clip_by_name_and_a_turn_of_mood) {
  Stage s;
  int32_t ms = 0;
  CHECK(sv::rtcw_anims_clip(s.anims, s.ps, "Salute", gc::kRtcwPartBoth, ms));
  CHECK(ms > 500 && clip(s.ps.torso_anim) == kSalute);
  CHECK(!sv::rtcw_anims_clip(s.anims, s.ps, "moonwalk", gc::kRtcwPartBoth, ms));
  s.ps.legs_timer = s.ps.torso_timer = 0;
  CHECK(sv::rtcw_anims_turn(s.anims, s.ps, gc::kRtcwRelaxed, gc::kRtcwCombat) > 0);
  CHECK(clip(s.ps.legs_anim) == kStartle);
  CHECK(sv::rtcw_anims_turn(s.anims, s.ps, gc::kRtcwAlert, gc::kRtcwRelaxed) == -1);
}
