// The server core, defined: opening a server (the game, then the node, the session host and the
// hosting round it), the frame, the seats, closing, the status and banner lines. Its cvars are
// server_cvars.cpp's.
//
// ge:summary The server core's definitions: open, the frame, seats, close, status, banner
// ge:keywords server server_open server_frame server_close status banner seats public-status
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
#include "net/shared_servers.hpp"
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
  std::vector<std::string> shared;
  if (game.data_folder != nullptr && gn::names_shared(config.masters)) {
    gn::SharedWant want;
    want.game = game.shared_game;
    want.community = true;  // the beat is the engine's
    want.announce = true;
    shared = gn::shared_addresses(
        gn::read_shared_servers(gn::shared_servers_folder(game.data_folder())), want);
  }
  std::vector<std::string> said;
  if (!gn::master_addresses(config.masters, shared, bc.masters, said, error)) {
    error = "sv_master: " + error;
    return false;
  }
  for (const std::string& line : said) std::fprintf(stderr, "%s: %s\n", game.binary, line.c_str());
  bc.protocol = game.protocol;
  bc.kind = gn::NodeKind::game;
  bc.version = game.version;
  bc.seed = uint64_t{config.seed} * 6151u + 5u;
  gn::master_beat_init(s.beat, bc);
  return true;
}

}  // namespace

Server::~Server() { server_close(*this); }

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
            " slots: raise sv_maxclients or seat fewer bots";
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
      s.public_secret = gn::secret_seed(*transport, uint64_t{config.seed} + 0x51a7u);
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

bool server_configured(Server& s, const ServerConfig& config, std::string& error) {
  if (s.state == nullptr) return true;  // the next server_open reads it all
  FloodRule flood;
  if (!parse_flood_rule(config.floodprot, flood, error)) return false;
  ServerConfig next = config;
  next.map = s.config.map;
  next.maxclients = s.config.maxclients;
  next.bots = s.config.bots;
  next.seed = s.config.seed;
  next.visibility = s.config.visibility;
  if (s.game->configured != nullptr && !s.game->configured(s.state, next, error)) return false;
  s.config = std::move(next);
  // The listing says the new name and lock from its next answer on.
  if (s.hosting.node == nullptr) return true;
  gn::HostingConfig& hc = s.hosting.config;
  hc.name = s.config.hostname;
  hc.locked = !s.config.password.empty();
  gn::advert_name(s.hosting.advert, hc.name.c_str());
  s.hosting.advert.flags = static_cast<uint8_t>((s.hosting.advert.flags & ~gn::kAdvertLocked) |
                                                (hc.locked ? gn::kAdvertLocked : 0));
  return true;
}

std::string server_take_settings(Server& s, const ServerConfig& config, cn::Cvars& cvars,
                                 TakenSettings& taken) {
  const auto note = [&] {
    for (const cn::Cvar* v : cvars.sorted())
      if ((v->flags & cn::kServer) != 0) taken[v->name] = v->value;
  };
  std::string error;
  if (taken.empty() || server_configured(s, config, error)) {
    note();
    return {};
  }
  // Of the values that moved since, the refused one is the one whose return ends the refusal or
  // brings on the next one's; the others stay as set.
  std::vector<cn::Cvar*> moved;
  for (cn::Cvar* v : cvars.sorted()) {
    const auto was = taken.find(v->name);
    if (was != taken.end() && was->second != v->value) moved.push_back(v);
  }
  std::string said, refused = error;
  for (size_t i = 0; i < moved.size() && !refused.empty();) {
    cn::Cvar& v = *moved[i];
    const std::string now = v.value;
    cvars.set(v, taken[v.name], cn::Source::code);
    std::string next;
    if (!server_configured(s, config, next) && next == refused) {
      cvars.set(v, now, cn::Source::code);
      ++i;
      continue;
    }
    said += (said.empty() ? "" : "\n") + refused + ". " + v.name + " is " +
            (v.value.empty() ? "empty" : v.value) + " again.";
    refused = next;
    moved.erase(moved.begin() + static_cast<std::ptrdiff_t>(i));
    i = 0;
  }
  if (!refused.empty())
    said += (said.empty() ? "" : "\n") + refused + ". The server keeps the settings it had.";
  note();
  return said;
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
            " slots: seat fewer bots first";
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
