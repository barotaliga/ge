// OUR TV NODE FOR A GAME ON kits/gen3 (`setv +set fs_basegame <game>`): the relay
// (gen3_tv_relay.hpp) on its sockets behind the network module's calls (net_module.hpp's
// `tv_open`): one of our servers' broadcast, a server of the game watched as a spectator, or a
// recording round and round, shown to the game's own clients and, asked for, to our own windows.
//
// A game's module row names `&gen3_tv_open<C>`; `C` is the relay's, and
//   static constexpr int kTvPort, kMasterPort, kGamePort;  // where each is when no port is told
//   static constexpr std::string_view kEnding;             // a player's own recording (".dm_68")
//   static constexpr const ge::gen3::PackGame& kPacks;     // its packs, for a game whose servers
//                                                          // check them (left out: none do)
//
// ge:summary Our TV node for a game on gen3: the relay on its sockets behind the module's calls
// ge:keywords gen3 tv-node setv tv_open module-tv gen3_tv_open relay sockets own-windows module-row
// ge:skill gen3 net
// ge:test tests/shooters_edge_q3_tv_relay_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "net/address.hpp"
#include "net/transport.hpp"
#include "shooters_edge/net/gen3_tv_packs.hpp"
#include "shooters_edge/net/gen3_tv_relay.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/net/tv_seat.hpp"

namespace shooters_edge::net {

template <class C>
struct Gen3TvNode {
  ge::net::Transport up, face, wire;  // wire: our own windows' (--wire), when asked for
  TvPages pages;                      // browsers' (--web), when asked for
  Gen3TvRelay<C> relay;
  size_t logged = 0;
};

template <class C>
void gen3_tv_update(void* node, int64_t now_us, std::vector<std::string>& log) {
  Gen3TvNode<C>& n = *static_cast<Gen3TvNode<C>*>(node);
  gen3_tv_relay_update(n.relay, now_us);
  for (; n.logged < n.relay.log.size(); n.logged++) log.push_back(n.relay.log[n.logged]);
}

template <class C>
std::string gen3_tv_status(const void* node) {
  return std::string(C::kTitle) +
         " tv: " + gen3_tv_relay_status(static_cast<const Gen3TvNode<C>*>(node)->relay) + ". ";
}

template <class C>
void gen3_tv_close(void* node) {
  auto* n = static_cast<Gen3TvNode<C>*>(node);
  gen3_tv_relay_close(n->relay, n->relay.now_us);
  n->relay.wire_host.reset();
  if (n->relay.pages != nullptr) tv_pages_close(n->pages, n->relay.now_us);
  ge::net::close_transport(n->up);
  ge::net::close_transport(n->face);
  ge::net::close_transport(n->wire);
  delete n;
}

template <class C>
bool gen3_tv_open(const TvOpen& o, ModuleTv& out, std::string& said, std::string& error,
                  std::string& next) {
  const std::string title = C::kTitle, ending = std::string(C::kEnding);
  if (o.demo.empty() && !o.has_server && !o.has_watch) {
    error = "a " + title + " TV watches one server or plays one recording";
    next =
        "--server=<host:port> (our server's tv_port), --watch=<host:port> (any server of the "
        "game, as a spectator) or --demo=<file.ged or file" +
        ending + ">";
    return false;
  }
  auto n = std::make_unique<Gen3TvNode<C>>();
  ge::net::Address bind = o.bind;
  if (bind.port == 0) bind.port = C::kTvPort;
  Gen3TvRelayConfig rc;
  rc.face.name = o.name.empty() ? std::string(kTvSeatName) : o.name;
  rc.face.password = o.password;
  rc.delay_s = tv_delay(o.delay_s, !o.has_watch);  // a TV port is held back already
  rc.masters = o.masters;
  for (ge::net::Address& m : rc.masters)
    if (m.port == 0) m.port = C::kMasterPort;
  if (!o.demo.empty()) {
    if (!gen3_tv_relay_play(n->relay, n->face, o.demo_bytes, rc, error)) {
      error = o.demo + ": " + error;
      next = "name a recording a " + title + " server of ours made (.ged) or a player's own (" +
             ending + ")";
      return false;
    }
  }
  // For pages the port is our TV's own, where a hub asks what the node shows; the game's clients
  // have the face when no page is asked for.
  const bool to_pages = o.web_port > 0;
  TvPagesConfig pc;
  if (to_pages) {
    pc.name = rc.face.name;
    if (o.has_watch || o.has_server)
      pc.source =
          !o.match_of.empty() ? o.match_of : ge::net::to_string(o.has_watch ? o.watch : o.server);
    pc.delay_s = o.demo.empty() ? rc.delay_s : 0;
    pc.web_port = uint16_t(o.web_port);
    pc.masters = o.masters;
    pc.seed = tv_pages_seed();
    rc.delay_s = 0;  // the pages' node holds the match back, and says for how long
    rc.masters.clear();
    if (!tv_pages_open(n->pages, bind, pc, error)) {
      error = "the TV node did not open on " + ge::net::to_string(bind) + ": " + error;
      next = "pick a free --port (and --web)";
      return false;
    }
  } else if (!ge::net::open_udp_transport(n->face, bind, &error)) {
    error = "the TV's socket did not open on " + ge::net::to_string(bind) + ": " + error;
    next = "pick a free --port";
    return false;
  }
  if (!o.demo.empty()) {
    said =
        title + " tv on " + ge::net::to_string(bind) + ", playing " + o.demo + " round and round";
  } else {
    if (!ge::net::open_udp_transport(n->up, ge::net::ipv4(0, 0, 0, 0, 0), nullptr)) {
      ge::net::close_transport(n->face);
      if (to_pages) tv_pages_close(n->pages, 0);
      error = "the socket to the server did not open";
      next = "check the machine's sockets";
      return false;
    }
    if (o.has_watch) {
      ge::net::Address game = o.watch;
      if (game.port == 0) game.port = C::kGamePort;
      rc.server_password = o.server_password;
      if constexpr (requires { C::kPacks; }) {
        const ge::classic::content::Profile* row = ge::classic::content::find_profile(C::kId);
        if (row != nullptr && !o.content.empty())
          rc.packs_for = [row, folder = o.content](std::string_view system,
                                                   ge::gen3::PackList& packs) {
            gen3_seat_packs(C::kPacks, *row, folder, system, packs);
          };
      }
      gen3_tv_relay_watch(n->relay, n->up, n->face, game, rc, 0);
    } else {
      gen3_tv_relay_open(n->relay, n->up, n->face, o.server, rc, 0);
    }
    said = title + " tv on " + ge::net::to_string(bind) +
           (o.has_watch ? ", a spectator on " + ge::net::to_string(o.watch)
                        : ", watching " + ge::net::to_string(o.server)) +
           ", " + std::to_string(int(to_pages ? pc.delay_s : rc.delay_s)) + " s behind" +
           (o.has_watch ? "" : " the server's own TV");
  }
  if (o.wire_bind.port != 0) {  // our own windows on the engine's TV wire too
    if (!ge::net::open_udp_transport(n->wire, o.wire_bind, &error)) {
      ge::net::close_transport(n->face);
      ge::net::close_transport(n->up);
      if (to_pages) tv_pages_close(n->pages, 0);
      error = "the socket for our own windows did not open on " + ge::net::to_string(o.wire_bind) +
              ": " + error;
      next = "pick a free --wire port";
      return false;
    }
    gen3_tv_relay_serve_wire(n->relay, n->wire, 32);
    said += "; our own windows on " + ge::net::to_string(o.wire_bind) + " (se -tv)";
  }
  if (to_pages) {
    gen3_tv_relay_serve_pages(n->relay, n->pages);
    said += "; browsers on tcp " + std::to_string(o.web_port) +
            (pc.masters.empty() ? "" : ", listed at the masters");
  }
  out.node = n.release();
  out.update = &gen3_tv_update<C>;
  out.status = &gen3_tv_status<C>;
  out.close = &gen3_tv_close<C>;
  return true;
}

}  // namespace shooters_edge::net
