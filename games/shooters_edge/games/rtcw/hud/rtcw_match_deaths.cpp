// ge:summary The words for each cause of death in a Return to Castle Wolfenstein match
// ge:keywords rtcw multiplayer obituary rtcw_match_death cause-table own-hand by-another
// ge:skill ui shooter
// ge:test tests/rtcw_match_hud_test.cpp
#include "shooters_edge/games/rtcw/hud/rtcw_match_deaths.hpp"

#include <span>
#include <string_view>

#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_language.hpp"

namespace shooters_edge::hud {

namespace gc = ge::classic;

namespace {

struct Told {
  int32_t cause;  // the campaign's number
  std::string_view verb, with;
};

constexpr Told kAlone[] = {
    {gc::kRtcwDeathFalling, "fell to his death", {}},
    {gc::kRtcwDeathWater, "drowned", {}},
    {gc::kRtcwDeathCrush, "was crushed", {}},
    {gc::kRtcwDeathSuicide, "committed suicide", {}},
    {gc::kRtcwDeathTriggerHurt, "was killed", {}},
    {gc::kRtcwDeathSlime, "died by toxic materials", {}},
};
constexpr Told kOwnHand[] = {
    {gc::kRtcwDeathGrenadeSplash, "dove on his own grenade", {}},
    {gc::kRtcwDeathRocketSplash, "vaporized himself", {}},
    {gc::kRtcwDeathDynamite, "dynamited himself to pieces", {}},
    {gc::kRtcwDeathDynamiteSplash, "dynamited himself to pieces", {}},
    {gc::kRtcwDeathAirstrike, "obliterated himself", {}},
    {gc::kRtcwDeathExplosive, "died in his own explosion", {}},
};
constexpr std::string_view kKilled = "was killed by", kBlasted = "was blasted by",
                           kExploded = "was exploded by", kStabbed = "was stabbed by";
constexpr Told kByAnother[] = {
    {gc::kRtcwDeathKnife, kStabbed, "'s knife"},
    {gc::kRtcwDeathKnife2, kStabbed, "'s knife"},
    {gc::kRtcwDeathKnifeStealth, kStabbed, "'s knife"},
    {gc::kRtcwDeathMp40, kKilled, "'s MP40"},
    {gc::kRtcwDeathThompson, kKilled, "'s Thompson"},
    {gc::kRtcwDeathSten, kKilled, "'s Sten"},
    {gc::kRtcwDeathLuger, kKilled, "'s Luger 9mm"},
    {gc::kRtcwDeathColt, kKilled, "'s .45ACP 1911"},
    {gc::kRtcwDeathMauser, kKilled, "'s Mauser"},
    {gc::kRtcwDeathSniperrifle, kKilled, "'s sniper rifle"},
    {gc::kRtcwDeathGrenadeLauncher, kExploded, "'s grenade"},
    {gc::kRtcwDeathGrenadePineapple, kExploded, "'s grenade"},
    {gc::kRtcwDeathGrenadeSplash, kExploded, "'s grenade"},
    {gc::kRtcwDeathRocketLauncher, kBlasted, "'s Panzerfaust"},
    {gc::kRtcwDeathRocketSplash, kBlasted, "'s Panzerfaust"},
    {gc::kRtcwDeathDynamite, kBlasted, "'s dynamite"},
    {gc::kRtcwDeathDynamiteSplash, kBlasted, "'s dynamite"},
    {gc::kRtcwDeathAirstrike, kBlasted, "'s support fire"},
    {gc::kRtcwDeathVenom, "was ventilated by", "'s Venom"},
    {gc::kRtcwDeathFlamethrower, "was cooked by", "'s flamethrower"},
    {gc::kRtcwDeathMachinegun, "was perforated by", "'s crew-served MG42"},
};

// The campaign's number of a match's cause: three of the match's own stand before the water.
int32_t campaign_cause(int32_t told) {
  constexpr int32_t kOwn = 3;
  if (told <= gc::kRtcwDeathAirstrike) return told;
  return told > gc::kRtcwDeathAirstrike + kOwn ? told - kOwn : gc::kRtcwDeathUnknown;
}

const Told* told_of(std::span<const Told> table, int32_t cause) {
  for (const Told& t : table)
    if (t.cause == cause) return &t;
  return nullptr;
}

}  // namespace

RtcwDeathTold rtcw_match_death(const RtcwMatchTexts& texts, int32_t dead, int32_t by, int32_t told,
                               int32_t reader) {
  const auto known = [&texts](int32_t n) { return n >= 0 && size_t(n) < texts.players.size(); };
  RtcwDeathTold out;
  if (!known(dead)) return out;
  const RtcwMatchPlayerText& victim = texts.players[size_t(dead)];
  const int32_t cause = campaign_cause(told);
  std::string& line = out.line;
  line = victim.name + "^7 ";
  const Told* alone = told_of(kAlone, cause);
  if (by == dead) {
    const Told* own = told_of(kOwnHand, cause);
    line.append(rtcw_say(own != nullptr ? own->verb : "killed himself")).append(".");
    return out;
  }
  if (alone != nullptr) {
    line.append(rtcw_say(alone->verb)).append(".");
    return out;
  }
  if (!known(by)) {
    line += cause == gc::kRtcwDeathMachinegun ? "was riddled by machinegun fire" : "died.";
    return out;
  }
  const RtcwMatchPlayerText& killer = texts.players[size_t(by)];
  const bool own_side = killer.side == victim.side;
  if (by == reader) {
    out.killer = rtcw_say(own_side ? "You killed ^1TEAMMATE^7" : "You killed");
    out.killer.append(" ").append(victim.name);
  }
  if (own_side) {
    line.append(rtcw_say("^1WAS KILLED BY TEAMMATE^7")).append(" ").append(killer.name);
    return out;
  }
  const Told* how = told_of(kByAnother, cause);
  line.append(rtcw_say(how != nullptr ? how->verb : kKilled))
      .append(" ")
      .append(killer.name)
      .append("^7");
  if (how != nullptr) line += rtcw_say(how->with);
  return out;
}

}  // namespace shooters_edge::hud
