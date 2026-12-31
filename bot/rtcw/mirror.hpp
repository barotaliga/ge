// THE WORLD A STANDALONE BOT SEES IN RETURN TO CASTLE WOLFENSTEIN'S MULTIPLAYER, rebuilt every tick
// from its own client's connection and the map's file: what the server did not send it does not
// know. A row of the pool is an entity's number and one.
//
// - ITSELF: the player of the newest snapshot, moved on by the moves sent since then
//   (games/rtcw/net/rtcw_ahead.hpp) under the rules the server told (`RtcwTold`). A watcher, a
//   player in limbo and one who follows another has no body.
// - THE OTHERS: where their paths have them now; their health is not sent, so alive is 100.
// - THINGS that lie about, by their row of the game's item table; grenades and rockets in flight;
//   the map's moving parts.
// - WHAT A TRACE MEETS: the map, and the moving parts as the newest snapshot has them.
// - THE JOB (work_rtcw.hpp), chosen each tick once the level's objectives are learned. The brain is
//   sent to its place as it is sent home with a flag (`SquadMirror::ctf`): a carrier goes there and
//   does not chase, whatever it is armed with. At a post it is let go near it, to fight.
//
// `RtcwBotSeat` is what the client and this share: the client owns it.
//
// ge:summary A standalone bot's world in Return to Castle Wolfenstein, off what its client got
// ge:keywords sebot-rtcw rtcw-mirror rtcwclientmirror rtcwseat rtcwtold run-ahead brush-trace
// ge:keywords items missiles movers ctf-view client-world
// ge:skill bots net shooter
// ge:test tests/rtcw_sebot_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "bot/rtcw/work_rtcw.hpp"
#include "bot/squad/squad_client.hpp"
#include "bsp/trace.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_ahead.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_net.hpp"

namespace shooters_edge::net {

// The first player's text of a match.
inline constexpr int32_t kRtcwMatchPlayers = 576;

// What a server says about how its players move, off its two infos.
struct RtcwTold {
  ge::classic::RtcwMoveRules rules{.release = RtcwRelease::kMulti};
  bool silent = false, no_clips = false;
  int32_t fixed_ms = 0;
  const ge::classic::RtcwWorn* worn = nullptr;
  const ge::classic::RtcwWornMove* physics = nullptr;
  const ge::shooter::BodyBoxes* body = nullptr;
};
RtcwTold rtcw_told(const std::vector<std::string>& texts);

struct RtcwBotSeat {
  int32_t server_time = 0;  // now, by the client's clock
  std::array<int32_t, kRtcwMaxClients> scores{};
  ge::classic::RtcwPlayerState me;  // moved on to now
  RtcwTold told;
  RtcwWork work;
  std::weak_ptr<ge::bsp::BrushTracer> level;  // its mirror's: what the hands feel ahead
};

struct RtcwClientMirror : SquadMirror {
  const RtcwMpClientEnd* end = nullptr;
  RtcwBotSeat* seat = nullptr;

  // Kept from one update to the next.
  const ge::bsp::Map* map = nullptr;
  std::shared_ptr<ge::bsp::BrushTracer> tracer;
  sh::Solid ground;  // the level's brushes
  RtcwSolids<RtcwRelease::kMulti> solids;
  RtcwAhead<RtcwRelease::kMulti> ahead;
  std::vector<int> thing_models;  // by the item's row
  int body_model = 0, rocket_model = 0, grenade_model = 0;
  double before = -1;  // the last update's time, s
  bool learned = false;
  int64_t updates = 0, ran_ahead = 0;

  bool start(const SquadMap& map, std::string& error) override;
  void update() override;
};

}  // namespace shooters_edge::net
