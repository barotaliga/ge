// A figure in motion (kits/gen3/figure.hpp): a clip's frames (held, going round, backwards); a
// part's clock (both frames the clip's first until start plus the blend, frame k+1 whole at
// start + blend + k frame times, the older frame's share falling between, a held clip letting the
// next start at once, a clock that jumped back); the swing (slack, limit, pace); the tag chain at
// scale 1 and scaled (the legs' axes scaled, the origin lowered so the feet stay down).
//
// ge:summary Tests: the kit's figure clips, part clocks with blend-in, swing and scaled tag chain
// ge:keywords test gen3 figure clip_frame run_part reset_part blend-in swing place_figure scale
// ge:skill gen3 testing
#include <cmath>
#include <string>

#include "check.hpp"
#include "gen3/figure.hpp"

namespace g3 = ge::gen3;

namespace {

const std::string kLook = "; read kits/gen3/figure.cpp (skill: gen3)";

g3::FigureClip clip(int first, int count, int repeat, int frame_ms, int lead_ms) {
  g3::FigureClip c;
  c.first = first;
  c.count = count;
  c.repeat = repeat;
  c.frame_ms = frame_ms;
  c.lead_ms = lead_ms;
  return c;
}

}  // namespace

TEST(a_clip_holds_its_last_frame_or_goes_round_its_last_frames) {
  bool held = false;
  const g3::FigureClip hold = clip(10, 5, 0, 100, 0);
  CHECK(g3::clip_frame(hold, 2, &held) == 12 && !held);
  CHECK_MSG(g3::clip_frame(hold, 9, &held) == 14 && held, "a clip with no repeat holds" + kLook);
  const g3::FigureClip loop = clip(10, 5, 3, 100, 0);
  // Steps 5, 6, 7, 8 go round frames 12, 13, 14, 12.
  CHECK(g3::clip_frame(loop, 5, &held) == 12 && !held);
  CHECK(g3::clip_frame(loop, 7, &held) == 14);
  CHECK_MSG(g3::clip_frame(loop, 8, &held) == 12, "a repeat goes round the last frames" + kLook);
  g3::FigureClip back = hold;
  back.backwards = true;
  CHECK_MSG(g3::clip_frame(back, 0, &held) == 14, "backwards starts at its end" + kLook);
}

TEST(a_clip_is_timed_from_its_start_plus_its_blend) {
  const g3::FigureClip c = clip(20, 10, 0, 50, 30);  // 50 ms frames, blended in over 30 ms
  g3::PartClock part;
  g3::reset_part(c, part, 1, 1000);
  CHECK(part.frame == 20 && part.before == 20);
  // Before start + blend (1030): both frames the first.
  g3::run_part(c, part, 1, 1010, 1);
  CHECK_MSG(part.frame == 20 && part.before == 20,
            "before the blend ends both frames are the clip's first, got " +
                std::to_string(part.before) + "," + std::to_string(part.frame) + kLook);
  // Frame 21 shows whole at 1030 + 50 = 1080; at 1055 half of 20 still shows.
  g3::run_part(c, part, 1, 1030, 1);
  g3::run_part(c, part, 1, 1055, 1);
  CHECK_MSG(part.before == 20 && part.frame == 21 && std::fabs(part.back - 0.5f) < 1e-6f,
            "at 1055: " + std::to_string(part.before) + "->" + std::to_string(part.frame) +
                " back " + std::to_string(part.back) + kLook);
  // At 1080 frame 21 is whole and the part heads for 22, whole at 1030 + 2 x 50.
  g3::run_part(c, part, 1, 1080, 1);
  CHECK_MSG(part.frame == 22 && part.frame_at == 1130,
            "frame k+1 at start + blend + k frames" + kLook);
}

TEST(a_held_clip_lets_the_next_start_at_once) {
  const g3::FigureClip once = clip(0, 2, 0, 100, 0);
  g3::PartClock part;
  g3::reset_part(once, part, 1, 0);
  for (int t = 0; t <= 400; t += 50) g3::run_part(once, part, 1, t, 1);
  CHECK(part.frame == 1);
  CHECK_MSG(part.frame_at <= 400, "a held clip waits on nothing" + kLook);
  const g3::FigureClip next = clip(5, 4, 0, 100, 100);
  g3::run_part(next, part, 2, 410, 1);
  CHECK_MSG(part.clip_from <= 510, "the next clip starts from now plus its blend" + kLook);
}

TEST(a_swing_waits_for_its_slack_and_is_never_left_past_its_limit) {
  g3::Swing s;
  g3::swing(20, 25, 90, 0.3f, 10, s);
  CHECK_MSG(s.angle == 0 && !s.turning, "20 degrees behind a 25 slack does not turn" + kLook);
  g3::swing(30, 25, 90, 0.3f, 10, s);
  CHECK_MSG(s.turning && s.angle > 5.9f && s.angle < 6.1f,
            "past the slack it turns at twice the rate: " + std::to_string(s.angle) + kLook);
  g3::Swing far;
  g3::swing(170, 25, 90, 0.3f, 10, far);
  CHECK_MSG(std::fabs(g3::angle_apart(170, far.angle)) <= 90,
            "left " + std::to_string(g3::angle_apart(170, far.angle)) + " behind" + kLook);
}

TEST(a_scaled_figure_keeps_its_feet_on_the_floor) {
  const ge::morph::Model none;  // no tags: each tag at rest
  g3::FigurePose pose;
  const float flat[3] = {0, 0, 0};
  pose.legs = pose.torso = pose.head = g3::figure_axes(flat);
  const g3::FigurePlaces one = g3::place_figure(pose, none, none, {100, 200, 300});
  CHECK(one.legs.origin[2] == 300 && one.legs.axis[0][0] == 1);
  const g3::FigurePlaces small = g3::place_figure(pose, none, none, {100, 200, 300}, 0.75f);
  CHECK_MSG(small.legs.origin[2] == 300 - 24 * 0.25f,
            "a figure at 0.75 drops 6: " + std::to_string(small.legs.origin[2]) + kLook);
  CHECK_MSG(small.legs.axis[0][0] == 0.75f && small.legs.axis[2][2] == 0.75f,
            "the legs' axes are scaled" + kLook);
  CHECK(small.legs.origin[0] == 100 && small.legs.origin[1] == 200);
}
