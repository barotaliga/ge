// HOW MANY PLAY AT ONCE (`sv_playcaps`), the same rule for every game's server (docs/servers.md
// § Keeping order): the most players in the match, the most on each side, and how far one side may
// be ahead of another in number. Who comes past them watches and is told why; the server's own
// slots (`sv_maxclients`) stay as they are, so a full match can still be watched.
//
// The game asks before it puts a player in the match or moves him to a side (`caps_refuse`), with
// how many each side has now; a player who changes side does not count on the one he leaves. Being
// ahead never shuts every side: the one that is behind takes him.
//
// The rule is `kCapRules` (an endpoint's, read when the server starts by `caps_settings`); unset or
// 0 is no cap.
//
// ge:summary sv_playcaps: the most who play, the most a side, how far a side may be ahead
// ge:keywords sv_playcaps play-caps team-size-cap team-balance uneven-teams max-players-in-match
// ge:keywords caps_refuse caps_settings caps_words side-full
// ge:skill net
// ge:test tests/server_order_test.cpp
#pragma once

#include <span>
#include <string>
#include <string_view>

#include "server/rule_text.hpp"
#include "server/server.hpp"

namespace ge::server {

inline constexpr GameRule kCapRules[] = {
    {"sv_playcaps", "How many may play at once, in all and on each side.", nullptr,
     "0: as many as there are slots (the default); \"P S L\": P players at most, S on a side, and "
     "no side more than L ahead of another in number (0 for each: no cap)"},
};

struct CapRule {
  int players = 0;  // in the match at once
  int side = 0;     // on one side
  int lead = 0;     // one side ahead of another
};

enum class CapWhy : unsigned char { none, full, side_full, side_ahead };

// The rule from `text` (empty: what `out` holds), or from `c`'s. False with `error`.
bool parse_cap_rule(std::string_view text, CapRule& out, std::string& error);
inline bool caps_settings(const ServerConfig& c, CapRule& out, std::string& error) {
  return parse_cap_rule(rule_text(c, "sv_playcaps"), out, error);
}

// Why a player may not play on `side`: `on` how many each side has (one number for a game with no
// sides), `from` the side he plays on now (-1: he does not play yet).
CapWhy caps_refuse(const CapRule& rule, std::span<const int> on, int side, int from);
// What he is told, `side` the side's name as the game says it ("" for none); "" for `none`.
std::string caps_words(CapWhy why, std::string_view side);

}  // namespace ge::server
