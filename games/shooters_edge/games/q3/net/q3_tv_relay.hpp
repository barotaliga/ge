// OUR TV FOR QUAKE III ARENA: the shared relay (net/gen3_tv_relay.hpp) made for the game: a
// server's broadcast, a server of the game watched as a spectator, or a recording, a server's or a
// player's own, shown to the game's own clients and to our windows.
//
// ge:summary Our TV for Quake III Arena: a server's broadcast or a recording, delayed, to the face
// ge:keywords q3 tv relay delay recording round-and-round tv-client stream blocks steps face
// ge:keywords q3_tv_relay_open q3_tv_relay_play q3_tv_relay_watch q3_tv_relay_update redial setv
// ge:keywords spectator follow stock-server single-view eye wire own-windows
// ge:skill net replay
// ge:test tests/shooters_edge_q3_tv_relay_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/games/q3/client/q3_metadata.hpp"
#include "shooters_edge/games/q3/net/q3_browse.hpp"
#include "shooters_edge/games/q3/net/q3_dedicated.hpp"
#include "shooters_edge/games/q3/net/q3_host.hpp"
#include "shooters_edge/games/q3/net/q3_packs.hpp"
#include "shooters_edge/games/q3/net/q3_tv_face.hpp"
#include "shooters_edge/games/q3/net/q3_tv_wire.hpp"
#include "shooters_edge/net/gen3_tv_relay.hpp"

namespace shooters_edge::net {

// What the relay and its node ask of the game.
struct Q3Relayed : Q3Watched {
  static constexpr const char *kId = "q3", *kTitle = "Quake III Arena";
  static constexpr std::string_view kRecordedGame = client::kQ3RecordedGame;
  static constexpr std::string_view kHeartbeatWord = kQ3HeartbeatWord, kFollowNext = "follownext",
                                    kEnding = ".dm_68";
  static constexpr const ge::gen3::PackGame& kPacks = kQ3PackGame;
  static constexpr int kTvPort = 27961, kMasterPort = kQ3MasterPort, kGamePort = kPortQ3;
  static std::string seat_info(const std::string& name, const std::string& password);
  static int rider(const Q3PlayerState& p) { return p.client; }
  static bool riding(const Q3PlayerState& p) {
    return (p.move_flags & ge::classic::kQ3MfFollow) != 0;
  }
  static void eye(const Q3ServerStream& stream, const Q3Snapshot& snap, int player, Q3TvState& out);
  static bool from_demo(std::span<const uint8_t> recording, std::vector<uint8_t>& stream,
                        std::string& error);
};

using Q3TvRelayConfig = Gen3TvRelayConfig;
using Q3TvRelay = Gen3TvRelay<Q3Relayed>;

inline void q3_tv_relay_open(Q3TvRelay& relay, ge::net::Transport& up_port,
                             ge::net::Transport& face_port, const ge::net::Address& server,
                             const Q3TvRelayConfig& config, int64_t now_us) {
  gen3_tv_relay_open(relay, up_port, face_port, server, config, now_us);
}
inline void q3_tv_relay_watch(Q3TvRelay& relay, ge::net::Transport& up_port,
                              ge::net::Transport& face_port, const ge::net::Address& server,
                              const Q3TvRelayConfig& config, int64_t now_us) {
  gen3_tv_relay_watch(relay, up_port, face_port, server, config, now_us);
}
inline bool q3_tv_relay_play(Q3TvRelay& relay, ge::net::Transport& face_port,
                             std::span<const uint8_t> recording, const Q3TvRelayConfig& config,
                             std::string& error) {
  return gen3_tv_relay_play(relay, face_port, recording, config, error);
}
inline void q3_tv_relay_serve_wire(Q3TvRelay& relay, ge::net::Transport& port, int max_viewers) {
  gen3_tv_relay_serve_wire(relay, port, max_viewers);
}
inline void q3_tv_relay_update(Q3TvRelay& relay, int64_t now_us) {
  gen3_tv_relay_update(relay, now_us);
}
inline void q3_tv_relay_close(Q3TvRelay& relay, int64_t now_us) {
  gen3_tv_relay_close(relay, now_us);
}
inline std::string q3_tv_relay_status(const Q3TvRelay& relay) {
  return gen3_tv_relay_status(relay);
}

}  // namespace shooters_edge::net
