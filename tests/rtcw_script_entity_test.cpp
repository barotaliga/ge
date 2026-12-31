// Tests: Return to Castle Wolfenstein's entity script commands
// (games/shooters_edge/games/rtcw/server/rtcw_script_entity.hpp). Commands read with their names
// found among the spawned entities (a marker by targetname in any case, a cast by its exact name
// before a scripted thing, the whole text for alertentity), refused when a name is missing or
// unknown; playanim's frames, its loop and how long it holds; faceangles' turn the short way round.
//
// ge:summary Tests of Return to Castle Wolfenstein's entity script commands:
// ge:summary reading, names, anim frames, turns
// ge:keywords rtcw entity-script gotomarker trigger playanim faceangles alertentity
// ge:skill shooter testing
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_script_entity.hpp"

namespace {

namespace sv = shooters_edge::server;
namespace cl = ge::classic;
using sv::RtcwEntityAction;
using sv::RtcwEntityCommand;

sv::RtcwScriptAction act(RtcwEntityAction op, const std::string& text) {
  sv::RtcwScriptAction a;
  a.op = static_cast<uint8_t>(op);
  a.name = "cmd";
  a.text = text;
  size_t at = 0;
  while (at < text.size()) {
    const size_t end = text.find(' ', at);
    const size_t stop = end == std::string::npos ? text.size() : end;
    if (stop > at) a.words.push_back(text.substr(at, stop - at));
    at = stop + 1;
  }
  return a;
}

sv::RtcwSpLevel level() {
  const std::vector<sv::RtcwSpawnPairs> blocks = {
      {{"classname", "worldspawn"}},
      {{"classname", "info_notnull"}, {"targetname", "Mark1"}, {"angles", "0 90 0"}},
      {{"classname", "script_mover"}, {"scriptName", "lift"}, {"targetname", "lift_t"}},
      {{"classname", "ai_soldier"}, {"ainame", "Hans"}},
      {{"classname", "func_door"}, {"targetname", "two words"}},
  };
  return sv::rtcw_sp_spawn_level(blocks, 2);
}

}  // namespace

TEST(rtcw_entity_commands_find_their_names) {
  const sv::RtcwSpLevel l = level();
  RtcwEntityCommand c;
  std::string fault;
  CHECK(sv::rtcw_entity_command_read(act(RtcwEntityAction::kGotoMarker, "mark1 64 DECCEL wait"), l,
                                     c, fault));
  CHECK(c.target == 0 && c.speed == 64.0f);
  CHECK(c.flags == (sv::kRtcwCommandDeccel | sv::kRtcwCommandWait));
  CHECK(
      !sv::rtcw_entity_command_read(act(RtcwEntityAction::kGotoMarker, "nowhere 64"), l, c, fault));
  CHECK(fault.find("\"nowhere\"") != std::string::npos);
  CHECK(!sv::rtcw_entity_command_read(act(RtcwEntityAction::kGotoMarker, "mark1"), l, c, fault));
  // a cast by its exact name, then a scripted thing in any case, and the player
  CHECK(sv::rtcw_entity_command_read(act(RtcwEntityAction::kTrigger, "Hans go"), l, c, fault));
  CHECK(c.reaches == sv::RtcwTriggerTarget::kCast && c.target == 2 && c.name == "go");
  CHECK(sv::rtcw_entity_command_read(act(RtcwEntityAction::kTrigger, "LIFT up"), l, c, fault));
  CHECK(c.reaches == sv::RtcwTriggerTarget::kEntity && c.target == 1);
  CHECK(!sv::rtcw_entity_command_read(act(RtcwEntityAction::kTrigger, "hans go"), l, c, fault));
  CHECK(sv::rtcw_entity_command_read(act(RtcwEntityAction::kTrigger, "player x"), l, c, fault));
  CHECK(c.reaches == sv::RtcwTriggerTarget::kCast && c.target == -1);
  CHECK(!sv::rtcw_entity_command_read(act(RtcwEntityAction::kTrigger, "lift"), l, c, fault));
  // alertentity takes its whole text; attachtotag a targetname, then a scriptName
  CHECK(
      sv::rtcw_entity_command_read(act(RtcwEntityAction::kAlertEntity, "two words"), l, c, fault));
  CHECK(c.target == 3);
  CHECK(sv::rtcw_entity_command_read(act(RtcwEntityAction::kAttachToTag, "lift tag_top"), l, c,
                                     fault));
  CHECK(c.target == 1 && c.name == "tag_top");
  CHECK(!sv::rtcw_entity_command_read(act(RtcwEntityAction::kAttachToTag, "lift"), l, c, fault));
}

TEST(rtcw_entity_commands_decode_their_words) {
  const sv::RtcwSpLevel l = level();
  RtcwEntityCommand c;
  std::string fault;
  CHECK(sv::rtcw_entity_command_read(act(RtcwEntityAction::kFaceAngles, "0 270 0 gototime accel"),
                                     l, c, fault));
  CHECK(c.angles[1] == 270.0f && (c.flags & sv::kRtcwCommandMoveTime) &&
        (c.flags & sv::kRtcwCommandAccel));
  CHECK(!sv::rtcw_entity_command_read(act(RtcwEntityAction::kFaceAngles, "0 90 0"), l, c, fault));
  CHECK(sv::rtcw_entity_command_read(act(RtcwEntityAction::kMissionSuccess, "2 NoDisplay"), l, c,
                                     fault));
  CHECK(c.first == 2 && (c.flags & sv::kRtcwCommandNoDisplay));
  CHECK(
      !sv::rtcw_entity_command_read(act(RtcwEntityAction::kMissionSuccess, "2 loud"), l, c, fault));
  CHECK(sv::rtcw_entity_command_read(act(RtcwEntityAction::kMissionFailed, ""), l, c, fault));
  CHECK(c.ms == 6000 && c.first == 0);
  CHECK(sv::rtcw_entity_command_read(act(RtcwEntityAction::kMusicPlay, "sound/music/a.wav 900"), l,
                                     c, fault));
  CHECK(c.name == "sound/music/a.wav" && c.ms == 0);  // mu_play ignores its fade
  CHECK(sv::rtcw_entity_command_read(act(RtcwEntityAction::kMusicStart, "sound/music/a.wav 900"), l,
                                     c, fault));
  CHECK(c.ms == 900);
  CHECK(!sv::rtcw_entity_command_read(act(RtcwEntityAction::kMusicFade, "0.5"), l, c, fault));
  CHECK(sv::rtcw_entity_command_read(act(RtcwEntityAction::kPlaySound, "sound/x.wav LOOPING"), l, c,
                                     fault));
  CHECK(c.flags & sv::kRtcwCommandLooping);
  CHECK(!sv::rtcw_entity_command_read(act(RtcwEntityAction::kPlayAnim, "0 10 rate"), l, c, fault));
}

TEST(rtcw_entity_anim_frames_and_hold) {
  const sv::RtcwSpLevel l = level();
  RtcwEntityCommand c;
  std::string fault;
  // no option word: one frame shown, over at once
  CHECK(sv::rtcw_entity_command_read(act(RtcwEntityAction::kPlayAnim, "0 10"), l, c, fault));
  sv::RtcwEntityAnim a = sv::rtcw_entity_anim(c, 0, false);
  CHECK(a.frame == 0 && a.over && !a.animate);
  // a rate: runs first to last at 20 a second (500 ms here), shown at 10 a second
  CHECK(
      sv::rtcw_entity_command_read(act(RtcwEntityAction::kPlayAnim, "0 10 rate 10"), l, c, fault));
  a = sv::rtcw_entity_anim(c, 250, false);
  CHECK(a.frame == 2 && a.animate && !a.over);
  a = sv::rtcw_entity_anim(c, 500, false);
  CHECK(a.frame == 5 && a.over && !a.animate);
  // looping for a time
  CHECK(sv::rtcw_entity_command_read(act(RtcwEntityAction::kPlayAnim, "4 8 looping 1000"), l, c,
                                     fault));
  a = sv::rtcw_entity_anim(c, 300, false);
  CHECK(a.frame == 6 && a.animate && !a.over);  // frame 10 wraps to 6
  CHECK(sv::rtcw_entity_anim(c, 1000, false).over);
  // forever: over at once, still turning; until the marker: while the move lasts
  CHECK(sv::rtcw_entity_command_read(act(RtcwEntityAction::kPlayAnim, "4 8 looping forever"), l, c,
                                     fault));
  a = sv::rtcw_entity_anim(c, 0, false);
  CHECK(a.over && a.animate);
  CHECK(sv::rtcw_entity_command_read(
      act(RtcwEntityAction::kPlayAnim, "4 8 looping untilreachmarker"), l, c, fault));
  CHECK(!sv::rtcw_entity_anim(c, 5000, true).over && sv::rtcw_entity_anim(c, 0, false).over);
  // too few words: the game only prints a note
  CHECK(sv::rtcw_entity_command_read(act(RtcwEntityAction::kPlayAnim, "4"), l, c, fault));
  a = sv::rtcw_entity_anim(c, 0, false);
  CHECK(a.frame == -1 && a.over);
}

TEST(rtcw_entity_turn_the_short_way) {
  const float from[3] = {0.0f, 350.0f, 0.0f};
  const float to[3] = {0.0f, 10.0f, 0.0f};
  cl::RtcwTrajectory t = sv::rtcw_entity_turn(from, to, 1000, 500, 0);
  CHECK(t.kind == cl::kRtcwTrLinearStop && t.time == 500 && t.duration == 1000);
  CHECK(t.base[1] == 350.0f && t.delta[1] == 20.0f);
  t = sv::rtcw_entity_turn(from, to, 1000, 500, sv::kRtcwCommandDeccel);
  CHECK(t.kind == cl::kRtcwTrDecelerate && t.delta[1] == 40.0f);
  t = sv::rtcw_entity_turn(to, from, 0, 0, sv::kRtcwCommandAccel);
  CHECK(t.kind == cl::kRtcwTrLinearStop && t.delta[1] == 0.0f);
}
