// The words for the player aimed at and the last attacker, defined (target_words.hpp).
//
// ge:summary tell_target, tell_attacker and their chat lines: a private word, or said aloud
// ge:keywords tell_target tell_attacker chat_target chat_attacker add_target_words sayable_name
// ge:skill classic console
// ge:test tests/classic_target_words_test.cpp
#include "shooters_edge/classic/target_words.hpp"

#include "shooters_edge/classic/glyph_caption.hpp"

namespace ge::classic {

namespace con = ge::console;

namespace {

using Whom = std::function<std::string()>;

std::string without(std::string_view text, std::string_view marks) {
  std::string out;
  for (const char ch : text)
    if (marks.find(ch) == std::string_view::npos) out += ch;
  return out;
}

void say_to(con::Console& c, const Whom& whom, bool aloud, std::string_view typed) {
  const std::string who = whom ? whom() : std::string();
  const std::string words = without(typed, aloud ? "\n\"" : "\n;");
  if (who.empty() || words.empty()) return;
  c.execute(aloud ? "say \"" + who + ": " + words + "\"" : "tell " + who + " " + words);
}

void open_to(con::ConsoleView& view, const TargetWords& words, const Whom& whom) {
  const std::string who = whom ? whom() : std::string();
  if (who.empty()) return;
  if (words.aloud) {
    view.open_chat(con::ChatTo::all);
    view.type(who + ": ");
    return;
  }
  view.open_chat_to(who, words.name ? words.name(who) : who);
}

}  // namespace

std::string sayable_name(std::string_view name) { return without(plain_text(name), "\n\";%$"); }

void add_target_words(con::Console& c, const TargetWords& words, con::ConsoleView* view) {
  const std::string heard = words.aloud ? " Everyone reads it." : "";
  c.add_command("tell_target",
                "tell_target <words>: Says the words to the player you aim at." + heard,
                [words](con::Console& k, const con::Args& a) {
                  say_to(k, words.aimed, words.aloud, a.rest(0));
                });
  c.add_command("tell_attacker",
                "tell_attacker <words>: Says the words to whoever last hurt you." + heard,
                [words](con::Console& k, const con::Args& a) {
                  say_to(k, words.attacker, words.aloud, a.rest(0));
                });
  if (view == nullptr) return;
  c.add_command(
      "chat_target", "chat_target: Opens a chat line to the player you aim at." + heard,
      [words, view](con::Console&, const con::Args&) { open_to(*view, words, words.aimed); });
  c.add_command(
      "chat_attacker", "chat_attacker: Opens a chat line to whoever last hurt you." + heard,
      [words, view](con::Console&, const con::Args&) { open_to(*view, words, words.attacker); });
  if (!words.keys) return;
  c.add_command_own("messagemode3", "chat_target");
  c.add_command_synonym("messagemode4", "chat_attacker");
}

}  // namespace ge::classic
