// Quake's TV node as its network row opens it (`NetModule::tv_open`, net/net_module.hpp): the TV
// program (`setv`) names no game's TV. One of three, by what it was given:
//   --watch=<server>   a spectator on a QuakeWorld server, its view broadcast live
//   (qw_watch_tv.hpp)
//   --demo=<file>      a client recording or a multiview recording played round and round to
//                      QuakeWorld clients (qw_tv_recording.hpp, qw_tv_udp.hpp), and the same
//                      recording as a netgame to single-player clients (q1_tv_netgame.hpp)
//   --server=<server>  a server's stream port relayed, a delay behind (qw_tv.hpp)
// Also the QuakeWorld face of the forward (`sefwd`): its route set by the connect's `prx` key
// (qw_forward.hpp), behind `NetModule::forward` (net/module_forward.hpp).
//
// ge:summary Quake's TV node and forward face as its network row opens them for setv and sefwd
// ge:keywords q1-tv tv-open setv watch demo relay netgame-face forward-face module-forward
// ge:skill shooter net
// ge:test tests/shooters_edge_game_module_test.cpp
#pragma once

#include <string>

#include "shooters_edge/net/net_module.hpp"

namespace shooters_edge::net {

// Its TV node opened into `out` (`NetModule::tv_open`).
bool q1_tv_open(const TvOpen& o, ModuleTv& out, std::string& said, std::string& error,
                std::string& next);

// Its forward's route face (`NetModule::forward`): made, set on the forward, freed, counted.
void* q1_face_new();
void q1_face_attach(ge::forward::Forward& f, void* face);
void q1_face_free(void* face);
std::string q1_face_counts(const void* face);

}  // namespace shooters_edge::net
