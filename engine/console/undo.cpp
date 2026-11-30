// Undo and redo for settings: the console's steps (console.hpp § UNDO) opened and closed as the
// buffer runs, and the `undo` and `redo` commands that put a step's settings back or change them
// again, printing each.
//
// ge:summary The console's undo and redo: a typed line's settings as one step, put back or again
// ge:keywords undo redo undo-step settings-history cvar-change note_changes open_step close_step
// ge:skill console
// ge:test tests/console_undo_test.cpp
#include <string>

#include "console/console.hpp"

namespace ge::console {

void Console::open_step(const Entry& e) {
  close_step();
  if (e.step == 0) return;
  open_id_ = e.step;
  open_.line = e.line;
  cvars_.note_changes(&open_.changes);
}

void Console::close_step() {
  if (open_id_ == 0) return;
  cvars_.note_changes(nullptr);
  std::vector<CvarChange>& c = open_.changes;
  std::erase_if(c, [](const CvarChange& x) { return x.was == x.now; });  // moved and back
  if (!c.empty()) {
    undo_.push_back(std::move(open_));
    if (undo_.size() > kUndoSteps) undo_.pop_front();
    redo_.clear();
  }
  open_ = {};
  open_id_ = 0;
}

namespace {

std::string count_text(size_t n) { return std::to_string(n) + (n == 1 ? " setting" : " settings"); }

// The step's settings set to their values before (`back`) or after, the last moved first when
// going back; each printed with the value it leaves, or why it was kept.
void replay(Console& con, const Console::UndoStep& step, bool back) {
  Cvars& cv = con.cvars();
  std::vector<CvarChange>* noting = cv.noting();
  cv.note_changes(nullptr);  // the undo's own sets are no step
  con.print(std::string(back ? "Undid " : "Redid ") + step.line + ": " +
            count_text(step.changes.size()) + ".");
  const size_t n = step.changes.size();
  for (size_t i = 0; i < n; ++i) {
    const CvarChange& x = step.changes[back ? n - 1 - i : i];
    const std::string& to = back ? x.was : x.now;
    const std::string& from = back ? x.now : x.was;
    const SetResult r = cv.set(x.name, to, Source::local);
    if (r == SetResult::changed || r == SetResult::same || r == SetResult::latched) {
      con.print("  " + x.name + " " + (to.empty() ? "\"\"" : to) + " (was " +
                (from.empty() ? "\"\"" : from) + ")");
    } else {
      const Cvar* c = cv.find(x.name);
      con.print("  " + (c != nullptr ? set_result_text(r, *c) : set_result_text(r, x.name)));
    }
  }
  cv.note_changes(noting);
}

}  // namespace

void register_undo_commands(Console& con) {
  con.add_command("undo",
                  "undo: Puts back the settings the last line changed, printing each; again for "
                  "the line before.",
                  [](Console& c, const Args&) {
                    if (c.undo_.empty()) {
                      c.print("Nothing to undo.");
                      return;
                    }
                    Console::UndoStep step = std::move(c.undo_.back());
                    c.undo_.pop_back();
                    replay(c, step, true);
                    c.redo_.push_back(std::move(step));
                  });
  con.set_command_related("undo", "redo");
  con.add_command("redo", "redo: Changes back the settings the last undo put back, printing each.",
                  [](Console& c, const Args&) {
                    if (c.redo_.empty()) {
                      c.print("Nothing to redo.");
                      return;
                    }
                    Console::UndoStep step = std::move(c.redo_.back());
                    c.redo_.pop_back();
                    replay(c, step, false);
                    c.undo_.push_back(std::move(step));
                  });
  con.set_command_related("redo", "undo");
}

}  // namespace ge::console
