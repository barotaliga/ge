// A match in the words of demo metadata (rtcw_match_words.hpp).
//
// ge:summary Return to Castle Wolfenstein's tables of metadata words: causes, modes, objectives
// ge:keywords rtcw demo-metadata cause-of-death weapon-names mode_name objectives holder
// ge:skill shooter replay
// ge:test tests/rtcw_metadata_test.cpp
#include "shooters_edge/games/rtcw/net/rtcw_match_words.hpp"

#include <algorithm>
#include <array>

#include "shooters_edge/games/rtcw/defs/rtcw_release.hpp"

namespace shooters_edge::net {

namespace {

namespace gc = ge::classic;
using Json = ge::core::JsonNode;

// Every weapon with the causes it kills by: its blast, its scope, one held in each hand.
struct Killer {
  std::string_view weapon;
  std::array<int8_t, 4> causes;  // 0: no more
};
constexpr std::array<Killer, 17> kKillers = {{
    {"knife", {12, 13, 14}},
    {"luger", {15, 24}},
    {"colt", {16, 25}},
    {"mp40", {17}},
    {"thompson", {18}},
    {"sten", {19}},
    {"mauser", {20}},
    {"sniper_rifle", {21}},
    {"fg42", {27, 28}},
    {"mg42", {3}},
    {"venom", {32, 33}},
    {"flamethrower", {34}},
    {"tesla", {35}},
    {"panzerfaust", {7, 29, 30}},
    {"grenade", {4, 5, 31, 38}},
    {"dynamite", {44, 45}},
    {"support_fire", {46, 49}},
}};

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
  for (const Killer& k : kKillers)
    if (cause > 0 && std::ranges::count(k.causes, cause) != 0) return k.weapon;
  return {};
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
