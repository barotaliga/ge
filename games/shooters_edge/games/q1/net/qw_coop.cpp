// Coop over the QuakeWorld protocol (qw_coop.hpp).
//
// ge:summary Coop over the network: the endpoint on the campaign, seats carried by the campaign
// ge:keywords coop campaign-door qw_coop coop-join
// ge:skill net shooter
// ge:test tests/shooters_edge_qw_coop_test.cpp
#include "shooters_edge/games/q1/net/qw_coop.hpp"

#include <memory>
#include <string>

#include "shooters_edge/games/q1/net/qw_admin.hpp"
#include "shooters_edge/games/q1/net/qw_endpoint_cfg.hpp"
#include "shooters_edge/games/q1/net/qw_login.hpp"
#include "shooters_edge/games/q1/net/qw_server.hpp"
#include "shooters_edge/games/q1/server/campaign.hpp"

namespace shooters_edge::net {

namespace {

struct Door {
  sv::Campaign* c = nullptr;
  std::unique_ptr<QwLogin> login;  // the logins, when asked (`logins`)
  QwServer s;
};

Door& door(void* d) { return *static_cast<Door*>(d); }

// A client's `begin`: he enters the campaign, unless it carried him onto this map already.
void seat_client(void* ctx, int slot, const std::string& name, bool /*spectator*/) {
  sv::Campaign& c = *door(ctx).c;
  if (c.server && c.server->clients[slot].active) return;
  sv::campaign_join(c, slot, name);
}

// A client gone: the campaign lets him go and carries him no more.
void unseat_client(void* ctx, int slot) {
  sv::Campaign& c = *door(ctx).c;
  c.players[slot].active = false;
  if (c.server && c.server->clients[slot].active) c.server.drop(slot);
}

void* open(void* game, gn::Transport& t, const std::string& hostname, uint32_t seed, int most,
           void (*tap)(void* ctx, const sv::RulesCommon& game), void* ctx, std::string& error) {
  sv::Campaign& c = *static_cast<sv::Campaign*>(game);  // Quake's campaign host's (q1_campaign)
  if (!c.server) {
    error = "No game is running. Type \"coopgame\" to start a coop game.";
    return nullptr;
  }
  auto d = std::make_unique<Door>();
  d->c = &c;
  ServerConfig cfg;
  cfg.hostname = hostname;
  cfg.seed = seed;
  cfg.most_players = most;
  cfg.native = true;  // sv_protocol hybrid: ours through the node, a classic client plainly
  if (!qw_start(d->s, c.server, t, cfg, error)) return nullptr;
  d->s.local_tap = tap;
  d->s.local_ctx = ctx;
  d->s.seat = seat_client;
  d->s.unseat = unseat_client;
  d->s.seat_ctx = d.get();
  return d.release();
}

// A client's line goes to the login first: a login line never reaches the campaign or chat.
bool coop_words(void* ctx, int slot, const std::string& line) {
  Door& o = door(ctx);
  return o.login && qw_login_line(*o.login, slot, line);
}

bool logins(void* d, const ge::server::ServerConfig& c, std::string& error) {
  Door& o = door(d);
  o.login = std::make_unique<QwLogin>();
  if (!qw_login_open(*o.login, o.s, c, error)) {
    o.login.reset();
    return false;
  }
  o.s.game_command = coop_words;
  o.s.game_ctx = &o;
  return true;
}

bool seat(void* d, int slot, const std::string& name, bool bot, std::string& error) {
  return qw_add_local(door(d).s, slot, name, error, bot);
}

void unseat(void* d, int slot) {
  QwServer& s = door(d).s;
  if (slot < 0 || slot >= sh::kMaxClients || !s.clients[slot].local) return;
  s.clients[slot].rules_active = false;  // the window let the campaign's seat go already
  qw_drop(s, slot, "left the game");
}

void unbind(void* d) { qw_unbind(door(d).s); }

bool rebind(void* d, std::string& error) {
  Door& o = door(d);
  return qw_change(o.s, o.c->server, error);
}

bool frame(void* d, const sh::Packet* local, int count, int64_t now_us, std::string& error) {
  Door& o = door(d);
  o.s.local_moves.assign(local, local + count);
  qw_frame(o.s, now_us);
  if (o.login) qw_login_frame(*o.login);
  sv::Campaign& c = *o.c;
  const sv::RulesCommon& now = *c.server;
  if (now.pending_map.empty() || !sv::campaign_next_read(c)) return true;
  const std::string map = now.pending_map;
  const sv::MapChange change = now.pending_change;
  qw_unbind(o.s);
  if (!sv::campaign_change(c, change, map, error)) return false;
  return qw_change(o.s, c.server, error);
}

bool admin(void* d, const std::string& line, std::string& out) {
  return qw_admin(door(d).s, line, out);
}

int joined(const void* d) {
  const QwServer& s = static_cast<const Door*>(d)->s;
  int n = 0;
  for (const QwClient& c : s.clients)
    if (!c.local && c.state == ConnState::spawned) n++;
  return n;
}

void close(void* d) {
  std::unique_ptr<Door> o(static_cast<Door*>(d));
  QwServer& s = o->s;
  s.seat = nullptr;
  s.unseat = nullptr;
  s.game_command = nullptr;
  s.name_rule = nullptr;
  if (s.game == nullptr) return;  // a next map that failed: nothing is left to tell them
  for (int i = 0; i < sh::kMaxClients; i++) {  // the campaign lets its seats go itself
    if (s.clients[i].state == ConnState::free || s.clients[i].local) continue;
    s.clients[i].rules_active = false;
    qw_drop(s, i, "the game ended");
  }
  qw_unbind(s);
}

}  // namespace

bool qw_coop_settings(void* d, const ge::server::ServerConfig& c, std::string& error) {
  QwServer& s = door(d).s;
  ServerConfig next = s.cfg;
  if (!server_settings(c, next, error)) return false;
  next.most_players = s.cfg.most_players;  // the party's seats, both protocols taken
  next.native = s.cfg.native;
  next.native_only = s.cfg.native_only;
  qw_take_settings(s, next);
  return true;
}

const client::CampaignDoor& qw_coop() {
  static const client::CampaignDoor d{open,   seat,   unseat, frame, unbind,
                                      rebind, logins, joined, close, admin};
  return d;
}

}  // namespace shooters_edge::net
