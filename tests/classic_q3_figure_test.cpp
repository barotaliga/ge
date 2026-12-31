// A Quake III Arena figure (games/shooters_edge/games/q3/defs/q3_figure.hpp): the animation table
// read (settings, the legs' frames renumbered, a clip played backwards, the team gestures a file
// may leave out, the clips made up after the file's, the texts refused), a clip's frame for a step,
// a part's clock from frame to frame (blended in, round its repeat, held at its end, faster under
// haste), the swing that follows only when left behind, the pose (legs turned the way the
// figure moves, the lean, the pain twitch, the fixed parts) and the three parts hung on their
// tags.
//
// ge:summary Tests a Quake III figure: its table, clips, part clocks, swing, pose and places
// ge:keywords test q3 q3-figure animation-table clip part-clock swing pose lean twitch tags
// ge:skill classic morph testing
#include <cmath>
#include <string>

#include "check.hpp"
#include "shooters_edge/games/q3/defs/q3_figure.hpp"

namespace cl = ge::classic;
namespace mo = ge::morph;

namespace {

// A table as a figure's file writes one: the whole body's six clips, the torso's seven from
// frame 90, the legs' twelve numbered on after the torso's (from 153), no team gestures.
std::string sample_text() {
  std::string text =
      "// a figure's table\nsex f\nheadoffset -3 0.5 0\nfootsteps Mech\nunknownword\n\n";
  int first = 0;
  for (int a = 0; a < 6; ++a) {  // deaths of 15 frames, held
    text += std::to_string(first) + "\t15\t0\t20\t\t// a death or its last frame\n";
    first += 15;
  }
  for (int a = 0; a < 7; ++a) {  // torso: 9 frames each from 90
    text += std::to_string(first) + " 9 " + (a == 5 ? "9" : "0") + " 15\n";
    first += 9;
  }
  for (int a = 0; a < 12; ++a) {               // legs: 8 frames each, numbered from 153
    const char* frames = a == 3 ? "-8" : "8";  // running back is run played backwards
    const char* rate = a == 4 ? "0" : "20";    // swimming names no rate
    text += std::to_string(first) + " " + frames + " 8 " + rate + "\n";
    first += 8;
  }
  return text;
}

cl::Q3AnimTable sample_table() {
  cl::Q3AnimTable table;
  std::string why;
  CHECK_MSG(cl::read_q3_anim_table(sample_text(), &table, &why), why);
  return table;
}

// How far an axis is from being one unit long, by its squared size.
float off_unit(const std::array<float, 3>& axis) {
  float squared = 0;
  for (const float part : axis) squared += part * part;
  return std::fabs(squared - 1);
}

}  // namespace

TEST(the_animation_table_reads_its_settings_and_clips) {
  const cl::Q3AnimTable t = sample_table();
  CHECK(t.voice == cl::Q3Voice::female && t.footsteps == cl::Q3Footsteps::mech);
  CHECK(t.head_offset == (std::array<float, 3>{-3, 0.5f, 0}));
  CHECK(!t.fixed_legs && !t.fixed_torso);
  CHECK(t.clips[cl::kQ3AnimDeath2].first == 30 && t.clips[cl::kQ3AnimDeath2].count == 15);
  CHECK(t.clips[cl::kQ3AnimDeath2].frame_ms == 50 && t.clips[cl::kQ3AnimDeath2].lead_ms == 50);
  CHECK(t.clips[cl::kQ3TorsoGesture].first == 90 && t.clips[cl::kQ3TorsoGesture].frame_ms == 66);
  CHECK(t.clips[cl::kQ3TorsoStand].first == 135 && t.clips[cl::kQ3TorsoStand].repeat == 9);
  // The legs' clips are numbered after the torso's 63 frames in the file; here they follow the
  // whole body's.
  CHECK(t.clips[cl::kQ3LegsWalkCrouched].first == 90);
  CHECK(t.clips[cl::kQ3LegsRun].first == 106 && !t.clips[cl::kQ3LegsRun].backwards);
  CHECK(t.clips[cl::kQ3LegsBack].first == 114 && t.clips[cl::kQ3LegsBack].count == 8 &&
        t.clips[cl::kQ3LegsBack].backwards);
  CHECK(t.clips[cl::kQ3LegsSwim].frame_ms == 1000);  // no rate: one frame a second
  CHECK(t.clips[cl::kQ3LegsTurn].first == 178);
  // A file with no team gestures plays the plain gesture for each.
  CHECK(t.clips[cl::kQ3TorsoNegative].first == 90 && t.clips[cl::kQ3TorsoNegative].count == 9);
  // The clips made up after the file's.
  CHECK(t.clips[cl::kQ3LegsBackWalk].first == t.clips[cl::kQ3LegsWalk].first &&
        t.clips[cl::kQ3LegsBackWalk].backwards && t.clips[cl::kQ3LegsBackCrouched].backwards);
  CHECK(t.clips[cl::kQ3FlagRun].count == 16 && t.clips[cl::kQ3FlagRun].frame_ms == 66);
  CHECK(t.clips[cl::kQ3FlagStand].first == 16 && t.clips[cl::kQ3FlagStand].frame_ms == 50);
  CHECK(t.clips[cl::kQ3FlagStandToRun].backwards && t.clips[cl::kQ3FlagStandToRun].repeat == 1);

  cl::Q3AnimTable fixed;
  std::string why;
  CHECK(cl::read_q3_anim_table("fixedlegs\nFIXEDTORSO sex N footsteps boot\n" + sample_text(),
                               &fixed, &why));
  CHECK(fixed.fixed_legs && fixed.fixed_torso && fixed.voice == cl::Q3Voice::female);
}

TEST(a_table_that_is_empty_short_or_too_long_is_refused) {
  cl::Q3AnimTable t;
  std::string why;
  CHECK(!cl::read_q3_anim_table("", &t, &why) && why.find("empty") != std::string::npos);
  CHECK(!cl::read_q3_anim_table("sex m\nfootsteps normal\n", &t, &why) &&
        why.find("no clip") != std::string::npos);
  CHECK(!cl::read_q3_anim_table("0 30 0 20\n30 1 0\n", &t, &why) &&
        why.find("clip 1 of 31") != std::string::npos);
  // The legs' clips are not the team gestures: a file that ends before them is short.
  std::string text = sample_text();
  text.resize(text.rfind('\n', text.size() - 2) + 1);
  CHECK(!cl::read_q3_anim_table(text, &t, &why) && why.find("clip 24") != std::string::npos);
  CHECK(!cl::read_q3_anim_table(sample_text() + std::string(20000, ' '), &t, &why) &&
        why.find("longer") != std::string::npos);
}

TEST(a_clips_step_goes_round_its_repeat_or_holds_its_last_frame) {
  bool held = false;
  const cl::Q3Clip round{10, 6, 4, 50, 50, false};  // its last four frames repeat
  CHECK(cl::q3_clip_frame(round, 0, &held) == 10 && !held);
  CHECK(cl::q3_clip_frame(round, 5, &held) == 15 && !held);
  CHECK(cl::q3_clip_frame(round, 6, &held) == 12 && !held);
  CHECK(cl::q3_clip_frame(round, 11, &held) == 13 && !held);
  const cl::Q3Clip once{10, 6, 0, 50, 50, false};
  CHECK(cl::q3_clip_frame(once, 5, &held) == 15 && !held);
  CHECK(cl::q3_clip_frame(once, 9, &held) == 15 && held);
  const cl::Q3Clip back{10, 6, 6, 50, 50, true};
  CHECK(cl::q3_clip_frame(back, 0, &held) == 15 && cl::q3_clip_frame(back, 7, &held) == 14);
}

TEST(a_parts_clock_blends_a_clip_in_and_walks_its_frames) {
  cl::Q3AnimTable t = sample_table();
  cl::Q3PartClock legs;
  cl::q3_reset_part(t, legs, cl::kQ3LegsIdle, 1000);  // idle: frames 162 .. 169 at 50 ms
  CHECK(legs.frame == 162 && legs.before == 162);
  cl::q3_run_part(t, legs, cl::kQ3LegsIdle, 1000, 1);
  CHECK(legs.frame == 162 && legs.frame_at == 1050);
  CHECK_BITS(legs.back, 1.0f);
  cl::q3_run_part(t, legs, cl::kQ3LegsIdle, 1020, 1);
  CHECK_BITS(legs.back, 0.6f);
  cl::q3_run_part(t, legs, cl::kQ3LegsIdle, 1050, 1);  // the first frame is whole: on to the next
  CHECK(legs.before == 162 && legs.frame == 163 && legs.frame_at == 1100);
  cl::q3_run_part(t, legs, cl::kQ3LegsIdle, 1075, 1);
  CHECK_BITS(legs.back, 0.5f);
  for (int now = 1100; now <= 1450; now += 50) cl::q3_run_part(t, legs, cl::kQ3LegsIdle, now, 1);
  CHECK(legs.before == 162 && legs.frame == 163);  // round the eight frames and one on

  // A new clip starts one frame's time after the frame the part was coming to.
  cl::q3_run_part(t, legs, cl::kQ3LegsRun, 1460, 1);
  CHECK(legs.playing == cl::kQ3LegsRun && legs.clip_from == 1550 && legs.frame == 163);
  cl::q3_run_part(t, legs, cl::kQ3LegsRun, 1500, 1);
  CHECK(legs.before == 163 && legs.frame == 106 && legs.frame_at == 1550);
  // The same clip with its restart mark flipped starts again.
  cl::q3_run_part(t, legs, cl::kQ3LegsRun | cl::kQ3AnimToggle, 1520, 1);
  CHECK(legs.clip_from == 1600);

  // A clip with no repeat holds its last frame, and the clock is then free to change at once.
  cl::Q3PartClock torso;
  cl::q3_reset_part(t, torso, cl::kQ3TorsoAttack, 0);  // 99 .. 107 at 66 ms
  for (int now = 0; now <= 2000; now += 11) cl::q3_run_part(t, torso, cl::kQ3TorsoAttack, now, 1);
  CHECK(torso.frame == 107 && torso.before == 107 && torso.frame_at == 1991);
  CHECK_BITS(torso.back, 0.0f);

  // Haste plays half as fast again: where the plain clock comes to its fifth step, this one
  // comes to its seventh.
  cl::Q3PartClock fast, plain;
  cl::q3_reset_part(t, fast, cl::kQ3TorsoStand, 0);
  cl::q3_reset_part(t, plain, cl::kQ3TorsoStand, 0);
  for (int now = 0; now <= 5 * 66; now += 66) {
    cl::q3_run_part(t, fast, cl::kQ3TorsoStand, now, 1.5f);
    cl::q3_run_part(t, plain, cl::kQ3TorsoStand, now, 1);
  }
  CHECK(plain.frame == 135 + 5 && fast.frame == 135 + 7);
}

TEST(a_swing_follows_only_when_left_behind) {
  cl::Q3Swing s;
  s.angle = 90;
  cl::q3_swing(110, 25, 90, cl::kQ3SwingRate, 20, s);  // within the slack: it stays
  CHECK(!s.turning);
  CHECK_BITS(s.angle, 90.0f);
  cl::q3_swing(120, 25, 90, cl::kQ3SwingRate, 20, s);  // 30 behind: twice the rate, 12 degrees
  CHECK(s.turning && std::fabs(s.angle - 102) < 0.01f);
  cl::q3_swing(120, 25, 90, cl::kQ3SwingRate, 20, s);  // 18 behind: the plain rate, 6 degrees
  CHECK(std::fabs(s.angle - 108) < 0.01f);
  cl::q3_swing(120, 25, 90, cl::kQ3SwingRate, 20, s);  // 12 behind: half the rate, 3 degrees
  CHECK(s.turning && std::fabs(s.angle - 111) < 0.01f);
  for (int i = 0; i < 5; ++i) cl::q3_swing(120, 25, 90, cl::kQ3SwingRate, 20, s);
  CHECK(!s.turning && std::fabs(s.angle - 120) < 0.01f);
  // The short way round, and never more than the limit behind.
  s.angle = 350;
  cl::q3_swing(40, 25, 90, cl::kQ3SwingRate, 10, s);
  CHECK(s.turning && std::fabs(s.angle - 356) < 0.01f);
  s.angle = 200;
  cl::q3_swing(40, 25, 90, cl::kQ3SwingRate, 10, s);
  CHECK(std::fabs(s.angle - 129) < 0.01f);  // 89 short of it on the far side
}

TEST(a_figure_at_rest_faces_its_view_and_one_that_moves_turns_its_legs) {
  const cl::Q3AnimTable t = sample_table();
  cl::Q3FigureMemory m;
  m.legs_yaw.angle = m.torso_yaw.angle = 90;
  cl::q3_reset_part(t, m.legs, cl::kQ3LegsIdle, 0);
  cl::q3_reset_part(t, m.torso, cl::kQ3TorsoStand, 0);
  cl::Q3FigureInput in;
  in.view = {0, 100, 0};  // ten degrees past its body: only the head turns
  in.frame_ms = 10;
  cl::Q3FigurePose pose = cl::q3_pose_figure(t, in, m);
  CHECK(std::fabs(pose.legs[0][0]) < 1e-6f && std::fabs(pose.legs[0][1] - 1) < 1e-6f);
  CHECK(std::fabs(pose.torso[0][0] - 1) < 1e-6f);
  CHECK(std::fabs(pose.head[0][0] - std::cos(10 * 3.14159265f / 180)) < 1e-4f &&
        pose.head[0][1] > 0.17f);
  CHECK(pose.legs_frame == 162 && pose.torso_frame == 135);
  for (const auto& axis : pose.head) CHECK(off_unit(axis) < 2e-5f);

  // Running to its front left: the legs swing 22 degrees toward it, the torso a quarter as far,
  // and the legs lean into the run.
  in.legs_anim = cl::kQ3LegsRun;
  in.move_dir = 1;
  in.velocity = {0, 320, 0};
  in.view = {0, 90, 0};
  for (in.now_ms = 10; in.now_ms <= 1000; in.now_ms += 10) pose = cl::q3_pose_figure(t, in, m);
  CHECK(std::fabs(m.legs_yaw.angle - 112) < 0.01f && std::fabs(m.torso_yaw.angle - 95.5f) < 0.01f);
  CHECK(!m.legs_yaw.turning);
  CHECK(pose.legs_frame >= 106 && pose.legs_frame < 114);
  CHECK(pose.legs[2][2] < 0.97f);  // leaning: 320 units a second is 16 degrees in all

  // A hit twitches the torso for a fifth of a second, to the other side each time.
  cl::q3_figure_hurt(m, 1000);
  in.now_ms = 1050;
  const cl::Q3FigurePose hurt = cl::q3_pose_figure(t, in, m);
  CHECK(m.pain_side && std::fabs(hurt.torso[1][2] - pose.torso[1][2]) > 0.1f);
  in.now_ms = 1200;
  const cl::Q3FigurePose after = cl::q3_pose_figure(t, in, m);
  CHECK(std::fabs(after.torso[1][2] - pose.torso[1][2]) < 0.02f);

  // Fixed legs stand under the torso and never lean; a fixed torso never pitches.
  cl::Q3AnimTable stiff = t;
  stiff.fixed_legs = stiff.fixed_torso = true;
  in.view = {40, 90, 0};
  cl::Q3FigurePose fixed;
  for (in.now_ms = 1210; in.now_ms <= 2200; in.now_ms += 10)
    fixed = cl::q3_pose_figure(stiff, in, m);
  CHECK_BITS(fixed.legs[2][2], 1.0f);
  CHECK(std::fabs(fixed.torso[0][0] - 1) < 1e-6f && std::fabs(fixed.torso[2][2] - 1) < 1e-6f);
  CHECK(fixed.head[0][2] < -0.6f);  // the head alone looks down the 40 degrees
}

TEST(a_slower_swing_lags_further_and_a_still_figure_shows_its_first_frames) {
  const cl::Q3AnimTable t = sample_table();
  const auto run = [&t](float rate, bool still, cl::Q3FigureMemory& m) {
    cl::q3_reset_part(t, m.legs, cl::kQ3LegsRun, 0);
    cl::q3_reset_part(t, m.torso, cl::kQ3TorsoStand, 0);
    cl::Q3FigureInput in;
    in.legs_anim = cl::kQ3LegsRun;
    in.view = {0, 90, 0};
    in.frame_ms = 10;
    in.swing_rate = rate;
    in.still = still;
    cl::Q3FigurePose pose;
    for (in.now_ms = 10; in.now_ms <= 100; in.now_ms += 10) pose = cl::q3_pose_figure(t, in, m);
    return pose;
  };
  // A tenth of a second after the view turned 90 degrees: the usual rate has caught up further.
  cl::Q3FigureMemory usual, slow, still;
  run(cl::kQ3SwingRate, false, usual);
  run(0.05f, false, slow);
  CHECK(usual.legs_yaw.angle > slow.legs_yaw.angle + 10);
  // Held still, every part shows frame 0 whole, its clocks running on underneath.
  const cl::Q3FigurePose held = run(cl::kQ3SwingRate, true, still);
  CHECK(held.legs_frame == 0 && held.legs_before == 0 && held.legs_back == 0);
  CHECK(held.torso_frame == 0 && held.torso_before == 0 && held.torso_back == 0);
  CHECK(still.legs.frame != 0);
}

TEST(the_three_parts_stand_on_their_tags) {
  // Legs whose torso tag rises from 20 to 24 units over two frames; a torso whose head tag is
  // 10 ahead and 30 up.
  mo::Model legs, torso;
  legs.tag_names = {"tag_torso"};
  legs.frames.resize(2);
  for (size_t f = 0; f < 2; ++f) {
    legs.frames[f].tags.resize(1);
    legs.frames[f].tags[0].origin = {0, 0, 20 + 4 * float(f)};
  }
  torso.tag_names = {"tag_head"};
  torso.frames.resize(1);
  torso.frames[0].tags.resize(1);
  torso.frames[0].tags[0].origin = {10, 0, 30};
  cl::Q3FigurePose pose;
  pose.legs = {{{0, 1, 0}, {-1, 0, 0}, {0, 0, 1}}};  // facing +y
  pose.torso = pose.head = {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
  pose.legs_before = 0;
  pose.legs_frame = 1;
  pose.legs_back = 0.25f;  // three quarters of the way to the second frame
  const cl::Q3FigurePlaces at = cl::q3_place_figure(pose, legs, torso, {100, 200, 50});
  CHECK(at.legs.origin == (std::array<float, 3>{100, 200, 50}));
  CHECK_BITS(at.torso.origin[2], 73.0f);
  CHECK(at.torso.axis == pose.legs);
  CHECK_BITS(at.head.origin[0], 100.0f);
  CHECK_BITS(at.head.origin[1], 210.0f);
  CHECK_BITS(at.head.origin[2], 103.0f);
  // A torso turned a quarter to its left on the legs carries the head round with it.
  pose.torso = {{{0, 1, 0}, {-1, 0, 0}, {0, 0, 1}}};
  const cl::Q3FigurePlaces turned = cl::q3_place_figure(pose, legs, torso, {100, 200, 50});
  CHECK_BITS(turned.head.origin[0], 90.0f);
  CHECK_BITS(turned.head.origin[1], 200.0f);
  CHECK_BITS(turned.torso.axis[0][0], -1.0f);
}
