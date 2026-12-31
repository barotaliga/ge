// Chat and voice lines in a match of Return to Castle Wolfenstein (rtcw_match_talk.hpp).
//
// ge:summary Return to Castle Wolfenstein's chat lines written out, who hears them, voice limits
// ge:keywords rtcw match chat tchat lchat vchat vtchat colour-code spam-protection say tell
// ge:skill shooter
// ge:test tests/rtcw_match_talk_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_match_talk.hpp"

#include <algorithm>
#include <cstdlib>
#include <string>

#include "gen3/oob.hpp"
#include "server/talk_debt.hpp"
#include "shooter/places.hpp"
#include "shooters_edge/classic/match_log.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_log.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_round.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_where.hpp"

namespace shooters_edge::server {

namespace {

// How a line reaches its hearers: the client's word for it, its colour, what stands round the
// speaker's name, and what the client does with it.
struct Manner {
  std::string_view word;
  char colour = '2';
  std::string_view open = "", close = "";
  bool to_side = false;
  bool places = false;  // says where the speaker is
  std::string (*log)(std::string_view name, std::string_view words) = gc::log_say;
  std::string_view after = "";  // whether the client puts the words in its own language
};
constexpr Manner kToAll{.word = "chat", .after = " 0"};
std::string log_limbo(std::string_view name, std::string_view words) {
  return std::string("say_limbo: ").append(name).append(": ").append(words);
}
constexpr Manner kToWaiting{.word = "lchat", .log = log_limbo};
constexpr Manner kToSide{.word = "tchat",
                         .colour = '5',
                         .open = "(",
                         .close = ")",
                         .to_side = true,
                         .places = true,
                         .log = gc::log_say_side,
                         .after = " 1"};
constexpr Manner kToOne{
    .word = "chat", .colour = '6', .open = "[", .close = "]", .places = true, .after = " 0"};

int32_t number_of(std::string_view word) { return std::atoi(std::string(word).c_str()); }

std::string joined(const std::vector<std::string_view>& words, size_t from) {
  std::string line;
  for (size_t n = from; n < words.size(); ++n) line.append(n > from ? " " : "").append(words[n]);
  std::erase(line, '"');
  return line;
}

bool here(const RtcwGameRules& r, int slot) {
  return slot >= 0 && slot < int(r.seats.size()) &&
         r.seats[size_t(slot)].state == RtcwSeatState::kPlaying;
}

// Those who watch are not heard by those who fight.
bool reaches(const RtcwGameRules& r, int from, int to) {
  return here(r, to) && (r.seats[size_t(from)].team != kRtcwTeamSpectator ||
                         r.seats[size_t(to)].team == kRtcwTeamSpectator);
}

// What stands before the words: the speaker, and where it is.
std::string speaker(const RtcwGameRules& r, int from, const Manner& how, bool placed) {
  const std::string name =
      std::string(how.open) + r.seats[size_t(from)].name + "^7" + std::string(how.close);
  const std::string place = placed ? rtcw_match_place_words(r, from) : std::string();
  return (how.to_side && !place.empty() ? "[lof]" : "") + sh::placed_name(name, place) + ": ";
}

void hand(RtcwGameRules& r, int from, int to, const Manner& how, const std::string& before,
          const std::string& words) {
  if (!reaches(r, from, to)) return;
  r.out.push_back({to, std::string(how.word) + " \"" + before + "^" + how.colour + words + "\"" +
                           std::string(how.after)});
}

std::string cut(std::string words) {
  constexpr size_t kMost = 149;
  words.resize(std::min(words.size(), kMost));
  return words;
}

void speak(RtcwGameRules& r, int from, const Manner& how, std::string words) {
  words = cut(std::move(words));
  const std::string before = speaker(r, from, how, how.places);
  rtcw_match_logs(r, how.log(r.seats[size_t(from)].name, words));
  if (r.set.keeps_talk) r.printed += before + words + "\n";
  for (int to = 0; to < int(r.seats.size()); ++to) {
    const bool own = r.seats[size_t(to)].team == r.seats[size_t(from)].team;
    if (own || !how.to_side) hand(r, from, to, how, before, words);
  }
}

// To one player and back to the speaker, who sees the line as it was heard.
void whisper(RtcwGameRules& r, int from, int to, const std::string& words) {
  if (!here(r, to)) return;
  rtcw_match_logs(
      r, gc::log_say_to("tell", r.seats[size_t(from)].name, r.seats[size_t(to)].name, cut(words)));
  for (const int hears : {to, from}) {
    const bool own = r.seats[size_t(hears)].team == r.seats[size_t(from)].team;
    hand(r, from, hears, kToOne, speaker(r, from, kToOne, own), cut(words));
  }
}

// Whether `slot` may call out once more; each call weighs on it for a while. It is heard while it
// owes less than the most, however much the call adds: the limit is that and one call (and half a
// millisecond less, since the level's clock counts whole ones).
bool may_call(RtcwGameRules& r, int slot) {
  constexpr int32_t kSharedMs = 34000;
  constexpr double kTooMuch = 30, kHalfMs = 0.0005;
  const int32_t calls = r.set.voice_calls;
  ge::server::TalkRule rule;
  const int32_t price_ms = calls == 0 ? 0 : kSharedMs / calls;
  rule.prices.callout = double(price_ms) / 1000;
  rule.limit_s = kTooMuch + rule.prices.callout - kHalfMs;
  if (!ge::server::talk_say(r.match.players[size_t(slot)].called_out, rule,
                            ge::server::TalkKind::callout, double(r.game.level_time) / 1000)) {
    r.out.push_back({slot, "print \"^1Spam Protection^7: VoiceChat ignored\n\""});
    return false;
  }
  return calls != 0;
}

void call_out(RtcwGameRules& r, int from, bool to_side, const std::string& what) {
  if (!may_call(r, from)) return;
  const RtcwSeat& seat = r.seats[size_t(from)];
  if (r.set.keeps_talk) r.printed += "voice: " + seat.name + " " + what + "\n";
  const float(&at)[3] = r.game.ents[size_t(from)].s.pos.base;
  // Heard and written (0), by whom, in which colour, which line, and from where.
  std::string line = to_side ? "vtchat 0 " : "vchat 0 ";
  line +=
      std::to_string(from) + " " + std::to_string(int(to_side ? kToSide.colour : kToAll.colour));
  line += " " + what;
  for (const float axis : at) line += " " + std::to_string(int32_t(axis));
  for (int to = 0; to < int(r.seats.size()); ++to)
    if (here(r, to) && (!to_side || r.seats[size_t(to)].team == seat.team))
      r.out.push_back({to, line});
}

void order(RtcwGameRules& r, int from, const std::vector<std::string_view>& words) {
  static constexpr std::string_view kOrders[] = {
      "hold your position", "hold this position", "come here", "cover me",
      "guard location",     "search and destroy", "report"};
  const int32_t which = words.size() > 2 ? number_of(words[2]) : 0;
  if (words.size() < 2 || which < 0 || which >= int32_t(std::size(kOrders))) return;
  whisper(r, from, number_of(words[1]), std::string(kOrders[which]));
}

}  // namespace

bool rtcw_match_talk_typed(RtcwGameRules& r, int slot, const std::vector<std::string_view>& words) {
  const auto is = [&](std::string_view word) { return ge::gen3::same_word(words[0], word); };
  const bool said = words.size() > 1;  // the word alone says nothing
  const auto spoken = [&](std::string_view word, const Manner& how) {
    if (!is(word)) return false;
    if (said) speak(r, slot, how, joined(words, 1));
    return true;
  };
  if (spoken("say", kToAll) || spoken("say_team", kToSide) || spoken("say_limbo", kToWaiting))
    return true;
  if (is("vsay") || is("vsay_team")) {
    if (said) call_out(r, slot, is("vsay_team"), joined(words, 1));
    return true;
  }
  if (is("tell")) {
    if (said) whisper(r, slot, number_of(words[1]), joined(words, 2));
    return true;
  }
  if (!is("gc")) return false;
  if (!rtcw_match_at_end(r)) order(r, slot, words);
  return true;
}

}  // namespace shooters_edge::server
