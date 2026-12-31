// ge:summary The line of sight through the players' boxes, and the scoreboard's asking
// ge:keywords rtcw multiplayer rtcw_under_crosshair player-box line-of-sight score-ask bound-key
// ge:skill ui shooter
// ge:test tests/rtcw_match_hud_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_match_screen.hpp"

#include <algorithm>
#include <cstdlib>
#include <optional>
#include <utility>

#include "gen3/text.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo_play.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_own_hands.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_language.hpp"

namespace shooters_edge::client {

namespace gc = ge::classic;
namespace sh = ge::shooter;

namespace {

constexpr float kFar = 8192;
constexpr int32_t kKeptAttacker = 7, kClients = 64, kKeptSide = 3;
constexpr int32_t kBrush = 0xffffff;  // a solid that is a model of the map, no box

struct Box {
  float lo[3], hi[3];
};

// The box a snapshot gives a body, a byte each: half its width, its foot, its top from -32.
std::optional<Box> body_of(const gc::RtcwEntityState& e) {
  if (e.type != gc::kRtcwTypePlayer || e.solid == 0 || e.solid == kBrush) return std::nullopt;
  constexpr int32_t kTopFrom = 32;
  const auto wide = float(e.solid & 0xff), foot = float((e.solid >> 8) & 0xff);
  const auto top = float(((e.solid >> 16) & 0xff) - kTopFrom);
  const float* at = e.pos.base;
  return Box{{at[0] - wide, at[1] - wide, at[2] - foot}, {at[0] + wide, at[1] + wide, at[2] + top}};
}

// How far along the line a box begins; nothing when it misses or begins behind.
std::optional<float> meets(const Box& box, const float (&eye)[3], const float (&way)[3]) {
  constexpr float kFlat = 1e-6F;
  float first = 0, last = kFar;
  for (size_t k = 0; k < 3; ++k) {
    const float slope = way[k] < 0 ? std::min(way[k], -kFlat) : std::max(way[k], kFlat);
    const auto [in, out] =
        std::minmax({(box.lo[k] - eye[k]) / slope, (box.hi[k] - eye[k]) / slope});
    first = std::max(first, in);
    last = std::min(last, out);
  }
  if (first <= 0 || first > last) return std::nullopt;
  return first;
}

}  // namespace

int32_t rtcw_under_crosshair(std::span<const gc::RtcwEntityState> entities, int32_t own,
                             sh::Vec3f eye, sh::Vec3f angles, const RtcwClearLine& clear) {
  const sh::Vec3f ahead = sh::angle_vectors(angles).forward;
  const float from[3] = {eye.x, eye.y, eye.z}, way[3] = {ahead.x, ahead.y, ahead.z};
  int32_t who = -1;
  float near = kFar;
  for (const gc::RtcwEntityState& e : entities) {
    const std::optional<Box> box = e.number != own ? body_of(e) : std::nullopt;
    const std::optional<float> at = box ? meets(*box, from, way) : std::nullopt;
    if (at && *at < near) near = *at, who = e.number;
  }
  if (who < 0 || !clear) return who;
  const sh::Vec3f met{eye.x + ahead.x * near, eye.y + ahead.y * near, eye.z + ahead.z * near};
  return clear(eye, met) ? who : -1;
}

bool RtcwMatchScreen::see(const RtcwDemoView& view, const DemoState& ds, const RtcwClearLine& clear,
                          int32_t time, bool joined,
                          const std::map<std::string, std::string>* binds) {
  constexpr int32_t kAskEveryMs = 2000;
  if (time < seen_ms_ || view.player.client != client_) {
    now = {};
    asked_ms_ = 0;
    hurt_by_ = -1;
    blows_ = view.player.damage_event;
  }
  seen_ms_ = time;
  if (std::exchange(blows_, view.player.damage_event) != blows_ && view.player.damage_count != 0) {
    const int32_t by = view.player.persistant[kKeptAttacker];
    hurt_by_ = by >= 0 && by < kClients && by != view.player.client ? by : -1;
  }
  client_ = view.player.client;
  now.told = &view.match;
  texts_ = view.match.texts;
  now.entities = view.entities;
  now.key = [binds](std::string_view word) {
    std::vector<std::string> keys;
    if (binds != nullptr)
      for (const auto& [key, bound] : *binds)
        if (ge::gen3::same_text(bound, word)) keys.push_back(key);
    return hud::rtcw_key_names(keys);
  };
  const int32_t who = rtcw_under_crosshair(view.entities, client_, ds.eye, ds.angles, clear);
  if (who >= 0) {
    now.looked_at = who;
    now.looked_since = time;
    if (joined) rtcw_own_hands().looked_at = who;
  }
  // One who only watches reads the scores on the page of sides too.
  const bool asked =
      scores_key || (now.side_menu && view.player.persistant[kKeptSide] == hud::kRtcwWatchers);
  if (now.board && !asked) now.board_let_go = time;
  if (!now.board && asked) now.board_since = time;
  now.board = asked;
  const bool over = view.match.texts && view.match.texts->stage == hud::RtcwMatchStage::shown;
  if (!joined || !(asked || over)) return false;
  if (asked_ms_ != 0 && time - asked_ms_ < kAskEveryMs) return false;
  asked_ms_ = time;
  return true;
}

int32_t RtcwMatchScreen::aimed_at() const {
  constexpr int32_t kRememberedMs = 1000;
  return seen_ms_ - now.looked_since <= kRememberedMs ? now.looked_at : -1;
}

std::string RtcwMatchScreen::name_of(int32_t client) const {
  const bool known = texts_ && client >= 0 && size_t(client) < texts_->players.size();
  return known ? texts_->players[size_t(client)].name : std::to_string(client);
}

ge::classic::TargetWords rtcw_target_words(const RtcwMatchScreen& match) {
  const auto told = [](int32_t client) { return client < 0 ? "" : std::to_string(client); };
  return {.aimed = [&match, told] { return told(match.aimed_at()); },
          .attacker = [&match, told] { return told(match.hurt_by()); },
          .name =
              [&match](std::string_view who) {
                return match.name_of(std::atoi(std::string(who).c_str()));
              },
          .keys = true};
}

}  // namespace shooters_edge::client
