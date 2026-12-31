// The packs' texts by name: rtcw_words.hpp.
//
// ge:summary Return to Castle Wolfenstein's text files read, and a text found by its short name
// ge:keywords rtcw words rtcw_words translation strings-txt pickupnames
// ge:skill ui classic
// ge:test tests/rtcw_hud_exit_test.cpp
#include "shooters_edge/games/rtcw/hud/rtcw_words.hpp"

#include <array>

#include "gen3/text.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_anim_words.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"

namespace shooters_edge::hud {

namespace {

// The names in the file's order, space separated: a run of texts and the place of its first.
struct Run {
  int32_t first = 0;
  std::string_view names;
};
constexpr std::array kRuns = std::to_array<Run>({
    {0, "end_time end_objectives end_secrets end_treasure end_attempts"},
    {6, "secretarea objectivesnotcomplete drankwine noitem gamesaved"},
    {27, "end_title end_exit end_noexit"},
    {30, "yes no keywait keychange pleasewait dynamitetimer"},
    {36, "second seconds minute minutes hour hours day days month months year years or"},
});
// The ways to fail: the plain one stands apart from those that say why.
constexpr std::string_view kFailure = "missionfail";
constexpr int32_t kFailures = 16, kPlainFailure = 5, kFirstReason = 11;

int32_t place_of(std::string_view name) {
  if (name.starts_with(kFailure) && name.size() > kFailure.size()) {
    const std::string_view digits = name.substr(kFailure.size());
    const int32_t reason = ge::gen3::read_int(digits);
    if (std::to_string(reason) != digits || reason > kFailures) return -1;
    return reason == 0 ? kPlainFailure : kFirstReason + reason - 1;
  }
  for (const Run& run : kRuns) {
    int32_t place = run.first;
    for (const std::string_view word : ge::gen3::split_words(run.names)) {
      if (word == name) return place;
      ++place;
    }
  }
  return -1;
}

// Every text of a file up to an empty one.
std::vector<std::string> texts_of(std::string_view file) {
  std::vector<std::string> out;
  ge::classic::rtcw_anim::Words words(file);
  for (std::string_view w = words.word(); !w.empty(); w = words.word()) out.emplace_back(w);
  return out;
}

}  // namespace

RtcwWords read_rtcw_words(std::string_view strings, std::string_view pickup_names) {
  return {texts_of(strings), texts_of(pickup_names)};
}

std::string rtcw_words_for(const RtcwWords& words, std::string_view name) {
  const int32_t place = place_of(name);
  if (place < 0 || size_t(place) >= words.texts.size()) return std::string(name);
  return words.texts[size_t(place)];
}

std::string rtcw_item_words(const RtcwWords& words, int32_t item) {
  const auto items = ge::classic::rtcw_sp_items();
  if (item < 0 || size_t(item) >= items.size()) return {};
  const auto at = size_t(item);
  if (at < words.items.size() && words.items[at] != "---") return words.items[at];
  return std::string(items[at].pickup_name);
}

}  // namespace shooters_edge::hud
