// Words for one player of a match (rtcw_talk_words.hpp).
//
// ge:summary The words and the chat line for the player aimed at and for the last attacker
// ge:keywords rtcw tell_target tell_attacker messagemode3 messagemode4 chat-line
// ge:skill console shooter
// ge:test tests/rtcw_talk_words_test.cpp
#include "shooters_edge/rtcw/client/rtcw_talk_words.hpp"

#include <algorithm>
#include <string>

#include "console/console.hpp"
#include "console/view.hpp"
#include "shooters_edge/rtcw/client/rtcw_match_screen.hpp"

namespace shooters_edge::client {
namespace {

namespace con = ge::console;

struct Hearer {
  const char* say;   // the word that says a line at once
  const char* open;  // the one that opens the chat line
  const char* key;   // and the name keys are bound to for it
  const char* whom;
  int32_t (RtcwMatchScreen::*who)() const;
};
constexpr Hearer kHearers[] = {
    {"tell_target", "chat_target", "messagemode3", "the player you aim at",
     &RtcwMatchScreen::aimed_at},
    {"tell_attacker", "chat_attacker", "messagemode4", "whoever hurt you last",
     &RtcwMatchScreen::hurt_by},
};

}  // namespace

void add_rtcw_talk_words(con::Console& c, const RtcwMatchScreen& match, con::ConsoleView* view) {
  for (const Hearer& h : kHearers) {
    const auto who = [&match, ask = h.who] { return (match.*ask)(); };
    std::string help = std::string(h.say) + " <words>: Says the words to " + h.whom + " alone.";
    c.add_command(h.say, help, [who](con::Console& k, const con::Args& a) {
      std::string words = a.rest(0);
      std::erase_if(words, [](char ch) { return ch == ';' || ch == '\n'; });
      if (const int32_t to = who(); to >= 0 && !words.empty())
        k.execute("cmd tell " + std::to_string(to) + " " + words);
    });
    if (view == nullptr) continue;
    help = std::string(h.open) + ": Opens a chat line to " + h.whom + ".";
    c.add_command(h.open, help, [who, view, &match](con::Console&, const con::Args&) {
      const int32_t to = who();
      if (to >= 0) view->open_chat_to(std::to_string(to), match.name_of(to));
    });
    c.add_command_own(h.key, h.open);
  }
}

}  // namespace shooters_edge::client
