// Tests: Return to Castle Wolfenstein's animation table (games/shooters_edge/games/rtcw/defs/
// rtcw_anim_table.hpp) and the words it is read in (rtcw_anim_words.hpp). The settings, a clip a
// line with what it works out, the blend and the priority (single player only: in multiplayer a
// seventh word starts the next clip), the legs' frames of a table that is not skeletal, the head
// frames, and the faults. The game's 34 shipped tables were checked against the game's own reader.
//
// ge:summary Tests of Return to Castle Wolfenstein's animation table (wolfanim.cfg)
// ge:keywords rtcw animation-table wolfanim-cfg clip priority blend skeletal headframes words
// ge:skill classic testing
// test-links: ge_classic
#include <string>

#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_anim_table.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_anim_words.hpp"

using namespace ge::classic;

namespace {

constexpr RtcwRelease kSp = RtcwRelease::kSingle;
constexpr RtcwRelease kMp = RtcwRelease::kMulti;

RtcwAnimTable read_ok(const std::string& text, RtcwRelease release = kSp) {
  RtcwAnimTable t;
  std::string why;
  CHECK_MSG(read_rtcw_anim_table(text, release, &t, &why), why);
  return t;
}

std::string read_fault(const std::string& text, RtcwRelease release = kSp) {
  RtcwAnimTable t;
  std::string why;
  CHECK(!read_rtcw_anim_table(text, release, &t, &why));
  return why;
}

}  // namespace

TEST(rtcw_anim_words_follow_the_game) {
  rtcw_anim::Words w("one // gone\n  \"two words\" /* a\nb */ three\x90 four\n\nfive");
  CHECK(w.word() == "one");
  CHECK(w.word(true).empty());  // the comment, then a line end: nothing, and the line end spent
  CHECK(w.word(true) == "two words");
  CHECK(w.quoted());
  CHECK(w.word(true) == "three");  // a line end inside a block comment does not end the line
  CHECK(w.word(true) == "four");   // a byte past 127 is white space
  CHECK(w.word(true).empty());
  w.back();
  CHECK(w.word() == "five");
  w.unread();
  CHECK(w.word() == "five");
  CHECK(w.word().empty());
  CHECK(rtcw_anim::whole(" -12x") == -12);
  CHECK(rtcw_anim::same("STARTANIMS", "startanims"));
}

TEST(rtcw_anim_table_reads_settings_and_clips) {
  const RtcwAnimTable t = read_ok(
      "// a figure\nVERSION 2\nSKELETAL\nfootsteps boot\nsex f\nheadoffset 1.5 -2 3\n"
      "STARTANIMS\n"
      "Walk 63 21 21 22 -1\n"
      "firing_mp40 85 30 30 15 0 100\n"
      "climb_up 10 4 4 0 5 0 7\n"
      "death_gut 200 40 0 20 0\n"
      "ENDANIMS\n");
  CHECK(t.version == 2);
  CHECK(t.skeletal);
  CHECK(t.footsteps == RtcwFootsteps::kBoot);
  CHECK(t.gender == RtcwGender::kFemale);
  CHECK(t.head_offset[0] == 1.5f && t.head_offset[1] == -2.0f && t.head_offset[2] == 3.0f);
  CHECK(t.clips.size() == 4);
  const RtcwClip& walk = t.clips[0];
  CHECK(walk.name == "walk");
  CHECK(walk.first == 63 && walk.frames == 21 && walk.loop_frames == 21);
  CHECK(walk.frame_ms == 45 && walk.initial_ms == 45);  // 1000 / 22, whole ms
  CHECK(walk.move_speed == -1);
  CHECK(walk.duration_ms == 45 + 45 * 21);
  CHECK(walk.priority == 0 && walk.flags == 0);
  const RtcwClip& firing = t.clips[1];
  CHECK(firing.blend_ms == 100);
  CHECK(firing.flags == kRtcwClipFiring);
  CHECK(firing.initial_ms == 40);  // after the whole time is worked out
  CHECK(firing.duration_ms == 66 + 66 * 30 + 100);
  const RtcwClip& climb = t.clips[2];
  CHECK(climb.frame_ms == 1000);  // no rate: one a second
  CHECK(climb.priority == 7);
  CHECK(climb.flags == kRtcwClipLadder);
  CHECK(t.clips[3].priority == 99);  // a death clip
  CHECK(rtcw_clip_index(t, "WALK") == 0);
  CHECK(rtcw_clip_index(t, "run") == -1);
}

TEST(rtcw_anim_table_multiplayer_reads_no_priority) {
  const std::string text =
      "VERSION 2 SKELETAL STARTANIMS\nidle 0 10 10 20 0 50 run 4 5 5 20 0\nENDANIMS";
  // Single player takes "run" as the priority (0), and "4" as the next clip's name.
  CHECK(read_fault(text, kSp).find("clip '4' ends before its move speed") != std::string::npos);
  const RtcwAnimTable mp = read_ok(text, kMp);
  CHECK(mp.clips.size() == 2);
  CHECK(mp.clips[0].priority == 0);
  CHECK(mp.clips[1].name == "run");
  CHECK(mp.clips[1].first == 4);
}

TEST(rtcw_anim_table_not_skeletal_counts_legs_past_the_torso) {
  std::string text = "VERSION 2\nSTARTANIMS\n";
  for (int i = 0; i < 107; ++i)
    text += "c" + std::to_string(i) + " " + std::to_string(i * 10) + " 5 0 20 0\n";
  const RtcwAnimTable t = read_ok(text + "ENDANIMS");
  CHECK(t.clips[104].first == 1040);
  CHECK(t.clips[105].first == t.clips[47].first);  // the gap 1050 - 470 taken off
  CHECK(t.clips[106].first == 1060 - (1050 - 470));
}

TEST(rtcw_anim_table_reads_head_frames) {
  std::string text = "VERSION 2 SKELETAL STARTANIMS\nidle 0 10 10 20 0\nENDANIMS\nHEADFRAMES\n";
  for (int i = 0; i < kRtcwHeadClips; ++i)
    text += "h" + std::to_string(i) + " " + std::to_string(300 + i * 3) + " 3 0\n";
  const RtcwAnimTable t = read_ok(text);
  CHECK(t.head_clip_count == kRtcwHeadClips);
  CHECK(t.head_clips[0].first == 0);
  CHECK(t.head_clips[4].first == 12);
  CHECK(t.head_clips[4].frames == 3);
  CHECK(read_fault("VERSION 2 STARTANIMS ENDANIMS HEADFRAMES\nh0 1 2 0\n").find("1 head clips") !=
        std::string::npos);
  CHECK(read_ok("VERSION 2 STARTANIMS ENDANIMS anything").head_clip_count == 0);
}

TEST(rtcw_anim_table_refuses_what_it_cannot_read) {
  CHECK(read_fault("footsteps wooden\n").find("footsteps 'wooden'") != std::string::npos);
  CHECK(read_fault("0 10 10 20 0\n").find("version 0") != std::string::npos);
  CHECK(read_fault("VERSION 1 STARTANIMS\n").find("version 1") != std::string::npos);
  CHECK(read_fault("VERSION 2 frames\n").find("'frames' is not a setting") != std::string::npos);
  CHECK(read_fault("VERSION 2 STARTANIMS\nidle 0 10 10 20\nrun 1 1 1 1 1\n").find("line 3") !=
        std::string::npos);
  std::string many = "VERSION 2 SKELETAL STARTANIMS\n";
  for (int i = 0; i <= rtcw_most_clips(kSp); ++i) many += "c 0 1 0 20 0\n";
  CHECK(read_fault(many).find("more than 256 clips") != std::string::npos);
  CHECK(read_ok(many, kMp).clips.size() == 257);
}
