// A game's face on the forward (`sefwd`, engine/hops/forward): how its clients and forwarders set a
// route up through ours (the destination named in the connect), its port, and its counts in the
// forward's status line. A forward given `--server` sends every client there and needs no face;
// one without needs the home game's (`NetModule::forward`, net/net_module.hpp).
//
// ge:summary A game row's face on the forward: its route set by its own connect, its port, counts
// ge:keywords module-forward forward-face sefwd route net-module module-table
// ge:skill shooter net
// ge:test tests/shooters_edge_game_module_test.cpp
#pragma once

#include <cstdint>
#include <string>

namespace ge::forward {
struct Forward;
}  // namespace ge::forward

namespace shooters_edge::net {

struct ModuleForward {
  uint16_t port = 0;  // its forwarders' port when none is given (0: none of its own)
  // A face made, set on `f` (which keeps a pointer to it: neither may move after), freed.
  void* (*face_new)() = nullptr;
  void (*attach)(ge::forward::Forward& f, void* face) = nullptr;
  void (*face_free)(void* face) = nullptr;
  // Its counts for the status line ("accepted 3, refused 1").
  std::string (*counts)(const void* face) = nullptr;
};

}  // namespace shooters_edge::net
