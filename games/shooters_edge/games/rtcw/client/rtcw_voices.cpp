// ge:summary A multiplayer match's callouts: each side's list read, one picked, its line of chat
// ge:keywords rtcw multiplayer rtcw_voices voice-chat callout voice-list read_rtcw_voices rtcw_call
// ge:skill audio shooter
// ge:test tests/rtcw_voices_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_voices.hpp"

#include <algorithm>
#include <utility>

#include "gen3/text.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_anim_words.hpp"

namespace shooters_edge::client {

namespace gen3 = ge::gen3;
using ge::classic::rtcw_anim::Words;

namespace {

constexpr std::array<std::string_view, 2> kLists = {"scripts/wm_axis_chat.voice",
                                                    "scripts/wm_allies_chat.voice"};

// A word's calls, a line each, up to its closing brace. False when it never closes.
bool read_calls(Words& words, std::vector<RtcwCall>& any) {
  std::string_view next = words.word();
  while (next != "}") {
    if (next.empty()) return false;
    RtcwCall& call = any.emplace_back();
    for (std::string* part : {&call.file, &call.line, &call.sign}) {
      if (next.empty() || next == "}") break;
      part->assign(next);
      next = words.word(true);
    }
    while (!next.empty() && next != "}") next = words.word(true);  // the rest of the line
    if (next.empty()) next = words.word();
  }
  return true;
}

// A list opens with whose voices it holds, a man's; then each word and its calls.
std::string read_list(std::string_view text, std::vector<RtcwCalls>& list) {
  Words words(text);
  if (words.word().empty()) return " is empty";
  for (std::string_view name = words.word(); !name.empty(); name = words.word()) {
    RtcwCalls calls;
    calls.word = name;
    if (words.word() != "{") return ": no '{' after '" + calls.word + "'";
    if (!read_calls(words, calls.any)) return ": no closing '}' for '" + calls.word + "'";
    if (!calls.any.empty()) list.push_back(std::move(calls));
  }
  return {};
}

}  // namespace

bool read_rtcw_voices(const RtcwTextOpen& open, RtcwVoices* voices, std::string* why) {
  bool good = true;
  for (size_t side = 0; side < kLists.size(); ++side) {
    voices->sides[side].clear();
    std::string text;
    const std::string fault = open(std::string(kLists[side]), text)
                                  ? read_list(text, voices->sides[side])
                                  : std::string(" is not in the packs");
    if (fault.empty()) continue;
    if (good) why->assign(kLists[side]).append(fault);
    good = false;
  }
  return good;
}

const RtcwCall* rtcw_call(const RtcwVoices& voices, int32_t side, std::string_view word,
                          ge::core::Rng& rng) {
  for (const RtcwCalls& c : voices.sides[side == 1 ? 0 : 1])
    if (gen3::same_text(c.word, word)) return &c.any[ge::core::pick_index(rng, c.any.size())];
  return nullptr;
}

std::string rtcw_call_line(RtcwHeardBy by, std::string_view name, std::string_view place,
                           int32_t colour, std::string_view words) {
  struct Marks {
    std::string_view before, after, opens, closes;
  };
  static constexpr std::array<Marks, 3> kMarks = {
      {{"", " ", "(", "): "}, {"(", ")", "(", "): "}, {"[", "]", "[", "]: "}}};
  const Marks& m = kMarks[size_t(by)];
  std::string line;
  for (const std::string_view part : {m.before, name, m.after, std::string_view("^3"), m.opens,
                                      place.empty() ? std::string_view(" ") : place, m.closes})
    line.append(part);
  line += '^';
  line += char(colour);
  return line.append(words);
}

bool rtcw_call_is_taunt(std::string_view word) {
  static constexpr std::array<std::string_view, 5> kTaunts = {"praise", "taunt", "kill_insult",
                                                              "kill_gauntlet", "death_insult"};
  return std::find(kTaunts.begin(), kTaunts.end(), word) != kTaunts.end();
}

}  // namespace shooters_edge::client
