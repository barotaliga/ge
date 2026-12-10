// The joined server's macros (remote_macros.hpp).
//
// ge:summary The connection's macros and the rates stepped while joined
// ge:keywords cl_ping cl_lag cl_pps cl_mps net_uprate net_dnrate remote_rates_step serverip
// ge:keywords connectiontype latency ping
// ge:skill net console
// ge:test tests/shooters_edge_remote_macros_test.cpp
#include "shooters_edge/net/remote_macros.hpp"

#include <cmath>
#include <cstdint>
#include <vector>

#include "core/num_text.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/net/remote.hpp"

namespace shooters_edge::net {

std::string lag_text(const ge::hud::NetHistory& h) {
  int lost = 0, came = 0;
  for (int i = 0; i < ge::hud::kNetPackets; i++) {
    const ge::hud::PacketMark m = ge::hud::net_mark(h, i);
    if (m == ge::hud::PacketMark::lost)
      lost++;
    else if (m == ge::hud::PacketMark::arrived || m == ge::hud::PacketMark::stale)
      came++;
  }
  const double share = came > 0 ? 100.0 * lost / came : 0;
  return ge::core::num::to_fixed(share, 2) + "%";
}

void remote_rates_step(Remote& r, double wall_s) {
  if (r.transport == nullptr) return;
  const JoinedEnd* joined = joined_end(r);
  const int moves = joined != nullptr ? joined->tick : 0;
  ge::net::rates_step(r.rates, wall_s, *r.transport, static_cast<uint64_t>(moves < 0 ? 0 : moves));
}

void add_remote_macros(ge::console::Console& con, Remote& r) {
  con.add_macro(
      "cl_server", [&r] { return r.active ? r.server_name : std::string(); },
      ge::console::MacroKind::plain, "The server joined (\"\" when none).");
  // The older clients' names: $serverip (the server joined), $connectiontype (disconnected,
  // spectator or player), $latency and $ping (the round trip, ms).
  con.add_macro(
      "serverip", [&r] { return r.active ? r.server_name : std::string(); },
      ge::console::MacroKind::plain, "The server joined (\"\" when none).");
  // Joined as a spectator, or watching through TV.
  const auto watching = [&r] {
    const client::DemoState& s = r.demo.state;
    return r.watch != nullptr ||
           (s.player >= 0 && static_cast<size_t>(s.player) < s.spectator.size() &&
            s.spectator[static_cast<size_t>(s.player)]);
  };
  con.add_macro(
      "connectiontype",
      [&r, watching] {
        if (!r.active) return std::string("disconnected");
        return std::string(watching() ? "spectator" : "player");
      },
      ge::console::MacroKind::plain, "disconnected, spectator or player.");
  // A script's value (docs/console.md § Functions): 1 while joined to watch, else 0.
  con.add_macro(
      "spectating", [&r, watching] { return std::string(r.active && watching() ? "1" : "0"); },
      ge::console::MacroKind::plain,
      "1 while joined to watch (as a spectator or through TV), else 0.");
  con.add_macro(
      "cl_ping",
      [&r] {
        const ge::hud::NetHistory* h = remote_net(r);
        return std::to_string(h != nullptr ? std::lround(ge::hud::net_ping_ms(*h)) : 0);
      },
      ge::console::MacroKind::plain, "The round trip to the server, in milliseconds.");
  for (const char* name : {"latency", "ping"})
    con.add_macro(
        name,
        [&r] {
          const ge::hud::NetHistory* h = remote_net(r);
          return std::to_string(h != nullptr ? std::lround(ge::hud::net_ping_ms(*h)) : 0);
        },
        ge::console::MacroKind::plain,
        "The round trip to the server, in milliseconds (as cl_ping).");
  con.add_macro(
      "cl_lag",
      [&r] {
        const ge::hud::NetHistory* h = remote_net(r);
        return h != nullptr ? lag_text(*h) : std::string("0.00%");
      },
      ge::console::MacroKind::plain, "The share of packets lost on the way, as 1.25%.");
  // A rate a second, whole; 0 while nothing is joined.
  const auto rate = [&r](double ge::net::Rates::*field) {
    return [&r, field] {
      const bool joined = r.active && !r.watch;
      return std::to_string(joined ? std::lround(r.rates.*field) : 0);
    };
  };
  // $cl_fps: the client's frames a second; ours builds one move a frame, so the moves' rate.
  con.add_macro("cl_fps", rate(&ge::net::Rates::counted), ge::console::MacroKind::plain,
                "The moves sent to the server in the last second.");
  // $cl_numentities: the entities in the newest frame read; $cl_weaponmodel: the held weapon's
  // model as the server names it ("models/weapons/v_rail/tris.md2"; "" when none or not joined).
  con.add_macro(
      "cl_numentities",
      [&r] {
        int n = 0;
        if (r.active && !r.watch)
          for (const client::DemoEntity& e : r.demo.state.entities) n += e.present ? 1 : 0;
        return std::to_string(n);
      },
      ge::console::MacroKind::plain, "The things the server's newest frame showed.");
  con.add_macro(
      "cl_weaponmodel",
      [&r] {
        if (!r.active || r.watch || r.joined == nullptr || !r.joined->quirks.weapon_model ||
            r.demo.last_frame < 0)
          return std::string();
        const int gun = r.demo.views[static_cast<size_t>(r.demo.last_frame & 15)].gun_model;
        const std::vector<std::string>& models = r.demo.state.models;
        return gun > 0 && static_cast<size_t>(gun) < models.size()
                   ? models[static_cast<size_t>(gun)]
                   : std::string();
      },
      ge::console::MacroKind::plain,
      "Quake II: the held weapon's model as the server names it (\"\" when none).");
  con.add_macro("cl_pps", rate(&ge::net::Rates::sent_packets), ge::console::MacroKind::plain,
                "The packets sent to the server in the last second.");
  con.add_macro("cl_mps", rate(&ge::net::Rates::counted), ge::console::MacroKind::plain,
                "The moves sent to the server in the last second.");
  con.add_macro("net_uprate", rate(&ge::net::Rates::sent_bytes), ge::console::MacroKind::plain,
                "The bytes sent to the server in the last second.");
  con.add_macro("net_dnrate", rate(&ge::net::Rates::received_bytes), ge::console::MacroKind::plain,
                "The bytes received from the server in the last second.");
}

}  // namespace shooters_edge::net
