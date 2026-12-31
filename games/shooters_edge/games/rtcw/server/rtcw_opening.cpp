// A campaign level begun and ended under the rules (rtcw_opening.hpp).
//
// ge:summary Return to Castle Wolfenstein's level start, its own saves, and the player held
// ge:keywords rtcw campaign playerstart autosave current death reload freeze
// ge:skill save shooter
// ge:test tests/rtcw_passage_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_opening.hpp"

#include <algorithm>
#include <iterator>
#include <string>
#include <utility>

#include "gen3/oob.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_camera.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_save.hpp"

namespace shooters_edge::server {

namespace {

constexpr int32_t kLiesMs = 1700;  // how long the fallen player lies before the level is left
constexpr int32_t kLightFromMs = 500, kLightOverMs = 750, kSoundOverMs = 2000;
constexpr int32_t kMusicInMs = 1000;

bool alive(const RtcwGameRules& r) { return r.game.clients[0].stats[gc::kRtcwStatHealth] > 0; }

}  // namespace

void rtcw_keep_save(RtcwGameRules& r, std::string slot) {
  RtcwOwnSave s{.slot = std::move(slot), .bytes = {}};
  std::string error;
  if (rtcw_save_now(r, r.set.started_unix, s.bytes, error))
    r.saves.push_back(std::move(s));
  else
    r.out.push_back(
        {-1, "print \"The level could not be saved as " + s.slot + ": " + error + "\n\""});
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
  r.out.push_back({-1, "rockandroll"});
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
  if (!r.campaign.track.empty())
    r.out.push_back({-1, "mu_start " + r.campaign.track + " " + std::to_string(kMusicInMs)});
}

bool rtcw_save_ordered(RtcwGameRules& r, const std::vector<std::string_view>& words) {
  if (!r.game.single() || words.empty() || !ge::gen3::same_word(words[0], "savegame")) return false;
  // As a level begins or is left it saves itself.
  if (rtcw_out_of_play(r)) return true;
  std::string_view name = words.size() > 1 ? words[1] : std::string_view();
  name = name.substr(0, name.rfind('.'));
  const auto spells = [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
  };
  std::string wrong;
  if (name.empty())
    wrong = "Name the game to save: savegame <name>";
  else if (ge::gen3::same_word(name, kRtcwSaveCurrent))
    wrong = "The game keeps \"current\" for itself. Choose another name.";
  else if (!std::ranges::all_of(name, spells))
    wrong = "A saved game's name takes letters, digits and _ only.";
  else
    wrong = rtcw_save_problem(r);
  if (!wrong.empty()) {
    r.out.push_back({-1, "print \"" + wrong + "\n\""});
    return true;
  }
  const size_t before = r.saves.size();
  rtcw_keep_save(r, std::string(name));
  if (r.saves.size() > before) r.out.push_back({-1, "cp gamesaved"});
  return true;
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
