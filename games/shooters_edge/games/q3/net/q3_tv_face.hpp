// QUAKE III ARENA'S TV FACE: the shared one (gen3/tv_face.hpp) made for the game, so its own
// clients watch a broadcast (q3_tv.hpp) as spectators following a player.
//
// ge:summary Quake III Arena's TV face: stock clients watch a broadcast as spectators following
// ge:keywords q3 tv face viewers spectator follow stock-client broadcast q3tvface server-end
// ge:keywords q3_tv_face_show q3_tv_face_frame q3_tv_face_receive follow-next viewer-chat
// ge:skill net replay
// ge:test tests/shooters_edge_q3_tv_face_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "gen3/tv_face.hpp"
#include "net/address.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/net/q3_net_server.hpp"
#include "shooters_edge/games/q3/net/q3_tv.hpp"

namespace shooters_edge::net {

// What the face asks of the game.
struct Q3Watched {
  using End = Q3EndGame;
  using Tv = Q3TvGame;
  static constexpr int kAttackButton = ge::classic::kQ3ButtonAttack;
  static constexpr const char* kCarried[] = {"sv_cheats", "g_synchronousClients", "pmove_fixed",
                                             "pmove_msec", "timescale"};
  static bool left_out(std::string_view line);
  static void mark_followed(Q3PlayerState& p) { p.move_flags |= ge::classic::kQ3MfFollow; }
  static void nobody_followed(Q3PlayerState& p, int slot) {
    p.move_type = ge::classic::kQ3MoveSpectator;
    p.client = slot;
    p.ground_entity = kQ3EntityNone;
  }
  static std::string chat_line(const std::string& name, const std::string& said) {
    return "chat \"[TV] " + name + "^7:" + said + "\"";
  }
};

using Q3TvFaceConfig = ge::gen3::TvFaceConfig;
using Q3TvViewer = ge::gen3::TvViewer;
using Q3TvFace = ge::gen3::TvFace<Q3Watched>;

inline void q3_tv_face_start(Q3TvFace& face, const Q3TvFaceConfig& config, Q3Send send) {
  ge::gen3::tv_face_start(face, config, std::move(send));
}
inline void q3_tv_face_receive(Q3TvFace& face, const ge::net::Address& from,
                               std::span<const uint8_t> datagram, int32_t now_ms) {
  ge::gen3::tv_face_receive(face, from, datagram, now_ms);
}
inline void q3_tv_face_show(Q3TvFace& face, const Q3TvState& state) {
  ge::gen3::tv_face_show(face, state);
}
inline void q3_tv_face_frame(Q3TvFace& face, int32_t now_ms) {
  ge::gen3::tv_face_frame(face, now_ms);
}
inline int q3_tv_face_viewers(const Q3TvFace& face) { return ge::gen3::tv_face_viewers(face); }

}  // namespace shooters_edge::net
