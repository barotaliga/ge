// THE LEVELS' STEPS for the `campaign-play` lab, a table a game: what a level does not tell the
// player who plays it (kits/shooterbots/solo_plan.hpp has the words), and the runs they are held
// to. A level that is not here is played by `leave` alone.
//
// A kept run moves with any change to the bot, the move, the weapons, the monsters or the rules:
// play the levels again with `--keep=1`, see that each still ends, write the new rows. No pack is
// in the tree: a run with `--game` holds them, CI does not.
//
// ge:summary The campaign levels' steps and kept runs for the lab that plays them
// ge:keywords campaign-play solo plans steps golden kept-rows trail e1m1 demo1
// ge:skill shooterbots labs
// ge:test tests/shooters_edge_solo_q1_test.cpp
#pragma once

#include <algorithm>
#include <string_view>

namespace shooters_edge::labs {

struct SoloLevel {
  std::string_view map, steps;
};

inline constexpr SoloLevel kSoloLevels[] = {
    {"hall", "leave"},
    // The one who holds the passage shut only a blast puts down: the launcher first.
    {"e1m3", "touch weapon_grenadelauncher\nwork t12\ntouch item_key2\nleave"},
    {"e1m5", "touch item_key1\nwork t2\nleave"},
    {"e1m6", "touch item_key1\nwork t1\ntouch item_key2\nleave"},
    // The bolt is loosed with both its poles up, three times, and each time they sink again.
    {"e1m7",
     "touch item_sigil\nrush\nwork t13\nwork t12\nwork t14\nstand 780 64 168 stay 3\n"
     "work t13\nwork t12\nwork t14\nstand 780 64 168 stay 3\nwork t13\nwork t12\nwork t14\n"
     "loud\nleave"},
    // The first way down leads to the lower of the next level's two ways in.
    {"demo2", "leave t9"},
    {"demo3", "work t108\ntouch key_blue_key\nleave"},
    // Come back to by the far side of it.
    {"demo2.2", "leave t86"},
};

inline std::string_view solo_steps(std::string_view map) {
  for (const SoloLevel& l : kSoloLevels)
    if (l.map == map) return l.steps;
  return "leave";
}

// The runs of the levels, a line each as `--keep=1` prints them (engine/play/level_report.hpp):
// `<the level the run began on>><the level>.<skill>`, and in Quake the campaign's seed.
inline constexpr std::string_view kSoloKept = R"(
demo1>demo1.0 left 1 5671 760deb4e4a8705a9
demo1>demo1.1 left 1 6186 472fcdfb9007a278
demo1>demo2.0 left 1 17368 c056681ee3ad804f
demo1>demo2.1 left 1 13145 5b95e04e43086332
demo1>demo2.2.0 left 1 11632 bf0ba2ab6bd6c0fd
demo1>demo2.2.1 left 1 18164 ff879ef52c25eabd
demo1>demo3.0 left 3 71241 3e11ba477f6409da 1:f6710c0e7e099a1f 2:a24228b0d51c4917
demo1>demo3.1 left 3 21585 85f7033ec06c0215 1:9139b71a9230ecec 2:10860fb16030ad72
e1m1>e1m1.0.1 left 1 39205 9dded79fabc799ad
e1m1>e1m1.0.2 left 1 6281 216cc54b9f010fc6
e1m1>e1m1.0.3 left 1 6386 7b4c3ef6d8332dc7
e1m1>e1m2.0.1 left 1 17424 34f5275c1e49b491
e1m1>e1m2.0.2 left 1 23581 f11df922f6b7903f
e1m1>e1m2.0.3 left 1 19222 09e9b309906cc525
e1m1>e1m3.0.1 left 4 17791 698cf57985b3af1c 1:28fdfc9adc396d19 2:318351cc749ad8bb 3:e63b98f99f8e69ae
e1m1>e1m3.0.2 left 4 48207 064c9290577aad17 1:28fdfc9adc396d19 2:51e09349c815eea1 3:eea4ddd9dec73639
e1m1>e1m3.0.3 left 4 19094 be2ad0392047f51b 1:28fdfc9adc396d19 2:e31dc16f3380008f 3:e6c83e59652c1f98
e1m1>e1m4.0.1 left 1 12110 1dc8b1163f93a475
e1m1>e1m4.0.2 left 1 12302 4db059c25663ace0
e1m1>e1m4.0.3 left 1 18813 f0bbd9b971451998
e1m1>e1m5.0.1 left 3 57999 59443f95ce19ab68 2:d87d84515b92f188
e1m1>e1m5.0.2 left 3 38365 dc4bee0cf45c1649 2:a2b507f388ed28a6
e1m1>e1m5.0.3 left 3 112231 ab352cd4b2249734 2:d89a14b1cf1aa554
e1m1>e1m6.0.1 left 4 12037 08446cec55db5948 1:5a0ef689b0318863 2:960ad0b9cb3b4739 3:3374b310f1f24c8a
e1m1>e1m6.0.2 left 4 74172 f0c9b685ab6a9d3e 1:8f18c7b2c0af8cb8 2:1343256361150451 3:d7070bc2517e364e
e1m1>e1m6.0.3 left 4 42479 d5ec5bc5ca36f774 1:d801a16c0ed944a4 2:a466fec5339b0a65 3:bbe5f507722d3d42
e1m1>e1m7.0.1 left 15 4031 f3db48e27ff2b421 2:533822f00deef004 3:550395036f9981cf 4:ce5fecdb54aeaaa7 5:a043065b11f73b6c 6:c8634cb5e818ee50 7:1c11bbf0dfeb7bf4 8:c83c69ea013a0e28 9:4e8f4c6e907a9869 10:db12a247f0accc5f 11:cd8dead584f88b9d 12:b8a23339a4019d0d 14:f22d71e81279a0ec
e1m1>e1m7.0.2 left 15 4440 29f94d9bc26213b6 2:533822f00deef004 3:550395036f9981cf 4:ce5fecdb54aeaaa7 5:a043065b11f73b6c 6:c8634cb5e818ee50 7:1c11bbf0dfeb7bf4 8:c83c69ea013a0e28 9:4e8f4c6e907a9869 10:db12a247f0accc5f 11:cd8dead584f88b9d 12:b8a23339a4019d0d 14:12af330aab5c421d
e1m1>e1m7.0.3 left 15 4031 f3db48e27ff2b421 2:533822f00deef004 3:550395036f9981cf 4:ce5fecdb54aeaaa7 5:a043065b11f73b6c 6:c8634cb5e818ee50 7:1c11bbf0dfeb7bf4 8:c83c69ea013a0e28 9:4e8f4c6e907a9869 10:db12a247f0accc5f 11:cd8dead584f88b9d 12:b8a23339a4019d0d 14:f22d71e81279a0ec
e1m8>e1m8.0.1 left 1 24901 8ce055d113046547
e1m8>e1m8.0.2 left 1 19478 47c276d42e871d19
e1m8>e1m8.0.3 left 1 35578 3c765cfe0b0329b1
)";

inline std::string_view solo_kept(std::string_view row) {
  for (std::string_view rest = kSoloKept; !rest.empty();) {
    const std::string_view line = rest.substr(0, rest.find('\n'));
    if (line.starts_with(row) && line.substr(row.size()).starts_with(' ')) return line;
    rest.remove_prefix(std::min(line.size() + 1, rest.size()));
  }
  return {};
}

}  // namespace shooters_edge::labs
