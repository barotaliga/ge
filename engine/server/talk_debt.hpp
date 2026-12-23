// HOW MUCH ONE PLAYER MAY TALK AND CALL OUT (`sv_talkdebt`), the same rule for every game's server
// (docs/servers.md § Keeping order): every line a player sends costs him some seconds of DEBT, the
// debt falls by a second each second, and a line that would take it past the limit is refused and
// he alone is told. Unlike the flood rule (guards.hpp, lines counted in a window and then a
// silence), a dear line (a voice call every speaker plays) weighs more than a typed one, both draw
// on one purse, and nobody is silenced: he waits only for the debt to fall.
//
// - THE PRICE of each kind of line is the game's (`TalkPrices`: a line to all, to the side, to one
//   player, a call-out), in seconds.
// - A REFUSED LINE costs nothing, so trying again does not push the wait away.
// - A line dearer than the whole limit is let through when nothing is owed, so no kind of line is
//   ever shut off by a small limit.
//
// The clock is the caller's (the server's own time, s). The rule is `kTalkRules` (an endpoint's,
// read when the server starts by `talk_settings`); 0, the default, is no limit.
//
// ge:summary sv_talkdebt: each line a player sends adds to a debt that falls; past it, refused
// ge:keywords sv_talkdebt talk-debt chat-limit voice-chat callout call-out spam talk_say
// ge:keywords talk_settings talk_refusal talk-prices price-per-line
// ge:skill net
// ge:test tests/server_order_test.cpp
#pragma once

#include <string>
#include <string_view>

#include "server/rule_text.hpp"
#include "server/server.hpp"

namespace ge::server {

inline constexpr GameRule kTalkRules[] = {
    {"sv_talkdebt", "How far ahead of the clock a player may talk and call out.", nullptr,
     "0: no limit (the default); N: each line costs a second or more, the debt falls a second a "
     "second, and a line that would take it past N is refused"},
};

enum class TalkKind : unsigned char { all, side, direct, callout };

// Each kind's price, s. A game with its own sense of what is loud gives its own.
struct TalkPrices {
  double all = 1, side = 1, direct = 1, callout = 2;
};

struct TalkRule {
  double limit_s = 0;  // 0: no limit
  TalkPrices prices;
};

struct TalkDebt {
  double clear_at = 0;  // the server time the debt is paid at
};

// The rule's limit from `text` (empty: what `out` holds), or from `c`'s. False with `error`.
bool parse_talk_rule(std::string_view text, TalkRule& out, std::string& error);
inline bool talk_settings(const ServerConfig& c, TalkRule& out, std::string& error) {
  return parse_talk_rule(rule_text(c, "sv_talkdebt"), out, error);
}

double talk_price(const TalkPrices& p, TalkKind kind);
// Whether a line of `kind` goes out now; when it does it is charged.
bool talk_say(TalkDebt& d, const TalkRule& rule, TalkKind kind, double now);
// What the player alone is told of a line just refused: how long until such a line goes out.
std::string talk_refusal(const TalkDebt& d, const TalkRule& rule, TalkKind kind, double now);

}  // namespace ge::server
