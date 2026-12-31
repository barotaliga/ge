// A small single player level with nothing in the way, its player and its characters, for the
// tests of the campaign step.
//
// ge:summary Test fixture: a Return to Castle Wolfenstein campaign level run by frame
// ge:keywords rtcw campaign fixture crowd campaign-frame
// ge:skill shooter testing
#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_frame.hpp"

namespace rtcw_crowd {

namespace sv = shooters_edge::server;
namespace gc = ge::classic;

// Every line gets through, no place holds anything; the level's box is a cube of 8192 units.
struct Open {
  static void cube(void*, int32_t, ge::shooter::Vec3f& lo, ge::shooter::Vec3f& hi) {
    constexpr float kHalf = 4096;
    lo = {-kHalf, -kHalf, -kHalf};
    hi = {kHalf, kHalf, kHalf};
  }
  static sv::RtcwTrace clear(void*, ge::shooter::Vec3f, ge::shooter::Vec3f to, ge::shooter::Vec3f,
                             ge::shooter::Vec3f, int32_t, ge::shooter::Vec3f, ge::shooter::Vec3f,
                             int32_t) {
    return sv::RtcwTrace{.end = to, .normal = {}};
  }
  static int32_t empty(void*, ge::shooter::Vec3f, int32_t, ge::shooter::Vec3f, ge::shooter::Vec3f) {
    return 0;
  }
};

inline sv::RtcwCollide open_level() {
  using G = sv::RtcwSpaceGame;
  return {{nullptr, &Open::cube, &Open::clear, &ge::gen3::sweep_box<G>, &Open::empty,
           &ge::gen3::box_contents<G>}};
}

// The level started and run until its characters have joined.
struct Crowd {
  sv::RtcwGame game;
  std::unique_ptr<sv::RtcwSpace> space = std::make_unique<sv::RtcwSpace>();
  sv::RtcwSpLevel level;
  sv::RtcwCampaign c;

  Crowd(const std::vector<sv::RtcwSpawnPairs>& blocks, const char* script,
        ge::shooter::Vec3f player, const sv::RtcwCollide& collide = open_level(),
        const sv::RtcwAnimFiles& figures = {}, const char* entities = "",
        std::string_view guests = {}) {
    sv::rtcw_game_begin(game, gc::kRtcwGameSingle, 1);
    game.anims.files = figures;
    ge::gen3::space_clear(*space, collide);
    game.space = space.get();
    level = sv::rtcw_sp_spawn_level(blocks, gc::kRtcwGameSingle);
    for (const sv::RtcwSpEntity& e : level.entities) {
      game.sp[static_cast<size_t>(e.number)] = e;
      game.ents[static_cast<size_t>(e.number)].r.origin = {e.origin[0], e.origin[1], e.origin[2]};
    }
    sv::RtcwEnt& p = game.ents[0];
    p.s.type = gc::kRtcwTypePlayer;
    p.r.mins = {-18, -18, -24};
    p.r.maxs = {18, 18, 48};
    game.clients[0].view_height = 40;
    game.clients[0].stats[gc::kRtcwStatHealth] = 100;
    place(0, player);
    sv::rtcw_campaign_start(
        game, c, level, sv::RtcwScriptFile(sv::RtcwScriptKind::kEntity, "maps/t.script", entities),
        sv::RtcwScriptFile(sv::RtcwScriptKind::kCast, "maps/t.ai", script), {}, {}, guests);
    constexpr int32_t kJoined = 400;
    for (int32_t t = 50; t <= kJoined; t += 50) frame(t);
    for (size_t s = 0; s < c.cast_in.size(); ++s)
      if (s == 0 || c.cast_in[s] >= 0) game.clients[s].ground_entity = gc::kRtcwEntityWorld;
  }

  void place(int32_t slot, ge::shooter::Vec3f at) {
    float* o = game.clients[static_cast<size_t>(slot)].origin;
    o[0] = at.x;
    o[1] = at.y;
    o[2] = at.z;
    game.ents[static_cast<size_t>(slot)].r.origin = at;
  }
  void frame(int32_t time) {
    game.previous_time = game.level_time;
    game.level_time = time;
    sv::rtcw_campaign_frame(game, c);
  }
  // `ms` of frames of 50 ms.
  void run(int32_t ms) {
    for (const int32_t end = game.level_time + ms; game.level_time < end;)
      frame(game.level_time + 50);
  }
};

}  // namespace rtcw_crowd
