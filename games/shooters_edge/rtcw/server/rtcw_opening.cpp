// A campaign level begun and ended under the rules (rtcw_opening.hpp).
//
// ge:summary Return to Castle Wolfenstein's level start, its own saves, and the player held
// ge:keywords rtcw campaign playerstart autosave current death reload freeze
// ge:skill save shooter
// ge:test tests/rtcw_passage_test.cpp
#include "shooters_edge/rtcw/server/rtcw_opening.hpp"

#include <algorithm>
#include <iterator>
#include <string>
#include <utility>

#include "shooters_edge/rtcw/server/rtcw_game_camera.hpp"
#include "shooters_edge/rtcw/server/rtcw_save.hpp"

namespace shooters_edge::server {

namespace {

constexpr int32_t kLiesMs = 1700;  // how long the fallen player lies before the level is left
constexpr int32_t kLightFromMs = 500, kLightOverMs = 750, kSoundOverMs = 2000;

bool alive(const RtcwGameRules& r) { return r.game.clients[0].stats[gc::kRtcwStatHealth] > 0; }

}  // namespace

void rtcw_keep_save(RtcwGameRules& r, std::string slot) {
  RtcwOwnSave s{.slot = std::move(slot), .bytes = {}};
  std::string error;
  if (rtcw_save_now(r, r.set.started_unix, s.bytes, error))
    r.saves.push_back(std::move(s));
  else
    r.console.push_back("The level could not be saved as " + s.slot + ": " + error);
}

bool rtcw_level_opens(RtcwGameRules& r) {
  RtcwCampaign& c = r.campaign;
  if (!c.gathering || r.seats.empty() || r.seats[0].state != RtcwSeatState::kPlaying ||
      !c.queue.waiting.empty())
    return false;
  c.gathering = false;
  rtcw_carried_on(std::exchange(r.set.carried, {}), r.set.map_name, r.game.clients[0]);
  c.mission.attempts = 0;
  c.mission.play_ms = 0;
  c.mission.aged_at = r.game.level_time;
  rtcw_mission_entered(c.mission, r.game.level_time);
  rtcw_campaign_player_starts(r.game, c);
  rtcw_keep_save(r, std::string(kRtcwSaveAutoFolder) + r.set.map_name);
  return true;
}

void rtcw_level_goes_on(RtcwGameRules& r, bool opened) {
  RtcwCampaign& c = r.campaign;
  if (!r.seats.empty() && r.seats[0].state == RtcwSeatState::kPlaying) {
    if (alive(r))
      r.fell_at = -1;
    else if (r.fell_at < 0)
      r.fell_at = r.game.level_time;
    else if (r.game.level_time > r.fell_at + kLiesMs && c.mission.leaving == RtcwLeaving::kNone)
      rtcw_tell_fade(c.scene, rtcw_mission_fallen(c.mission, r.game.level_time));
  }
  if (!c.scene.fade.empty()) rtcw_set_text(r, kRtcwSpTextFade, std::exchange(c.scene.fade, {}));
  if (opened && !rtcw_watches(r)) rtcw_keep_save(r, std::string(kRtcwSaveCurrent));
}

void rtcw_level_resumed(RtcwGameRules& r) {
  const int32_t now = r.game.level_time;
  rtcw_mission_entered(r.campaign.mission, now);
  rtcw_set_text(r, kRtcwSpTextFade, rtcw_fade_text(false, now + kLightFromMs, kLightOverMs));
  r.out.push_back({-1, "snd_fade 1 " + std::to_string(kSoundOverMs)});
}

bool rtcw_out_of_play(const RtcwGameRules& r) {
  return r.game.single() &&
         (r.campaign.gathering || r.campaign.mission.leaving != RtcwLeaving::kNone);
}

gc::RtcwCommand rtcw_held_command(RtcwGameRules& r, int slot, gc::RtcwCommand cmd) {
  const RtcwLeaving leaving = r.campaign.mission.leaving;
  const bool watches = slot == 0 && rtcw_watches(r);
  gc::RtcwPlayerState& ps = r.game.clients[static_cast<size_t>(slot)];
  // Held still by nothing any more, he moves again: a scene may end while the level still opens.
  if (r.game.single() && !watches && ps.move_type == gc::kRtcwMoveFreeze)
    ps.move_type = gc::kRtcwMoveNormal;
  if (!watches && (!rtcw_out_of_play(r) || leaving == RtcwLeaving::kFailed)) return cmd;
  cmd.buttons = 0;
  cmd.weapon_buttons = 0;
  cmd.forward_move = cmd.right_move = cmd.up_move = 0;
  cmd.kick = 0;
  if (watches || leaving == RtcwLeaving::kWaiting || leaving == RtcwLeaving::kNextMap ||
      leaving == RtcwLeaving::kCredits) {
    std::fill(std::begin(ps.velocity), std::end(ps.velocity), 0.0f);
    ps.move_type = gc::kRtcwMoveFreeze;
  }
  return cmd;
}

}  // namespace shooters_edge::server
