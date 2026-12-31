// Tests: Return to Castle Wolfenstein's animation played on a body (games/shooters_edge/games/rtcw/
// defs/rtcw_anim_play.hpp). A clip taken under 50 ms or by force and priority, the toggle bit,
// continuing a clip, the timers' padding in each release, a command's two parts on the first
// part's duration, the movement by the client's number with the movetype kept, events by a draw,
// and a dead body.
//
// ge:summary Tests of Return to Castle Wolfenstein's animation played on a body's legs and torso
// ge:keywords rtcw animation play-anim legs torso timer priority command movetype event
// ge:skill classic testing
// test-links: ge_classic
#include <string>

#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_anim_play.hpp"

using namespace ge::classic;

namespace {

constexpr RtcwRelease kSp = RtcwRelease::kSingle;
constexpr RtcwRelease kMp = RtcwRelease::kMulti;

RtcwAnimTable table(RtcwRelease release = kSp) {
  // The multiplayer release reads no priority column.
  std::string text =
      "VERSION 2 SKELETAL STARTANIMS\n"
      "idle 0 10 10 20 0\n"
      "walk 10 10 10 20 -1\n"
      "run 20 10 10 20 -1\n"
      "shoot 30 5 0 20 0\n"
      "aim 35 5 0 20 0\n";
  text += release == kSp ? "pain 40 5 0 20 0 0 10\n" : "pain 40 5 0 20 0 0\n";
  text += "ENDANIMS\n";
  RtcwAnimTable t;
  std::string why;
  CHECK_MSG(read_rtcw_anim_table(text, release, &t, &why), why);
  return t;
}

RtcwAnimScript script(RtcwAnimTable& t, RtcwRelease release = kSp) {
  RtcwAnimScript s;
  std::string why;
  CHECK_MSG(read_rtcw_anim_script("ANIMATIONS\n"
                                  "STATE RELAXED { idle { default {\n"
                                  "  both idle\n  both walk\n} }\n"
                                  "  run { default { legs run torso aim duration 300\n} } }\n"
                                  "STATECHANGES\n"
                                  "statechange relaxed alert { default { torso aim\n} }\n"
                                  "EVENTS\n"
                                  "pain { default { both pain\n both shoot\n} }\n"
                                  "death { default { both pain\n} }\n",
                                  release, t, &s, &why),
            why);
  return s;
}

int clip_of(uint16_t part) { return part & ~kRtcwAnimToggle; }

}  // namespace

TEST(rtcw_anim_play_clip_takes_parts) {
  const RtcwAnimTable t = table();
  RtcwAnimBody body;
  const int32_t walk_ms = t.clips[1].duration_ms;
  // An idle body takes the clip on both parts; the toggle flips; the timer pads 150 ms.
  CHECK(rtcw_play_clip(t, kSp, 1, kRtcwPartBoth, 0, true, false, false, &body) == walk_ms);
  CHECK(clip_of(body.legs) == 1 && clip_of(body.torso) == 1);
  CHECK((body.legs & kRtcwAnimToggle) != 0);
  CHECK(body.legs_ms == walk_ms + 150 && body.torso_ms == walk_ms + 150);
  // A running timer refuses an unforced clip; forced, the priority decides.
  CHECK(rtcw_play_clip(t, kSp, 2, kRtcwPartLegs, 0, true, false, false, &body) == -1);
  CHECK(rtcw_play_clip(t, kSp, 5, kRtcwPartLegs, 0, true, false, true, &body) ==
        t.clips[5].duration_ms);
  CHECK(clip_of(body.legs) == 5);
  CHECK(rtcw_play_clip(t, kSp, 2, kRtcwPartLegs, 0, true, false, true, &body) == -1);  // 0 < 10
  // The same clip played again flips the toggle so it reads as new.
  body.legs_ms = 0;
  const uint16_t before = body.legs;
  CHECK(rtcw_play_clip(t, kSp, 5, kRtcwPartLegs, 0, false, false, false, &body) > 0);
  CHECK(body.legs == (before ^ kRtcwAnimToggle));
  // Continuing the clip a part plays keeps it; a looping clip has its timer set again.
  body.torso_ms = 0;
  CHECK(rtcw_play_clip(t, kSp, 1, kRtcwPartTorso, 0, true, true, false, &body) == -1);
  CHECK(body.torso_ms == walk_ms + 150);
  // The torso alone answers -1 even when it takes the clip.
  body.torso_ms = 0;
  CHECK(rtcw_play_clip(t, kSp, 3, kRtcwPartTorso, 0, true, false, false, &body) == -1);
  CHECK(clip_of(body.torso) == 3);
}

TEST(rtcw_anim_play_multiplayer_forces_and_pads_otherwise) {
  const RtcwAnimTable t = table(kMp);
  RtcwAnimBody body;
  const int32_t ms = t.clips[1].duration_ms + 50;  // the clip's own duration, 50 ms more
  CHECK(rtcw_play_clip(t, kMp, 1, kRtcwPartLegs, 0, true, false, false, &body) == ms);
  CHECK(body.legs_ms == ms);                                                         // no padding
  CHECK(rtcw_play_clip(t, kMp, 2, kRtcwPartLegs, 0, true, false, true, &body) > 0);  // forced
  CHECK(clip_of(body.legs) == 2);
}

TEST(rtcw_anim_play_runs_commands_moves_and_events) {
  RtcwAnimTable t = table();
  const RtcwAnimScript s = script(t);
  RtcwAnimNow now;
  RtcwAnimBody body;
  // Movement: the command by the client's number; no timer is set; the movetype is kept.
  CHECK(rtcw_play_move(s, t, 3, kRtcwRelaxed, kRtcwMoveIdle, false, &now, &body) == 1);
  CHECK(clip_of(body.legs) == 1);  // client 3 of two commands: the second
  CHECK(body.legs_ms == 0);
  CHECK(now.value[kRtcwCondMovetype][0] == (1u << kRtcwMoveIdle));
  // Both parts run for the first part's duration, plus 50 ms.
  RtcwAnimBody run;
  const RtcwAnimCommand& two = s.items[size_t(s.moves[kRtcwRelaxed][kRtcwMoveRun][0])].commands[0];
  CHECK(rtcw_run_command(t, kSp, two, true, false, false, &run) == two.duration[0] + 50);
  CHECK(clip_of(run.legs) == 2 && clip_of(run.torso) == 4);
  CHECK(run.torso_ms == two.duration[0] + 50 + 150);  // not the torso's own 300 ms
  // An event draws its command and sets the timers.
  RtcwAnimPlayed hit = rtcw_play_event(s, t, kRtcwEventPain, 1, false, true, now, &body);
  CHECK(hit.command != nullptr && clip_of(body.legs) == 3);
  CHECK(hit.ms == t.clips[3].duration_ms + 50);
  // A change of state plays the torso alone: run, but answered -1.
  hit = rtcw_play_state_change(s, t, kRtcwRelaxed, kRtcwAlert, 0, now, &body);
  CHECK(hit.command != nullptr && hit.ms == -1);
  // A dead body moves no more and takes no event but death.
  body.dead = true;
  body.legs_ms = 0;
  CHECK(rtcw_play_move(s, t, 0, kRtcwRelaxed, kRtcwMoveIdle, false, &now, &body) == -1);
  CHECK(rtcw_play_event(s, t, kRtcwEventPain, 0, false, true, now, &body).ms == -1);
  CHECK(rtcw_play_event(s, t, kRtcwEventDeath, 0, false, true, now, &body).ms > 0);
  CHECK(clip_of(body.legs) == 5);
}
