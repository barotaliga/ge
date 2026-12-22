// THE WORDS RETURN TO CASTLE WOLFENSTEIN'S PACKS SAY THINGS IN: two files a translation replaces.
// `text/strings.txt` holds quoted texts whose place in the file is their meaning (the fifth is
// what the exit's board calls the attempts), and the rules and scripts name them by short names
// (`end_attempts`, `missionfail3`); `text/pickupnames.txt` holds what each item is called when it
// is picked up, in the items' order, `---` for one that keeps the name it is built with.
//
//   RtcwWords words = read_rtcw_words(strings_txt, pickupnames_txt);    // either may be empty
//   rtcw_words_for(words, "secretarea")   // "You found a secret area", or the name itself
//   rtcw_item_words(words, item)          // "Hot Meal"
//
// A message to the player goes through `rtcw_words_for` whole: one that is no name is said as it
// is. A line end is written as `\n`, two letters, in the files; the HUD's messages split there.
//
// ge:summary Return to Castle Wolfenstein's translated texts and item names, by name and by item
// ge:keywords rtcw words rtcw_words translation strings-txt pickupnames end_title missionfail
// ge:keywords secretarea localisation item-name
// ge:skill ui classic
// ge:test tests/rtcw_hud_exit_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace shooters_edge::hud {

inline constexpr const char* kRtcwWordsFile = "text/strings.txt";
inline constexpr const char* kRtcwItemWordsFile = "text/pickupnames.txt";

struct RtcwWords {
  std::vector<std::string> texts;  // by place in the file
  std::vector<std::string> items;  // by item
};

RtcwWords read_rtcw_words(std::string_view strings, std::string_view pickup_names);

std::string rtcw_words_for(const RtcwWords& words, std::string_view name);
std::string rtcw_item_words(const RtcwWords& words, int32_t item);

}  // namespace shooters_edge::hud
