// Plays a figure's animation script on a body (rtcw_anim_play.hpp).
//
// ge:summary Plays Return to Castle Wolfenstein's animation commands on a body's legs and torso
// ge:keywords rtcw animation play-anim legs torso timer priority command movetype event
// ge:skill classic morph
// ge:test tests/rtcw_anim_play_test.cpp
#include "shooters_edge/games/rtcw/defs/rtcw_anim_play.hpp"

namespace ge::classic {

namespace {

constexpr int32_t kTakesBelowMs = 50;  // a part takes a new clip when its timer is under this
constexpr int32_t kPaddingMs = 150;    // single player: added to a set timer
constexpr int32_t kCommandMs = 50;     // added to a command's duration
constexpr int32_t kMultiClipMs = 50;   // multiplayer: added to a clip's own duration

// One part takes the clip; true when it started it.
bool take(const RtcwAnimTable& table, RtcwRelease release, int clip, int32_t duration,
          bool set_timer, bool is_continue, bool force, uint16_t* part, int32_t* timer) {
  const int playing = *part & ~kRtcwAnimToggle;
  bool takes = *timer < kTakesBelowMs;
  if (!takes && force) {
    takes = release == RtcwRelease::kMulti ||
            table.clips[size_t(clip)].priority >= table.clips[size_t(playing)].priority;
  }
  if (!takes) return false;
  const int32_t timer_ms = duration + (release == RtcwRelease::kSingle ? kPaddingMs : 0);
  if (!is_continue || playing != clip) {
    *part = uint16_t(((*part & kRtcwAnimToggle) ^ kRtcwAnimToggle) | clip);
    if (set_timer) *timer = timer_ms;
    return true;
  }
  if (set_timer && table.clips[size_t(clip)].loop_frames) *timer = timer_ms;
  return false;
}

RtcwAnimPlayed run_drawn(const RtcwAnimScript& script, const RtcwAnimTable& table, int item,
                         uint32_t draw, bool is_continue, bool force, RtcwAnimBody* body) {
  if (item < 0) return {};
  const RtcwAnimItem& it = script.items[size_t(item)];
  if (it.commands.empty()) return {};
  const RtcwAnimCommand& command = it.commands[draw % it.commands.size()];
  return {rtcw_run_command(table, script.release, command, true, is_continue, force, body),
          &command};
}

}  // namespace

int32_t rtcw_play_clip(const RtcwAnimTable& table, RtcwRelease release, int clip, int8_t part,
                       int32_t force_ms, bool set_timer, bool is_continue, bool force,
                       RtcwAnimBody* body) {
  int32_t duration = force_ms;
  if (!duration) {
    duration =
        table.clips[size_t(clip)].duration_ms + (release == RtcwRelease::kMulti ? kMultiClipMs : 0);
  }
  bool legs_took = false;
  if (part == kRtcwPartLegs || part == kRtcwPartBoth) {
    legs_took = take(table, release, clip, duration, set_timer, is_continue, force, &body->legs,
                     &body->legs_ms);
  }
  if (part == kRtcwPartTorso || part == kRtcwPartBoth) {
    take(table, release, clip, duration, set_timer, is_continue, force, &body->torso,
         &body->torso_ms);
  }
  return legs_took ? duration : -1;
}

int32_t rtcw_run_command(const RtcwAnimTable& table, RtcwRelease release,
                         const RtcwAnimCommand& command, bool set_timer, bool is_continue,
                         bool force, RtcwAnimBody* body) {
  // Both parts run for the first part's duration.
  const int32_t duration = command.duration[0] + kCommandMs;
  bool legs_took = false;
  for (size_t i = 0; i < 2; ++i) {
    const int8_t part = command.part[i];  // -1: a word that names no part
    if (!part) continue;
    const bool played = rtcw_play_clip(table, release, command.clip[i], part, duration, set_timer,
                                       is_continue, force, body) > -1;
    if (part == kRtcwPartBoth || part == kRtcwPartLegs) legs_took = played;
  }
  return legs_took ? duration : -1;
}

int32_t rtcw_play_move(const RtcwAnimScript& script, const RtcwAnimTable& table, int client,
                       int state, int movetype, bool is_continue, RtcwAnimNow* now,
                       RtcwAnimBody* body) {
  if (body->dead && !(script.release == RtcwRelease::kMulti && movetype == kRtcwMoveFallen)) {
    return -1;
  }
  const int item = rtcw_move_item(script, state, movetype, *now);
  if (item < 0) return -1;
  // The movetype condition holds the one bit.
  now->value[kRtcwCondMovetype] = {0, 0};
  now->value[kRtcwCondMovetype][size_t(movetype / 32)] = 1u << (movetype % 32);
  const RtcwAnimItem& it = script.items[size_t(item)];
  if (it.commands.empty()) return 0;
  const RtcwAnimCommand& command = it.commands[size_t(client) % it.commands.size()];
  return rtcw_run_command(table, script.release, command, false, is_continue, false, body) != -1
             ? 1
             : 0;
}

RtcwAnimPlayed rtcw_play_event(const RtcwAnimScript& script, const RtcwAnimTable& table, int event,
                               uint32_t draw, bool is_continue, bool force, const RtcwAnimNow& now,
                               RtcwAnimBody* body) {
  if (event != kRtcwEventDeath && body->dead) return {};
  return run_drawn(script, table, rtcw_event_item(script, event, now), draw, is_continue, force,
                   body);
}

RtcwAnimPlayed rtcw_play_state_change(const RtcwAnimScript& script, const RtcwAnimTable& table,
                                      int old_state, int new_state, uint32_t draw,
                                      const RtcwAnimNow& now, RtcwAnimBody* body) {
  if (body->dead) return {};
  return run_drawn(script, table, rtcw_state_change_item(script, old_state, new_state, now), draw,
                   false, false, body);
}

}  // namespace ge::classic
