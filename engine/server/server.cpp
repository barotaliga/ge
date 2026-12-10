// The server core, defined: the settings' cvars, opening a server (the game, then the node, the
// session host and the hosting round it), the frame, the status and banner lines.
//
// ge:summary The server core's definitions: cvars, open, the frame, close, status, banner
// ge:keywords server server_open server_frame server_close add_server_cvars status banner
// ge:skill net
// ge:test tests/server_core_test.cpp
#include "server/server.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <utility>
#include <vector>

#include "account/join_service.hpp"
#include "core/num.hpp"
#include "core/num_text.hpp"
#include "loop/game_speed.hpp"
#include "net/packet.hpp"
#include "net/rendezvous.hpp"
#include "net/udp_socket.hpp"
#include "prof/zones.hpp"
#include "server/feature.hpp"
#include "server/guards.hpp"

namespace ge::server {

namespace {

namespace cn = ge::console;
namespace gn = ge::net;

// The session's channel: the node's one reliable channel, the session's alone.
gn::NodeConfig node_config(const ServerGame& game, const ServerConfig& c) {
  gn::NodeConfig nc;
  nc.protocol = game.protocol;
  nc.max_peers = c.maxclients;
  nc.accept = true;
  nc.channels.count = 1;
  nc.channels.delivery[0] = gn::Delivery::reliable;
  nc.keep_foreign = true;  // the LAN's pings arrive on the node's socket
  nc.seed = uint64_t{c.seed} * 1000003u + 17u;
  return nc;
}

int game_seated(const void* ctx) {
  const auto* s = static_cast<const Server*>(ctx);
  return s->game->seated ? s->game->seated(s->state) : 0;
}

// The node's foreign datagrams this frame: status asks answered, the masters' acks taken.
void answer_public(Server& s) {
  bool asked = false;
  gn::Status status;
  uint8_t out[gn::kMaxDatagram];
  for (const gn::Foreign& f : s.node.foreign) {
    const uint8_t* data = s.node.foreign_bytes.data() + f.offset;
    if (gn::master_beat_read(s.beat, data, f.size, f.from, s.now_us)) continue;
    if (!gn::is_status_ask(data, f.size)) continue;
    if (!asked) {
      status = server_public_status(s);
      asked = true;
    }
    const size_t n = gn::status_answer(data, f.size, f.from, s.game->protocol, s.node.secret,
                                       s.now_us, status, out, sizeof out);
    if (n) {
      gn::transport_send(*s.port, f.from, out, n, s.now_us);
      s.status_answers++;
    }
  }
}

// A datagram on an own-protocol game's socket offered first to the core (Transport::on_public):
// a master's ack taken, a hub's status ask answered; anything else left to the game.
bool own_public(void* ctx, const uint8_t* data, size_t size, const gn::Address& from,
                int64_t now_us) {
  Server& s = *static_cast<Server*>(ctx);
  if (gn::master_beat_read(s.beat, data, size, from, now_us)) return true;
  if (!gn::is_status_ask(data, size)) return false;
  uint8_t out[gn::kMaxDatagram];
  const size_t n = gn::status_answer(data, size, from, s.game->protocol, s.public_secret, now_us,
                                     server_public_status(s), out, sizeof out);
  if (n) {
    gn::transport_send(*s.port, from, out, n, now_us);
    s.status_answers++;
  }
  return true;
}

// sv_rendezvous read: "" none, else host[:port] (the rendezvous's port when left out); false with
// `error` when it names no address.
bool rendezvous_of(const std::string& text, gn::Address& out, std::string& error) {
  out = gn::Address{};
  if (text.empty() || gn::parse_address(text, out)) return true;
  const size_t colon = text.rfind(':');
  const std::string host = colon == std::string::npos ? text : text.substr(0, colon);
  const int port =
      colon == std::string::npos ? gn::kRendezvousPort : std::atoi(text.c_str() + colon + 1);
  std::string why;
  if (port <= 0 || port > 65535 ||
      !gn::resolve_ipv4(host, static_cast<uint16_t>(port), out, &why)) {
    error = "sv_rendezvous '" + text + "' is not an address (" + (why.empty() ? "bad port" : why) +
            "): write host:port, or leave it empty for none";
    return false;
  }
  return true;
}

// A game of its own protocol listed at `s.list_at` on its native node once it has one. A sealed
// node (`ServerConfig::join_key`) is listed with its host id and its master's tag, so a browser's
// account buys the token first.
void try_listing(Server& s) {
  gn::Node* node = s.game->native_node(s.state);
  if (node == nullptr) return;
  const ServerConfig& config = s.config;
  gn::HostingConfig hc;
  hc.protocol = s.game->listing != 0 ? s.game->listing : node->config.protocol;
  hc.name = config.hostname;
  hc.visibility = s.list_visibility;
  hc.locked = !config.password.empty();
  if (config.join_key != nullptr && config.join_key->ready) {
    hc.sealed = true;
    hc.host_id = config.join_key->host_id;
    hc.tag = std::strtoull(config.join_key->tag.c_str(), nullptr, 16);
  }
  hc.rendezvous = s.list_at;
  hc.open_port = false;  // sv_open_port's forward is the router keeper's (router.hpp)
  hc.seed = uint64_t{config.seed} * 104729u + 11u;
  hc.max_players = config.maxclients;
  hc.seated = game_seated;
  hc.seated_ctx = &s;
  gn::hosting_start(s.hosting, hc, *node, nullptr, nullptr, s.now_us);
  s.listing = true;
}

// The beat to sv_master's masters; false with `error` when one is not an address.
bool start_beat(Server& s, const ServerGame& game, const ServerConfig& config, std::string& error) {
  gn::MasterBeatConfig bc;
  if (!gn::master_list(config.masters, bc.masters, error)) {
    error = "sv_master: " + error;
    return false;
  }
  bc.protocol = game.protocol;
  bc.kind = gn::NodeKind::game;
  bc.version = game.version;
  bc.seed = uint64_t{config.seed} * 6151u + 5u;
  gn::master_beat_init(s.beat, bc);
  return true;
}

}  // namespace

Server::~Server() { server_close(*this); }

namespace {

// The game's meta-cvars (GameMeta rows), each a text cvar of its own kept in `c.metas`, then its
// levels declared over the settings above.
void add_game_metas(cn::Cvars& cvars, ServerConfig& c, const ServerGame& game) {
  std::vector<std::string> names;
  for (int i = 0; i < game.meta_count; i++)
    if (std::find(names.begin(), names.end(), game.metas[i].name) == names.end())
      names.emplace_back(game.metas[i].name);
  for (const std::string& name : names) {
    std::vector<cn::MetaLevel> levels;
    const GameMeta* first = nullptr;
    for (int i = 0; i < game.meta_count; i++) {
      const GameMeta& m = game.metas[i];
      if (name != m.name) continue;
      if (first == nullptr) first = &m;
      cn::MetaLevel level;
      level.value = m.value;
      const std::string sets = m.sets;
      for (size_t at = 0; at < sets.size();) {
        size_t end = sets.find(';', at);
        if (end == std::string::npos) end = sets.size();
        std::string pair = sets.substr(at, end - at);
        at = end + 1;
        const size_t a = pair.find_first_not_of(' ');
        if (a == std::string::npos) continue;
        pair = pair.substr(a);
        const size_t sp = pair.find(' ');
        cn::MetaSet set;
        set.name = pair.substr(0, sp);
        set.value = sp == std::string::npos ? std::string() : pair.substr(sp + 1);
        while (!set.value.empty() && set.value.back() == ' ') set.value.pop_back();
        level.sets.push_back(std::move(set));
      }
      levels.push_back(std::move(level));
    }
    if (first == nullptr) continue;      // never: the names are the rows' own
    std::string& field = c.metas[name];  // a map's node: its address outlives the inserts
    if (field.empty()) field = "0";
    cvars.bind({.name = name,
                .fallback = "0",
                .flags = static_cast<uint32_t>(cn::kServer),
                .help = first->help != nullptr ? first->help : "",
                .kind = cn::CvarKind::text,
                .values = first->values != nullptr ? first->values : ""},
               &field);
    std::string error;
    if (!cvars.add_meta(name, std::move(levels), error))
      std::fprintf(stderr,
                   "error: the game's meta-cvar %s is refused: %s. Fix its rows in the "
                   "game's ServerGame::metas.\n",
                   name.c_str(), error.c_str());
  }
}

}  // namespace

void add_server_cvars(cn::Cvars& cvars, ServerConfig& c, const ServerGame& game) {
  using cn::CvarKind;
  const uint32_t info = cn::kServer | cn::kServerInfo;
  const uint32_t latched_info = info | cn::kLatch;
  const uint32_t latched = cn::kServer | cn::kLatch;
  const int most = game.max_clients < kMaxClients ? game.max_clients : kMaxClients;
  if (c.map.empty()) c.map = game.default_map;
  if (game.default_hostname != nullptr && c.hostname == ServerConfig{}.hostname)
    c.hostname = game.default_hostname;
  if (c.port == 0) c.port = game.default_port;
  // The fallbacks copied first: binding writes each into the field it is read from.
  const std::string port = std::to_string(c.port), clients = std::to_string(c.maxclients);
  const std::string ip6 = c.ip6, ipv6 = std::to_string(c.ipv6);
  const std::string bots = std::to_string(c.bots), seed = std::to_string(c.seed);
  const std::string lobby = std::to_string(c.lobby);
  const std::string name = c.hostname, about = c.description, ip = c.ip, map = c.map;
  const std::string password = c.password, visibility = c.visibility;
  const std::string motd = c.motd, admin = c.admin, rotation = c.maprotation, mapcmd = c.mapcmd;
  const std::string spectators = std::to_string(c.max_spectators);
  const std::string spec_password = c.spectator_password, rendezvous = c.rendezvous, mod = c.mod;
  const std::string masters = c.masters;
  const std::string open_port = std::to_string(c.open_port), gateway = c.gateway;
  const std::string rcon = c.rcon_password;
  // Each setting's words (console/words.hpp): one sentence, then what each value does.
  auto bind = [&](std::string_view id, std::string_view fallback, uint32_t flags,
                  std::string_view help, CvarKind kind, double min, double max,
                  std::string_view values, auto* target) {
    for (int i = 0; i < game.name_count; i++)  // the game's own meaning of this name sets it aside
      if (game.names[i].own && id == game.names[i].name) return;
    cvars.bind({.name = id,
                .fallback = fallback,
                .flags = flags,
                .help = help,
                .kind = kind,
                .min = min,
                .max = max,
                .values = values},
               target);
  };
  constexpr double kAny = std::numeric_limits<double>::infinity();
  const std::string slots_values = "1.." + std::to_string(most) + ": that many players";
  const std::string bots_values =
      "0: no bots (the default); 1.." + std::to_string(most) + ": that many slots";
  bind("sv_hostname", name, info, "The server's name in the server browser and the lobby.",
       CvarKind::text, -kAny, kAny, "TEXT: the name shown", &c.hostname);
  bind("sv_description", about, info, "A line or two shown under the name in the browser.",
       CvarKind::text, -kAny, kAny, "\"\": none; TEXT: the line shown", &c.description);
  bind("net_ip", ip, latched, "The local address the server listens on.", CvarKind::text, -kAny,
       kAny, "\"\": every interface (the default); TEXT: that address only", &c.ip);
  bind("net_port", port, latched, "The UDP port the game listens on.", CvarKind::integer, 1, 65535,
       "1..65535: that port", &c.port);
  // A hosting window's name for its port (listen_console.cpp), so one cfg line serves both.
  cvars.add_synonym("sv_port", "net_port");
  bind("net_ip6", ip6, latched, "The local IPv6 address the server listens on as well.",
       CvarKind::text, -kAny, kAny, "\"\": every interface (the default); TEXT: that address only",
       &c.ip6);
  bind("net_ipv6", ipv6, latched, "Whether the server listens on IPv6 as well as IPv4.",
       CvarKind::integer, 0, 2,
       "0: IPv4 only; 1: IPv4 only (the default); 2: an IPv6 socket too, on net_ip6 and net_port",
       &c.ipv6);
  bind("sv_maxclients", clients, latched_info, "The most players the server seats at once.",
       CvarKind::integer, 1, static_cast<double>(most), slots_values, &c.maxclients);
  bind("sv_map", map, info, "The map the server starts on.", CvarKind::text, -kAny, kAny,
       "TEXT: the map's name", &c.map);
  bind("sv_bots", bots, latched, "How many player slots the game's bots fill at the start.",
       CvarKind::integer, 0, static_cast<double>(most), bots_values, &c.bots);
  bind("sv_lobby", lobby, latched_info,
       "Whether every map warms up in a lobby until everyone is ready.", CvarKind::integer, 0, 1,
       "0: the match starts at once (the default); 1: a warm-up until all say ready", &c.lobby);
  bind("sv_seed", seed, latched, "The seed every random choice of the run starts from.",
       CvarKind::integer, 0, 4294967295.0, "0..4294967295: that seed", &c.seed);
  bind("sv_password", password, cn::kServer, "The password a player must give to join.",
       CvarKind::text, -kAny, kAny, "\"\": none (the default); TEXT: that password", &c.password);
  bind("sv_visibility", visibility, cn::kServer, "Who can find the server.", CvarKind::text, -kAny,
       kAny,
       "lan: only the local network (the default); invite: those given its id; listed: everyone, "
       "in the public list",
       &c.visibility);
  bind("sv_motd", motd, cn::kServer, "The message a player sees on joining.", CvarKind::text, -kAny,
       kAny, "\"\": none; TEXT: the message", &c.motd);
  bind("sv_admin", admin, info, "How to reach the server's owner, shown in the server info.",
       CvarKind::text, -kAny, kAny, "\"\": not said; TEXT: a name, an address or a link", &c.admin);
  const std::string country = c.country, city = c.city, coords = c.coords, addr = c.public_addr;
  bind("sv_country", country, info, "The country the server is in, for browsers to show.",
       CvarKind::text, -kAny, kAny, "\"\": not said; TEXT: a two-letter country code (se)",
       &c.country);
  bind("sv_city", city, info, "The city the server is in, for browsers to show.", CvarKind::text,
       -kAny, kAny, "\"\": not said; TEXT: the city", &c.city);
  bind("sv_coords", coords, info, "Where the server is on the globe, for maps of servers.",
       CvarKind::text, -kAny, kAny, "\"\": not said; TEXT: \"latitude,longitude\" in degrees",
       &c.coords);
  bind("sv_publicaddr", addr, info, "The address a browser should show for this server.",
       CvarKind::text, -kAny, kAny,
       "\"\": the address it is reached at; TEXT: \"host:port\" to show instead", &c.public_addr);
  bind("sv_maprotation", rotation, info, "The maps played after the first, in turn.",
       CvarKind::text, -kAny, kAny,
       "\"\": the first map again; TEXT: map names with spaces between", &c.maprotation);
  bind("sv_mapcmd", mapcmd, cn::kServer, "A console line the server runs after each map loads.",
       CvarKind::text, -kAny, kAny,
       "\"\": none (the default); TEXT: the line, as typed at the server's console", &c.mapcmd);
  bind("con_prefix", "", cn::kServer, "The text put before each line the server's terminal prints.",
       CvarKind::text, -kAny, kAny,
       "\"\": none (the default); TEXT: that text, <?> first the syslog level, @ the level's "
       "letter, %H:%M and the rest the local time",
       &c.console_prefix);
  bind("con_history", "128", cn::kServer,
       "How many lines typed at the server's terminal are kept, and saved for the next start.",
       CvarKind::integer, 0, 4096,
       "0: none saved; 1..4096: that many, the oldest dropped first (128 the default)",
       &c.con_history);
  bind("con_completion_mode", "1", cn::kServer,
       "How Tab at the server's terminal lists the commands and settings a word could be.",
       CvarKind::integer, 0, 2,
       "0: one a line; 1: in columns (the default); 2: in columns, commands, settings and "
       "aliases apart",
       &c.con_tab_mode);
  bind("con_completion_threshold", "50", cn::kServer,
       "How many matches Tab at the server's terminal lists before it asks first.",
       CvarKind::integer, 0, kAny, "50: fifty (the default); a number: that many",
       &c.con_tab_threshold);
  bind("con_logfile", "0", cn::kServer,
       "Whether every line the server's terminal prints is kept in logs/<name>.log too.",
       CvarKind::integer, 0, kAny,
       "0: no log (the default); 1: a new file each time it opens; 2: added to the file's end",
       &c.con_logfile);
  bind("con_logfile_flush", "0", cn::kServer, "How soon each line reaches the log file.",
       CvarKind::integer, 0, kAny,
       "0: now and then (the default); 1: at the end of each line; 2: nothing held at all",
       &c.con_logfile_flush);
  bind("con_logfile_name", "console", cn::kServer,
       "The console log's name, in the logs folder of the game's folder.", CvarKind::text, -kAny,
       kAny, "TEXT: the name, .log added (console the default)", &c.con_logfile_name);
  bind("con_logfile_prefix", "[%Y-%m-%d %H:%M] ", cn::kServer,
       "The text put before each line of the console log.", CvarKind::text, -kAny, kAny,
       "TEXT: as con_prefix: <?> the syslog level, @ its letter, %H:%M and the rest the "
       "local time ([%Y-%m-%d %H:%M] the default); \"\": none",
       &c.con_logfile_prefix);
  bind("fs_autoexec", "1", cn::kServer,
       "Whether switching the mods runs the server's configs again from the new folders.",
       CvarKind::boolean, 0, 1,
       "0: only the folders change; 1: every layer's server.cfg read again (the default)",
       &c.fs_autoexec);
  bind("sv_fatalerror", "0", cn::kServer,
       "Whether an error the game could recover from ends the server instead.", CvarKind::boolean,
       0, 1,
       "0: the players are dropped and the server waits for the next map (the default); 1: the "
       "server ends with a failure, for whatever supervises it to start it again",
       &c.fatal_errors);
  bind("sv_bots_rest", "1", cn::kServer,
       "Whether the match rests while only bots are on, until a person joins.", CvarKind::boolean,
       0, 1,
       "0: the bots play on alone; 1: the match waits for a person, costing nothing (the "
       "default)",
       &c.bots_rest);
  bind("net_log", "0", cn::kServer,
       "Whether every packet the server sends and takes in is written to logs/<name>.log.",
       CvarKind::integer, 0, kAny,
       "0: no log (the default); 1: a new file each time it opens; 2: added to the file's end",
       &c.net_log);
  bind("net_log_flush", "0", cn::kServer, "How soon each packet reaches the packet log.",
       CvarKind::integer, 0, kAny,
       "0: now and then (the default); 1: at the end of each packet; 2: nothing held at all",
       &c.net_log_flush);
  bind("net_log_name", "network", cn::kServer,
       "The packet log's name, in the logs folder of the game's folder.", CvarKind::text, -kAny,
       kAny, "TEXT: the name, .log added (network the default)", &c.net_log_name);
  bind("sv_maxspectators", spectators, latched_info,
       "How many spectator slots the server has beside the players'.", CvarKind::integer, 0,
       static_cast<double>(kMaxClients),
       "0: spectators take free player slots (the default); 1..32: that many of their own",
       &c.max_spectators);
  bind("sv_spectatorpassword", spec_password, cn::kServer,
       "The password a spectator must give to watch.", CvarKind::text, -kAny, kAny,
       "\"\": none (the default); TEXT: that password", &c.spectator_password);
  const std::string autorecord = std::to_string(c.autorecord);
  bind("sv_autorecord", autorecord, cn::kServer,
       "Whether the server records every match, from its start to its end, and keeps a clan "
       "fight's matches together.",
       CvarKind::integer, 0, 2,
       "0: none (the default); 1: each match to demos/ in the game's folder, named by "
       "demo_name_multiview, a match with the last one's line-up joining it in one series (.geds); "
       "2: every match a file of its own",
       &c.autorecord);
  const std::string demo_inputs = std::to_string(c.demo_inputs);
  bind("sv_demo_inputs", demo_inputs, cn::kServer,
       "Whether the server's recordings and its TV broadcast keep what every player pressed: the "
       "buttons held, the view's angles and the moves, command by command.",
       CvarKind::integer, 0, 1,
       "0: none, a recording holds where players were and no more; 1: every player's input (the "
       "default), read by a keys overlay, a referee and anyone who studies how a player moves",
       &c.demo_inputs);
  const std::string demo_max = std::to_string(c.demo_max_kib);
  const std::string demo_dir_max = std::to_string(c.demo_max_dir_kib);
  const std::string demo_clear = std::to_string(c.demo_clear_old);
  bind("sv_demo_dir", c.demo_dir, cn::kServer,
       "The folder in the game's folder the server's recordings are written to.", CvarKind::text,
       -kAny, kAny, "demos: the default; NAME: that folder (no .. and no drive or root)",
       &c.demo_dir);
  bind("sv_demo_prefix", c.demo_prefix, cn::kServer,
       "Text put in front of the name of every recording the server makes.", CvarKind::text, -kAny,
       kAny, "\"\": none (the default); TEXT: that text", &c.demo_prefix);
  bind("sv_demo_suffix", c.demo_suffix, cn::kServer,
       "Text put after the name of every recording the server makes, before its extension.",
       CvarKind::text, -kAny, kAny, "\"\": none (the default); TEXT: that text", &c.demo_suffix);
  const std::string pov_name = c.demo_name_pov, multiview_name = c.demo_name_multiview;
  if (game.game_speed) loop::add_game_speed_cvars(cvars, c.speed, cn::kServer);
  if (game.demo_pov != nullptr)
    bind("sv_demo_pov", "0", cn::kServer,
         "Whether the server keeps every player's own recording, as his program would keep it.",
         CvarKind::boolean, 0, 1,
         "0: off (the default); 1: one file a player in the recordings folder's pov folder, "
         "written as the match goes",
         &c.demo_pov);
  bind("demo_name_pov", pov_name, cn::kServer, replay::kDemoNamePovHelp, CvarKind::text, -kAny,
       kAny, replay::kDemoNameValues, &c.demo_name_pov);
  bind("demo_name_multiview", multiview_name, cn::kServer, replay::kDemoNameMultiviewHelp,
       CvarKind::text, -kAny, kAny, replay::kDemoNameValues, &c.demo_name_multiview);
  bind("sv_demo_maxsize", demo_max, cn::kServer,
       "The size at which the server ends a recording it is making, in kilobytes.",
       CvarKind::integer, 0, kAny, "0: no limit (the default); N: ended past N kilobytes",
       &c.demo_max_kib);
  bind("sv_demo_maxdirsize", demo_dir_max, cn::kServer,
       "The most the recordings folder may hold when a recording starts, in kilobytes.",
       CvarKind::integer, 0, kAny,
       "0: no limit (the default); N: over N kilobytes, the oldest are removed by "
       "sv_demo_clearold, else the recording is refused",
       &c.demo_max_dir_kib);
  bind("sv_demo_clearold", demo_clear, cn::kServer,
       "How many of the oldest recordings are removed when the folder is over sv_demo_maxdirsize.",
       CvarKind::integer, 0, kAny,
       "0: none, the new recording is refused instead (the default); N: up to N of the oldest",
       &c.demo_clear_old);
  bind("sv_demo_master", c.demo_master, cn::kServer,
       "The demo master each finished recording is sent to: a hub that keeps a community's demos "
       "in one place, signed with this server's own key, which its operator lists (the key is "
       "printed when this is set).",
       CvarKind::text, -kAny, kAny,
       "\"\": none, recordings stay here (the default); TEXT: the hub's web address, such as "
       "hub.example.org or 203.0.113.7 with its port",
       &c.demo_master);
  const std::string tv_port = std::to_string(c.tv_port);
  const std::string tv_delay = core::num::to_string(c.tv_delay_s);
  const std::string tv_viewers = std::to_string(c.tv_max_viewers);
  bind("sv_tvport", tv_port, latched,
       "The UDP port the server's own TV serves spectators on, a match's every view behind a "
       "delay.",
       CvarKind::integer, 0, 65535, "0: no TV (the default); 1..65535: that port", &c.tv_port);
  bind("sv_tvdelay", tv_delay, latched,
       "How far behind the match the server's TV shows it, in seconds, so spectators cannot tell "
       "the players where their opponents are.",
       CvarKind::number, 0, 600, "0: as it happens; 1..600: that many seconds (15 the default)",
       &c.tv_delay_s);
  bind("sv_tvmaxviewers", tv_viewers, latched,
       "How many spectators may watch on the server's TV at once.", CvarKind::integer, 0,
       static_cast<double>(kMaxClients),
       "0: as many as the TV takes, 32; 1..32: that many (32 the default)", &c.tv_max_viewers);
  bind("rcon_password", rcon, cn::kServer,
       "The password that lets a remote console run server console lines from afar.",
       CvarKind::text, -kAny, kAny,
       "\"\": no remote console (the default); TEXT: that password, given as rcon <password> "
       "<line>",
       &c.rcon_password);
  bind("sv_rendezvous", rendezvous, latched,
       "The rendezvous server that lists this server and helps players reach it.", CvarKind::text,
       -kAny, kAny, "\"\": none (the default); TEXT: its host:port", &c.rendezvous);
  bind("sv_master", masters, latched, "The master servers this server reports itself to.",
       CvarKind::text, -kAny, kAny,
       "\"\": none, listed by no master (the default); TEXT: host:port addresses with spaces "
       "between (port 27900 when left out)",
       &c.masters);
  bind("sv_open_port", open_port, latched,
       "Whether the server asks the home router to forward its game port from the internet, so "
       "players anywhere can join a server run at home.",
       CvarKind::integer, 0, 1,
       "0: no (the default); 1: ask the router by PCP, NAT-PMP or UPnP and say the public address",
       &c.open_port);
  bind("sv_gateway", gateway, latched, "The home router sv_open_port asks.", CvarKind::text, -kAny,
       kAny,
       "\"\": the machine's default route where the system tells it, else UPnP's search (the "
       "default); TEXT: the router's address",
       &c.gateway);
  bind("sv_mod", mod, cn::kServer | cn::kServerInfo | cn::kReadOnly,
       "The mods' game directories laid over the base game, set by --mod.", CvarKind::text, -kAny,
       kAny, "\"\": the base game alone; TEXT: directories, lowest first, commas between", &c.mod);
  const std::string timeout = core::num::to_string(c.timeout_s);
  const std::string flood = c.floodprot, flood_msg = c.floodprot_msg;
  bind("sv_timeout", timeout, cn::kServer,
       "How long a client may go unheard before it is dropped, in seconds.", CvarKind::number, 1,
       3600, "1..3600: that many seconds", &c.timeout_s);
  const std::string countdown = core::num::to_string(c.countdown_s);
  const std::string intermission = core::num::to_string(c.intermission_s);
  bind("sv_countdown", countdown, cn::kServer,
       "With the lobby, the seconds between everyone being ready and the match.", CvarKind::number,
       0, 600, "0: the match starts at once; 1..600: that many seconds", &c.countdown_s);
  bind("sv_intermission", intermission, cn::kServer,
       "With the lobby, the seconds the scores stay up before the next map.", CvarKind::number, 0,
       600, "0: the next map at once; 1..600: that many seconds", &c.intermission_s);
  const std::string prewar = std::to_string(c.prewar);
  const std::string idle_kick = core::num::to_string(c.idle_kick_s);
  const std::string team_size = std::to_string(c.team_size_min);
  const std::string lock_join = std::to_string(c.lock_join);
  bind("sv_prewar", prewar, cn::kServer | cn::kServerInfo,
       "With the lobby, what players may do on the map before the match starts.", CvarKind::integer,
       0, 2,
       "0: nobody may fire; 1: everyone may fire and jump (the default); 2: only players who are "
       "ready may fire or jump",
       &c.prewar);
  bind("sv_idlekick", idle_kick, cn::kServer,
       "With the lobby, how long players who are not ready have once half the players are, in "
       "seconds, before they are kicked and the match starts.",
       CvarKind::number, 0, 600, "0: nobody is kicked (the default); 3..600: that many seconds",
       &c.idle_kick_s);
  bind("sv_teamsize_min", team_size, cn::kServer,
       "With the lobby and teams, the fewest players each team needs before the match may start.",
       CvarKind::integer, 0, 16, "0: any (the default); 1..16: that many on each team",
       &c.team_size_min);
  bind("sv_lockjoin", lock_join, cn::kServer,
       "With the lobby, who may join as a player while the match is played; anyone else watches.",
       CvarKind::integer, 0, 2,
       "0: anyone (the default); 1: only the match's own players coming back; 2: nobody",
       &c.lock_join);
  const std::string homemap = c.homemap;
  const std::string timelimit_max = core::num::to_string(c.timelimit_max);
  bind("sv_homemap", homemap, cn::kServer,
       "The map a server goes back to ten seconds after its last player leaves.", CvarKind::text,
       -kAny, kAny, "\"\": it stays on its map (the default); TEXT: that map's name", &c.homemap);
  bind("sv_timelimit_max", timelimit_max, cn::kServer,
       "The longest time limit, in minutes, players may vote for.", CvarKind::number, 0, 600,
       "0: no cap (the default); 1..600: that many minutes", &c.timelimit_max);
  bind("sv_floodprot", flood, cn::kServer,
       "How much a player may chat before being silenced for a while.", CvarKind::text, -kAny, kAny,
       "N N N: N lines in any S seconds, else silent for T seconds (\"10 1 1\" the default)",
       &c.floodprot);
  bind("sv_floodprot_msg", flood_msg, cn::kServer, "What a player who floods the chat is told.",
       CvarKind::text, -kAny, kAny,
       "\"\": how long the silence lasts (the default); TEXT: that message instead",
       &c.floodprot_msg);
  const std::string vote = std::to_string(c.vote);
  const std::string vote_time = core::num::to_string(c.vote_time_s);
  const std::string vote_wait = core::num::to_string(c.vote_wait_s);
  const std::string vote_allow = c.vote_allow, vote_deny = c.vote_deny;
  bind("sv_vote", vote, cn::kServer, "Whether players may vote to change a setting for the map.",
       CvarKind::integer, 0, 1, "0: no votes; 1: vote <name> <value> calls one (the default)",
       &c.vote);
  bind("sv_vote_time", vote_time, cn::kServer, "How long a vote stays open, in seconds.",
       CvarKind::number, 5, 600, "5..600: that many seconds", &c.vote_time_s);
  bind("sv_vote_wait", vote_wait, cn::kServer,
       "How long a player whose vote failed waits before calling another, in seconds.",
       CvarKind::number, 0, 3600, "0: no wait; 1..3600: that many seconds", &c.vote_wait_s);
  bind("sv_vote_allow", vote_allow, cn::kServer, "The settings players may vote on.",
       CvarKind::text, -kAny, kAny,
       "\"\": all but sv_vote_deny's (the default); TEXT: names with spaces between, * for any "
       "characters",
       &c.vote_allow);
  bind("sv_vote_deny", vote_deny, cn::kServer, "The settings no vote may change.", CvarKind::text,
       -kAny, kAny, "TEXT: names with spaces between, * for any characters", &c.vote_deny);
  // Timeouts in the match (timeout.hpp).
  const std::string timeouts = std::to_string(c.timeouts);
  const std::string timeout_length = core::num::to_string(c.timeout_length_s);
  const std::string timeout_resume = core::num::to_string(c.timeout_resume_s);
  bind("sv_pauses", timeouts, cn::kServer,
       "How many timeouts each team, or each player without teams, may call in a map.",
       CvarKind::integer, 0, 10, "0: none; 1..10: that many (1 the default)", &c.timeouts);
  bind("sv_pauses_length", timeout_length, cn::kServer,
       "How long a timeout stops the game, in seconds.", CvarKind::number, 10, 600,
       "10..600: that many seconds (60 the default)", &c.timeout_length_s);
  bind("sv_pauses_resume", timeout_resume, cn::kServer,
       "The count from a timeout's end back to play, in seconds.", CvarKind::number, 0, 30,
       "0: play at once; 1..30: that many seconds (5 the default)", &c.timeout_resume_s);
  // The logins (login.hpp).
  const std::string login = std::to_string(c.login.login);
  const std::string login_time = core::num::to_string(c.login.time_s);
  const std::string login_name = std::to_string(c.login.name);
  const std::string welcome = c.login.welcome, master = c.login.master, key = c.login.key;
  const std::string reserved = std::to_string(c.login.reserved);
  const std::string account_port = std::to_string(c.login.port);
  const std::string stats = std::to_string(c.login.stats);
  const std::string ranked = c.login.ranked;
  bind("sv_login", login, latched, "Whether players must log in to an account to play.",
       CvarKind::integer, 0, 2,
       "0: nobody is asked, a login still counts (the default); 1: players must log in, "
       "spectators may watch as guests; 2: everyone must",
       &c.login.login);
  bind("sv_login_time", login_time, cn::kServer,
       "How long a player who must log in has to do it, in seconds.", CvarKind::number, 10, 3600,
       "10..3600: that many seconds", &c.login.time_s);
  bind("sv_login_name", login_name, cn::kServer,
       "Whether a logged-in player is shown by the account's name.", CvarKind::integer, 0, 1,
       "0: by the name the player picks; 1: by the account's, and renaming is refused (the "
       "default)",
       &c.login.name);
  bind("sv_login_welcome", welcome, cn::kServer,
       "A line shown before the login prompt, such as where to get a login code.", CvarKind::text,
       -kAny, kAny, "\"\": none (the default); TEXT: that line", &c.login.welcome);
  bind("sv_accountmaster", master, latched,
       "The account master the server's logins are checked by.", CvarKind::text, -kAny, kAny,
       "\"\": the server is its own master, its accounts kept in its game folder (the default); "
       "TEXT: the master's host[:port]",
       &c.login.master);
  bind("sv_accountkey", key, latched, "The account master's public key, which signs its tickets.",
       CvarKind::text, -kAny, kAny,
       "\"\": learned from the master at the first answer and printed; TEXT: 64 hex digits",
       &c.login.key);
  bind("sv_reservednames", reserved, cn::kServer,
       "Whether guests may not use a registered player's name.", CvarKind::integer, 0, 1,
       "0: any name; 1: a registered name is the account's alone (the default)", &c.login.reserved);
  bind("sv_accountport", account_port, latched,
       "The UDP port the server's own account service answers on, when it is its own master.",
       CvarKind::integer, 0, 65535, "0: 27901 (the default); 1..65535: that port", &c.login.port);
  bind("sv_stats", stats, latched,
       "Whether each finished match's report goes to the account master, for players' stats.",
       CvarKind::integer, 0, 1,
       "0: no reports; 1: every match the game reports, to sv_accountmaster or to the server's "
       "own accounts (the default)",
       &c.login.stats);
  bind("sv_ranked", ranked, cn::kServer,
       "The ranked mode whose games the account master's matchmaker may send to this server.",
       CvarKind::text, -kAny, kAny,
       "\"\": none (the default); TEXT: that mode, as the server's match reports name it (1on1, "
       "2on2): its free seats are offered every 20 seconds, to a master that trusts its key",
       &c.login.ranked);
  for (int i = 0; i < game.rule_count; i++) {
    const GameRule& r = game.rules[i];
    std::string& field = c.rules[r.name];  // a map's node: its address outlives the inserts
    if (field.empty() && r.fallback != nullptr) field = r.fallback;
    const std::string fallback = field;
    cvars.bind({.name = r.name,
                .fallback = fallback,
                .flags = r.info ? info : static_cast<uint32_t>(cn::kServer),
                .help = r.help,
                .kind = CvarKind::text,
                .values = r.values != nullptr ? r.values : "",
                .related = r.related != nullptr ? r.related : ""},
               &field);
  }
  for (int i = 0; i < game.name_count; i++) {
    const SettingName& n = game.names[i];
    // A setting not registered yet may be a feature's: `add_feature_names` takes it after attach.
    if (cvars.find(n.setting) == nullptr) continue;
    if (!cvars.add_synonym(n.name, n.setting, n.part))
      std::fprintf(stderr,
                   "error: the game's name %s for %s is refused: it is a setting of its own. Fix "
                   "its row in the game's ServerGame::names.\n",
                   n.name, n.setting);
  }
  add_game_metas(cvars, c, game);
  // What a player reads next after each of these (the Related line in their help).
  constexpr std::pair<const char*, const char*> kRelated[] = {
      {"net_ip", "net_ip6 net_port"}, {"net_port", "net_ip"}, {"con_prefix", "con_timestamps"}};
  for (const auto& [word, related] : kRelated)
    if (auto* cvar = cvars.find(word)) cvar->related = related;
}

void add_feature_names(console::Cvars& cvars, const ServerGame& game) {
  for (int i = 0; i < game.name_count; i++) {
    const SettingName& n = game.names[i];
    // add_synonym is true again for a name the first pass took.
    if (cvars.find(n.setting) == nullptr || !cvars.add_synonym(n.name, n.setting, n.part))
      std::fprintf(stderr,
                   "error: the game's name %s for %s is refused: there is no such setting, from "
                   "the server or a feature. Fix its row in the game's ServerGame::names.\n",
                   n.name, n.setting);
  }
}

VoteSettings vote_settings(const ServerConfig& c) {
  VoteSettings v;
  v.enabled = c.vote != 0;
  v.time_s = c.vote_time_s;
  v.wait_s = c.vote_wait_s;
  v.allow = c.vote_allow;
  v.deny = c.vote_deny;
  return v;
}

TimeoutSettings timeout_settings(const ServerConfig& c) {
  TimeoutSettings t;
  t.per_side = c.timeouts;
  t.length_s = c.timeout_length_s;
  t.resume_s = c.timeout_resume_s;
  return t;
}

bool server_open(Server& s, const ServerGame& game, const ServerConfig& config,
                 gn::Transport* transport, gn::Transport* lan, std::string& error) {
  server_close(s);
  if (!game.create || !game.frame || !game.frame_seconds || !game.hash) {
    error = std::string(game.binary) +
            " is built wrong: its ServerGame lacks create, frame, frame_seconds or hash";
    return false;
  }
  const int most = game.max_clients < kMaxClients ? game.max_clients : kMaxClients;
  if (config.maxclients < 1 || config.maxclients > most) {
    error = "sv_maxclients " + std::to_string(config.maxclients) + " is outside 1.." +
            std::to_string(most);
    return false;
  }
  if (config.bots < 0 || config.bots > config.maxclients) {
    error = std::to_string(config.bots) + " bots do not fit " + std::to_string(config.maxclients) +
            " slots: raise sv_maxclients or lower sv_bots";
    return false;
  }
  FloodRule flood;
  if (!parse_flood_rule(config.floodprot, flood, error)) return false;
  gn::Visibility vis{};
  if (!gn::visibility_of(config.visibility, vis)) {
    error = "sv_visibility '" + config.visibility + "' must be lan, invite or listed";
    return false;
  }
  s.game = &game;
  s.config = config;
  if (s.features) s.features->server = &s;
  s.state = game.create(config, error);
  if (!s.state) return false;
  s.speed_told = config.speed;
  if (game.game_speed && game.speed) game.speed(s.state, s.speed_told);
  s.frame_s = game.frame_seconds(s.state);
  s.frame = 0;
  s.now_us = 0;
  s.phase = game.phase != nullptr ? game.phase(s.state) : LobbyPhase::match;
  s.phase_since_us = 0;
  s.phase_changes.clear();
  s.phase_changed = 0;
  s.tv_frame_bytes.clear();
  s.tv_frame_at = -1;
  if (transport == nullptr) return true;
  if (game.serve) {
    if (!game.net_frame) {
      error = std::string(game.binary) +
              " is built wrong: its ServerGame serves its own protocol without net_frame";
      server_close(s);
      return false;
    }
    if (!start_beat(s, game, config, error) || !game.serve(s.state, *transport, error)) {
      server_close(s);
      return false;
    }
    s.networked = s.own_protocol = true;
    s.port = transport;
    // Its own node registered and listed at the rendezvous (no session: its slots and seats),
    // now or, a sealed node opening once its host key is in, on the frame it opens.
    gn::Address rv;
    if (!rendezvous_of(config.rendezvous, rv, error)) {
      server_close(s);
      return false;
    }
    if (game.native_node != nullptr && vis != gn::Visibility::lan &&
        rv.family != gn::Family::none) {
      s.list_at = rv;
      s.list_visibility = vis;
      try_listing(s);
    }
    // Only with masters to beat to, or a host that says its socket outlives the server
    // (`answer_status`): the hook and the bye touch the socket (a listen game may free its socket
    // first).
    if (!s.beat.config.masters.empty() || config.answer_status) {
      s.public_secret = (uint64_t{config.seed} + 0x51a7u) * 0x9e3779b97f4a7c15ull;
      transport->on_public = own_public;
      transport->public_ctx = &s;
      s.public_hooked = true;
    }
    return true;
  }
  s.networked = true;
  s.port = transport;
  if (!start_beat(s, game, config, error)) {
    server_close(s);
    return false;
  }

  gn::node_init(s.node, node_config(game, config), *transport);
  gn::SessionConfig sc;
  sc.max_players = config.maxclients;
  sc.need_ready = false;
  sc.host_plays = false;
  sc.seed = uint64_t{config.seed} * 7919u + 3u;
  if (s.features) {
    sc.admit = features_admit;
    sc.admit_ctx = s.features;
    sc.chat_filter = features_chat;
    sc.chat_filter_ctx = s.features;
  }
  gn::session_host_init(s.session, sc, s.node, 0);
  gn::HostingConfig hc;
  hc.protocol = game.protocol;
  hc.name = config.hostname;
  hc.visibility = vis;
  hc.locked = !config.password.empty();
  if (!rendezvous_of(config.rendezvous, hc.rendezvous, error)) {
    server_close(s);
    return false;
  }
  hc.open_port = false;  // the router's forward comes with the rendezvous (M53d)
  hc.seed = uint64_t{config.seed} * 104729u + 11u;
  hc.seated = game_seated;
  hc.seated_ctx = &s;
  gn::hosting_start(s.hosting, hc, s.node, s.session, lan, nullptr, 0);
  return true;
}

// A match the game says just ended: the server's part added, kept with the last few.
void take_report(Server& s) {
  if (s.game->match_report == nullptr) return;
  net::MatchReport r;
  if (!s.game->match_report(s.state, r)) return;
  const int64_t unix_us = s.config.unix_us != nullptr ? s.config.unix_us() : 0;
  r.start_s = (unix_us / 1000 - r.duration_ms) / 1000;
  r.id = (static_cast<uint64_t>(r.start_s) << 16) ^ ++s.matches_reported;
  r.game = s.game->base_dir != nullptr ? s.game->base_dir : "";
  r.version = std::to_string(s.game->version);
  r.server = s.config.hostname;
  if (s.config.port > 0)
    r.address = (s.config.ip.empty() ? std::string("0.0.0.0") : s.config.ip) + ":" +
                std::to_string(s.config.port);
  s.reports.push_back(std::move(r));
  if (s.reports.size() > kReportsKept) s.reports.erase(s.reports.begin());
}

// The game's phase read after a frame, a change kept.
void take_phase(Server& s) {
  if (s.game->phase == nullptr) return;
  const LobbyPhase now = s.game->phase(s.state);
  if (now == s.phase) return;
  s.phase_changes.push_back({s.frame, s.now_us, s.phase, now});
  if (s.phase_changes.size() > kPhaseChangesKept) s.phase_changes.erase(s.phase_changes.begin());
  s.phase_changed++;
  s.phase = now;
  s.phase_since_us = s.now_us;
}

bool server_bots_alone(const Server& s) {
  if (!s.state || s.config.bots_rest == 0 || s.port == nullptr || s.game->people == nullptr ||
      s.game->seated == nullptr)
    return false;
  if (s.game->people(s.state) > 0 || s.game->seated(s.state) <= 0) return false;
  return s.own_protocol || !s.networked || gn::node_connected_count(s.node) == 0;
}

void server_frame(Server& s) {
  GE_ZONE("server.frame");
  if (!s.state) return;
  // ServerGame::speed: the settings as the console left them (main.cpp copies them in each frame).
  if (s.game->game_speed && s.game->speed &&
      (s.config.speed.timescale != s.speed_told.timescale ||
       s.config.speed.fixed_ms != s.speed_told.fixed_ms)) {
    s.speed_told = s.config.speed;
    s.game->speed(s.state, s.speed_told);
  }
  if (const bool rest = server_bots_alone(s); rest != s.resting) {
    s.resting = rest;
    if (s.game->rest != nullptr) s.game->rest(s.state, rest);
  }
  if (s.own_protocol) {
    {
      GE_ZONE("server.game");
      s.game->net_frame(s.state, s.now_us);
    }
    take_report(s);
    if (!s.listing && s.list_at.family != gn::Family::none) try_listing(s);
    if (s.listing) gn::hosting_update(s.hosting, s.now_us);  // after the game's node's update
    if (!s.beat.config.masters.empty()) gn::master_beat_update(s.beat, *s.port, s.now_us);
    s.now_us = server_next_us(s);
    s.frame++;
    take_phase(s);
    if (s.features) features_frame(*s.features);
    return;
  }
  if (!s.resting) {
    GE_ZONE("server.game");
    s.game->frame(s.state);
  }
  take_report(s);
  s.now_us = server_next_us(s);
  s.frame++;
  take_phase(s);
  if (!s.networked) {
    if (s.features) features_frame(*s.features);
    return;
  }
  GE_ZONE("server.net");  // the node, the public answers, the session, hosting, the masters
  gn::node_update(s.node, s.now_us);
  answer_public(s);
  gn::session_host_update(s.session, s.now_us);
  if (s.features) features_frame(*s.features);
  gn::hosting_update(s.hosting, s.now_us);
  gn::master_beat_update(s.beat, *s.port, s.now_us);
  gn::node_flush(s.node, s.now_us);
}

bool server_set_seats(Server& s, int seats, std::string& error) {
  const ServerGame& game = *s.game;
  const int most = game.max_clients < kMaxClients ? game.max_clients : kMaxClients;
  if (seats < 1 || seats > most) {
    error = "sv_maxclients " + std::to_string(seats) + " is outside 1.." + std::to_string(most);
    return false;
  }
  if (s.config.bots > seats) {
    error = std::to_string(s.config.bots) + " bots do not fit " + std::to_string(seats) +
            " slots: lower sv_bots first";
    return false;
  }
  if (seats == s.config.maxclients) return true;
  const int had = s.config.maxclients;
  if (s.networked) {
    if (!gn::session_host_set_max_players(s.session, seats)) {
      error = "a player sits in a seat past " + std::to_string(seats) +
              ": the seats stay until they leave";
      return false;
    }
    if (!gn::node_set_max_peers(s.node, seats)) {
      gn::session_host_set_max_players(s.session, had);
      error = "a client holds a connection slot past " + std::to_string(seats) +
              ": the seats stay until it leaves";
      return false;
    }
  }
  if (game.set_seats != nullptr && s.state != nullptr && !game.set_seats(s.state, seats, error)) {
    if (s.networked) {
      gn::node_set_max_peers(s.node, had);
      gn::session_host_set_max_players(s.session, had);
    }
    return false;
  }
  s.config.maxclients = seats;
  s.hosting.config.max_players = seats;
  s.hosting.advert.max_players = seats;
  return true;
}

std::string server_seats_at_map(Server& s, cn::Cvars& cvars) {
  cn::Cvar* v = cvars.find("sv_maxclients");
  if (v == nullptr || !v->has_latched) return {};
  const int want = std::atoi(v->latched.c_str());
  std::string error;
  if (!server_set_seats(s, want, error))
    return "Seats stay at " + std::to_string(s.config.maxclients) + ": " + error + ".";
  const std::string value = v->latched;
  v->has_latched = false;
  v->latched.clear();
  cvars.set(*v, value, cn::Source::code);
  return "Seats: " + std::to_string(s.config.maxclients) + ".";
}

void server_close(Server& s) {
  if (s.networked && !s.own_protocol) {
    gn::hosting_stop(s.hosting, s.now_us);
    gn::master_beat_stop(s.beat, *s.port, s.now_us);
    gn::node_flush(s.node, s.now_us);
  }
  if (s.listing) {  // unlisted at once (asked again only while the server lives)
    gn::hosting_stop(s.hosting, s.now_us);
    s.listing = false;
  }
  s.list_at = gn::Address{};
  if (s.networked && s.own_protocol && s.public_hooked) {
    if (!s.beat.config.masters.empty()) gn::master_beat_stop(s.beat, *s.port, s.now_us);
    s.port->on_public = nullptr;
    s.port->public_ctx = nullptr;
  }
  s.public_hooked = false;
  s.networked = false;
  s.own_protocol = false;
  s.port = nullptr;
  if (s.state && s.game && s.game->destroy) s.game->destroy(s.state);
  s.state = nullptr;
  s.resting = false;  // the next game starts awake, its own writers off (pov_record.hpp)
  s.demo_pov_on = false;
  s.demo_pov_tried = 0;
}

gn::Status server_public_status(const Server& s) {
  gn::Status st;
  st.kind = gn::NodeKind::game;
  st.protocol = s.game ? s.game->protocol : 0;
  st.version = s.game ? s.game->version : 0;
  st.name = s.config.hostname;
  st.map = s.config.map;
  st.max_players = s.config.maxclients;
  st.max_spectators = s.config.max_spectators;
  st.locked = !s.config.password.empty();
  st.phase = s.own_protocol ? gn::StatusPhase::playing  // the game's fill_status may say more
             : s.session.phase == gn::SessionPhase::playing ? gn::StatusPhase::playing
                                                            : gn::StatusPhase::lobby;
  if (s.game && s.game->phase && s.state)  // the game's own phases say it
    st.phase = s.phase == LobbyPhase::match          ? gn::StatusPhase::playing
               : s.phase == LobbyPhase::countdown    ? gn::StatusPhase::countdown
               : s.phase == LobbyPhase::intermission ? gn::StatusPhase::intermission
                                                     : gn::StatusPhase::lobby;
  // A server whose game runs at another speed says so, as a browser and a client must know: the
  // `timescale` key, only while it is not 1 (`fixedtime` changes nothing a viewer sees).
  if (s.game && s.game->game_speed && loop::scale(s.config.speed) != 1)
    st.keys.push_back({"timescale", core::num::to_string(loop::scale(s.config.speed))});
  if (s.game && s.game->fill_status && s.state) s.game->fill_status(s.state, st);
  if (s.features) features_server_info(*s.features, st);
  return st;
}

bool server_map_loaded(const Server& s, std::string& seen) {
  if (!s.state) return false;
  std::string map = server_public_status(s).map;
  if (map.empty() || map == seen) return false;
  seen = std::move(map);
  return true;
}

std::string server_map(const Server& s) {
  std::string map = s.state ? server_public_status(s).map : std::string();
  return map.empty() ? s.config.map : map;
}

uint64_t server_digest(const Server& s) { return s.state && s.game ? s.game->hash(s.state) : 0; }

double server_time(const Server& s) { return static_cast<double>(s.now_us) / 1e6; }

int64_t server_next_us(const Server& s) {
  return static_cast<int64_t>(core::num::round(static_cast<double>(s.frame + 1) * s.frame_s * 1e6));
}

std::string server_status(const Server& s) {
  char head[96];
  std::snprintf(head, sizeof head, "t=%.1f s frame=%lld seated=%d", server_time(s),
                static_cast<long long>(s.frame), s.game && s.game->seated ? game_seated(&s) : 0);
  std::string out = head;
  // The core's own session's players (a game on its own protocol counts its clients itself).
  if (s.networked && !s.own_protocol)
    out += " clients=" + std::to_string(gn::session_player_count(s.session, false));
  if (s.game && s.game->status) out += " " + s.game->status(s.state);
  char hash[32];
  std::snprintf(hash, sizeof hash, " hash=%016llx",
                static_cast<unsigned long long>(server_digest(s)));
  return out + hash;
}

std::string server_banner(const Server& s) {
  const ServerConfig& c = s.config;
  std::string out = std::string(s.game ? s.game->binary : "server") + ": \"" + c.hostname + "\"";
  if (!c.description.empty()) out += " (" + c.description + ")";
  out += ", map " + c.map + ", " + std::to_string(c.bots) + " of " + std::to_string(c.maxclients) +
         " slots filled by bots, seed " + std::to_string(c.seed);
  if (s.own_protocol)
    out += ", on " + gn::to_string(s.port->local) + " (the game's own protocol)";
  else if (s.networked)
    out += ", on " + gn::to_string(s.node.transport->local) + " (" + c.visibility + ")";
  else
    out += ", offline";
  return out;
}

}  // namespace ge::server
