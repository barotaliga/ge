// Return to Castle Wolfenstein's entity script commands: the reading, the anim frames, the turn.
//
// ge:summary Return to Castle Wolfenstein's entity script commands: decoding, names, anim, turn
// ge:keywords rtcw entity-script gotomarker faceangles playanim trigger rtcw_entity_command
// ge:skill shooter classic
// ge:test tests/rtcw_script_entity_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_script_entity.hpp"

#include <cstddef>

#include "gen3/text.hpp"

namespace shooters_edge::server {

namespace {

using Act = RtcwEntityAction;
using ge::gen3::read_float;
using ge::gen3::read_int;
using ge::gen3::same_text;

bool is_cast(const RtcwSpEntity& e) {
  return e.spawn >= kRtcwSpawnAiSoldier && e.spawn <= kRtcwSpawnAiCivilian;
}

// The word at `i`, or empty past the end.
std::string_view word(const RtcwScriptAction& a, size_t i) {
  return i < a.words.size() ? std::string_view(a.words[i]) : std::string_view();
}

bool refuse(std::string& fault, const RtcwScriptAction& a, std::string_view why) {
  fault = a.name;
  fault += ' ';
  fault += a.text;
  fault += ": ";
  fault += why;
  return false;
}

bool refuse_name(std::string& fault, const RtcwScriptAction& a, std::string_view what,
                 std::string_view name) {
  std::string why = "no ";
  why += what;
  why += " is called \"";
  why += name;
  why += "\" on this map";
  return refuse(fault, a, why);
}

// The option words of gotomarker and faceangles from `from` on.
uint16_t motion_options(const RtcwScriptAction& a, size_t from) {
  uint16_t flags = 0;
  for (size_t i = from; i < a.words.size(); ++i) {
    const std::string_view w = a.words[i];
    if (same_text(w, "accel"))
      flags |= kRtcwCommandAccel;
    else if (same_text(w, "deccel"))
      flags |= kRtcwCommandDeccel;
    else if (same_text(w, "wait"))
      flags |= kRtcwCommandWait;
    else if (same_text(w, "turntotarget"))
      flags |= kRtcwCommandTurn;
  }
  return flags;
}

bool read_goto(const RtcwScriptAction& a, const RtcwSpLevel& level, RtcwEntityCommand& c,
               std::string& fault) {
  if (word(a, 0).empty()) return refuse(fault, a, "a marker's name must come first");
  c.target = rtcw_entity_by_target_name(level, word(a, 0));
  if (c.target < 0) return refuse_name(fault, a, "marker", word(a, 0));
  if (word(a, 1).empty()) return refuse(fault, a, "a speed must follow the marker");
  c.speed = read_float(word(a, 1));
  c.flags = motion_options(a, 2) &
            (kRtcwCommandAccel | kRtcwCommandDeccel | kRtcwCommandWait | kRtcwCommandTurn);
  return true;
}

bool read_trigger(const RtcwScriptAction& a, const RtcwSpLevel& level, RtcwEntityCommand& c,
                  std::string& fault) {
  if (word(a, 0).empty() || word(a, 1).empty())
    return refuse(fault, a, "a name and an event must follow");
  c.name = word(a, 1);
  if (word(a, 0) == "player") {
    c.reaches = RtcwTriggerTarget::kCast;
    return true;
  }
  c.target = rtcw_entity_cast(level, word(a, 0));
  if (c.target >= 0) {
    c.reaches = RtcwTriggerTarget::kCast;
    return true;
  }
  c.target = rtcw_entity_by_script_name(level, word(a, 0));
  if (c.target >= 0) {
    c.reaches = RtcwTriggerTarget::kEntity;
    return true;
  }
  return refuse_name(fault, a, "cast or scripted thing", word(a, 0));
}

bool read_face(const RtcwScriptAction& a, RtcwEntityCommand& c, std::string& fault) {
  if (a.words.size() < 4) return refuse(fault, a, "pitch, yaw, roll and a time must follow");
  for (size_t i = 0; i < 3; ++i) c.angles[i] = static_cast<float>(read_int(a.words[i]));
  if (same_text(a.words[3], "gototime"))
    c.flags |= kRtcwCommandMoveTime;
  else
    c.ms = read_int(a.words[3]);
  // only the word straight after the time counts
  if (same_text(word(a, 4), "accel")) c.flags |= kRtcwCommandAccel;
  if (same_text(word(a, 4), "deccel")) c.flags |= kRtcwCommandDeccel;
  return true;
}

// A `playanim` the game would only print a note for is read with no options and no frames: it
// is then over at once and leaves the frame.
bool read_anim(const RtcwScriptAction& a, RtcwEntityCommand& c, std::string& fault) {
  if (a.words.size() < 2) {
    c.first = c.last = -1;
    return true;
  }
  c.first = read_int(a.words[0]);
  c.last = read_int(a.words[1]);
  size_t i = 2;
  if (word(a, i).empty()) return true;
  c.flags |= kRtcwCommandOptions;
  if (same_text(word(a, i), "looping")) {
    c.flags |= kRtcwCommandLooping;
    const std::string_view len = word(a, i + 1);
    if (len.empty()) {
      c.flags = 0;
      c.first = c.last = -1;
      return true;
    }
    if (same_text(len, "untilreachmarker"))
      c.flags |= kRtcwCommandUntilMarker;
    else if (same_text(len, "forever"))
      c.flags |= kRtcwCommandForever;
    else
      c.ms = read_int(len);
    i += 2;
  }
  if (same_text(word(a, i), "rate")) {
    if (word(a, i + 1).empty()) return refuse(fault, a, "a rate must follow the word rate");
    c.rate = read_int(word(a, i + 1));
  }
  return true;
}

bool read_success(const RtcwScriptAction& a, RtcwEntityCommand& c, std::string& fault) {
  if (word(a, 0).empty()) return refuse(fault, a, "an objective's number must follow");
  c.first = read_int(word(a, 0));
  if (word(a, 1).empty()) return true;
  if (!same_text(word(a, 1), "nodisplay")) return refuse(fault, a, "only nodisplay may follow");
  c.flags |= kRtcwCommandNoDisplay;
  return true;
}

bool read_tag(const RtcwScriptAction& a, const RtcwSpLevel& level, RtcwEntityCommand& c,
              std::string& fault) {
  if (word(a, 0).empty()) return refuse(fault, a, "a name and a tag must follow");
  c.target = rtcw_entity_by_target_name(level, word(a, 0));
  if (c.target < 0) {
    for (size_t i = 0; i < level.entities.size() && c.target < 0; ++i)
      if (same_text(level.entities[i].script_name, word(a, 0))) c.target = static_cast<int32_t>(i);
  }
  if (c.target < 0) return refuse_name(fault, a, "thing", word(a, 0));
  if (word(a, 1).empty()) return refuse(fault, a, "a tag must follow the name");
  c.name = word(a, 1);
  return true;
}

// The commands that carry a word or two and need nothing found.
bool read_words(const RtcwScriptAction& a, RtcwEntityCommand& c, std::string& fault) {
  switch (static_cast<Act>(a.op)) {
    case Act::kPlaySound:
      c.name = word(a, 0);
      if (same_text(word(a, 1), "looping")) c.flags |= kRtcwCommandLooping;
      return true;
    case Act::kMusicStart:
    case Act::kMusicPlay:
    case Act::kMusicQueue:
      if (word(a, 0).empty()) return refuse(fault, a, "a music file must follow");
      c.name = word(a, 0);
      // mu_play starts at full volume whatever follows
      if (static_cast<Act>(a.op) == Act::kMusicStart && !word(a, 1).empty())
        c.ms = read_int(word(a, 1));
      return true;
    case Act::kMusicStop:
      if (!word(a, 0).empty()) c.ms = read_int(word(a, 0));
      return true;
    case Act::kMusicFade:
      if (word(a, 0).empty() || word(a, 1).empty())
        return refuse(fault, a, "a volume and a fade time must follow");
      c.speed = read_float(word(a, 0));
      c.ms = read_int(word(a, 1));
      return true;
    case Act::kMissionFailed:
      c.ms = (word(a, 0).empty() ? 6 : read_int(word(a, 0))) * 1000;
      c.first = word(a, 1).empty() ? 0 : read_int(word(a, 1));
      if (c.first < 0) c.first = 0;
      return true;
    case Act::kStartCam:
      if (word(a, 0).empty()) return refuse(fault, a, "a camera file must follow");
      c.name = word(a, 0);
      return true;
    case Act::kPrint:
      if (a.text.empty()) return refuse(fault, a, "some text must follow");
      c.name = a.text;
      return true;
    case Act::kSetHealth:
      if (a.text.empty()) return refuse(fault, a, "a health must follow");
      c.health = read_int(a.text);
      return true;
    case Act::kWait:
      if (word(a, 0).empty()) return refuse(fault, a, "a time must follow");
      c.ms = read_int(word(a, 0));
      return true;
    default:
      c.name = a.text;
      return true;
  }
}

}  // namespace

int32_t rtcw_entity_by_target_name(const RtcwSpLevel& level, std::string_view name) {
  for (size_t i = 0; i < level.entities.size(); ++i)
    if (same_text(level.entities[i].target_name, name)) return static_cast<int32_t>(i);
  return -1;
}

int32_t rtcw_entity_cast(const RtcwSpLevel& level, std::string_view name) {
  for (size_t i = 0; i < level.entities.size(); ++i)
    if (is_cast(level.entities[i]) && level.entities[i].ai_name == name)
      return static_cast<int32_t>(i);
  return -1;
}

int32_t rtcw_entity_by_script_name(const RtcwSpLevel& level, std::string_view name) {
  for (size_t i = 0; i < level.entities.size(); ++i)
    if (level.entities[i].scripted && same_text(level.entities[i].script_name, name))
      return static_cast<int32_t>(i);
  return -1;
}

bool rtcw_entity_command_read(const RtcwScriptAction& action, const RtcwSpLevel& level,
                              RtcwEntityCommand& out, std::string& fault) {
  out = RtcwEntityCommand{};
  out.op = action.op;
  switch (static_cast<Act>(action.op)) {
    case Act::kGotoMarker:
      return read_goto(action, level, out, fault);
    case Act::kTrigger:
      return read_trigger(action, level, out, fault);
    case Act::kAlertEntity:
      if (action.text.empty()) return refuse(fault, action, "a name must follow");
      out.target = rtcw_entity_by_target_name(level, action.text);
      if (out.target < 0) return refuse_name(fault, action, "thing", action.text);
      return true;
    case Act::kFaceAngles:
      return read_face(action, out, fault);
    case Act::kPlayAnim:
      return read_anim(action, out, fault);
    case Act::kMissionSuccess:
      return read_success(action, out, fault);
    case Act::kAttachToTag:
      return read_tag(action, level, out, fault);
    default:
      return read_words(action, out, fault);
  }
}

RtcwEntityAnim rtcw_entity_anim(const RtcwEntityCommand& c, int32_t ms, bool moving) {
  RtcwEntityAnim out;
  if (c.first < 0) {  // the note the game prints instead: nothing changes
    out.frame = -1;
    out.over = true;
    return out;
  }
  const bool looping = (c.flags & kRtcwCommandLooping) != 0;
  const bool forever = (c.flags & kRtcwCommandForever) != 0;
  // frames shown at the rate; a rate of nothing never leaves the first
  int32_t ideal = c.first;
  if (c.rate > 0) {
    const float step = static_cast<float>(1000.0 / static_cast<double>(c.rate));
    ideal += static_cast<int32_t>(static_cast<float>(ms) / step);
  }
  if (looping) {
    const int32_t span = c.last - c.first;
    out.frame = span != 0 ? c.first + (ideal - c.first) % span : c.first;
    out.animate = true;
  } else if (ideal > c.last) {
    out.frame = c.last;
  } else {
    out.frame = ideal;
    out.animate = true;
  }
  if (forever) {
    out.over = true;
    return out;
  }
  // how long the command holds the script
  bool over = true;
  if (c.flags & kRtcwCommandOptions) {
    if (!looping)
      over = (c.last - c.first) * 50 <= ms;
    else if (c.flags & kRtcwCommandUntilMarker)
      over = !moving;
    else
      over = c.ms <= ms;
  }
  if (over) out.animate = false;
  out.over = over;
  return out;
}

ge::classic::RtcwTrajectory rtcw_entity_turn(const float from[3], const float to[3], int32_t ms,
                                             int32_t time, uint16_t flags) {
  ge::classic::RtcwTrajectory t;
  t.kind = ge::classic::kRtcwTrLinearStop;
  t.time = time;
  t.duration = ms;
  for (int i = 0; i < 3; ++i) {
    t.base[i] = from[i];
    // the short way round
    float diff = to[i] - from[i];
    while (diff > 180.0f) diff -= 360.0f;
    while (diff < -180.0f) diff += 360.0f;
    if (ms == 0) continue;
    if (flags & (kRtcwCommandAccel | kRtcwCommandDeccel)) {
      t.delta[i] = static_cast<float>(2000.0 * static_cast<double>(diff) / static_cast<double>(ms));
    } else {
      t.delta[i] = diff * static_cast<float>(1000.0 / static_cast<double>(ms));
    }
  }
  if (ms != 0 && (flags & kRtcwCommandAccel))
    t.kind = ge::classic::kRtcwTrAccelerate;
  else if (ms != 0 && (flags & kRtcwCommandDeccel))
    t.kind = ge::classic::kRtcwTrDecelerate;
  return t;
}

}  // namespace shooters_edge::server
