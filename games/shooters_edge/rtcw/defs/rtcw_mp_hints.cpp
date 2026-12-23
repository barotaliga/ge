// A match's cursor hints (rtcw_mp_hints.hpp).
//
// ge:summary Return to Castle Wolfenstein's match hints numbered from the campaign's
// ge:keywords rtcw match cursor-hint numbers words
// ge:skill classic shooter
// ge:test tests/rtcw_match_hints_test.cpp
#include "shooters_edge/rtcw/defs/rtcw_mp_hints.hpp"

#include <algorithm>
#include <array>

#include "gen3/oob.hpp"

namespace ge::classic {

namespace {

constexpr std::array kCampaignOnly = {RtcwHint::kNoActivate, RtcwHint::kNoExit, RtcwHint::kExitFar,
                                      RtcwHint::kNoExitFar};
// What a match adds, in its order from the one after `kBuild`.
constexpr std::array kAdded = {RtcwHint::kDisarm, RtcwHint::kRevive, RtcwHint::kDynamite,
                               RtcwHint::kBadUser};
constexpr int32_t kShared = int32_t(RtcwHint::kBuild) + 1 - int32_t(kCampaignOnly.size());

}  // namespace

int32_t rtcw_mp_hint_number(RtcwHint hint) {
  if (hint == RtcwHint::kDynamiteOnly) return rtcw_mp_hint_number(RtcwHint::kBreakable) + 1;
  const auto* added = std::ranges::find(kAdded, hint);
  if (added != kAdded.end()) return kShared + int32_t(added - kAdded.begin());
  if (std::ranges::find(kCampaignOnly, hint) != kCampaignOnly.end()) return 0;
  const auto before = std::ranges::count_if(kCampaignOnly, [&](RtcwHint h) { return h < hint; });
  return int32_t(hint) - int32_t(before);
}

RtcwHint rtcw_mp_hint_of(int32_t number) {
  if (number <= 0) return RtcwHint::kNone;
  // From the last: the breakable one it has of its own comes before the campaign's big one.
  for (auto n = uint8_t(RtcwHint::kDynamiteOnly); n > 0; --n)
    if (rtcw_mp_hint_number(RtcwHint{n}) == number) return RtcwHint{n};
  return RtcwHint::kNone;
}

RtcwHint rtcw_mp_hint_named(std::string_view word) {
  if (gen3::same_word(word, "hint_disarm")) return RtcwHint::kDisarm;
  if (gen3::same_word(word, "hint_revive")) return RtcwHint::kRevive;
  if (gen3::same_word(word, "hint_dynamite")) return RtcwHint::kDynamite;
  return rtcw_sp_hint_named(word);
}

}  // namespace ge::classic
