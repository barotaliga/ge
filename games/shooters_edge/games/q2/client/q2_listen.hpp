// QUAKE II'S EVENTS ON THE LISTEN SERVER: the calls its row of the client's module table hands
// client/listen/listen.cpp (q2_listen.cpp says what each takes).
//
// ge:summary Quake II's events on the listen server, as its client module row's calls
// ge:keywords q2 listen take_named listen-fx client-module effects-mark
// ge:skill shooter
// ge:test tests/shooters_edge_listen_test.cpp
#pragma once

#include <string_view>

#include "shooter/vec.hpp"

namespace shooters_edge::server {
struct NetEvent;
struct RulesCommon;
}  // namespace shooters_edge::server

namespace shooters_edge::client {

struct Listen;
struct Effect;
struct Missile;

// Its own events taken whole (true), or `e` marked with a monster flash's cases (false).
bool q2_listen_named(Listen& l, const server::NetEvent& ev, Effect& e);
// A blast's kind byte by its event's name (empty: our rules' plain blast, a rocket's).
void q2_listen_blast(Listen& l, std::string_view name, const ge::shooter::Vec3f& at);
// A classic hit's specks, smoke and flash by its event's name.
void q2_listen_puff(const server::NetEvent& ev, Effect& hit);
// A mission pack's own point effect by its kind byte, with its sound.
bool q2_listen_point(Listen& l, const server::NetEvent& ev, Effect& e);
// Once a rules frame: an item back throws its glow, a teleporter's pad its rising specks.
void q2_listen_frame_fx(Listen& l, const server::RulesCommon& s);
// A game library's entity's trail mark and spinning lights by its effect bits.
bool q2_effects_mark(int effects, Missile& m);
// True when the window's own game runs Quake II's rules (games/q2/server/q2_server.hpp).
bool listen_is_q2(const Listen& l);

}  // namespace shooters_edge::client
