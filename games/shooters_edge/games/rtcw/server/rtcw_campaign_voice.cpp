// The campaign's characters heard (rtcw_campaign_voice.hpp).
//
// ge:summary Return to Castle Wolfenstein's campaign voices put among the sounds to play
// ge:keywords rtcw campaign voice sight-sound pain-sound death-sound quiet-death flame-death
// ge:skill shooter
// ge:test tests/rtcw_campaign_scene_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_campaign_voice.hpp"

#include <string>
#include <string_view>

#include "shooters_edge/games/rtcw/server/rtcw_campaign_guest.hpp"

namespace shooters_edge::server {

namespace {

using Sound = gc::RtcwCastSound;

constexpr int32_t kHeadStruck = 0x8000;  // the entity flag of a body shot in the head

Sound dies_with(const gc::RtcwPlayerState& ps, int32_t cause) {
  const bool quiet = (ps.entity_flags & kHeadStruck) != 0 || cause == gc::kRtcwDeathKnifeStealth ||
                     cause == gc::kRtcwDeathSniperrifle || cause == gc::kRtcwDeathSnooperscope;
  if (quiet) return Sound::kQuietDeath;
  return cause == gc::kRtcwDeathFlamethrower ? Sound::kFlameDeath : Sound::kDeath;
}

}  // namespace

void rtcw_campaign_voice(RtcwGame& game, const RtcwCampaign& c, int32_t slot, Sound sound,
                         int32_t from) {
  const int32_t cast = c.cast_in[static_cast<size_t>(slot)];
  if (cast < 0) return;
  // A guest cries as it sights its enemy; its other sounds go with what it does.
  if (const gc::RtcwGuest* guest = rtcw_campaign_guest(c, slot); guest != nullptr) {
    if (sound == Sound::kSight) rtcw_campaign_guest_cries(game, slot, guest->sights);
    return;
  }
  const gc::RtcwCastRow& row =
      gc::rtcw_cast_row(c.casts[static_cast<size_t>(cast)].setup.character);
  const std::string_view name = row.sounds[static_cast<size_t>(sound)];
  if (!name.empty()) game.anims.sounds.push_back({from < 0 ? slot : from, std::string(name)});
}

void rtcw_campaign_dying_voice(RtcwGame& game, const RtcwCampaign& c, const RtcwHurt& hurt) {
  const gc::RtcwPlayerState& ps = game.clients[static_cast<size_t>(hurt.slot)];
  if (ps.stats[gc::kRtcwStatHealth] > kRtcwBurstHealth)
    rtcw_campaign_voice(game, c, hurt.slot, dies_with(ps, hurt.cause));
}

}  // namespace shooters_edge::server
