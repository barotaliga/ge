// A match in the words of demo metadata (rtcw_match_words.hpp).
//
// ge:summary Return to Castle Wolfenstein's tables of demo metadata words: causes, modes, objectives
// ge:keywords rtcw demo-metadata cause-of-death weapon-names mode_name objectives holder
// ge:skill shooter replay
// ge:test tests/rtcw_metadata_test.cpp
#include "shooters_edge/rtcw/net/rtcw_match_words.hpp"

#include <algorithm>
#include <iterator>

#include "shooters_edge/rtcw/defs/rtcw_release.hpp"

namespace shooters_edge::net {

namespace {

namespace gc = ge::classic;
using Json = ge::core::JsonNode;

struct Cause {
  int32_t cause;
  std::string_view weapon;
};
constexpr Cause kCauses[] = {
    {3, "mg42"},          {4, "grenade"},       {5, "grenade"},      {7, "panzerfaust"},
    {12, "knife"},        {13, "knife"},        {14, "knife"},       {15, "luger"},
    {16, "colt"},         {17, "mp40"},         {18, "thompson"},    {19, "sten"},
    {20, "mauser"},       {21, "sniper_rifle"}, {24, "luger"},       {25, "colt"},
    {27, "fg42"},         {28, "fg42"},         {29, "panzerfaust"}, {30, "panzerfaust"},
    {31, "grenade"},      {32, "venom"},        {33, "venom"},       {34, "flamethrower"},
    {35, "tesla"},        {38, "grenade"},      {44, "dynamite"},    {45, "dynamite"},
    {46, "support_fire"}, {49, "support_fire"},
};

}  // namespace

RtcwModeWords rtcw_mode_words(int32_t game_type) {
  switch (game_type) {
    case gc::kRtcwGameStopwatch:
      return {"objective", "Stopwatch"};
    case gc::kRtcwGameCheckpoint:
      return {"checkpoint", "Checkpoint"};
    case gc::kRtcwGameCaptureHold:
      return {"hold", "Capture & Hold"};
    default:
      return {"objective", "Objective"};
  }
}

std::string_view rtcw_metadata_weapon(int32_t cause) {
  const auto* found = std::ranges::find(kCauses, cause, &Cause::cause);
  return found == std::end(kCauses) ? std::string_view() : found->weapon;
}

Json rtcw_objectives_told(const RtcwHeldObjectives& all) {
  Json out;
  out.kind = Json::Kind::array;
  for (const auto& [name, holder] : all) {
    Json one;
    one.kind = Json::Kind::object;
    one.members.push_back({"name", Json::of_string(name)});
    if (holder == 0 || holder == 1)
      one.members.push_back(
          {"holder", Json::of_string(std::string(kRtcwSideWords[size_t(holder)]))});
    out.items.push_back(std::move(one));
  }
  return out;
}

void rtcw_set_more(ge::replay::metadata::More& more, std::string_view key, Json value) {
  for (ge::core::JsonMember& m : more)
    if (m.key == key) {
      m.value = std::move(value);
      return;
    }
  more.push_back({std::string(key), std::move(value)});
}

}  // namespace shooters_edge::net
