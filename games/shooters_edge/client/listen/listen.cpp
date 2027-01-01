// The listen server (listen.hpp): the mod server and its local player, maps loaded, started,
// changed and stopped, the campaign begun, and each frame run.
//
// ge:summary The listen server: the mod server and its local player, maps loaded and changed
// ge:keywords listen-server listen_frame listen_advance load_named_map baseline_progs forced-view
// ge:keywords listen_start listen_change
// ge:skill shooter quakec
// ge:test tests/shooters_edge_listen_test.cpp
#include "shooters_edge/client/listen/listen.hpp"
#include "prof/zones.hpp"
#include "shooters_edge/classic/content/borrowed_textures.hpp"
#include "shooters_edge/client/remix/remix.hpp"

#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <string_view>
#include <utility>
#include <vector>

#include "core/num.hpp"
#include "quakec/layout.hpp"
#include "quakec/vm.hpp"
#include "server/net_restart.hpp"
#include "shooter/client.hpp"
#include "shooters_edge/classic/app/q2_fx_switches.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/client/listen/host_dedicated.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/server/announce.hpp"
#include "shooters_edge/server/baseline_mod.hpp"
#include "shooters_edge/server/game_module.hpp"

namespace sb = ge::shooterbots;
#include "shooters_edge/client/listen/listen_internal.hpp"

namespace shooters_edge::client {

namespace pg = ge::quakec;

using namespace detail::listen;

namespace {

int64_t unix_now(const Listen& l) {
  return l.opt.unix_us != nullptr ? l.opt.unix_us() : wall_unix_us();
}

// The program's client messages this frame (the all-clients stream, then the player's own), read
// and emptied: nothing else drains a listen server's reliable streams.
void read_streams(Listen& l, const sv::RulesCommon& s, bool clear = true) {
  const sv::MessageSink& out = s.out;
  const double now = s.sv.time;
  if (l.campaign_host) {
    read_campaign(l.campaign, out.all, now);
    read_campaign(l.campaign, out.one[0], now);
    const size_t first = l.effects.size();
    read_effects(l.campaign, out.unreliable, l.effects);
    // The particle bursts the program asked for (the server's events: blood, a big burst).
    for (const sv::NetEvent& ev : out.events) {
      if (ev.kind != sv::EventKind::particle || (ev.to & 1u) == 0) continue;
      Effect e;
      e.code = -1;
      e.colour = static_cast<int>(ev.values[0]);
      e.kind = ev.text == "explosion"  ? EffectKind::explosion
               : ev.text == "particle" ? EffectKind::burst
                                       : EffectKind::blood;
      e.at = e.end = ev.origin;
      // A burst's drops and its way as the wire would carry them: the count a byte, each axis of
      // the way in sixteenths from -8 to 7.94.
      e.count = std::clamp(static_cast<int>(ev.values[1]), 0, 255);
      for (int k = 0; k < 3; k++) {
        const float w = ev.dir[k];
        e.way[k] = std::clamp(std::trunc(w * 16), -128.f, 127.f) / 16;
      }
      l.effects.push_back(e);
    }
    for (size_t i = first; i < l.effects.size(); i++)
      if (l.effects[i].kind == EffectKind::explosion && l.effects[i].code != 12)  // 12: its own
        take_blast(l, l.effects[i].at, l.effects[i].code);
    for (const sv::NetEvent& ev : out.events) take_named(l, ev);
  }
  if (!clear) return;  // the door routes them to the clients, then empties them
  sv::MessageSink& sink = l.server->out;
  sink.all.clear();
  for (auto& one : sink.one) one.clear();  // the other slots' streams: nobody reads them
}

// The door's view of each frame, before it routes it: what the player sees, hears and reads.
void door_tap(void* ctx, const sv::RulesCommon& s) {
  Listen& l = *static_cast<Listen*>(ctx);
  take_events(l, s);
  read_streams(l, s, false);
}

// A coop campaign served to others: the door opened on the port, the player its local seat. A
// failure is printed and the game stays the window's alone. `loopback`: a port on this computer
// alone (the window's companions, `listen_coop_port`) when the game opens none to others.
void open_door(Listen& l, int loopback = 0) {
  const ListenOptions& o = l.opt;
  const bool home = loopback > 0 && o.port <= 0 && o.transport == nullptr;
  if (o.door == nullptr || (o.port <= 0 && o.transport == nullptr && !home) || !coop_on(l)) return;
  if (!home) pick_port(l, "coop");  // a port another program holds passed over
  if (o.port <= 0 && o.transport == nullptr && !home) return;
  std::string error;
  auto port = std::make_unique<ge::net::Transport>();
  if (home) {
    const auto at = static_cast<uint16_t>(loopback);
    if (!ge::net::open_udp_transport(*port, ge::net::ipv4(127, 0, 0, 1, at), &error)) {
      say(l, "coop: the companions' port " + std::to_string(loopback) + " did not open: " + error);
      return;
    }
  } else if (o.transport == nullptr) {
    const auto at = static_cast<uint16_t>(o.port);
    if (!ge::net::open_udp_transport(*port, ge::net::ipv4(0, 0, 0, 0, at), &error)) {
      say(l, "coop: the port " + std::to_string(o.port) + " did not open: " + error +
                 ". Pick another sv_port, or 0 to play alone.");
      return;
    }
  }
  l.port = std::move(port);
  ge::net::Transport& t = o.transport != nullptr ? *o.transport : *l.port;
  l.door_calls = o.door;
  l.door = o.door->open(l.campaign_host->game(), t, o.hostname, o.seed, kPartyMost + 1, door_tap,
                        &l, error);
  if (l.door == nullptr) {
    say(l, "coop: others cannot join: " + error);
    return;
  }
  // The logins on the coop game, as on a match.
  ge::server::ServerConfig c;
  if (l.door_calls->logins != nullptr &&
      (!open_logins(l, c, error) || ((c.accounts != nullptr || c.account_link != nullptr) &&
                                     !l.door_calls->logins(l.door, c, error))))
    say(l, "coop: logins are off: " + error);
  l.net_s = 0;
  if (!l.door_calls->seat(l.door, 0, o.player, false, error)) {
    say(l, "coop: others cannot join: " + error);
    close_door(l);
    return;
  }
  say(l, "coop: others may join on port " + std::to_string(o.port) + "\n");
}

}  // namespace

void listen_print(Listen& l, int level, const std::string& text) {
  l.print_levels.resize(l.prints.size(), 2);
  l.print_levels.push_back(level);
  l.prints.push_back(text);
}

bool baseline_progs(pg::Progs& out, std::string& error) { return sv::baseline_mod(out, error); }

std::unique_ptr<LoadedMap> map_from_bytes(std::span<const uint8_t> bytes, const std::string& name,
                                          std::string& error) {
  auto m = std::make_unique<LoadedMap>();
  m->name = name;
  m->file.assign(bytes.begin(), bytes.end());
  if (!sv::read_bsp_map(m->file, name, &m->bsp, &m->spec, error)) return nullptr;
  m->from_file = true;
  return m;
}

bool use_entity_file(const SearchPath& files, std::span<const std::string> candidates, LoadedMap& m,
                     std::string& said) {
  std::string text;
  std::vector<ge::bsp::Entity> parsed;
  if (!ge::classic::content::open_entity_file(files, candidates, text, parsed, said)) return false;
  // The rules spawn from the map's parsed entities, a hosted library from its text: both.
  m.bsp.map.entities = std::move(parsed);
  m.bsp.map.entity_text = text;
  m.spec.entities = std::move(text);
  return true;
}

std::unique_ptr<LoadedMap> load_named_map(const SearchPath& files, const std::string& name,
                                          std::string& error) {
  if (name == "arena") {
    auto m = std::make_unique<LoadedMap>();
    m->name = name;
    m->spec.name = name;
    m->spec.models = sv::arena_models(true);
    m->spec.entities = sv::kBaselineArenaEntities;
    return m;
  }
  std::vector<uint8_t> store;
  const std::span<const uint8_t> bytes = find_file(files, "maps/" + name + ".bsp", store);
  if (bytes.empty()) {
    error = "no map maps/" + name + ".bsp in " +
            (files.folder.empty() ? std::string("the search path") : files.folder) +
            " or its packs. Check the name and the game folder (\"map arena\" is built in).";
    return nullptr;
  }
  // A free build of a map the game came with, drawn with the player's own textures.
  if (ge::classic::content::stock_map(name)) {
    std::vector<uint8_t> dressed(bytes.begin(), bytes.end());
    if (ge::classic::content::borrow_textures(files.vfs, name, dressed) > 0)
      return map_from_bytes(dressed, name, error);
  }
  return map_from_bytes(bytes, name, error);
}

bool listen_start(Listen& l, const pg::Progs& progs, std::unique_ptr<LoadedMap> map,
                  const ListenOptions& opt, std::string& error) {
  if (single_player(progs)) return listen_campaign(l, progs, std::move(map), opt, error);
  l.companion_coop = false;
  l.door_company = false;
  close_match(l);  // a campaign's door first: it reads the campaign
  l.campaign_host.reset();
  l.progs = &progs;
  l.opt = opt;
  l.map = std::move(map);
  return start_map(l, error);
}

void listen_stop(Listen& l) {
  ListenOptions opt = std::move(l.opt);
  // What the game printed stays: the window reads on from where it was, so the next game's first
  // lines (a player's name before " entered the game") are not taken as read already.
  std::vector<std::string> prints = std::move(l.prints), centres = std::move(l.centres);
  std::vector<int> levels = std::move(l.print_levels);
  Cinematic film = cinematic_put_away(std::move(l.film));
  close_match(l);  // the rules' views into the maps go before the maps do
  l.campaign_host.reset();
  l.next.reset();
  l.map.reset();
  l = Listen{};
  l.opt = std::move(opt);
  l.prints = std::move(prints);
  l.print_levels = std::move(levels);
  l.centres = std::move(centres);
  l.film = std::move(film);
}

void listen_farewell(Listen& l, const std::string& reason, bool restart) {
  if (!l.match || l.match->game == nullptr || l.match->game->quit == nullptr) return;
  if (l.match->state != nullptr) l.match->game->quit(l.match->state, reason, restart);
}

bool listen_net_restart(Listen& l, int& port, std::string& said) {
  if (!l.match || !l.port || l.opt.transport != nullptr || l.port->local.port == 0) {
    said = "No game is hosted for others here, so there is no connection to open again.\n";
    return false;
  }
  const int good = l.port->local.port;
  std::string ip;
  if (!ge::server::net_restart(*l.port, ip, port, "", good, said)) return false;
  const ge::server::ServerGame* game = l.match->game;
  if (game != nullptr && game->reopened != nullptr && l.match->state != nullptr)
    game->reopened(l.match->state, *l.port);
  return true;
}

int listen_bot_port(Listen& l, std::string& said) {
  said.clear();
  if (!l.match || !l.port || l.campaign_host || l.opt.transport != nullptr) {
    said = "Bots join a deathmatch: start one first.";
    return 0;
  }
  if (l.port->kind != ge::net::TransportKind::none) return l.port->local.port;
  const int port = free_port(l.bot_port > 0 ? l.bot_port : 27500, "127.0.0.1");
  std::string error;
  if (port == 0 || !ge::net::open_udp_transport(
                       *l.port, ge::net::ipv4(127, 0, 0, 1, static_cast<uint16_t>(port)), &error)) {
    said = "The bots found no free port on this computer to join on" +
           (error.empty() ? std::string(".") : ": " + error);
    return 0;
  }
  l.bot_port = port;
  return port;
}

int listen_company_port(Listen& l, std::string& said) {
  said.clear();
  const ge::console::Cvar* dm = l.server != nullptr ? l.server->cvars.find("deathmatch") : nullptr;
  if (!l.match || l.campaign_host || l.rules == nullptr ||
      (!l.port && l.opt.transport == nullptr) || (dm != nullptr && dm->on())) {
    said = "Companions join a single-player or co-op game: start one first.";
    return 0;
  }
  if (!coop_on(l)) {  // single player turns cooperative while the companions play
    l.rules->console("coop 1");
    if (!coop_on(l)) {
      said = "This game has no room for a companion.";
      return 0;
    }
    l.companion_coop = true;
    say(l, "The game is cooperative while you have company.");
  }
  if (l.opt.transport != nullptr) return l.opt.transport->local.port;  // a test's network
  if (l.port->kind != ge::net::TransportKind::none) {  // `removebot` finds them on it
    l.bot_port = l.port->local.port;
    return l.bot_port;
  }
  const int port = free_port(l.bot_port > 0 ? l.bot_port : 27500, "127.0.0.1");
  std::string error;
  if (port == 0 || !ge::net::open_udp_transport(
                       *l.port, ge::net::ipv4(127, 0, 0, 1, static_cast<uint16_t>(port)), &error)) {
    said = "The companions found no free port on this computer to join on" +
           (error.empty() ? std::string(".") : ": " + error);
    return 0;
  }
  l.bot_port = port;
  return port;
}

int listen_coop_port(Listen& l, std::string& said) {
  said.clear();
  if (!l.campaign_host || l.server == nullptr || l.opt.door == nullptr) {
    said = "Companions join a campaign: start one first.";
    return 0;
  }
  if (!coop_on(l)) {  // single player turns cooperative while the companions play
    l.campaign_host->set_coop(true);
    if (!coop_on(l)) {
      said = "This game has no room for a companion.";
      return 0;
    }
    l.companion_coop = true;
    say(l, "The game is cooperative while you have company.");
  }
  if (l.door == nullptr) {
    const int port = l.opt.port > 0 || l.opt.transport != nullptr
                         ? 0
                         : free_port(l.bot_port > 0 ? l.bot_port : 27500, "127.0.0.1");
    if (port == 0 && l.opt.port <= 0 && l.opt.transport == nullptr) {
      said = "The companions found no free port on this computer to join on.";
      return 0;
    }
    open_door(l, port);
    if (l.door == nullptr) {
      said = "The companions cannot join this game.";
      return 0;
    }
    if (port > 0) l.bot_port = port;
  }
  if (l.opt.transport != nullptr) return l.opt.transport->local.port;
  return l.port ? l.port->local.port : 0;
}

void listen_router(Listen& l, ge::server::RouterKeep& k, int64_t now_us) {
  // The port others join on: the match's or the coop door's own socket (a test's network has none).
  const bool open = (l.match || l.door != nullptr) && l.port && l.opt.transport == nullptr;
  const uint16_t port = open && l.opt.open_port != 0 ? l.port->local.port : 0;
  ge::server::router_keep(k, port, l.opt.gateway, now_us);
  for (std::string& line : k.r.said) say(l, std::move(line));
  k.r.said.clear();
}

bool listen_change(Listen& l, std::unique_ptr<LoadedMap> map, std::string& error) {
  if (l.campaign_host) {
    const std::string name = map->name;
    l.next = std::move(map);
    if (l.door != nullptr) l.door_calls->unbind(l.door);
    if (!l.campaign_host->restart(name, error)) {
      close_door(l);
      return false;
    }
    if (l.door != nullptr && !l.door_calls->rebind(l.door, error)) {
      say(l, "coop: others cannot join: " + error);
      close_door(l);
    }
    campaign_entered(l);
    l.map_changed = false;
    return true;
  }
  // No match yet, or one of the other kind (a deathmatch's lobby while `deathmatch 0` now asks
  // for single player or coop, or the other way), or one on the remix's old items, files or
  // moves (`cr_items` changed since it started): the match started afresh on the map.
  if (!l.match || l.host->lobby != (l.opt.lobby && !wants_campaign(l.opt)) ||
      l.host->worn != l.opt.arsenal || l.host->worn_over != l.opt.over_mod ||
      l.host->worn_info != l.opt.remix_info || l.host->files != l.opt.files) {
    l.map = std::move(map);
    return start_map(l, error);
  }
  // The server moves onto the map with everyone on it (a new map: warmup again).
  if (!l.host->change(l.host->game, std::shared_ptr<LoadedMap>(std::move(map)), error))
    return false;
  catch_up(l);
  l.restarted = false;
  entered(l);
  return true;
}

bool listen_campaign(Listen& l, const pg::Progs& progs, std::unique_ptr<LoadedMap> map,
                     const ListenOptions& opt, std::string& error) {
  close_match(l);  // a campaign has no lobby
  l.campaign_host.reset();
  l.before_remix.clear();
  l.progs = &progs;
  l.opt = opt;
  l.failed.clear();
  const std::string name = map->name;
  l.next = std::move(map);
  const CampaignRow* row = campaign_row(opt);
  if (row == nullptr || row->start == nullptr) {
    error = "this game plays no single-player campaign";
    return false;
  }
  l.campaign_host = row->start(l, progs, opt, name, error);
  if (!l.campaign_host) return false;
  l.companion_coop = false;
  l.door_company = false;
  campaign_entered(l);
  l.bots_due = std::min(opt.companions, kPartyMost);  // sebot children, once the door is open
  l.bots_due_skill = sb::aim_skill_name(opt.companion_skill);
  open_door(l);
  l.map_changed = false;
  return true;
}

double listen_tic(const Listen& l) {
  return l.campaign_host ? l.campaign_host->step() : l.server->sv.set.mintic;
}

namespace {

// How far `a` lies from `b`, degrees within half a turn.
double turned_by(float a, float b) {
  double d = static_cast<double>(a) - b;
  while (d > 180) d -= 360;
  while (d < -180) d += 360;
  return d;
}

// The view within the pitch the rules allow, so none of the mouse's travel is lost past it.
void hold_pitch(Listen& l) {
  const float most = l.server != nullptr ? l.server->pitch_limit : 0;
  if (most > 0) l.view.x = std::clamp(l.view.x, -most, most);
}

// THE VIEW TURNED by rules that say so themselves (RulesCommon::turns_by_offset), taken once each;
// `named` is the view the last command named. False when they turned nothing. A turn of a hair (a
// slow turning floor's) is added to the view, which keeps what the command's rounding dropped.
bool take_turn(Listen& l, sh::Vec3f named) {
  const sv::RulesCommon::Turn& t = l.server->turns[0];
  if (!l.server->clients[0].active || t.count == l.turns_taken) return false;
  l.turns_taken = t.count;
  const double down = turned_by(t.angles.x, named.x), left = turned_by(t.angles.y, named.y);
  constexpr double kHair = 0.01;
  if (std::abs(down) <= kHair && std::abs(left) <= kHair) {
    l.view.x = static_cast<float>(l.view.x + down);
    l.view.y = static_cast<float>(l.view.y + left);
    return false;
  }
  l.view = {t.angles.x, t.angles.y, 0};
  return true;
}

}  // namespace

constexpr int kMuzzleFlashBit = 2;  // the entity's muzzle-flash effect bit

void listen_frame(Listen& l, sh::MoveCmd cmd) {
  cmd.msec = static_cast<uint8_t>(ge::core::num::round(listen_tic(l) * 1000));
  listen_move(l, cmd, 1);
}

void listen_move(Listen& l, sh::MoveCmd cmd, int frames) {
  GE_ZONE("listen.frame");
  if (l.server != nullptr && l.server->turns_by_offset) take_turn(l, l.view);  // between frames
  hold_pitch(l);
  cmd.angles = l.view;
  // The easy jump: the aid strafes for him from the server's own player (speedjump_assist.hpp).
  if (l.server != nullptr && l.server->sv.clients[0].active && l.server->sv.clients[0].speedjump) {
    const sh::Edict& me = l.server->sv.edicts[1];
    sh::MoveState s;
    s.velocity = me.velocity;
    s.ground = (me.flags & sh::kFlagOnGround) != 0 ? 0 : -1;
    s.type = sh::move_type_of(me, false);
    s.waterlevel = me.waterlevel;
    // The move's air law: the classic one, unless rules that keep their own players say theirs.
    sh::SpeedJumpRules air = sh::kClassicJumpRules;
    if (l.rules != nullptr && l.rules->calls != nullptr && l.rules->calls->aid != nullptr)
      l.rules->calls->aid(l.rules->rules, 0, s, air);
    // His own share when the server granted him one (`*speedjump`, games/q1/net/qw_admin.hpp).
    const std::string granted = sv::info_value(l.server->clients[0].userinfo, "*speedjump");
    const float share = granted.empty() ? l.server->sv.set.move.speedjump
                                        : static_cast<float>(std::atof(granted.c_str()));
    cmd = sh::assisted_command(cmd, s, share, l.speedjump_view, l.jump_aid, air);
  } else {
    l.jump_aid = {};
  }
  if (l.impulse != 0) {
    cmd.impulse = static_cast<uint8_t>(l.impulse);
    l.impulse = 0;
  }
  l.cmds[0] = l.cmds[1];
  l.cmds[1] = l.cmds[2];
  l.cmds[2] = cmd;
  sh::Packet p;
  p.client = 0;
  p.sequence = ++l.sequence;
  if (l.server != nullptr && l.server->turns_by_offset) p.turns_taken = l.turns_taken;
  for (int i = 0; i < 3; i++) p.cmds[i] = l.cmds[i];
  if (l.campaign_host) {
    const sh::Packet* sent = &p;
    const int count = 1;
    if (l.door != nullptr) {  // the endpoint's frame: the network's moves, then the local seats'
      l.net_s += l.campaign_host->step();
      const auto now_us = static_cast<int64_t>(ge::core::num::round(l.net_s * 1e6));
      if (l.accounts) ge::server::server_accounts_update(*l.accounts, unix_now(l));
      if (!l.door_calls->frame(l.door, sent, count, now_us, l.failed)) {
        close_door(l);
        l.rules = nullptr;
        l.server = nullptr;
        return;
      }
      if (l.campaign_host->maps_started() != l.maps_started) campaign_entered(l);
      if (l.companion_coop && l.door_calls->joined != nullptr) {
        if (l.door_calls->joined(l.door) > 0) {
          l.door_company = true;
        } else if (l.door_company) {
          l.campaign_host->set_coop(false);
          l.companion_coop = false;
          l.door_company = false;
          say(l, "You play alone again.");
        }
      }
    } else {
      // A gun's flash lasts the one frame it was fired in: the program sets the bit as the
      // monster shoots and leaves it for the server to clear once the frame is out, so it is
      // cleared here before the next (else a soldier would seem to fire on every frame after).
      if (l.server != nullptr && program_vm(l) != nullptr)
        for (int e = 1; e < l.server->sv.num_edicts; e++) {
          if (l.server->sv.edicts[size_t(e)].free) continue;
          const int fx = static_cast<int>(field_named(l, e, "effects"));
          if ((fx & kMuzzleFlashBit) != 0)
            set_field_named(l, e, "effects", static_cast<float>(fx & ~kMuzzleFlashBit));
        }
      if (!l.campaign_host->frame(sent, count, l.failed)) {
        l.rules = nullptr;
        l.server = nullptr;
        return;
      }
      if (l.campaign_host->maps_started() != l.maps_started) campaign_entered(l);
      take_events(l, *l.server);
      read_streams(l, *l.server);
      sv::clear_frame(l.server->out);
    }
  } else {  // the match server's frame: his move first, then the bots' and the network's
    l.host->ctx = &l;
    l.host->move(l.host->game, p);
    for (int i = 0; i < frames; i++) ge::server::server_frame(*l.match);
    if (l.accounts) {
      ge::server::server_accounts_update(*l.accounts, unix_now(l));
      ge::server::server_accounts_reports(*l.accounts, *l.match, unix_now(l));
    }
    if (catch_up(l)) entered(l);  // the lobby's restart into the match: a new server
    if (l.companion_coop && l.server != nullptr) {  // company that joined over the network
      int joined = 0;
      for (int i = 1; i < sh::kMaxClients; i++) joined += l.server->clients[i].active ? 1 : 0;
      if (joined > 0) {
        l.door_company = true;
      } else if (l.door_company) {
        l.rules->console("coop 0");
        l.companion_coop = false;
        l.door_company = false;
        say(l, "You play alone again.");
      }
    }
  }
  sv::RulesCommon& s = *l.server;
  l.frames++;
  if (l.campaign.turned) {
    l.view = {l.campaign.angles.x, l.campaign.angles.y, 0};
    l.campaign.turned = false;
  }
  if (s.turns_by_offset) {
    l.forced = take_turn(l, cmd.angles);
    return;
  }
  // The mod's forced view (a spawn, a teleport) leaves the player's angles off the ones sent: by
  // more than a sent angle's rounding (65536ths of a turn, kept within -180..180), so a view that
  // was only rounded stays the player's own (and his easy jump's aim with it).
  const sh::Edict& me = s.sv.edicts[1];
  const auto moved = [](float a, float b) { return std::abs(turned_by(a, b)) > 0.01; };
  l.forced = s.clients[0].active &&
             (moved(me.v_angle.x, cmd.angles.x) || moved(me.v_angle.y, cmd.angles.y));
  if (l.forced) l.view = {me.v_angle.x, me.v_angle.y, 0};
}

int listen_advance(Listen& l, double wall_s, const sh::MoveCmd& cmd) {
  GE_ZONE("listen");  // the server frames due, the bots' thinking in them
  const double tic = listen_tic(l);
  hold_pitch(l);
  l.owed += wall_s;
  int n = 0;
  // The impulse is sent once, in the first of the frames due: a slow wall frame runs several,
  // and a toggle (a pack's alternate rockets) sent in each would flip as many times.
  // A button down in a wall frame that runs no server frame (a quick click between two of them)
  // goes with the next one that runs.
  sh::MoveCmd c = cmd;
  c.buttons |= std::exchange(l.taps, uint8_t{0});
  if (l.by_picture && !l.campaign_host && l.server != nullptr && l.pending_map.empty()) {
    c.msec = static_cast<uint8_t>(std::clamp(ge::core::num::round(wall_s * 1000), 0.0, 250.0));
    for (; l.owed >= tic && n < kMostFrames; n++) l.owed -= tic;
    if (l.owed >= tic) l.owed = 0;
    // The recorded lengths count whole: the speed check would trim those over the server's step.
    l.server->sv.clients[0].speed_bank_ms = sh::kSpeedBankMaxMs;
    listen_move(l, c, n);
    return n;
  }
  while (l.owed >= tic && n < kMostFrames && l.pending_map.empty() && l.cinematic.empty() &&
         l.server != nullptr) {
    l.owed -= tic;
    listen_frame(l, c);
    c.impulse = 0;
    n++;
    if (const sv::RunnerCalls* rc = runner_calls(l);
        rc != nullptr && rc->take_cinematic != nullptr && l.rules != nullptr)
      l.cinematic = rc->take_cinematic(l.rules->rules);  // the world waits while it plays
  }
  if (l.owed > tic) l.owed = 0;  // a stall: the time is dropped, never paid down
  if (n == 0 && l.server != nullptr) l.taps = c.buttons;
  return n;
}

}  // namespace shooters_edge::client
