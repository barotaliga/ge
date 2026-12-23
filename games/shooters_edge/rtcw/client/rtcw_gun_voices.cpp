// The held guns' lasting sounds (rtcw_gun_voices.hpp).
//
// ge:summary Flamethrower, venom and tesla sounds that last, worked out from what is held
// ge:keywords rtcw rtcw_gun_voices flamethrower hiss jet roar crackle venom spin tesla zap loop
// ge:skill audio shooter
// ge:test tests/rtcw_gun_voices_test.cpp
#include "shooters_edge/rtcw/client/rtcw_gun_voices.hpp"

#include <algorithm>

#include "gen3/figure.hpp"
#include "shooters_edge/rtcw/defs/rtcw_cast_table.hpp"
#include "shooters_edge/rtcw/defs/rtcw_fire.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_weapons.hpp"

namespace shooters_edge::client {

namespace gc = ge::classic;

namespace {

using V3 = std::array<float, 3>;
using Holder = RtcwGunVoices::Holder;

// Louder first within a kind, the kinds in this order.
constexpr std::string_view kHiss = "sound/weapons/flamethrower/fl_blow.wav",
                           kJet = "sound/weapons/flamethrower/fl_stream.wav",
                           kCrackle = "sound/world/firecrack1.wav",
                           kRoar = "sound/weapons/flamethrower/fl_fire.wav",
                           kWindsUp = "sound/weapons/venom/venomsu1.wav",
                           kWindsDown = "sound/weapons/venom/venomsd1.wav", kZap = "teslaZap";
constexpr float kQuiet = 30.0f / 255;

V3 along(const V3& from, const V3& way, float far) {
  return {from[0] + way[0] * far, from[1] + way[1] * far, from[2] + way[2] * far};
}

// What of its own burns: how strongly, 0 for nothing.
float burns(const RtcwGunHolder& g, int32_t now_ms, bool& crackles) {
  const gc::RtcwEntityState& e = *g.told;
  if (!g.body) {
    gc::RtcwNozzle n;
    return gc::rtcw_level_fire(e, g.angles, n) ? n.force : 0;
  }
  if ((e.flags & gc::kRtcwFlagDead) != 0) return 0;
  if (e.ai_character == static_cast<int32_t>(gc::RtcwCastCharacter::kZombie)) {
    const gc::RtcwBreath breath = gc::rtcw_zombie_breath(e, now_ms);
    crackles = breath.burns;
    if (breath.burns) return breath.force;
  }
  const bool fires = (e.flags & gc::kRtcwFlagBurns) != 0;
  return fires && g.weapon == gc::kRtcwWeaponFlamethrower ? 1.0f : 0.0f;
}

void burn(RtcwGunVoices& v, Holder& h, const RtcwGunHolder& g, const V3& way, int32_t now_ms) {
  constexpr float kOut = 250;
  constexpr float kSwings = 0.9998f;  // the cosine of a turn in one frame
  bool crackles = false;
  const float force = burns(g, now_ms, crackles);
  const bool gun =
      g.body && g.weapon == gc::kRtcwWeaponFlamethrower && (g.told->flags & gc::kRtcwFlagDead) == 0;
  if (force <= 0 && !gun) return;
  const float same = way[0] * h.way[0] + way[1] * h.way[1] + way[2] * h.way[2];
  v.loops.push_back({h.entity, kHiss, g.at, force > 0 && same < kSwings ? 1.0f : kQuiet});
  if (force <= 0) return;
  v.loops.push_back({h.entity, crackles ? kCrackle : kJet, g.at, 1});
  h.burned_ms = now_ms;
  h.fire = along(g.at, way, kOut * force);
}

void turn_barrels(RtcwGunVoices& v, Holder& h, const RtcwGunHolder& g) {
  if (g.weapon != gc::kRtcwWeaponVenom) return;
  const bool spins = (g.told->flags & gc::kRtcwFlagBurns) != 0;
  if (spins != h.spins) v.cues.push_back({spins ? kWindsUp : kWindsDown, h.entity, g.at});
  h.spins = spins;
}

void zap(RtcwGunVoices& v, Holder& h, const RtcwGunHolder& g, const V3& way, int32_t now_ms,
         ge::core::Rng& dice) {
  constexpr int32_t kEveryMs = 200;
  constexpr float kOut = 300;
  if (g.weapon != gc::kRtcwWeaponTesla || (g.told->flags & gc::kRtcwFlagBurns) == 0 ||
      now_ms < h.zaps_ms)
    return;
  h.zaps_ms = now_ms + kEveryMs + ge::core::int_in(dice, 0, kEveryMs - 1);
  v.cues.push_back({kZap, -1, g.at});
  v.cues.push_back({kZap, -1, along(g.at, way, kOut)});
}

void seat_loops(RtcwGunVoices& v) {
  std::array<bool, kRtcwGunLoops> free{}, kept{};
  for (size_t n = 0; n < kRtcwGunLoops; ++n) free[n] = v.seats[n].file.empty();
  for (const RtcwGunLoop& l : v.loops) {
    size_t seat = kRtcwGunLoops;
    for (size_t n = 0; n < kRtcwGunLoops && seat == kRtcwGunLoops; ++n) {
      const RtcwGunLoop& was = v.seats[n];
      if (!kept[n] && was.entity == l.entity && was.file == l.file && was.volume == l.volume)
        seat = n;
    }
    for (size_t n = 0; n < kRtcwGunLoops && seat == kRtcwGunLoops; ++n)
      if (free[n] && !kept[n]) seat = n;
    if (seat == kRtcwGunLoops) continue;  // none to be had before the next frame
    v.seats[seat] = l;
    kept[seat] = true;
  }
  for (size_t n = 0; n < kRtcwGunLoops; ++n)
    if (!kept[n]) v.seats[n] = {};
}

Holder& holder_of(RtcwGunVoices& v, int32_t entity) {
  for (Holder& h : v.holders)
    if (h.entity == entity) return h;
  return v.holders.emplace_back(Holder{.entity = entity});
}

}  // namespace

void step_rtcw_gun_voices(RtcwGunVoices& voices, std::span<const RtcwGunHolder> who, int32_t now_ms,
                          ge::core::Rng& dice) {
  constexpr int32_t kDiesOutMs = 700;
  voices.loops.clear();
  voices.cues.clear();
  for (const RtcwGunHolder& g : who) {
    Holder& h = holder_of(voices, g.told->number);
    const V3 way = ge::gen3::figure_axes(g.angles.data())[0];
    burn(voices, h, g, way, now_ms);
    if (g.body) {
      turn_barrels(voices, h, g);
      zap(voices, h, g, way, now_ms, dice);
    }
    h.way = way;
  }
  std::erase_if(voices.holders, [&](const Holder& h) {
    return (h.burned_ms < 0 || now_ms - h.burned_ms > kDiesOutMs) &&
           std::ranges::none_of(who,
                                [&](const RtcwGunHolder& g) { return g.told->number == h.entity; });
  });
  for (const Holder& h : voices.holders)
    if (h.burned_ms >= 0 && now_ms >= h.burned_ms && now_ms - h.burned_ms <= kDiesOutMs)
      voices.loops.push_back({h.entity, kRoar, h.fire, 1});
  std::ranges::stable_sort(voices.loops, [](const RtcwGunLoop& a, const RtcwGunLoop& b) {
    return a.file != b.file ? a.file < b.file : a.volume > b.volume;
  });
  if (voices.loops.size() > kRtcwGunLoops) voices.loops.resize(kRtcwGunLoops);
  seat_loops(voices);
}

}  // namespace shooters_edge::client
