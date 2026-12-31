// The sounds of the player's own state as it changes (rtcw_own_sounds.hpp).
//
// ge:summary Return to Castle Wolfenstein: which change of the player's state sounds, and how
// ge:keywords rtcw rtcw_own_sounds pain-voice grenade-fuse tick barrel-spin powerup-ends
// ge:skill audio classic shooter
// ge:test tests/rtcw_own_sounds_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_own_sounds.hpp"

#include <utility>

#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"

namespace shooters_edge::client {

namespace {

namespace gc = ge::classic;
constexpr int32_t kSecond = 1000;

RtcwCue own(std::string_view name, RtcwChannel channel, RtcwCueFrom from = RtcwCueFrom::kEntity) {
  return {std::string(name), channel, from, true};
}

// A power's last seconds are counted down, one sound as each passes.
bool counts_down(int32_t ends_ms, int32_t before_ms, int32_t now_ms) {
  constexpr int32_t kCounted = 5 * kSecond;
  const int32_t left = ends_ms - now_ms;
  return left > 0 && left < kCounted && left / kSecond != (ends_ms - before_ms) / kSecond;
}

// A stick's fuse runs up, a grenade's down.
std::string_view fuse_tick(int32_t before_ms, int32_t now_ms, bool dynamite) {
  if (now_ms == 0) return {};
  if (!dynamite) return rtcw_grenade_tick(before_ms, now_ms);
  return before_ms % kSecond > now_ms % kSecond ? "sound/weapons/grenade/grenpulse4.wav"
                                                : std::string_view();
}

}  // namespace

std::vector<RtcwCue> rtcw_own_heard(RtcwOwnSounds& was, const gc::RtcwPlayerState& ps,
                                    const RtcwOwnAsk& ask) {
  constexpr int32_t kBetweenCries = 500;
  std::vector<RtcwCue> out;
  const int32_t health = ps.stats[gc::kRtcwStatHealth];
  const bool spins = ask.big_gun && ask.firing_state;
  const RtcwOwnSounds before = std::exchange(
      was, {ps.client, ask.time_ms, health, ps.grenade_time_left, was.cried_ms, spins});
  if (before.client != ps.client || ask.time_ms < before.time_ms) {
    was.cried_ms = RtcwOwnSounds{}.cried_ms;
    return out;
  }

  if (health > 0 && health < before.health - 1 && ask.time_ms - before.cried_ms >= kBetweenCries) {
    out.push_back(own(rtcw_pain_voice(health), RtcwChannel::kVoice));
    was.cried_ms = ask.time_ms;
  }
  const std::string_view tick = fuse_tick(before.fuse_ms, ps.grenade_time_left, ask.dynamite);
  if (!tick.empty()) out.push_back(own(tick, RtcwChannel::kLocal, RtcwCueFrom::kEars));
  if (ask.big_gun && spins != before.spinning)
    out.push_back(own(spins ? kRtcwSpinUpSound : kRtcwSpinDownSound, RtcwChannel::kWeapon));
  if (ask.match) return out;  // a match counts no power down
  for (const int32_t ends : ps.powerups)
    if (counts_down(ends, before.time_ms, ask.time_ms))
      out.push_back(own(kRtcwPowerEndsSound, RtcwChannel::kItem));
  return out;
}

std::string_view rtcw_match_called(RtcwMatchCalls& was, const RtcwMatchClock& clock) {
  constexpr std::string_view kTwoMinutes[] = {"sound/multiplayer/axis/g-twominutes1.wav",
                                              "sound/multiplayer/allies/a-twominutes1.wav"};
  constexpr std::string_view kHalfAMinute[] = {"sound/multiplayer/axis/g-thirtyseconds1.wav",
                                               "sound/multiplayer/allies/a-thirtyseconds1.wav"};
  constexpr std::string_view kWon[] = {"sound/multiplayer/music/s_stinglow.wav",
                                       "sound/multiplayer/music/l_complete_2.wav"};
  if (clock.over && clock.winner >= 0 && !std::exchange(was.won, true))
    return kWon[clock.winner == 0 ? 0 : 1];
  constexpr float kMinute = 60 * kSecond, kLast = kMinute / 2, kFarOff = 2 * kMinute;
  const float limit = clock.limit_minutes * kMinute;
  if (limit <= 0) return {};
  // Called within the second that it is due in, or not at all: who joins later is not told.
  const auto due = [&](float before) {
    const float late = float(clock.time_ms) - (limit - before);
    return late > 0 && late < float(kSecond);
  };
  const bool sided = clock.side == 1 || clock.side == 2;
  const auto side = size_t(clock.side == 2);
  if (limit > kFarOff && due(kFarOff) && !std::exchange(was.two_minutes, true))
    return sided ? kTwoMinutes[side] : std::string_view();
  if (due(kLast) && !std::exchange(was.half_a_minute, true))
    return sided ? kHalfAMinute[side] : std::string_view();
  return {};
}

}  // namespace shooters_edge::client
