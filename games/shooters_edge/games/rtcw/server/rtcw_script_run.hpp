// RETURN TO CASTLE WOLFENSTEIN'S LEVEL SCRIPTS RUN: an entity's or a cast member's block
// (rtcw_script.hpp) driven by the events the game sends it and by the game's frames.
//
// - **An event** (`trigger door1`, `pain 50`, `death`): the block's first event of that kind whose
//   parameters answer it starts. An event with no parameters answers every event of its kind;
//   `trigger`, `activate` and a cast's other named events answer the same name (without regard to
//   case); `pain` answers when the event's number lies above the health the entity had after the
//   hit and at or below what it had before it (`"<after> <before>"`). A cast's named event with an
//   empty name also answers any name.
// - **Starting an event** runs its actions at once, in the same frame. When they all finish, the
//   entity goes back to whatever it was running before (the event was a side trip); when one holds
//   (a `wait`, a move under way), the earlier run is dropped and this one carries on in the
//   entity's next frames. Every start counts up the run's id, so a caller can tell whether the
//   entity's run changed under it.
// - **A frame** carries the run on: actions are tried in order from the one that held; one that is
//   not finished holds the rest until a later frame. The matching, the run's place and the walk
//   over the actions are the generation's level script runner (gen3/level_script.hpp:
//   `script_find_event`, `ScriptRunner`, `script_run`, `script_waited`); the gate before a frame
//   (a held world, a paused cast, the player's run while a save loads) and the side trip's
//   return (a cast keeps its cleared goal) are this game's. A move or an animation the script
//   started goes on every frame first, whether an event runs or not.
// - **The run's own actions**, the same for every entity: `wait <ms>` (finished once more than that
//   has passed since the action started), `accum <n> <op> <m>` (eight counters an entity; `inc`,
//   `set`, `random`, `bitset`, `bitreset`, and the six `abort_if_` tests that end the event when
//   they hold), `resetscript` (an entity's: holds once in the frame its action started, then lets
//   the event go on), `backupscript` (keeps where the run stood at the start of this frame, once
//   until restored) and `restorescript` (goes back to it and holds until the next frame). Every
//   other action is the game's (`Host::act`).
// - **A cast member's run** differs: it does not go on while the cast is paused by its script
//   (unless forced), the player's own run holds every event but `spawn` while a saved game is
//   still loading, and the cast keeps the target of a move it chases (`goto_id`, `goto_entity`)
//   and whether the action is being tried for the first time (`first_call`), both reset as each
//   action starts.
//
// The Host a run is given: `bool held()` (true while a saved game is pending or the mission's
// figures are on the screen: no entity script runs), `bool loading()` (a saved game still loading:
// the player's cast run holds), `bool act(Script&, const RtcwScriptAction&)`
// (a game action: true when finished), `void carry_on(Script&)` (a move or animation under way),
// `void stop_moving(Script&)` (a `backupscript` while moving: the entity stops where it is),
// `ge::core::Rng& rng()` and `void fault(std::string)` (a script that cannot go on).
//
// ge:summary Return to Castle Wolfenstein's level scripts run: events, frames, waits, counters
// ge:keywords rtcw script-run script-event script-status accum wait resetscript backupscript
// ge:keywords restorescript script-id first-call pause campaign rtcw_entity_script_event
// ge:skill shooter quakec
// ge:test tests/rtcw_script_run_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/prng.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_script.hpp"

namespace shooters_edge::server {

inline constexpr int kRtcwScriptCounters = 8;
using RtcwScriptCounters = std::array<int32_t, kRtcwScriptCounters>;

// Where a run stands. Copied whole by an event that finishes at once and by backup and restore.
struct RtcwScriptStatus {
  // The kit's runner: the event running (-1 none), the action being tried, when that action
  // started (ms of game time), and the run id that counts every event started.
  ge::gen3::ScriptRunner run;
  uint32_t flags = 0;        // RtcwScriptFlag bits
  int32_t goto_id = -1;      // a cast's: the marker or cast a move chases
  int32_t goto_entity = -1;  // a cast's: the entity it chases
};

enum RtcwScriptFlag : uint8_t {
  kRtcwScriptMoving = 1u << 0,          // an entity's move under way (`gotomarker`)
  kRtcwScriptAnimating = 1u << 1,       // an entity's animation under way (`playanim`)
  kRtcwScriptWaitingRestore = 1u << 2,  // backed up, waiting for `restorescript`
  kRtcwScriptFirstCall = 1u << 3,       // a cast's action tried for the first time
  kRtcwScriptUnharmed = 1u << 4,        // no other cast harms it (`noaidamage`)
};

// One entity's or cast member's script: its block's events and its run.
struct RtcwScript {
  RtcwScriptKind kind = RtcwScriptKind::kEntity;
  std::string name;                     // the scriptname or ainame
  std::vector<RtcwScriptEvent> events;  // the block's events (none: nothing runs)
  ge::gen3::ScriptBlock shape;          // the same block as the kit read it (RtcwScriptBlock::kit)
  RtcwScriptStatus status;
  RtcwScriptStatus at_frame;  // `status` as the frame began (what a backup keeps)
  RtcwScriptStatus backup;
  RtcwScriptCounters counters{};
  int32_t pause_until = 0;  // a cast's: its run does not go on through this time
  bool player = false;      // a cast's: the player's own run
  int32_t tag = -1;         // the caller's own number for the script (its index in a list)
};

// The event's index in the block that answers `kind` with `params`, or -1 (the kit's match by
// the kind's rules, rtcw_script_words).
inline int rtcw_script_answer(const RtcwScript& s, uint8_t kind, std::string_view params) {
  return ge::gen3::script_find_event(s.shape, rtcw_script_words(s.kind), kind, params);
}

// `accum`'s words on `counters`: true when the event must end here (an `abort_if_` held). A fault
// (a missing word, a counter out of range, an unknown op, `random 0`) goes to `fault`.
bool rtcw_script_accum(RtcwScriptCounters& counters, std::span<const std::string> words,
                       ge::core::Rng& rng, std::string& fault);

// The run's own actions on `s` at `time`: the answer when `a` is one of them (true: finished).
// Returns false in `handled` for an action that is the game's.
template <class Host>
bool rtcw_script_own(RtcwScript& s, const RtcwScriptAction& a, int32_t time, Host& host,
                     bool& handled);

// Carries `s` on in a frame at `time`: true when nothing is left running. `force` lets a paused
// cast member's run go on (an event's own start).
template <class Host>
bool rtcw_script_run(RtcwScript& s, int32_t time, Host& host, bool force = false);

// The event of `kind` with `params` that answers made the one `s` runs, from its first action; none
// of it has run yet. False when nothing answers.
inline bool rtcw_script_enter(RtcwScript& s, uint8_t kind, std::string_view params, int32_t time) {
  const int index = rtcw_script_answer(s, kind, params);
  if (index < 0) return false;
  s.status.run.event = index;
  s.status.run.action = 0;
  s.status.run.changed_ms = time;
  ++s.status.run.run_id;
  if (s.kind == RtcwScriptKind::kCast) {
    s.status.goto_id = -1;
    s.status.goto_entity = -1;
    s.status.flags |= kRtcwScriptFirstCall;
  }
  return true;
}

// Sends `s` an event of `kind` with `params` at `time`, starting the answering event.
template <class Host>
void rtcw_script_event(RtcwScript& s, uint8_t kind, std::string_view params, int32_t time,
                       Host& host);

// Whether a `trigger` action of `self` is done once its target's event has been sent: `id_before`
// is self's run id before. A trigger that changed the run it stands in must not go on in it (the
// new event goes on next frame): a cast's trigger is not done when its own run changed (whoever
// it reached), an entity's when it triggered itself and changed its run. An entity's trigger to a
// cast member is always done.
inline bool rtcw_script_trigger_done(const RtcwScript& self, int32_t id_before, bool target_is_self,
                                     bool target_is_cast) {
  const bool same = self.status.run.run_id == id_before;
  if (self.kind == RtcwScriptKind::kCast) return same;
  return target_is_cast || !target_is_self || same;
}

// The frame's start: what a `backupscript` in this frame keeps.
inline void rtcw_script_frame_begins(RtcwScript& s) { s.at_frame = s.status; }

// ---- definitions ----

namespace rtcw_script_detail {

inline bool is(const RtcwScript& s, const RtcwScriptAction& a, RtcwEntityAction e,
               RtcwCastAction c) {
  return s.kind == RtcwScriptKind::kEntity ? a.op == static_cast<uint8_t>(e)
                                           : a.op == static_cast<uint8_t>(c);
}

// Ends the running event at its last action (an `abort_if_` held).
inline void end_event(RtcwScript& s) {
  s.status.run.action =
      static_cast<int32_t>(s.events[static_cast<size_t>(s.status.run.event)].actions.size()) - 1;
}

int32_t read_whole(std::string_view word);

}  // namespace rtcw_script_detail

template <class Host>
bool rtcw_script_own(RtcwScript& s, const RtcwScriptAction& a, int32_t time, Host& host,
                     bool& handled) {
  using rtcw_script_detail::is;
  handled = true;
  const bool entity = s.kind == RtcwScriptKind::kEntity;
  if (is(s, a, RtcwEntityAction::kAccum, RtcwCastAction::kAccum)) {
    std::string fault;
    const bool end = rtcw_script_accum(s.counters, a.words, host.rng(), fault);
    if (!fault.empty()) host.fault(s.name + ": accum " + a.text + ": " + fault);
    if (end) rtcw_script_detail::end_event(s);
    return true;
  }
  if (is(s, a, RtcwEntityAction::kBackupScript, RtcwCastAction::kBackupScript)) {
    if (!(s.status.flags & kRtcwScriptWaitingRestore)) {
      if (entity && (s.status.flags & kRtcwScriptMoving)) {
        s.status.flags &= ~kRtcwScriptMoving;
        host.stop_moving(s);
      }
      s.backup = s.at_frame;
      s.status.flags |= kRtcwScriptWaitingRestore;
    }
    return true;
  }
  if (is(s, a, RtcwEntityAction::kRestoreScript, RtcwCastAction::kRestoreScript)) {
    s.status = s.backup;
    if (entity) {
      s.status.run.changed_ms = time;
    } else {
      s.status.goto_id = -1;
      s.status.goto_entity = -1;
    }
    return false;
  }
  if (entity && a.op == static_cast<uint8_t>(RtcwEntityAction::kWait)) {
    if (a.words.empty()) {
      host.fault(s.name + ": wait must have a duration");
      return true;
    }
    return ge::gen3::script_waited(s.status.run, rtcw_script_detail::read_whole(a.words[0]), time);
  }
  if (entity && a.op == static_cast<uint8_t>(RtcwEntityAction::kResetScript)) {
    return time != s.status.run.changed_ms;
  }
  handled = false;
  return false;
}

// What a run may do this frame, decided before its first action: go on, report the event over
// (nothing left to run), or hold for a later frame.
enum class RtcwScriptGate : uint8_t { kGo, kOver, kHold };

template <class Host>
RtcwScriptGate rtcw_script_gate(RtcwScript& s, int32_t time, Host& host, bool force) {
  const auto over = [&s] {
    s.status.run.event = -1;
    return RtcwScriptGate::kOver;
  };
  if (s.kind == RtcwScriptKind::kCast) {
    // a cast: idle, empty, waiting on the save to load, or paused
    if (s.status.run.event < 0) return RtcwScriptGate::kOver;
    if (s.events.empty()) return over();
    const bool spawning = s.events[static_cast<size_t>(s.status.run.event)].kind ==
                          static_cast<uint8_t>(RtcwCastEvent::kSpawn);
    if (s.player && !spawning && host.loading()) return RtcwScriptGate::kHold;
    return force || time > s.pause_until ? RtcwScriptGate::kGo : RtcwScriptGate::kOver;
  }
  // an entity: the whole world held, nothing scripted, or a move it carries on with first
  if (host.held()) return RtcwScriptGate::kHold;
  if (s.events.empty()) return over();
  if (s.status.flags & (kRtcwScriptMoving | kRtcwScriptAnimating)) host.carry_on(s);
  return s.status.run.event < 0 ? RtcwScriptGate::kOver : RtcwScriptGate::kGo;
}

template <class Host>
bool rtcw_script_run(RtcwScript& s, int32_t time, Host& host, bool force) {
  const RtcwScriptGate gate = rtcw_script_gate(s, time, host, force);
  if (gate != RtcwScriptGate::kGo) return gate == RtcwScriptGate::kOver;
  const int32_t running = s.status.run.event;
  bool held = false;
  ge::gen3::script_run(
      s.status.run, s.shape, time,
      [&](const ge::gen3::ScriptAction&, ge::gen3::ScriptRunner& r) {
        const RtcwScriptAction& step =
            s.events[static_cast<size_t>(r.event)].actions[static_cast<size_t>(r.action)];
        bool shared = false;
        const bool finished =
            rtcw_script_own(s, step, time, host, shared) || (!shared && host.act(s, step));
        if (s.kind != RtcwScriptKind::kCast) {
          held = !finished;
        } else if (finished) {
          // the next action is a first call with no goal
          s.status.flags |= kRtcwScriptFirstCall;
          s.status.goto_id = -1;
          s.status.goto_entity = -1;
        } else {
          held = true;
          // carrying on next frame: no longer a first call, unless the action
          // moved the cast to another event
          if (s.status.run.event == running) s.status.flags &= ~kRtcwScriptFirstCall;
        }
        return finished;
      },
      [&](const ge::gen3::ScriptEvent&, const ge::gen3::ScriptAction&) {
        if constexpr (requires { host.comes_to(s, s.events[0].actions[0], time); }) {
          const ge::gen3::ScriptRunner& at = s.status.run;
          host.comes_to(s, s.events[size_t(at.event)].actions[size_t(at.action)], time);
        }
      },
      !force);  // forced: an event's own start, whose first step has not been told
  return !held && s.status.run.event < 0;
}

template <class Host>
void rtcw_script_event(RtcwScript& s, uint8_t kind, std::string_view params, int32_t time,
                       Host& host) {
  const RtcwScriptStatus before = s.status;
  if (!rtcw_script_enter(s, kind, params, time)) return;
  if (!rtcw_script_run(s, time, host, true)) return;
  // ended in this call: the earlier run carries on (a cast keeps its cleared goal)
  if (s.kind == RtcwScriptKind::kEntity) {
    s.status = before;
  } else {
    s.status.run = before.run;
    s.status.flags = before.flags;
  }
}

}  // namespace shooters_edge::server
