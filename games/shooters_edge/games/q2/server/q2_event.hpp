// A NET EVENT FROM QUAKE II'S RULES: stamped with the level's time and queued on the frame's
// output for the clients (a sound, an effect, a print), and the centre print to one player. Every
// rules file that sends one (the map, the targets, the fight, the monsters, the packs' things and
// weapons) sends it through here.
//
// ge:summary Quake II's rules' net events: one stamped and queued, a centre print to one player
// ge:keywords q2 net-event event centerprint centre-print queue level-time
// ge:skill shooter net
#pragma once

#include <string>
#include <utility>

#include "shooter/server.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"

namespace shooters_edge::server {

// `ev` stamped with the level's time and queued on the frame's output.
inline void event(Q2Server& s, NetEvent ev) {
  ev.time = s.level_time;
  s.out.events.push_back(std::move(ev));
  s.out.events_total++;
}

// `text` printed in the middle of player `slot`'s screen (none for a slot out of range).
inline void centre_to(Q2Server& s, int slot, const std::string& text) {
  if (slot < 0 || slot >= ge::shooter::kMaxClients) return;
  NetEvent ev;
  ev.kind = EventKind::centerprint;
  ev.to = 1u << slot;
  ev.reliable = true;
  ev.text = text;
  event(s, std::move(ev));
}

}  // namespace shooters_edge::server
