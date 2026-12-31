// The words of the cursor hints (rtcw_sp_hints.hpp).
//
// ge:summary Return to Castle Wolfenstein's cursor hint words read off a map's key
// ge:keywords rtcw cursor-hint cursorhint words rtcw_sp_hint_named
// ge:skill classic shooter
// ge:test tests/rtcw_game_hints_test.cpp
#include "shooters_edge/games/rtcw/defs/rtcw_sp_hints.hpp"

#include "gen3/oob.hpp"

namespace ge::classic {

namespace {

// Each hint's word without what they all begin with, by number from 1. A map that says "none" wants
// no icon where the game would show one.
constexpr std::string_view kBegins = "hint_";
constexpr std::string_view kWords =
    "none player activate noactivate door door_rotating door_locked door_rotating_locked mg42 "
    "breakable breakable_big chair alarm health treasure knife ladder button water caution danger "
    "secret question exclamation clipboard weapon ammo armor powerup holdable inventory scenaric "
    "exit noexit exit_far noexit_far plyr_friend plyr_neutral plyr_enemy plyr_unknown build";

}  // namespace

RtcwHint rtcw_sp_hint_named(std::string_view word) {
  if (!gen3::same_word(word.substr(0, kBegins.size()), kBegins)) return RtcwHint::kNone;
  word.remove_prefix(kBegins.size());
  std::string_view rest = kWords;
  for (uint8_t number = 1; !rest.empty(); ++number) {
    const size_t end = rest.find(' ');
    if (gen3::same_word(rest.substr(0, end), word)) return RtcwHint{number};
    rest = end == std::string_view::npos ? std::string_view() : rest.substr(end + 1);
  }
  return RtcwHint::kNone;
}

}  // namespace ge::classic
