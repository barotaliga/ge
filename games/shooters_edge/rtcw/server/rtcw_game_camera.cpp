// A scene watched through a camera (rtcw_game_camera.hpp).
//
// ge:summary Return to Castle Wolfenstein's player watching a scene: begun, followed, ended
// ge:keywords rtcw camera cutscene skip portal
// ge:skill shooter camera
// ge:test tests/rtcw_game_camera_test.cpp
#include "shooters_edge/rtcw/server/rtcw_game_camera.hpp"

#include <array>
#include <cstdlib>
#include <string>
#include <utility>

#include "gen3/oob.hpp"
#include "gen3/space.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_told.hpp"
#include "shooters_edge/rtcw/server/rtcw_opening.hpp"

namespace shooters_edge::server {

namespace {

namespace g3 = ge::gen3;

constexpr float kNearStart = 256;

gc::RtcwPlayerState& player(RtcwGameRules& r) { return r.game.clients[0]; }

void begins(RtcwGameRules& r) {
  if (rtcw_watches(r)) return;
  RtcwEnt& e = rtcw_borrow(r);
  r.camera.entity = e.s.number;
  r.camera.at = r.game.ents[0].r.origin;
  e.s.type = kRtcwTypeCamera;
  e.r.sv_flags = kRtcwSvPortal;
  player(r).entity_flags |= gc::kRtcwFlagViewingCamera;
  r.game.ents[0].s.flags |= gc::kRtcwFlagViewingCamera;
  rtcw_camera_frame(r);
}

bool near_a_start(const RtcwGameRules& r) {
  const sh::Vec3f at = r.game.ents[0].r.origin;
  for (const RtcwSpot& s : r.spots) {
    const sh::Vec3f to = s.origin - at;
    if (s.class_name == "info_player_deathmatch" && sh::dot(to, to) < kNearStart * kNearStart &&
        g3::space_sees(r.space, at, s.origin))
      return true;
  }
  return false;
}

void ends(RtcwGameRules& r) {
  if (!rtcw_watches(r)) return;
  rtcw_give_back(r, std::exchange(r.camera, {}).entity);
  gc::RtcwPlayerState& ps = player(r);
  ps.entity_flags &= ~gc::kRtcwFlagViewingCamera;
  r.game.ents[0].s.flags &= ~gc::kRtcwFlagViewingCamera;
  if (ps.move_type == gc::kRtcwMoveFreeze && !rtcw_out_of_play(r))
    ps.move_type = gc::kRtcwMoveNormal;
  if (near_a_start(r)) rtcw_keep_save(r, std::string(kRtcwSaveCurrent));
}

void moves(RtcwGameRules& r, const std::vector<std::string_view>& words) {
  if (words.size() != 4) return;
  std::array<float, 3> at{};
  for (size_t i = 0; i < at.size(); ++i) {
    at[i] = std::strtof(std::string(words[i + 1]).c_str(), nullptr);
    // Not a number, or no place a map can have.
    if (!(at[i] > -65536.0f && at[i] < 65536.0f)) return;
  }
  r.camera.at = {at[0], at[1], at[2]};
}

}  // namespace

bool rtcw_watches(const RtcwGameRules& r) { return r.camera.entity >= 0; }

bool rtcw_camera_told(RtcwGameRules& r, int slot, const std::vector<std::string_view>& words) {
  if (!r.game.single() || slot != 0 || words.empty()) return false;
  const std::string_view what = words[0];
  const bool playing = r.seats[0].state == RtcwSeatState::kPlaying && !r.held;
  if (g3::same_word(what, "startCamera")) {
    if (playing) begins(r);
  } else if (g3::same_word(what, "stopCamera")) {
    ends(r);
  } else if (g3::same_word(what, "setCameraOrigin")) {
    if (rtcw_watches(r)) moves(r, words);
  } else if (g3::same_word(what, "cameraInterrupt")) {
    if (rtcw_watches(r)) r.campaign.calls.push_back({"player", "cameraInterrupt"});
  } else {
    return false;
  }
  return true;
}

void rtcw_camera_frame(RtcwGameRules& r) {
  if (!rtcw_watches(r)) return;
  RtcwEnt& e = r.game.ents[size_t(r.camera.entity)];
  const sh::Vec3f at = r.game.ents[0].r.origin;
  e.r.origin = at;
  const std::array<float, 3> stands{at.x, at.y, at.z};
  const std::array<float, 3> sees{r.camera.at.x, r.camera.at.y, r.camera.at.z};
  for (size_t i = 0; i < stands.size(); ++i) {
    e.s.origin[i] = e.s.pos.base[i] = stands[i];
    e.s.origin2[i] = sees[i];
  }
  g3::space_link(r.space, e);
}

}  // namespace shooters_edge::server
