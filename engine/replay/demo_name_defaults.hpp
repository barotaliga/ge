// THE TWO NAME TEMPLATES' DEFAULTS AND HELP (docs/replays.md § A recording's name): the text
// `demo_name_pov` and `demo_name_multiview` start as, and the words a console shows for them, kept
// apart from demo_name.hpp so a settings struct (the server's `ServerConfig`, a client's) can hold
// the defaults with no more than <string_view>. Every program that registers the two settings
// takes its default and its help from here, so a client and a server mean the same by them.
//
// ge:summary The demo name templates' defaults and help text, for any settings struct to hold
// ge:keywords demo-name demo_name_pov demo_name_multiview recording-name template defaults
// ge:keywords kDemoNamePov kDemoNameMultiview demo-file-name
// ge:skill replay console
// ge:test tests/replay_demo_name_test.cpp
#pragma once

#include <string_view>

namespace ge::replay {

// One player's own recording: 2026-11-15_clan9_vs_deathrow_e1m2_4on4_pov-nikodemus.
inline constexpr std::string_view kDemoNamePov = "{date}_{versus}_{map}_{mode}_pov-{player}";
// A recording of every player (a server's, a TV's):
// 2026-11-15_clan9_vs_deathrow_e1m2_4on4_multiview.
inline constexpr std::string_view kDemoNameMultiview = "{date}_{versus}_{map}_{mode}_multiview";

inline constexpr std::string_view kDemoNamePovHelp =
    "The name of a recording kept from one player's view, made of {words} filled from the match.";
inline constexpr std::string_view kDemoNameMultiviewHelp =
    "The name of a recording of every player (the server's, a broadcast's), made of {words} "
    "filled from the match.";
// The values' line both share: what each word becomes.
inline constexpr std::string_view kDemoNameValues =
    "TEXT: {date} {time} {year} {month} {day} {hour} {minute} {second} {map} {game} {mode} "
    "{server} {player} {team} {enemy} {teams} {versus} {pov} (a part in [brackets] is left out "
    "when a word in it is empty)";

}  // namespace ge::replay
