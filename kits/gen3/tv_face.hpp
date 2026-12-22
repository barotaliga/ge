// A TV FACE: a game's own clients watching a broadcast (tv.hpp). A face is a server end of the
// game's protocol (server_end.hpp) with no rules behind it: whoever holds it shows it the match as
// it stands (`tv_face_show`, a kept broadcast state moved on a step), and each viewer is sent that
// match through one player's eyes, as a spectator following that player.
//
// A VIEWER connects as to any server (a password when the face has one), is given the level
// (the match's strings with the face's own id and no file check, since a face holds no packs to
// prove against), and then a snapshot at each step of the match: the followed player's state,
// marked as followed, and the entities that player was shown. The fire button takes the next
// player; `follow <number>` takes one by number. With nobody in the match the viewer waits at
// the map's origin.
//
// THE LINES the server told its clients reach the viewers as the server's commands: those for
// everyone to everyone, those for one player to whoever follows that player. A changed string goes
// out by the end's own means, so the lines that only carry one are left out. A viewer's `say`
// reaches the other viewers, never the match.
//
// A NEW LEVEL is seen by the server's id in the match's system info: every viewer is given the
// new level as a client of the server would be.
//
// THE GAME comes in as `C`:
//   using End, Tv;                     // the server end's game, the broadcast's
//   static constexpr int kAttackButton;                   // a move's fire bit
//   static constexpr <array of const char*> kCarried;     // system info pairs a client acts on
//   static bool left_out(std::string_view line);          // a line no viewer is sent
//   static void mark_followed(Player&);                   // the state of a player followed
//   static void nobody_followed(Player&, int slot);       // a zeroed state, for a viewer waiting
//   static std::string chat_line(const std::string& name, const std::string& said);
//                                      // a viewer's words (each with a space before it) as a
//                                      command
// The templates are defined in tv_face_impl.hpp: a game includes it in one file and instantiates
// them.
//
// ge:summary A TV face for any game on the technology: its own clients watch a broadcast as
// ge:summary spectators following a player, off a kept multi-view state; fire for the next player
// ge:keywords gen3 tv-face tvface viewers spectator follow stock-client broadcast server-end
// ge:keywords tv_face_show tv_face_frame tv_face_receive tv_face_start follow-next viewer-chat
// ge:skill gen3 net replay
// ge:test tests/shooters_edge_q3_tv_face_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>

#include "gen3/server_end.hpp"
#include "gen3/tv.hpp"
#include "net/address.hpp"

namespace ge::gen3 {

struct TvFaceConfig {
  std::string name = "Shooter's Edge TV";  // what a server list shows
  std::string password;                    // "" lets everyone in
  int max_viewers = 32;
  uint32_t seed = 1;
};

struct TvViewer {
  int follow = -1;  // the player followed (-1: none yet)
  bool fire_held = false;
  int32_t shown_ms = -1;  // the match's time in the last snapshot sent
};

template <class C>
struct TvFace {
  TvFaceConfig config;
  ServerEnd<typename C::End> end;
  TvState<typename C::Tv> shown;  // the match as last shown
  bool have = false;
  std::string source_id;  // the match's own server id, as its system info says it
  std::array<TvViewer, size_t(C::End::kMaxClients)> viewers = {};
  uint64_t levels = 0, snapshots = 0, lines = 0, switches = 0;
};

template <class C>
void tv_face_start(TvFace<C>& face, const TvFaceConfig& config, Send send);
// One datagram from a viewer.
template <class C>
void tv_face_receive(TvFace<C>& face, const net::Address& from, std::span<const uint8_t> datagram,
                     int32_t now_ms);
// The match a step on: its strings, its lines (told once, now), and what the next snapshots show.
template <class C>
void tv_face_show(TvFace<C>& face, const TvState<typename C::Tv>& state);
// Once a frame of whoever runs the face: what viewers did, the snapshots due.
template <class C>
void tv_face_frame(TvFace<C>& face, int32_t now_ms);
// Viewers in (connected or further).
template <class C>
int tv_face_viewers(const TvFace<C>& face);

}  // namespace ge::gen3
