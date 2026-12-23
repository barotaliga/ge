// The talking rule (talk_debt.hpp states it).
//
// ge:summary sv_talkdebt defined: the value read, a line charged or refused, the wait in words
// ge:keywords sv_talkdebt parse_talk_rule talk_price talk_say talk_refusal
// ge:skill net
// ge:test tests/server_order_test.cpp
#include "server/talk_debt.hpp"

#include "server/rule_text.hpp"

namespace ge::server {

namespace {

double owed(const TalkDebt& d, double now) { return d.clear_at > now ? d.clear_at - now : 0; }

}  // namespace

bool parse_talk_rule(std::string_view text, TalkRule& out, std::string& error) {
  if (text.empty()) return true;
  int limit = 0;
  if (!rule_number(text, 3600, limit)) {
    error = "sv_talkdebt \"" + std::string(text) +
            "\" is not a whole number of seconds, 0 (no limit) to 3600 (--explain=sv_talkdebt "
            "shows where it was set)";
    return false;
  }
  out.limit_s = limit;
  return true;
}

double talk_price(const TalkPrices& p, TalkKind kind) {
  switch (kind) {
    case TalkKind::side:
      return p.side;
    case TalkKind::direct:
      return p.direct;
    case TalkKind::callout:
      return p.callout;
    case TalkKind::all:
      break;
  }
  return p.all;
}

bool talk_say(TalkDebt& d, const TalkRule& rule, TalkKind kind, double now) {
  if (rule.limit_s <= 0) return true;
  const double before = owed(d, now), price = talk_price(rule.prices, kind);
  if (before > 0 && before + price > rule.limit_s) return false;
  d.clear_at = now + before + price;
  return true;
}

std::string talk_refusal(const TalkDebt& d, const TalkRule& rule, TalkKind kind, double now) {
  const double before = owed(d, now);
  const double over = before + talk_price(rule.prices, kind) - rule.limit_s;
  const double wait = over < before ? over : before;  // a dear line waits for a clean purse
  int s = static_cast<int>(wait);
  if (wait > s || s < 1) s++;
  return "You are talking too much. Wait " + std::to_string(s) +
         (s == 1 ? " second.\n" : " seconds.\n");
}

}  // namespace ge::server
