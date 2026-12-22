// What a map's scripts do to its scenes, each order carried out once: the map's campaign started
// in an empty space and run until its characters have joined, then every scene order of every
// joined character, of the player and of every scripted entity given (rtcw_campaign_scene.hpp).
// Counted: the orders, those that ask for what the map lacks (each noted), and the orders no step
// of the campaign does yet. Part of the `se-rtcw-campaign` lab.
//
// ge:summary The campaign lab's count of scene orders carried out, refused and still to come
// ge:keywords lab rtcw campaign scene-orders playsound facetargetangles fireattarget faceangles
// ge:skill shooter labs
// ge:test tests/rtcw_campaign_scene_test.cpp
#pragma once

#include <cstdint>
#include <initializer_list>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/rtcw/server/rtcw_campaign_frame.hpp"
#include "shooters_edge/rtcw/server/rtcw_campaign_scene.hpp"

namespace shooters_edge::labs {

struct RtcwSceneTally {
  int64_t orders = 0;
  int64_t refused = 0;  // of them, those that name what the map lacks
  int64_t to_come = 0;  // orders the campaign leaves out
  int64_t faults = 0;   // of the scripts as the level ran its first seconds
  std::vector<std::string> notes;
};

namespace rtcw_scenes {

using Cast = server::RtcwCastAction;
using Thing = server::RtcwEntityAction;

inline bool to_come(const server::RtcwScript& s, uint8_t op) {
  if (s.kind == server::RtcwScriptKind::kEntity)
    return op == static_cast<uint8_t>(Thing::kStartCam) ||
           op == static_cast<uint8_t>(Thing::kAttachToTag);
  for (const Cast c :
       {Cast::kSaveGame, Cast::kSavePersistant, Cast::kEndGame, Cast::kSpawnCast, Cast::kStartCam,
        Cast::kStartCamBlack, Cast::kStopCam, Cast::kMount, Cast::kUnmount, Cast::kLightningDamage})
    if (op == static_cast<uint8_t>(c)) return true;
  return false;
}

}  // namespace rtcw_scenes

// The map `level` counted into `tally`; `things` and `casts` are its entity and its cast script,
// `figures` where the characters' figures are read.
inline void rtcw_count_scenes(const std::string& map, const server::RtcwSpLevel& level,
                              const server::RtcwScriptFile& things,
                              const server::RtcwScriptFile& casts,
                              const server::RtcwAnimFiles& figures, RtcwSceneTally& tally) {
  constexpr int32_t kFrameMs = 50, kRunMs = 4000;
  auto game = std::make_unique<server::RtcwGame>();
  auto c = std::make_unique<server::RtcwCampaign>();
  server::rtcw_game_begin(*game, ge::classic::kRtcwGameSingle, 1);
  game->anims.files = figures;
  for (const server::RtcwSpEntity& e : level.entities) {
    const auto at = static_cast<size_t>(e.number);
    game->sp[at] = e;
    game->ents[at].r.origin = {e.origin[0], e.origin[1], e.origin[2]};
  }
  game->ents[0].s.type = ge::classic::kRtcwTypePlayer;
  game->clients[0].stats[ge::classic::kRtcwStatHealth] = 100;
  server::rtcw_campaign_start(*game, *c, level, things, casts);
  for (int32_t t = kFrameMs; t <= kRunMs; t += kFrameMs) {
    game->previous_time = game->level_time;
    game->level_time = t;
    server::rtcw_campaign_frame(*game, *c);
  }
  const auto note = [&](std::initializer_list<std::string_view> parts) {
    std::string& line = tally.notes.emplace_back(map);
    for (const std::string_view p : parts) line.append(": ").append(p);
  };
  for (const std::string& f : c->faults) note({f});
  tally.faults += static_cast<int64_t>(c->faults.size());
  for (server::RtcwCampaignScript& cs : c->scripts) {
    size_t command = 0;
    for (const server::RtcwScriptEvent& ev : cs.script.events) {
      for (const server::RtcwScriptAction& a : ev.actions) {
        const size_t at = command++;
        bool done = true, taken = false;
        std::string fault;
        tally.to_come += rtcw_scenes::to_come(cs.script, a.op);
        if (cs.script.kind == server::RtcwScriptKind::kEntity)
          taken = server::rtcw_campaign_scene_command(*game, *c, cs, cs.commands[at], done);
        else
          taken =
              server::rtcw_campaign_scene_order({*game, *c, cs.script, a, cs.number}, done, fault);
        tally.orders += taken;
        if (fault.empty()) continue;
        ++tally.refused;
        note({cs.script.name, a.name, fault});
      }
    }
  }
}

}  // namespace shooters_edge::labs
