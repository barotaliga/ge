// The deck while one watches: `controls_record` records the player being watched
// (controls_deck.hpp, input/controls_watch.hpp).
//
// ge:summary The controls deck records the player watched in a demo, and says how true it is
// ge:keywords controls-deck controls_record demo watched-player record-from-demo
// ge:skill input
// ge:test tests/platform_controls_test.cpp
#include <fstream>
#include <utility>

#include "platform/controls_deck.hpp"
#include "platform/controls_deck_words.hpp"

namespace ge::platform {

using deck::path_words;
using deck::words;

void ControlsDeck::begin_watch(const input::Watched& first) {
  want_record_ = false;
  if (!first.refused.empty()) {
    console_.print(first.refused);
    return;
  }
  if (!host_.hands || (!first.has_commands && !host_.moves)) {
    console_.print("The player you watch can't be recorded from this " + first.from + ".");
    return;
  }
  if (first.dead) {
    console_.print(first.name + " is dead now. Record once they are back.");
    return;
  }
  input::ControlsStart start;
  if (host_.describe) host_.describe(start);
  watch_.emplace();
  watch_->begin(std::move(start), host_.hands(), host_.moves, first);
  console_.print("Recording " + watch_->name() + ". Type controls_stop when you have seen enough.");
  if (!first.has_commands)
    console_.print(
        "This " + first.from +
        " does not tell the keys they press: they are worked out from how they move, and may "
        "stray.");
}

void ControlsDeck::watch_frame() {
  if (!watch_) return;
  const auto seen = host_.watched();
  std::string why = seen.empty() ? "You no longer watch anyone." : "";
  for (const input::Watched& w : seen)
    if (why.empty() && !watch_->add(w)) why = watch_->ended();
  if (!why.empty() || want_stop_ || watch_->seconds() > deck::kLongest) end_watch(why);
}

void ControlsDeck::end_watch(const std::string& why) {
  if (!watch_) return;
  input::ControlsWatch w = std::move(*watch_);
  watch_.reset();
  if (!why.empty()) console_.print(why);
  if (w.seconds() <= 0) {
    console_.print("Nothing was recorded: no time passed.");
    return;
  }
  const input::ControlsFile f = w.finish();
  const std::string text = input::write_controls(f);
  path_ = new_file(f.start);
  std::ofstream out(path_, std::ios::binary);
  out << text;
  out.close();
  if (out.fail()) {
    console_.print("The recording could not be written to " + path_words(path_) + ".");
    return;
  }
  last_ = path_;
  console_.print(w.name() + words(" was recorded: %.1f seconds, in", w.seconds()));
  console_.print(path_words(path_));
  if (w.exact())
    console_.print(w.lost() == 0 ? "These are their own controls, command by command."
                                 : words("These are their own controls, but %d of their commands "
                                         "never got here: your player may go another way.",
                                         w.lost()));
  else
    console_.print(words("The keys are worked out: %.1f units off their way at most.", w.worst()));
  if (!w.exact() && w.moved() > 0)
    console_.print(
        words("Something else moved them %d %s (a blast, a lift, a teleporter): there "
              "your player may go another way.",
              w.moved(), w.moved() == 1 ? "time" : "times"));
  print_whole(text);
}

}  // namespace ge::platform
