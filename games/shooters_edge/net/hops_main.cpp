// THE HOPS, HEADLESS: one source built as three executables, one per hop, each run between a
// player's client and a server as a process of its own, so any client (ours or an existing one)
// goes through it. `SE_HOP` (set by the CMake target) picks the binary:
//
//   sefwd   a forward (engine/hops/forward with the home game's face, `NetModule::forward`: Quake's
//           routes by the connect's `prx`), or a fixed route to one server (fixed.hpp)
//   seproxy the near or far proxy (engine/hops/proxy), or both with a lossy link between them
//   setv    a TV node: the game's own (`NetModule::tv_open`; +set fs_basegame <id>, else the home
//           game's: Quake's in q1_tv.hpp, Quake II's in q2_tv_relay.hpp and q2_tv_demo.hpp), or a
//           playlist of recordings (client/tv/tv_playlist_host.hpp); its delay by default:
//           net/tv_delay.hpp
//
// Each runs until stopped or `--seconds`, a status line every `--status` seconds.
//
//   sefwd --port=30000 --allow=<host[:port],...> | --open
//   sefwd --port=<p> --server=<host:port>   (a fixed route: fixed.hpp)
//   sefwd ... --webtransport=<UDP port>|--websocket=<TCP port>   pages in a browser too
//   sefwd ... --master=<host[:port],...>   listed there, so a hub offers its pages
//   sefwd|setv ... --master=shared (the default), --shared-servers=<folder>, --cfg-trace: the
//        servers folder every program shares (shared_masters.hpp), listed where one announces
//   seproxy --port=<near> --server=<host:port> [--link-loss=0.1] [--copies=3]
//   seproxy near --port=<p> --far=<host:port> --server=<host:port> [--copies=3]
//   seproxy far --port=<p> --allow=<host[:port],...> | --open [--copies=3]
//   setv --port=27900 --server=<host:stream port> [--server-password=<pw>] [--password=<pw>]
//        [--delay=45] [--name=tv] [--stream=<id>] [--web=<tcp port> --match-of=<server>]
//   setv --port=27900 --demo=<client recording> [--password=<pw>] [--name=tv]
//        a client recording played round and round to any QuakeWorld client, the oldest too,
//        over plain protocol 28; a single-player one (.dem) converted for them; a multiview
//        recording gives every player's view on request,
//        the hottest player's followed by default ([--autotrack=0] the lowest slot's)
//        (qw_tv_udp.hpp, qw_tv_recording.hpp); the same recording as a netgame to
//        single-player clients on [--netgame-port=26000] (0: none; q1_tv_netgame.hpp)
//   setv --port=27900 --watch=<server host:port> [--web=<tcp port>] [--master=<host[:port],...>]
//        [--server-password=<pw>] [--delay=45] [--name=<name>]   a spectator on any server
//        broadcast live on our TV wire: game windows (se -tv) and browsers (the hub's Watch)
//        (qw_watch_tv.hpp)
//   setv --port=27900 --playlist=<list> [--web=<tcp port>] [--master=<host[:port],...>]
//        [--name=<name>]   a list of recordings (any format the game plays, one file a line)
//        broadcast one after another on a clock every viewer shares; a viewer may step off it
//        and back (client/tv/tv_playlist_host.hpp); --playlists=<folder> (with it or alone):
//        playlist files (title:, description:, then recordings) a viewer browses and watches;
//        --source=<archive:<item>, github:<owner>/<repo> or hub:<address>> (with them or alone,
//        again for more):
//        the recordings there as playlists to browse, each fetched when first picked and kept in
//        --cache=<folder> [--source-refresh=<s>] (client/tv/tv_demo_source.hpp)
//   setv +set fs_basegame q2 --port=27911 --server=<q2 host:port> [--server-password=<pw>]
//        [--password=<pw>] [--delay=45] [--name=tv]   (q2_tv_relay.hpp)
//   setv +set fs_basegame q2 --port=27911 --demo=<file.dm2>   round and round (q2_tv_demo.hpp)
//   setv +set fs_basegame q3 --port=27961 --server=<host:tv port> | --watch=<host:port> |
//        --demo=<file.ged or file.dm_68> [--delay=<s>] [--password=<pw>] [--name=tv]
//        [--content=<install>: its packs shown to a server that checks files]
//        [--wire=<udp port>: our windows too, q3_tv_wire.hpp]   (q3_tv_relay.hpp)
//
// voice: agent (a command-line tool's main: its errors are for whoever runs it).
//
// ge:summary The hops headless (sefwd, seproxy, setv): our forward, proxies or TV node as a process
// ge:keywords sefwd seproxy setv shooters_edge_hops hops-cli forward proxy tv-node relay
// ge:keywords headless live-server prx link-loss stream-port
// ge:skill net
#include <algorithm>
#include <chrono>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "cli/game/gamecli.hpp"
#include "core/num_text.hpp"
#include "hops/forward/fixed.hpp"
#include "hops/forward/forward.hpp"
#include "hops/forward/websocket.hpp"
#include "hops/proxy/proxy.hpp"
#include "net/address.hpp"
#include "net/conditions.hpp"
#include "net/master.hpp"
#include "net/packet.hpp"
#include "net/transport.hpp"
#include "server/process.hpp"
#include "shooters_edge/client/content/data_folders.hpp"
#include "shooters_edge/client/content/game_home_setup.hpp"
#include "shooters_edge/client/content/install_search.hpp"
#include "shooters_edge/client/content/installs.hpp"
#include "shooters_edge/client/tv/tv_playlist_host.hpp"
#include "shooters_edge/client/window/settings.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/net/shared_masters.hpp"
#include "webtransport/forward.hpp"

namespace sn = shooters_edge::net;
namespace gn = ge::net;
namespace fw = ge::forward;
namespace px = ge::proxy;

namespace {

volatile std::sig_atomic_t g_stop = 0;
void on_signal(int) { g_stop = 1; }

bool flag(const std::string& a, const char* name, std::string& out) {
  const std::string p = std::string("--") + name + "=";
  if (a.rfind(p, 0) != 0) return false;
  out = a.substr(p.size());
  return true;
}

// The first line of `path` (a password kept where its owner alone reads it, not in a command line
// everyone on the machine sees); false when there is none.
bool first_line(const std::string& path, std::string& out) {
  std::ifstream f(path, std::ios::binary);
  if (!f || !std::getline(f, out)) return false;
  if (!out.empty() && out.back() == '\r') out.pop_back();
  return !out.empty();
}

#ifndef SE_HOP
#error "SE_HOP names the binary: 1 sefwd, 2 seproxy, 3 setv (games/shooters_edge/CMakeLists.txt)"
#endif
enum class Hop : uint8_t { forward = 1, proxy = 2, tv = 3 };
constexpr Hop kHop = static_cast<Hop>(SE_HOP);
constexpr const char* kBinary = kHop == Hop::forward ? "sefwd"
                                : kHop == Hop::proxy ? "seproxy"
                                                     : "setv";

void usage() {
  if (kHop == Hop::forward)
    std::printf(
        "sefwd [flags]: our forward, for any QuakeWorld client\n"
        "  --port=30000 --allow=<host[:port],...> | --open   (the route in prx)\n"
        "  --port=<p> --server=<host:port>: every client to that server, for a client that\n"
        "      cannot name a route (Quake II's, any game's)\n"
        "  ... --webtransport=<port>: pages in a browser too, on that UDP port\n"
        "      (https://host:port/play?to=<server>; the certificate's hash is printed)\n"
        "  ... --websocket=<port>: pages whose browser has no WebTransport, on that TCP port\n"
        "      (ws://host:port/play?to=<server>)\n"
        "  ... --master=<host[:port],...>: listed there, so a hub offers its pages (default:\n"
        "      shared, the files of the servers folder that say announce 1)\n");
  else if (kHop == Hop::proxy)
    std::printf(
        "seproxy [near|far] [flags]: our proxies, for any QuakeWorld client\n"
        "  seproxy --port=<near> --server=<host:port> [--link-loss=0..1]: near on --port,\n"
        "      far on the next, a link between them losing --link-loss each way\n"
        "  seproxy near --port=<p> --far=<host:port> --server=<host:port>\n"
        "  seproxy far --port=<p> --allow=<host[:port],...> | --open\n");
  else
    std::printf(
        "setv [+set fs_basegame q1|q2] [flags]: our TV node (fs_basegame q2: Quake II's)\n"
        "  setv --port=27900 --watch=<server host:port> [--web=<tcp port>]\n"
        "      [--master=<host[:port],...>] [--server-password=<pw>] [--delay=45] [--name=<n>]:\n"
        "      a spectator on any server, its view broadcast live to game windows\n"
        "      (se -tv <host:port>) and, with --web, to browsers; listed at --master so the\n"
        "      game's hub shows Watch on that server's card, or on --match-of=<host:port>'s when\n"
        "      players join by another address than the one watched. A server asks for its map: it "
        "is\n"
        "      looked for in --maps=<folder> (again for another), your own install of the game,\n"
        "      the web folders of --map-sources=<address,...>, then asked of the server\n"
        "  setv --port=27900 --playlist=<list> [--web=<tcp port>] [--master=<host[:port],...>]\n"
        "      [--name=<n>]: the recordings the list names (a file a line, then its title;\n"
        "      any format the game plays) broadcast in order, round and round, on a clock\n"
        "      every viewer shares; listed at --master so the game's hub shows the channel.\n"
        "      --playlists=<folder> (with it or alone): every .txt there is a playlist to\n"
        "      browse (a line title: <words>, a line description: <words>, then recordings\n"
        "      as in a list), which a viewer picks and watches from its start.\n"
        "      --source=<address> (with them or alone; again for another): the recordings of an\n"
        "      Internet Archive item (archive:<item>, its page or its download address) or a\n"
        "      GitHub repository (github:<owner>/<repo>[@<ref>][/<folder>], its page) or a hub's\n"
        "      demo archive (hub:<its web address>: every server's demos it was sent) as\n"
        "      playlists to browse, one a folder (a server), a large Dzip or zip there read by its "
        "directory\n"
        "      alone; each recording is fetched when a viewer first picks it and kept in\n"
        "      --cache=<folder> (the system's temporary folder by default);\n"
        "      --source-refresh=<seconds> lists each source again so often (10 to 86400; off\n"
        "      by default): new recordings join their playlists, none is taken away\n"
        "  setv --port=27900 --server=<host:stream port> [--server-password=<pw>]\n"
        "      [--password=<pw>] [--delay=45] [--name=tv]: a server's stream port relayed;\n"
        "      --stream=<id>: one stream of a relay; --web=<tcp port>: on our TV wire too, to\n"
        "      game windows and browsers, --match-of=<server> naming the server whose match it\n"
        "      is (a hub's Watch)\n"
        "  setv --port=27900 --demo=<client recording> [--password=<pw>] [--name=tv]: a\n"
        "      client recording played round and round to any QuakeWorld client, the oldest\n"
        "      too, over plain protocol 28; a single-player one (.dem) converted for\n"
        "      them; a multiview recording (.mvd) gives every\n"
        "      player's view, chosen with the track keys or fire, the hottest player's\n"
        "      followed until then (--autotrack=0: the lowest slot's); the same recording\n"
        "      to single-player clients as a netgame on --netgame-port=26000 (0: none)\n"
        "  setv +set fs_basegame q2 --port=27911 --server=<host:port> [--server-password=<pw>]\n"
        "      [--password=<pw>] [--delay=45] [--name=tv]: a watcher on a server of the\n"
        "      Quake II, its match served to Quake II's own clients\n"
        "      or --demo=<file.dm2> in place of --server: a recording, played round and\n"
        "      round at the game's pace\n"
        "  setv +set fs_basegame q3 --port=27961 --server=<host:tv port> [--delay=0]\n"
        "      [--password=<pw>] [--master=<host[:port],...>] [--name=tv]: one of our Quake\n"
        "      III Arena servers' TV port, its match served to the game's own clients\n"
        "      or --watch=<host:port> [--server-password=<pw>]: any server of the game,\n"
        "      watched as a spectator riding with a player\n"
        "      [--content=<folder>] with it: your install of the game (the folder holding\n"
        "      baseq3), whose files are shown to a server that checks them; most do\n"
        "      or --demo=<file.ged or file.dm_68>: a recording, a server's or a player's\n"
        "      own, played round and round\n"
        "      [--wire=<udp port>]: the same match on our TV wire too, for our own game\n"
        "      windows (se -tv <host:port>), each watching the player it picks\n"
        "      [--web=<tcp port>] with --watch (q2 too): the match to browsers and to our game\n"
        "      windows on --port in place of the game's own clients, listed at --master so the\n"
        "      hub shows Watch on that server's card\n");
  std::printf(
      "Every one: [--bind=<ip>] (default every interface; the proxy's pair: 127.0.0.1)\n"
      "  [--copies=3] [--name=<name>] [--seconds=<n>, 0 until stopped] [--status=10]\n");
  if (kHop != Hop::proxy)
    std::printf(
        "  [--shared-servers=<folder>]: the servers folder every program shares, a file a master\n"
        "      (default: the player's own); --cfg-trace: says what is in it, and stops\n");
  if (kHop == Hop::tv)
    std::printf(
        "--password-file=<file>, --server-password-file=<file>: either password read from a "
        "file's\n"
        "  first line, in place of --password= and --server-password=, which everyone on the\n"
        "  machine can see.\n"
        "--delay=<s> is what this node adds. Without it viewers are 45 s behind a live server,\n"
        "  and as far behind as the source where it is held back already (our server's TV port,\n"
        "  its sv_tvdelay; a relay's --stream).\n");
}

// "host[:port]", the home game's server port when none; false when it is no address.
bool destination(const std::string& text, gn::Address& out) {
  if (text.empty()) return false;
  if (gn::parse_address(text, out)) return out.port != 0;
  const sn::NetModule* home = sn::home_net_module();
  const size_t colon = text.rfind(':');
  std::string host = text;
  int port = home != nullptr ? home->port : 0;
  if (colon != std::string::npos) {
    host = text.substr(0, colon);
    port = std::atoi(text.c_str() + colon + 1);
  }
  if (port < 1 || port > 65535) return false;
  if (gn::parse_address(host + ":" + std::to_string(port), out)) return true;
  return gn::resolve_ipv4(host, static_cast<uint16_t>(port), out, nullptr);
}

bool addresses(const std::string& list, std::vector<gn::Address>& out) {
  size_t at = 0;
  while (at <= list.size()) {
    const size_t end = std::min(list.find(',', at), list.size());
    if (end > at) {
      gn::Address a;
      if (!destination(list.substr(at, end - at), a)) return false;
      out.push_back(a);
    }
    at = end + 1;
  }
  return !out.empty();
}

constexpr int kForwardPort = 30000;  // a forward's port when neither --port nor its game gives one

bool open_upstream(gn::Transport& out) {
  return gn::open_udp_transport(out, gn::ipv4(0, 0, 0, 0, 0), nullptr);
}

struct Options {
  std::string kind, name, bind, server_password, password, demo;
  const sn::NetModule* module = nullptr;  // tv: a game module's own (fs_basegame <id>)
  int port = 0, copies = 3, webtransport = 0, websocket = 0, web = 0;
  int netgame_port = 26000;  // tv --demo: the netgame face for single-player clients (0: none)
  int wire_port = 0;         // tv: the match on our TV wire for our own windows (0: none)
  double link_loss = 0, delay = -1, seconds = 0, status = 10;
  bool autotrack = true;  // a multiview recording's followed view rides the hottest player
  bool open = false;
  std::vector<gn::Address> allow, masters;
  std::string master = "shared";  // --master: where it is listed (shared_masters.hpp)
  std::string shared_servers;     // --shared-servers: the servers folder ("": the player's own)
  bool trace = false;             // --cfg-trace: the servers folder said, and no more
  gn::Address server{}, far{};
  bool has_server = false, has_far = false, has_watch = false;
  gn::Address watch;              // setv --watch: the server a spectator broadcasts
  std::string content;            // setv --content: the install whose packs that spectator proves
  std::vector<std::string> maps;  // setv --maps: where a watched server's map is looked for
  std::string map_sources;        // setv --map-sources: the web folders asked for one they lack
  std::string stream;             // setv --stream: one stream of a relay at --server
  std::string match_of;           // setv --match-of: the server whose match the broadcast is
  std::string playlist;   // setv --playlist: the list of recordings broadcast on a shared clock
  std::string playlists;  // setv --playlists: a folder of playlist files viewers browse
  std::vector<std::string> sources;  // setv --source: demo sources whose recordings they browse
  std::string cache;                 // setv --cache: where those recordings are kept
  double source_refresh_s = 0;       // setv --source-refresh: each source listed again so often
};

int fail(const std::string& what, const std::string& next) {
  std::fprintf(stderr, "%s: %s; next: %s\n", kBinary, what.c_str(), next.c_str());
  return 2;
}

gn::Address at(const std::string& bind, int port) {
  gn::Address a = gn::ipv4(0, 0, 0, 0, static_cast<uint16_t>(port));
  if (!bind.empty()) gn::parse_address(bind + ":" + std::to_string(port), a);
  return a;
}

// The player's data folders (client/content/data_folders.hpp), as `main` opened them.
shooters_edge::client::DataFolders& data_folders() {
  static shooters_edge::client::DataFolders folders;
  return folders;
}

// The folder of the player's own install of `m`'s game ("": none known).
std::string install_folder(const sn::NetModule& m) {
  namespace cl = shooters_edge::client;
  const cl::DataFolders& folders = data_folders();
  cl::BaseGame base = cl::read_base_game(cl::series_settings_files(folders.root, ""), {});
  cl::settle_installs(base, folders, {});
  return base.dir(m.id);
}

// The hops, all of one process's kinds (only one is opened).
// The server's packets as one end of the proxies passes them on, counted by the classic channel's
// sequence (its low 31 bits; out-of-band packets are not counted): gaps at the far end were lost
// before our link, gaps at the near end were lost before or on it.
struct SeqCount {
  uint32_t last = 0;
  uint64_t seen = 0, gaps = 0;
  void take(const px::Passed& p) {
    if (p.to_server || p.datagram.size() < 4) return;
    const uint32_t seq =
        (static_cast<uint32_t>(p.datagram[0]) | static_cast<uint32_t>(p.datagram[1]) << 8 |
         static_cast<uint32_t>(p.datagram[2]) << 16 | static_cast<uint32_t>(p.datagram[3]) << 24) &
        0x7fffffffu;
    if (seq == 0x7fffffffu) return;
    seen++;
    if (last != 0 && seq > last + 1) gaps += seq - last - 1;
    if (seq > last) last = seq;
  }
};

struct Hops {
  SeqCount near_seq, far_seq;
  gn::Transport fwd_port, near_client, near_link, far_link;
  gn::FakeLink near_fake, far_fake;
  fw::Forward fwd;
  ge::webtransport::WebForward web;           // pages' sessions, when --webtransport
  fw::WsForward ws;                           // pages' links, when --websocket
  gn::MasterBeat beat;                        // the forward listed at --master's masters
  const sn::NetModule* fwd_module = nullptr;  // the game whose face routes the forward's clients
  void* fwd_face = nullptr;                   // its face (ModuleForward), when no --server
  fw::FixedFace fixed;
  px::ProxyNear near;
  px::ProxyFar far;
  shooters_edge::client::PlaylistTv playlist;  // --playlist: recordings on a shared clock
  bool has_playlist = false;
  sn::ModuleTv module_tv;  // the game's TV (fs_basegame <id>, else the home game's), when open
  bool forward = false, has_near = false, has_far = false;
  bool has_web = false, has_ws = false, beating = false, fixed_route = false;
};

std::string status_line(const Hops& h) {
  std::string s;
  if (h.forward && h.fixed_route)
    s += "forward: clients " + std::to_string(h.fwd.clients.size()) + ", taken " +
         std::to_string(h.fixed.clients) + ", proven " + std::to_string(h.fixed.proven) +
         ", answers held back " + std::to_string(h.fixed.held_back) + ". ";
  else if (h.forward)
    s += "forward: clients " + std::to_string(h.fwd.clients.size()) + ", " +
         h.fwd_module->forward.counts(h.fwd_face) + ". ";
  if (h.has_web) {
    uint64_t up = 0, down = 0;
    for (const auto& c : h.web.fwd.clients) {
      up += c->packets_up;
      down += c->packets_down;
    }
    s += "pages: " + std::to_string(h.web.sessions.size()) + " on, " +
         std::to_string(h.web.stats.opened) + " came, " + std::to_string(h.web.stats.refused) +
         " refused, packets " + std::to_string(up) + " up and " + std::to_string(down) + " down. ";
  }
  if (h.has_ws)
    s += "pages by WebSocket: " + std::to_string(h.ws.fwd.clients.size()) + " on, " +
         std::to_string(h.ws.stats.opened) + " came, " + std::to_string(h.ws.stats.refused) +
         " refused. ";
  if (h.has_near) {
    uint64_t up = 0, game = 0;
    for (const auto& n : h.near.clients) {
      up += n->link.stats.bytes_out;
      game += n->link.stats.payload_out;
    }
    s += "near: clients " + std::to_string(h.near.clients.size()) + ", link bytes up " +
         std::to_string(up) + " for the game's " + std::to_string(game) + ". ";
  }
  if (h.has_far) {
    uint64_t down = 0, game = 0;
    for (const auto& f : h.far.sessions) {
      down += f->link.stats.bytes_out;
      game += f->link.stats.payload_out;
    }
    s += "far: sessions " + std::to_string(h.far.sessions.size()) + ", link bytes down " +
         std::to_string(down) + " for the game's " + std::to_string(game) + ". ";
  }
  if (h.has_near && h.has_far && h.near_seq.seen > 0) {
    const uint64_t lost = h.near_seq.gaps > h.far_seq.gaps ? h.near_seq.gaps - h.far_seq.gaps : 0;
    s += "server packets lost on the link " + std::to_string(lost) + " of " +
         std::to_string(h.near_seq.seen + h.near_seq.gaps) + " (" +
         ge::core::num::to_fixed(100.0 * double(lost) / double(h.near_seq.seen + h.near_seq.gaps),
                                 1) +
         "%). ";
  }
  if (h.near_fake.lost + h.far_fake.lost > 0)
    s += "link frames lost " + std::to_string(h.near_fake.lost) + " up, " +
         std::to_string(h.far_fake.lost) + " down. ";
  if (h.module_tv.node != nullptr) s += h.module_tv.status(h.module_tv.node);
  if (h.has_playlist) s += shooters_edge::client::playlist_tv_status(h.playlist) + ". ";
  return s;
}

int run(int argc, char** argv) {
  if (argc < 2 || std::string(argv[1]) == "--help" || std::string(argv[1]) == "-h") {
    usage();
    return argc < 2 ? 2 : 0;
  }
  Options o;
  int first = 1;
  if (kHop == Hop::forward) {
    o.kind = "forward";
  } else if (kHop == Hop::proxy) {
    const std::string end = argv[1];
    o.kind = end == "near" ? "proxy-near" : end == "far" ? "proxy-far" : "proxy";
    if (o.kind != "proxy") first = 2;
  } else {
    o.kind = "tv";
  }
  for (int i = first; i < argc; i++) {
    const std::string a = argv[i];
    std::string v;
    if (a == "--help" || a == "-h") {
      usage();
      return 0;
    } else if (flag(a, "port", v)) {
      o.port = std::atoi(v.c_str());
    } else if (flag(a, "websocket", v)) {
      o.websocket = std::atoi(v.c_str());
      if (o.websocket <= 0 || o.websocket > 65535)
        return fail("--websocket=" + v + " is no port", "--websocket=<tcp port>");
    } else if (flag(a, "webtransport", v)) {
      o.webtransport = std::atoi(v.c_str());
      if (o.webtransport <= 0 || o.webtransport > 65535)
        return fail("--webtransport=" + v + " is no port", "--webtransport=<udp port>");
    } else if (flag(a, "bind", v)) {
      o.bind = v;
    } else if (flag(a, "allow", v)) {
      if (!addresses(v, o.allow))
        return fail("--allow=" + v + " holds no address", "host:port,...");
    } else if (kHop == Hop::tv && a == "+set" && i + 2 < argc &&
               std::string(argv[i + 1]) == "fs_basegame") {
      const std::string n = argv[i + 2];
      i += 2;
      o.kind = "tv";
      o.module = sn::net_module(n);
      if (o.module == nullptr) {
        std::string ids;
        for (const sn::NetModule* m : sn::net_modules())
          ids.append(ids.empty() ? "" : ", ").append(m->id);
        return fail("fs_basegame " + n + " is no game in this build",
                    "+set fs_basegame with one of " + ids);
      }
    } else if (flag(a, "master", v)) {
      o.master = v;
    } else if (flag(a, "shared-servers", v)) {
      o.shared_servers = v;
    } else if (a == "--cfg-trace") {
      o.trace = true;
    } else if (a == "--open") {
      o.open = true;
    } else if (flag(a, "server", v)) {
      if (!destination(v, o.server)) return fail("--server=" + v + " is no address", "host:port");
      o.has_server = true;
    } else if (kHop == Hop::tv && flag(a, "watch", v)) {
      if (!destination(v, o.watch))
        return fail("--watch=" + v + " is no address", "--watch=<server host:port>");
      o.has_watch = true;
    } else if (kHop == Hop::tv && flag(a, "content", v)) {
      o.content = v;
    } else if (kHop == Hop::tv && flag(a, "maps", v)) {
      o.maps.push_back(v);
    } else if (kHop == Hop::tv && flag(a, "map-sources", v)) {
      o.map_sources = v;
    } else if (kHop == Hop::tv && flag(a, "stream", v)) {
      o.stream = v;
    } else if (kHop == Hop::tv && flag(a, "match-of", v)) {
      gn::Address m;
      if (!destination(v, m))
        return fail("--match-of=" + v + " is no address", "--match-of=<server host:port>");
      o.match_of = gn::to_string(m);
    } else if (kHop == Hop::tv && flag(a, "playlist", v)) {
      o.playlist = v;
    } else if (kHop == Hop::tv && flag(a, "playlists", v)) {
      o.playlists = v;
    } else if (kHop == Hop::tv && flag(a, "source", v)) {
      for (size_t at = 0; at <= v.size();) {
        const size_t comma = std::min(v.find(',', at), v.size());
        if (comma > at) o.sources.push_back(v.substr(at, comma - at));
        at = comma + 1;
      }
    } else if (kHop == Hop::tv && flag(a, "cache", v)) {
      o.cache = v;
    } else if (kHop == Hop::tv && flag(a, "source-refresh", v)) {
      o.source_refresh_s = std::atof(v.c_str());
      if (o.source_refresh_s < 10 || o.source_refresh_s > 86400)
        return fail("--source-refresh=" + v + " is not 10 to 86400 seconds",
                    "--source-refresh=<seconds, such as 300>");
    } else if (kHop == Hop::tv && flag(a, "web", v)) {
      o.web = std::atoi(v.c_str());
      if (o.web <= 0 || o.web > 65535)
        return fail("--web=" + v + " is no port", "--web=<tcp port>");
    } else if (flag(a, "far", v)) {
      if (!destination(v, o.far)) return fail("--far=" + v + " is no address", "host:port");
      o.has_far = true;
    } else if (flag(a, "copies", v)) {
      o.copies = std::atoi(v.c_str());
    } else if (flag(a, "link-loss", v)) {
      o.link_loss = std::atof(v.c_str());
    } else if (flag(a, "server-password", v)) {
      o.server_password = v;
    } else if (flag(a, "password", v)) {
      o.password = v;
    } else if (kHop == Hop::tv && flag(a, "server-password-file", v)) {
      if (!first_line(v, o.server_password))
        return fail("--server-password-file=" + v + " holds no password",
                    "a file whose first line is the password");
    } else if (kHop == Hop::tv && flag(a, "password-file", v)) {
      if (!first_line(v, o.password))
        return fail("--password-file=" + v + " holds no password",
                    "a file whose first line is the password");
    } else if (flag(a, "delay", v)) {
      o.delay = std::atof(v.c_str());
      if (o.delay < 0) return fail("--delay=" + v + " is no delay", "--delay=<seconds, 0 or more>");
    } else if (flag(a, "demo", v)) {
      o.demo = v;
    } else if (flag(a, "netgame-port", v)) {
      o.netgame_port = std::atoi(v.c_str());
    } else if (flag(a, "wire", v)) {
      o.wire_port = std::atoi(v.c_str());
    } else if (flag(a, "autotrack", v)) {
      o.autotrack = v != "0";
    } else if (flag(a, "name", v)) {
      o.name = v;
    } else if (flag(a, "seconds", v)) {
      o.seconds = std::atof(v.c_str());
    } else if (flag(a, "status", v)) {
      o.status = std::atof(v.c_str());
    } else {
      return fail("unknown argument '" + a + "'", std::string(kBinary) + " --help");
    }
  }
  if (o.module == nullptr) o.module = sn::home_net_module();  // no fs_basegame: the home game's
  auto owned = std::make_unique<Hops>();
  Hops& h = *owned;
  std::string error;
  if (o.shared_servers.empty())
    o.shared_servers = gn::shared_servers_folder(sn::shared_data()).string();
  if (o.trace) {
    for (const std::string& line : sn::servers_trace(o.shared_servers))
      std::printf("%s\n", line.c_str());
    return 0;
  }
  if (kHop != Hop::proxy) {  // the proxies are listed nowhere
    // A TV that plays recordings of its own relays no game's broadcast.
    const bool own = kHop == Hop::tv && o.playlist.empty() && o.playlists.empty() &&
                     o.sources.empty() && o.module != nullptr && o.module->tv_own_masters &&
                     o.web <= 0;  // a TV for pages is listed where a hub looks
    std::vector<std::string> said;
    if (!sn::program_masters(own ? o.module : nullptr, o.master, o.shared_servers, o.masters, said,
                             error))
      return fail("--master: " + error, "--master=<host[:port],...>, or shared");
    for (const std::string& line : said) std::fprintf(stderr, "%s: %s\n", kBinary, line.c_str());
  }
  if (o.kind == "forward") {
    if (o.allow.empty() && !o.open && !o.has_server)
      return fail("a forward reaches only what it allows", "--allow=<host:port,...> or --open");
    h.fwd_module = sn::home_net_module();
    const sn::ModuleForward* face = h.fwd_module != nullptr ? &h.fwd_module->forward : nullptr;
    if (!o.has_server && (face == nullptr || face->attach == nullptr))
      return fail("no game in this build routes a forward's clients by their connect",
                  "--server=<host:port>: every client to that server");
    const int fwd_port = face != nullptr && face->port > 0 ? face->port : kForwardPort;
    const gn::Address bind = at(o.bind, o.port > 0 ? o.port : fwd_port);
    if (!gn::open_udp_transport(h.fwd_port, bind, &error))
      return fail("the forward's socket did not open on " + gn::to_string(bind) + ": " + error,
                  "pick a free --port");
    fw::ForwardConfig fc;
    fc.name = o.name.empty() ? "forward" : o.name;
    fc.allow = o.allow;
    if (o.has_server) fc.allow.push_back(o.server);
    fc.open = o.open;
    fc.seed = static_cast<uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
    fw::forward_init(h.fwd, fc, h.fwd_port, open_upstream);
    h.forward = true;
    if (o.has_server) {
      h.fixed.to = o.server;
      fw::fixed_route_attach(h.fwd, h.fixed);
      h.fixed_route = true;
      std::printf("forward on %s, every client to %s\n", gn::to_string(bind).c_str(),
                  gn::to_string(o.server).c_str());
    } else {
      h.fwd_face = face->face_new();
      face->attach(h.fwd, h.fwd_face);
      std::printf("forward on %s\n", gn::to_string(bind).c_str());
    }
    if (o.webtransport > 0) {
      ge::webtransport::Certificate cert;
      const auto unix_now = static_cast<int64_t>(std::time(nullptr));
      if (!ge::webtransport::make_certificate(cert, unix_now, fc.name, &error))
        return fail("the forward's certificate could not be made: " + error, "run it again");
      const gn::Address web_bind = at(o.bind, o.webtransport);
      if (!ge::webtransport::web_forward_start(h.web, cert, web_bind, fc, open_upstream, &error))
        return fail(
            "the WebTransport socket did not open on " + gn::to_string(web_bind) + ": " + error,
            "pick a free --webtransport port");
      h.has_web = true;
      // The forward's record says where pages connect and how they trust it (a hub reads it).
      h.fwd.config.keys.emplace_back(fw::kWebTransportKey, std::to_string(o.webtransport));
      fw::status_put_cert(h.fwd.config.keys, ge::webtransport::hash_hex(cert));
      std::printf("webtransport on %s, certificate %s\n", gn::to_string(web_bind).c_str(),
                  ge::webtransport::hash_hex(cert).c_str());
    }
    if (o.websocket > 0) {
      const gn::Address ws_bind = at(o.bind, o.websocket);
      if (!fw::ws_forward_start(h.ws, ws_bind, fc, open_upstream, &error))
        return fail("the WebSocket port did not open on " + gn::to_string(ws_bind) + ": " + error,
                    "pick a free --websocket port");
      h.has_ws = true;
      h.fwd.config.keys.emplace_back(fw::kWebSocketKey, std::to_string(o.websocket));
      std::printf("websocket on %s\n", gn::to_string(ws_bind).c_str());
    }
    if (!o.masters.empty()) {
      gn::MasterBeatConfig bc;
      bc.masters = o.masters;
      bc.protocol = gn::protocol_id("shooters_edge", 1);  // listed among the game's nodes
      bc.kind = gn::NodeKind::forward;
      bc.version = fc.version;
      bc.seed = fc.seed;
      gn::master_beat_init(h.beat, bc);
      h.fwd_port.on_public = [](void* ctx, const uint8_t* d, size_t n, const gn::Address& from,
                                int64_t now_us) {
        return gn::master_beat_read(*static_cast<gn::MasterBeat*>(ctx), d, n, from, now_us);
      };
      h.fwd_port.public_ctx = &h.beat;
      h.beating = true;
      std::printf("listed at %zu master(s)\n", o.masters.size());
    }
  } else if (o.kind == "proxy" || o.kind == "proxy-near" || o.kind == "proxy-far") {
    const bool near = o.kind != "proxy-far", far = o.kind != "proxy-near";
    if (near && !o.has_server)
      return fail("the near proxy leads to one server", "--server=<host:port>");
    if (o.kind == "proxy-near" && !o.has_far)
      return fail("the near proxy needs its far one", "--far=<host:port>");
    if (o.kind == "proxy-far" && o.allow.empty() && !o.open)
      return fail("the far proxy reaches only what it allows", "--allow=<host:port,...> or --open");
    if (o.port <= 0) return fail("a proxy needs a port", "--port=<p>");
    px::ProxyConfig pc;
    pc.link.repeat = o.copies;
    pc.link.pack = true;
    pc.link.code = true;
    pc.allow = o.kind == "proxy" ? std::vector<gn::Address>{o.server} : o.allow;
    pc.open = o.open;
    const auto seed =
        static_cast<uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
    const std::string pair_bind = o.bind.empty() && o.kind == "proxy" ? "127.0.0.1" : o.bind;
    gn::Address far_at = o.far;
    if (far) {
      far_at = at(pair_bind, o.kind == "proxy" ? o.port + 1 : o.port);
      if (!gn::open_udp_transport(h.far_link, far_at, &error))
        return fail(
            "the far proxy's socket did not open on " + gn::to_string(far_at) + ": " + error,
            "pick a free --port");
      pc.name = "far";
      pc.seed = seed + 1;
      pc.tap = [&h](const px::Passed& p) { h.far_seq.take(p); };
      px::proxy_far_init(h.far, pc, h.far_link, open_upstream);
      h.has_far = true;
      std::printf("far proxy on %s\n", gn::to_string(far_at).c_str());
    }
    if (near) {
      const gn::Address near_at = at(o.bind, o.port);
      if (!gn::open_udp_transport(h.near_client, near_at, &error) ||
          !gn::open_udp_transport(h.near_link, at(pair_bind, 0), &error))
        return fail(
            "the near proxy's sockets did not open on " + gn::to_string(near_at) + ": " + error,
            "pick a free --port");
      pc.name = "near";
      pc.seed = seed;
      pc.tap = [&h](const px::Passed& p) { h.near_seq.take(p); };
      px::proxy_near_init(h.near, pc, h.near_client, h.near_link, far_at, o.server);
      h.has_near = true;
      std::printf("near proxy on %s, to %s by way of %s\n", gn::to_string(near_at).c_str(),
                  gn::to_string(o.server).c_str(), gn::to_string(far_at).c_str());
    }
    if (o.link_loss > 0) {
      gn::LinkConditions bad;
      bad.loss = o.link_loss;
      if (h.has_near) transport_fake(h.near_link, &h.near_fake, bad, seed + 2);
      if (h.has_far) transport_fake(h.far_link, &h.far_fake, bad, seed + 3);
      std::printf("the link loses %s of its frames each way (a test)\n",
                  ge::core::num::to_fixed(o.link_loss, 2).c_str());
    }
  } else if (o.kind == "tv" &&
             (!o.playlist.empty() || !o.playlists.empty() || !o.sources.empty())) {
    shooters_edge::client::PlaylistTvConfig pc;
    pc.shelf = o.playlists;
    pc.sources = o.sources;
    pc.source_refresh_s = o.source_refresh_s;
    pc.cache = !o.cache.empty() ? o.cache
                                : (std::filesystem::temp_directory_path() / "setv-cache").string();
    h.playlist.sources.http.user_agent = "shooters-edge-tv";
    if (!o.name.empty()) pc.name = o.name;
    pc.web_port = static_cast<uint16_t>(o.web);
    pc.masters = o.masters;
    pc.seed = static_cast<uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
    const gn::Address bind = at(o.bind, o.port > 0 ? o.port : 27900);
    const int64_t unix_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                                std::chrono::system_clock::now().time_since_epoch())
                                .count();
    if (!shooters_edge::client::playlist_tv_open(h.playlist, bind, o.playlist, pc, unix_ms, error))
      return fail("the TV node did not open on " + gn::to_string(bind) + ": " + error,
                  "pick a free --port (and --web), and a --playlist, --playlists or --source that "
                  "names recordings");
    h.has_playlist = true;
    std::printf("tv on %s, a playlist of %zu, %zu to browse%s%s\n", gn::to_string(bind).c_str(),
                h.playlist.host.tv.playlist.entries.size(), h.playlist.host.tv.shelf.size(),
                o.web > 0 ? (", browsers on tcp " + std::to_string(o.web)).c_str() : "",
                o.masters.empty() ? "" : ", listed at the masters");
  } else if (o.kind == "tv" && o.module != nullptr) {
    sn::TvOpen to;
    to.bind = at(o.bind, o.port > 0 ? o.port : o.module->tv_port);
    to.has_server = o.has_server;
    to.server = o.server;
    to.has_watch = o.has_watch;
    to.watch = o.watch;
    to.content = o.content;
    to.map_folders = o.maps;
    if (o.has_watch) to.map_folders.push_back(install_folder(*o.module));
    to.map_sources = o.map_sources;
    to.stream = o.stream;
    to.match_of = o.match_of;
    to.name = o.name;
    to.password = o.password;
    to.server_password = o.server_password;
    to.delay_s = o.delay;
    to.masters = o.masters;
    to.demo = o.demo;
    to.web_port = o.web;
    to.autotrack = o.autotrack;
    if (o.netgame_port > 0) to.netgame_bind = at(o.bind, o.netgame_port);
    if (o.wire_port > 0) to.wire_bind = at(o.bind, o.wire_port);
    if (!o.demo.empty()) {
      std::ifstream in(o.demo, std::ios::binary);
      to.demo_bytes.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
      if (!in.good() && to.demo_bytes.empty())
        return fail("the recording " + o.demo + " did not open", "name a recording that exists");
    }
    std::string said, next;
    if (!o.module->tv_open(to, h.module_tv, said, error, next)) return fail(error, next);
    std::printf("%s\n", said.c_str());
  } else if (o.kind == "tv") {
    return fail("this build has no game with a TV", "build it with a game in SE_GAMES");
  } else {
    return fail("no hop '" + o.kind + "'", std::string(kBinary) + " --help");
  }
  std::fflush(stdout);
  std::signal(SIGINT, on_signal);
  std::signal(SIGTERM, on_signal);
  const auto start = std::chrono::steady_clock::now();
  double next_status = o.status;
  size_t tv_log = 0, web_log = 0, ws_log = 0;
  std::vector<std::string> module_log;  // a game module's TV's new lines this pass
  while (g_stop == 0) {
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
    const int64_t now_us = std::chrono::duration_cast<std::chrono::microseconds>(
                               std::chrono::steady_clock::now() - start)
                               .count();
    const double now = static_cast<double>(now_us) / 1e6;
    if (h.beating) gn::master_beat_update(h.beat, h.fwd_port, now_us);
    if (h.forward) fw::forward_update(h.fwd, now_us);
    if (h.has_web) {
      ge::webtransport::web_forward_update(h.web, now_us);
      for (; web_log < h.web.log.size(); web_log++)
        std::printf("webtransport: %s\n", h.web.log[web_log].c_str());
    }
    if (h.has_ws) {
      fw::ws_forward_update(h.ws, now_us);
      for (; ws_log < h.ws.log.size(); ws_log++)
        std::printf("websocket: %s\n", h.ws.log[ws_log].c_str());
    }
    if (h.has_near) px::proxy_near_update(h.near, now_us);
    if (h.has_far) px::proxy_far_update(h.far, now_us);
    if (h.module_tv.node != nullptr) {
      module_log.clear();
      h.module_tv.update(h.module_tv.node, now_us, module_log);
      for (const std::string& line : module_log) std::printf("tv: %s\n", line.c_str());
    }
    if (h.has_playlist) {
      shooters_edge::client::playlist_tv_update(h.playlist, now_us);
      for (; tv_log < h.playlist.log.size(); tv_log++)
        std::printf("tv: %s\n", h.playlist.log[tv_log].c_str());
    }
    if (o.status > 0 && now >= next_status) {
      next_status += o.status;
      std::printf("%.0f s: %s\n", now, status_line(h).c_str());
      std::fflush(stdout);
    }
    if (o.seconds > 0 && now >= o.seconds) break;
  }
  std::printf("stopped: %s\n", status_line(h).c_str());
  if (h.beating) {
    const int64_t end_us = std::chrono::duration_cast<std::chrono::microseconds>(
                               std::chrono::steady_clock::now() - start)
                               .count();
    gn::master_beat_stop(h.beat, h.fwd_port, end_us);
  }
  if (h.forward) fw::forward_close(h.fwd);
  if (h.fwd_face != nullptr) h.fwd_module->forward.face_free(h.fwd_face);
  if (h.has_web) ge::webtransport::web_forward_close(h.web);
  if (h.has_ws) fw::ws_forward_close(h.ws);
  if (h.has_far) px::proxy_far_close(h.far);
  if (h.has_playlist) {
    const int64_t end_us = std::chrono::duration_cast<std::chrono::microseconds>(
                               std::chrono::steady_clock::now() - start)
                               .count();
    shooters_edge::client::playlist_tv_close(h.playlist, end_us);
  }
  if (h.module_tv.node != nullptr) h.module_tv.close(h.module_tv.node);
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  namespace cl = shooters_edge::client;
  // The player's data folder, whose servers folder every program shares (data_folders.hpp).
  std::vector<std::string> words(argv, argv + argc);
  const cl::FolderWords said = cl::take_folder_words(&words);
  const std::string placed = cl::placed_folder(ge::server::self_dir(argv[0]));
  data_folders() =
      cl::open_folders(placed, ge::gamecli::prefs_dir("gameengine2", "shooters_edge"), said);
  if (const std::string note = cl::use_folders(data_folders(), placed); !note.empty())
    std::fprintf(stderr, "%s: %s\n", kBinary, note.c_str());
  sn::set_shared_data(data_folders().root);
  std::vector<char*> given;
  given.reserve(words.size());
  for (std::string& w : words) given.push_back(w.data());
  return run(static_cast<int>(given.size()), given.data());
}
