// From one campaign level to the next (rtcw_passage.hpp).
//
// ge:summary Return to Castle Wolfenstein's things carried to the next level, and a level's fades
// ge:keywords rtcw campaign next-level persistent carry fade music notice
// ge:skill shooter
// ge:test tests/rtcw_passage_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_passage.hpp"

#include <algorithm>
#include <iterator>

#include "shooters_edge/games/rtcw/server/rtcw_campaign_frame.hpp"

namespace shooters_edge::server {

namespace {

// Each list a player takes along, his and the carried one beside each other.
template <class Player, class Carried, class Each>
void lists(Player& ps, Carried& c, const Each& each) {
  each(ps.weapons, c.weapons);
  each(ps.ammo, c.ammo);
  each(ps.ammo_clip, c.clips);
  each(ps.stats, c.stats);
  each(ps.persistant, c.kept);
  each(ps.powerups, c.powerups);
  each(ps.holdable, c.holdable);
}

// `track` once, and quiet after it.
void last_track(RtcwScene& scene, std::string_view track) {
  scene.words.push_back("mu_play sound/music/" + std::string(track) + ".wav 0\n");
  scene.music.emplace_back();
}

}  // namespace

RtcwLuggage rtcw_carry(const ge::classic::RtcwPlayerState& ps, std::string_view map) {
  RtcwLuggage c;
  c.map = std::string(map);
  c.weapon = ps.weapon;
  lists(ps, c, [](const auto& his, auto& carried) {
    std::copy(std::begin(his), std::end(his), carried.begin());
  });
  return c;
}

bool rtcw_carried_on(const RtcwLuggage& c, std::string_view map, ge::classic::RtcwPlayerState& ps) {
  if (c.map.empty() || c.map != map) return false;
  ps.weapon = c.weapon;
  lists(ps, c, [](auto& his, const auto& carried) {
    std::copy(carried.begin(), carried.end(), std::begin(his));
  });
  return true;
}

std::string rtcw_fade_text(bool out, int32_t start, int32_t length) {
  std::string text = out ? "1 " : "0 ";
  text += std::to_string(start);
  text += ' ';
  text += std::to_string(length);
  return text;
}

void rtcw_tell_fade(RtcwScene& scene, const RtcwFade& fade) {
  scene.fade = rtcw_fade_text(true, fade.start, fade.length);
  scene.words.push_back("snd_fade 0 " + std::to_string(fade.sound_ms));
}

void rtcw_tell_left(RtcwScene& scene, const RtcwFade& fade) {
  if (fade.music) last_track(scene, "l_complete_1");
  scene.music.emplace_back();
  rtcw_tell_fade(scene, fade);
}

void rtcw_tell_failed(RtcwScene& scene, const RtcwFade& fade) {
  last_track(scene, "l_failed_1");
  rtcw_tell_fade(scene, fade);
  scene.words.push_back("cp missionfail" + std::to_string(fade.means));
}

void rtcw_tell_unfinished(RtcwScene& scene) {
  scene.words.emplace_back("cp objectivesnotcomplete");
}

}  // namespace shooters_edge::server
