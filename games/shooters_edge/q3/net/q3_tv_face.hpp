// QUAKE III ARENA'S TV FACE: the game's own clients watching a broadcast (q3_tv.hpp). A face is a
// server end of the game's protocol (q3_net_server.hpp) with no rules behind it: whoever holds
// it shows it the match as it stands (`q3_tv_face_show`, a kept broadcast state moved on a step),
// and each viewer is sent that match through one player's eyes, as a spectator following him.
//
// A VIEWER connects as to any server (a password when the face has one), is given the level
// (the match's strings with the face's own id and no file check, since a face holds no packs to
// prove against), and then a snapshot at each step of the match: the followed player's state,
// marked as followed, and the entities that player was shown. The fire button takes the next
// player; `follow <number>` takes one by number. With nobody in the match the viewer waits at
// the map's origin.
//
// THE LINES the server told its clients reach the viewers as the server's commands: those for
// everyone to everyone, those for one player to whoever follows him. A changed string goes out
// by the end's own means, so the lines that only carry one are left out. A viewer's `say`
// reaches the other viewers, never the match.
//
// A NEW LEVEL is seen by the server's id in the match's system info: every viewer is given the
// new level as a client of the server would be.
//
// ge:summary Quake III Arena's TV face: stock clients watch a broadcast as spectators following
// ge:summary a player, off a kept multi-view state; fire for the next player
// ge:keywords q3 tv face viewers spectator follow stock-client broadcast q3tvface server-end
// ge:keywords q3_tv_face_show q3_tv_face_frame q3_tv_face_receive follow-next viewer-chat
// ge:skill net replay
// ge:test tests/shooters_edge_q3_tv_face_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>

#include "net/address.hpp"
#include "shooters_edge/q3/net/q3_net_server.hpp"
#include "shooters_edge/q3/net/q3_tv.hpp"

namespace shooters_edge::net {

struct Q3TvFaceConfig {
  std::string name = "Shooter's Edge TV";  // what a server list shows
  std::string password;                    // "" lets everyone in
  int max_viewers = 32;
  uint32_t seed = 1;
};

struct Q3TvViewer {
  int follow = -1;  // the player followed (-1: none yet)
  bool fire_held = false;
  int32_t shown_ms = -1;  // the match's time in the last snapshot sent
};

struct Q3TvFace {
  Q3TvFaceConfig config;
  Q3ServerEnd end;
  Q3TvState shown;  // the match as last shown
  bool have = false;
  std::string source_id;  // the match's own server id, as its system info says it
  std::array<Q3TvViewer, ge::classic::kQ3MaxClients> viewers = {};
  uint64_t levels = 0, snapshots = 0, lines = 0, switches = 0;
};

void q3_tv_face_start(Q3TvFace& face, const Q3TvFaceConfig& config, Q3Send send);
// One datagram from a viewer.
void q3_tv_face_receive(Q3TvFace& face, const ge::net::Address& from,
                        std::span<const uint8_t> datagram, int32_t now_ms);
// The match a step on: its strings, its lines (told once, now), and what the next snapshots show.
void q3_tv_face_show(Q3TvFace& face, const Q3TvState& state);
// Once a frame of whoever runs the face: what viewers did, the snapshots due.
void q3_tv_face_frame(Q3TvFace& face, int32_t now_ms);
// Viewers in (connected or further).
int q3_tv_face_viewers(const Q3TvFace& face);

}  // namespace shooters_edge::net
