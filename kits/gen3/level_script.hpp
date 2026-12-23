// A LEVEL'S EVENT SCRIPTS, as games on this technology run them: a text of named blocks, each a
// list of events, each a list of actions. A thing in the level (a mover, a character) owns the
// block named for it; when something happens to it an event fires, and its actions run one after
// another, each reporting done (go on at once) or not yet (ask again next frame), so a script can
// wait for a time, for a mover to arrive or for another script. The kit reads the text and runs
// the events; the game names its events and actions, says how each event's argument matches,
// and performs each action.
//
// - **Words**: `//` and `/* */` comments, double quotes keep a word with spaces, words end at white
//   space; a brace counts only as a word's first byte. Names match ignoring case.
// - **Blocks**: a name, then `{ events }`. Only the FIRST block whose name matches the owner's is
//   read; reading stops at its closing brace.
// - **Events**: the event's name, then any words up to `{` (its argument, joined by single
//   spaces), then `{ actions }`. **Actions**: the action's name, then the rest of its line (a word
//   that held spaces quoted again). An unknown event or action, too many of either, or a brace
//   out of place is a fault naming its line.
// - **Matching a fired event**: the first event in the block with that name whose argument
//   matches: no argument written matches any; otherwise by the event's rule (any, the text
//   ignoring case, or a range: fired as "after before", it matches when after < N <= before).
// - **Starting an event**: the place the runner was at is kept; the new event runs at once from
//   its first action; if it ends in that call the kept place comes back and the earlier event
//   carries on (its run id too), else the earlier one is dropped. A run id counts every start, so
//   an action that fires its own script's event sees whether a new event took over.
// - **Steps told**: with a listener (`tell`), every action is told once, as it is first run and
//   before it is performed, with the event it belongs to; one asked again each frame while it
//   waits is not told again. The listener's owner knows whose script it is (`ScriptStep`'s
//   `owner` is his to fill in); `script_step_text` writes a step as a line.
//
// - **Waiting a time**: done once the last change + the duration < now.
//
// ge:summary A level's event scripts: blocks of events of actions, read and run with done/not yet
// ge:keywords gen3 level-script script-block event action trigger wait run-id pain-range
// ge:keywords script-step step-told script-trace listener
// ge:keywords script-runner done-not-yet entity-script character-script
// ge:skill gen3
// ge:test tests/gen3_level_script_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ge::gen3 {

// How an event's written argument matches the argument it is fired with.
enum class ScriptMatch : uint8_t {
  any,    // every argument
  text,   // the same text, case ignored
  range,  // fired as "after before": after < N <= before, N the written number
};

struct ScriptEventKind {
  std::string_view name;
  ScriptMatch match = ScriptMatch::text;
};

// A game's words: its events and actions in order (a script names them by these), and its caps.
struct ScriptWords {
  std::span<const ScriptEventKind> events;
  std::span<const std::string_view> actions;
  size_t max_events = 64;   // in one block
  size_t max_actions = 64;  // in one event
  size_t max_argument = 0;  // above 0: an argument longer is cut to this
};

struct ScriptAction {
  int32_t action = 0;  // index into the game's actions
  std::string argument;
  int32_t line = 0;
};

struct ScriptEvent {
  int32_t event = 0;  // index into the game's events
  std::string argument;
  std::vector<ScriptAction> actions;
};

// The block a thing owns: empty when the text names none for it.
struct ScriptBlock {
  std::vector<ScriptEvent> events;
};

// Reads the block named `owner` from `text`: false with `fault` (its line named) on damage.
bool read_script_block(std::string_view text, std::string_view owner, const ScriptWords& words,
                       ScriptBlock& block, std::string& fault);

// The event a name fires (its index among the game's events), -1 for none.
int32_t script_event_index(const ScriptWords& words, std::string_view name);

// The first event of `block` for `event` that `argument` matches, -1 for none.
int32_t script_find_event(const ScriptBlock& block, const ScriptWords& words, int32_t event,
                          std::string_view argument);

// Where a thing's script is.
struct ScriptRunner {
  int32_t event = -1;      // the running event's place in the block, -1 for none
  int32_t action = 0;      // the next action to run
  int32_t changed_ms = 0;  // when the last action finished or the event started
  int32_t run_id = 0;      // counts every start
};

// One action as it starts, for a listener.
struct ScriptStep {
  std::string_view owner;  // whose script it is (the game's word)
  const ScriptEvent& event;
  const ScriptAction& action;
};
// A step as a line to print: "lift1: trigger up: wait 500 (line 8)".
std::string script_step_text(const ScriptWords& words, const ScriptStep& step);

// The game's half: runs one action, true when it is done. `runner` is the caller's, for the
// action to read its times (a wait) or its run id (a trigger of its own script).
// `tell` (event, action) hears each action as it starts; `begun`: the next one started earlier
// and waits.
template <class Perform, class Tell>
void script_run(ScriptRunner& r, const ScriptBlock& block, int32_t now_ms, Perform&& perform,
                Tell&& tell, bool begun = true) {
  while (r.event >= 0) {
    const ScriptEvent& e = block.events[static_cast<size_t>(r.event)];
    if (r.action >= static_cast<int32_t>(e.actions.size())) {
      r.event = -1;  // the event has ended
      return;
    }
    const int32_t run = r.run_id;
    if (!begun) tell(e, e.actions[static_cast<size_t>(r.action)]);
    begun = false;
    if (!perform(e.actions[static_cast<size_t>(r.action)], r)) return;
    if (r.run_id != run) return;  // the action started another event of this script
    ++r.action;
    r.changed_ms = now_ms;
  }
}

template <class Perform>
void script_run(ScriptRunner& r, const ScriptBlock& block, int32_t now_ms, Perform&& perform) {
  script_run(r, block, now_ms, perform, [](const ScriptEvent&, const ScriptAction&) {});
}

// Fires an event: starts the matching event (none: nothing happens, false) and runs it at once,
// putting the earlier place back when the new event ends in that call.
template <class Perform, class Tell>
bool script_fire(ScriptRunner& r, const ScriptBlock& block, const ScriptWords& words, int32_t event,
                 std::string_view argument, int32_t now_ms, Perform&& perform, Tell&& tell) {
  const int32_t found = script_find_event(block, words, event, argument);
  if (found < 0) return false;
  const ScriptRunner kept = r;
  r.event = found;
  r.action = 0;
  r.changed_ms = now_ms;
  const int32_t run = ++r.run_id;
  script_run(r, block, now_ms, perform, tell, false);
  if (r.event < 0 && r.run_id == run) r = kept;  // ended in this call: the earlier carries on
  return true;
}
template <class Perform>
bool script_fire(ScriptRunner& r, const ScriptBlock& block, const ScriptWords& words, int32_t event,
                 std::string_view argument, int32_t now_ms, Perform&& perform) {
  return script_fire(r, block, words, event, argument, now_ms, perform,
                     [](const ScriptEvent&, const ScriptAction&) {});
}

// A wait's answer: done once the last change + `duration_ms` < now.
inline bool script_waited(const ScriptRunner& r, int32_t duration_ms, int32_t now_ms) {
  return r.changed_ms + duration_ms < now_ms;
}

}  // namespace ge::gen3
