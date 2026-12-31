// The listen server's host side (listen.hpp), shared by its files: the server's events and sounds
// taken in, the match closed and caught up, logins opened, a map started, the campaign's maps and
// entry, the door to other players.
//
// ge:summary The listen server's host side: events taken, a map started, the campaign, the door
// ge:keywords listen-server take_events start_map campaign_map open_logins catch_up
// ge:keywords close_door
// ge:skill shooter quakec
// ge:test tests/shooters_edge_listen_test.cpp
#include "prof/zones.hpp"
#include "shooters_edge/client/listen/listen.hpp"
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
#include "shooters_edge/client/module/client_module.hpp"
#if SE_BUILT_Q1
#include "shooters_edge/games/q1/defs/q1_arms.hpp"
#endif
#include "shooters_edge/server/announce.hpp"
#include "shooters_edge/server/baseline_mod.hpp"
#include "shooters_edge/server/game_module.hpp"

namespace sb = ge::shooterbots;
#include "shooters_edge/client/listen/listen_internal.hpp"
#include "shooters_edge/client/remix/remix_live.hpp"

namespace shooters_edge::client {

namespace pg = ge::quakec;

using namespace detail::listen;

namespace detail::listen {

void say(Listen& l, std::string text) {
  if (text.empty() || text.back() != '\n') text += '\n';
  l.prints.push_back(std::move(text));
}

bool arena_effect(std::span<const uint8_t> b, Effect& e) {
  if (b.size() < 2 || b[0] != kTempEntity) return false;
  size_t i = 2;
  const auto coord = [&] {
    const auto raw = static_cast<int16_t>(b[i] | (b[i + 1] << 8));
    i += 2;
    return static_cast<float>(raw) / 8.0f;
  };
  const auto point = [&] {
    const float x = coord(), y = coord();
    return sh::Vec3f{x, y, coord()};
  };
  e.code = b[1];
  size_t body = 6;
  switch (b[1]) {
    case 0:  // a spike, a big spike, the two monsters' spikes
    case 1:
    case 7:
    case 8:
      e.kind = EffectKind::spike;
      e.count = b[1] == 1 ? 2 : 1;
      break;
    case 2:  // a gunshot: its count of pellets
      e.kind = EffectKind::impact;
      body = 7;
      break;
    case 5:  // the beams: an entity and two points
    case 6:
    case 9:
      e.kind = EffectKind::beam;
      body = 14;
      break;
    case 10:
      e.kind = EffectKind::lava;
      break;
    case 11:
      e.kind = EffectKind::teleport;
      break;
    case 12:  // blood: its count; the beam's blood
      e.kind = EffectKind::blood;
      body = 7;
      break;
    case 13:
      e.kind = EffectKind::blood;
      break;
    default:
      return false;
  }
  if (b.size() < 2 + body) return false;
  if (body == 7) e.count = b[i++];
  if (e.kind == EffectKind::beam) {
    e.entity = static_cast<int16_t>(b[i] | (b[i + 1] << 8));
    i += 2;
  }
  e.at = point();
  e.end = e.kind == EffectKind::beam ? point() : e.at;
  return true;
}

void take_blast(Listen& l, const sh::Vec3f& at, int code) {
  l.explosions.push_back(at);
  if (code != kSpawnBlast) return;
  l.explosion_codes.resize(l.explosions.size());
  l.explosion_codes.back() = kSpawnBlast;
}

void take_named(Listen& l, const sv::NetEvent& ev, bool quake_look) {
  if ((ev.to & 1u) == 0) return;
#if SE_BUILT_Q1
  // Quake's own look in any game (Quake's weapons fired whole by Quake II's rules,
  // shooters_edge/games/q1/defs/q1_arms.hpp): its `q1_` name drawn as Quake's temporary entity of
  // that name.
  if (const char* own = ge::classic::q1_look_name(ev.text.c_str()); own != nullptr) {
    if (std::string_view(own) == "lightning2") {  // the shaft: Quake's own bolt, held by its owner
      Effect beam;
      beam.kind = EffectKind::beam;
      beam.code = 6;
      beam.entity = ev.ent;
      beam.at = ev.origin;
      beam.end = {ev.values[0], ev.values[1], ev.values[2]};
      l.effects.push_back(beam);
      return;
    }
    sv::NetEvent quake = ev;
    quake.text = std::string("te_") + own;
    take_named(l, quake, true);
    return;
  }
#endif
  // Another game's shot: the played game's own effect for it, with the word of whose it was.
  if (const auto shot = ge::classic::told_shot(ev.text); shot.end != ge::classic::ShotEnd::none) {
    const size_t effects = l.effects.size(), blasts = l.explosions.size();
    const ClientModule* own = listen_look(l);
    sv::NetEvent stock = ev;
    stock.text = own != nullptr && own->told_own != nullptr ? own->told_own(shot)
                 : shot.end == ge::classic::ShotEnd::wall   ? "te_gunshot"
                 : shot.end == ge::classic::ShotEnd::flesh  ? "te_blood"
                 : shot.end == ge::classic::ShotEnd::spark  ? "te_spike"
                                                            : "te_explosion";
    take_named(l, stock, quake_look);
    const ToldWord word = told_word(shot, {ev.values[0], ev.values[1], ev.values[2]});
    if (l.effects.size() > effects) {
      l.effects.back().told = word;
      l.effects.back().round = word.round;
    }
    if (l.explosions.size() > blasts) {
      l.explosion_told.resize(l.explosions.size());
      l.explosion_told.back() = word;
    }
    return;
  }
  // A game module's own events (its flashes, bursts and specks: client_module.hpp), taken whole
  // by it; and the module whose look the hits and blasts take (its game, or its weapons fired
  // whole by ours).
  Effect e;
  e.code = -1;
  e.name = ev.text;
  for (const ClientModule* m : client_modules())
    if (m->listen_named != nullptr && m->listen_named(l, ev, e)) return;
  const ClientModule* look = quake_look ? nullptr : listen_look(l);
  if (ev.kind == sv::EventKind::trail_effect) {
    e.kind = EffectKind::named_trail;
    e.entity = ev.ent;
    e.at = ev.origin;
    e.end = {ev.values[0], ev.values[1], ev.values[2]};
    l.effects.push_back(std::move(e));
    return;
  }
  if (ev.kind != sv::EventKind::point_effect) return;
  const float n = ev.values[3];  // the times asked for, 1..255 (NaN: once)
  const int count = !(n >= 1) ? 1 : n > 255 ? 255 : static_cast<int>(n);
  // Quake II's names for effects Quake has: its sparks off a wall are a gunshot's hit,
  // its blasts an explosion; the BFG's burst is an explosion and its own green burst too.
  const std::string_view name = ev.text;
  const bool blast = name == "te_bfg_bigexplosion" || name == "te_bfg_explosion" ||
                     name == "te_rocket_explosion" || name == "te_grenade_explosion" ||
                     name == "te_explosion1" || name == "te_explosion2" ||
                     name == "te_plasma_explosion" || name == "te_plain_explosion" ||
                     name == "te_tracker_explosion" || name == "te_nukeblast" ||
                     name == "te_explosion1_big" || name == "te_explosion1_np";
  if (blast) {
    l.explosions.push_back(ev.origin);
    if (look != nullptr) look->listen_blast(l, name, ev.origin);  // its ball, light and specks
  }
  if (blast && name != "te_bfg_bigexplosion") return;
  const bool sparks = name == "te_sparks" || name == "te_bullet_sparks" ||
                      name == "te_screen_sparks" || name == "te_shield_sparks" ||
                      name == "te_laser_sparks" || name == "te_shotgun";
  if (uint8_t kind = 0; sv::qw_temp_entity(sparks                    ? "te_gunshot"
                                           : name == "te_greenblood" ? "te_blood"
                                                                     : ev.text,
                                           kind)) {
    if (kind == kExplosion || kind == kSpawnBlast) {
      take_blast(l, ev.origin, kind);
      if (kind == kSpawnBlast) {  // and what it leaves round it
        Effect left;
        left.kind = EffectKind::explosion;
        left.code = kind;
        left.at = left.end = ev.origin;
        l.effects.push_back(left);
      }
      if (look != nullptr) look->listen_blast(l, {}, ev.origin);  // our rules' plain blast
      return;
    }
    std::vector<uint8_t> b = {kTempEntity, kind};
    if (kind == 2 || kind == 12) b.push_back(static_cast<uint8_t>(count));
    for (float c : {ev.origin.x, ev.origin.y, ev.origin.z})
      sv::encode(b, sv::WriteKind::coord, c, "");
    if (Effect classic; arena_effect(b, classic)) {
      if (look != nullptr) look->listen_puff(ev, classic);  // the module's own specks
      l.effects.push_back(classic);
    }
    return;
  }
  e.kind = EffectKind::named;
  e.at = e.end = ev.origin;
  e.way = {ev.values[0], ev.values[1], ev.values[2]};
  e.count = std::min(count, 64);
  for (const ClientModule* m : client_modules())  // a module's own point effect, by its kind byte
    if (m->listen_point != nullptr && m->listen_point(l, ev, e)) break;
  l.effects.push_back(std::move(e));
}

int sound_index(const sv::RulesCommon& s, const std::string& name) {
  for (size_t i = 1; i < s.sounds.size(); i++)
    if (s.sounds[i] == name) return static_cast<int>(i);
  return 0;
}

void take_sound(Listen& l, const sv::RulesCommon& s, const sv::NetEvent& ev) {
  if (ev.kind == sv::EventKind::ambient) {  // every client hears the level's loops
    DemoStaticSound st;
    st.origin = ev.origin;
    st.sound = sound_index(s, ev.text);
    st.volume = byte_volume(static_cast<int>(ev.values[0]));
    st.attenuation = byte_attenuation(static_cast<int>(ev.values[1]));
    l.static_sounds.push_back(st);
    return;
  }
  if (ev.kind != sv::EventKind::sound || (ev.to & 1u) == 0) return;
  if (ev.ent == 1 && is_footstep(ev.text)) ++l.own_steps;
  if (l.sounds.size() >= kMostListenSounds) return;  // nobody plays them (a test, a stall)
  DemoSound d;
  d.entity = ev.ent;
  d.channel = ev.level;
  d.sound = sound_index(s, ev.text);
  d.volume = byte_volume(static_cast<int>(ev.values[0]));
  d.attenuation = ev.values[1];
  d.origin = ev.origin;
  l.sounds.push_back(d);
}

void entered(Listen& l) {
  l.sequence = 0;
  for (sh::MoveCmd& c : l.cmds) c = {};
  l.frames = 0;
  l.owed = 0;
  l.pending_map.clear();
  l.explosions.clear();
  l.explosion_codes.clear();
  l.explosion_told.clear();
  l.blows.clear();
  l.knocks = {};
  l.own_kick.reset();
  l.own_kick_angles = {};
  l.own_dip = 0;
  l.effects.clear();
  l.entries++;
  l.remix_on = listen_remix_lines(l);
  l.sounds.clear();
  l.voices.clear();
  l.static_sounds.clear();  // the map's load sets its loops off before the first frame
  for (const sv::NetEvent& ev : l.server->out.events)
    if (ev.kind == sv::EventKind::ambient) take_sound(l, *l.server, ev);
  l.server->pending_map.clear();
  if (!l.server->load_note.empty()) say(l, "\n" + l.server->load_note);
  // The view the spawn turned the player to: put in the server leaves it in `angles` with
  // `fixangle` set, and only the end of the next server frame copies it to `v_angle`. Read from
  // `v_angle` alone, the first frames looked along yaw 0, and under the console (autopause runs no
  // server frame) the new map stayed seen that way until the console closed.
  const sh::Edict& me = l.server->sv.edicts[1];
  l.view = me.fixangle ? sh::Vec3f{me.angles.x, me.angles.y, 0} : me.v_angle;
  l.forced = true;
  l.turns_taken = l.server->turns[0].count;
  l.entered_at = l.server->sv.time;
  l.campaign = CampaignView{};
  // The four statistics the program counts in its globals (zeros when it keeps none).
  join_stats(l.campaign, global_named(l, "total_secrets"), global_named(l, "total_monsters"),
             global_named(l, "found_secrets"), global_named(l, "killed_monsters"));
}

void take_events(Listen& l, const sv::RulesCommon& s, bool prints) {
  // Only the events since the last take: a server whose frame does not empty its sink (Quake II's
  // own) still holds the ones taken before.
  const int64_t first = s.out.events_total - static_cast<int64_t>(s.out.events.size());
  if (l.events_sink != &s.out || l.events_taken > s.out.events_total) l.events_taken = first;
  l.events_sink = &s.out;
  const size_t from = static_cast<size_t>(std::max<int64_t>(0, l.events_taken - first));
  l.events_taken = s.out.events_total;
  for (size_t i = from; i < s.out.events.size(); i++) {
    const sv::NetEvent& ev = s.out.events[i];
    take_sound(l, s, ev);
    if (prints && ev.kind == sv::EventKind::print && (ev.to & 1u) != 0)
      listen_print(l, ev.level, ev.text);
    if (ev.kind == sv::EventKind::centerprint && (ev.to & 1u) != 0) l.centres.push_back(ev.text);
    if (ev.kind == sv::EventKind::stuffcmd && (ev.to & 1u) != 0) {
      if (ev.text == "menu_loadgame\n")
        l.load_menu_asked = true;
      else if (ev.text == "bf\n")  // the pickup flash (the program's on every pickup)
        ++l.bonuses;
      else
        l.stuffed.push_back(ev.text);
    }
    if (ev.text == "te_damage_dealt" && (ev.to & 1u) != 0 && ev.values[0] > 0)
      ++l.hits;  // a blow he dealt: the hit marker (cl_hit_markers), as a server reports it
    if (ev.kind == sv::EventKind::aim_bend && (ev.to & 1u) != 0)
      sh::aim_turn_bent(l.aim_turn, ev.ent);
    // The baseline mod's explosion: its temporary-entity message's first two bytes.
    if (ev.kind == sv::EventKind::multicast && ev.bytes.size() >= 2 && ev.bytes[0] == kTempEntity &&
        ev.bytes[1] == kExplosion)
      l.explosions.push_back(ev.origin);
    else if (Effect e;
             !l.campaign_host && ev.kind == sv::EventKind::multicast && arena_effect(ev.bytes, e))
      l.effects.push_back(e);
    else if (!l.campaign_host)
      take_named(l, ev);
  }
  if (const sv::ClientBlow& b = s.clients[0].blow; b.hit)
    l.blows.push_back({b.armor, b.blood, b.from});
  // A game module's world, once a rules frame (its items' glow, its pads' specks).
  if (const ClientModule* m = listen_module(l); m != nullptr && m->listen_frame_fx != nullptr)
    m->listen_frame_fx(l, s);
}

void host_heard(void* ctx, int talker, int gen, int seq, const std::vector<uint8_t>& data) {
  Listen& l = *static_cast<Listen*>(ctx);
  if (l.voices.size() >= kMostListenSounds) return;  // nobody plays them (a test, a stall)
  l.voices.push_back({talker, gen, seq, data});
}

void host_tap(void* ctx, const sv::RulesCommon& s) {
  take_events(*static_cast<Listen*>(ctx), s, false);
}

void host_print(void* ctx, int level, const std::string& text) {
  listen_print(*static_cast<Listen*>(ctx), level, text);
}

void close_match(Listen& l) {
  close_door(l);
  l.rules = nullptr;
  l.server = nullptr;
  l.room = nullptr;
  l.match.reset();
  l.host.reset();
  if (l.accounts) ge::server::server_accounts_close(*l.accounts);
  l.accounts.reset();
  if (l.port) ge::net::close_transport(*l.port);
  l.port.reset();
}

bool catch_up(Listen& l) {
  ListenHost& h = *l.host;
  h.ctx = &l;
  l.rules = h.rules;
  l.server = h.rules != nullptr ? h.rules->common : nullptr;
  l.room = h.room;
  if (!h.asked.empty()) {
    l.pending_map = h.asked;
    h.asked.clear();
  }
  if (h.changes == l.changes) return false;
  l.changes = h.changes;
  const bool same = l.map && h.map && l.map->name == h.map->name;
  l.map = h.map;
  if (same) l.restarted = true;
  return same;
}

int64_t wall_unix_us() {
  return static_cast<int64_t>(std::chrono::duration_cast<std::chrono::microseconds>(
                                  std::chrono::system_clock::now().time_since_epoch())
                                  .count());
}

bool open_logins(Listen& l, ge::server::ServerConfig& c, std::string& error) {
  c.login = l.opt.login;
  c.unix_us = l.opt.unix_us != nullptr ? l.opt.unix_us : wall_unix_us;
  if (l.opt.accounts != nullptr) {
    c.accounts = l.opt.accounts;
    return true;
  }
  if (c.login.login == 0 && c.login.master.empty()) return true;
  l.accounts = std::make_unique<ge::server::ServerAccounts>();
  std::string said;
  if (!ge::server::server_accounts_open(*l.accounts, c, l.opt.accounts_dir, c.unix_us, said,
                                        error)) {
    l.accounts.reset();
    return false;
  }
  if (l.accounts->hosted)
    say(l, "This game keeps its own player accounts (" +
               std::to_string(l.accounts->host.svc.store.accounts.size()) + " registered).");
  return true;
}

void pick_port(Listen& l, std::string_view what) {
  if (l.opt.port <= 0 || l.opt.transport != nullptr) return;
  const int wanted = l.opt.port, port = free_port(wanted);
  if (port == wanted) return;
  if (port == 0) {
    say(l, std::string(what) + ": ports " + std::to_string(wanted) + " to " +
               std::to_string(wanted + kPortTries - 1) +
               " are taken by other programs on this computer, so you play alone. Close them, or "
               "set sv_port to a free one.");
  } else {
    say(l, std::string(what) + ": port " + std::to_string(wanted) +
               " is taken by another program on this computer, so others join on port " +
               std::to_string(port) + ".");
  }
  l.opt.port = port;
}

bool start_map(Listen& l, std::string& error) {
  close_match(l);
  l.before_remix.clear();
  if (l.opt.game == nullptr) {
    error = "the game is built wrong: it has no server game for the match";
    return false;
  }
  auto h = std::make_unique<ListenHost>();
  h->progs = l.progs;
  h->module = l.opt.module != nullptr && !l.opt.module->empty() ? l.opt.module : nullptr;
  if (h->module == nullptr && l.opt.pack_rules && l.opt.pack_module != nullptr &&
      !l.opt.pack_module->empty())
    h->module = l.opt.pack_module;  // `sv_packrules 1`: the mission pack's own rules
  if (l.opt.native_library != nullptr) h->native_library = *l.opt.native_library;
  h->map = l.map;
  h->files = l.opt.files;
  h->load = std::move(l.load);  // a Quake II's save the first map loads
  h->load_name = l.load_name;
  h->lines = l.opt.item_names;
  h->worn = l.opt.arsenal;
  h->worn_over = l.opt.over_mod;
  h->worn_info = l.opt.remix_info;
  // A mod's module sets its own weapons and physics: classic remix's lines for them
  // (`worn_lines`: cr_items, cr_physics) are left out, the mod's boundaries standing, but for
  // those `cr_over_mods` sets over them (`over_mod`, below).
  if (h->module == nullptr && h->native_library.empty())
    h->lines.insert(h->lines.end(), l.opt.arsenal.begin(), l.opt.arsenal.end());
  h->lines.push_back("sv_rjump 1");  // the window's own server offers the rocket jump helpers
  h->lines.push_back("sv_rrjump 1");
  h->lines.insert(h->lines.end(), l.opt.console.begin(), l.opt.console.end());
  if (h->module != nullptr || !h->native_library.empty())  // `cr_over_mods`: over the mod's own
    h->lines.insert(h->lines.end(), l.opt.over_mod.begin(), l.opt.over_mod.end());
  h->lines.insert(h->lines.end(), l.opt.remix_info.begin(), l.opt.remix_info.end());
  // A lobby is a match's: a single-player or coop game (`deathmatch 0`) starts with the map, its
  // monsters in it, whatever `sv_lobby` says.
  const bool lobby = l.opt.lobby && !wants_campaign(l.opt);
  h->lobby = lobby;
  h->lobby_settings = l.opt.lobby_settings;
  h->guest_bots = l.opt.guest_bots;
  h->guest_bots_dir = l.opt.guest_bots_dir;
  h->player = l.opt.player;
  h->speedjump = kListenSpeedJump;
  h->tap = host_tap;
  h->print = host_print;
  h->heard = host_heard;
  h->ctx = &l;
  pick_port(l, "host");  // a port another program holds passed over, never a refusal to start
  ge::server::ServerConfig c;
  c.hostname = l.opt.hostname;
  c.map = l.map->name;
  c.seed = l.opt.seed;
  c.maxclients = l.opt.maxclients;
  c.password = l.opt.password;
  // Listed by the masters and the rendezvous only while others may join (alone: by nobody).
  if (l.opt.port > 0 || l.opt.transport != nullptr) {
    c.masters = l.opt.masters;
    c.rendezvous = l.opt.rendezvous;  // registered and listed there (sv_visibility)
    c.visibility = l.opt.visibility;
  } else {
    c.masters.clear();
  }
  // The bots beside the player in a match (a campaign's companions are `companions`), as many as
  // the slots after the player's hold.
  c.bots = wants_campaign(l.opt) ? 0 : std::clamp(l.opt.bots, 0, std::max(0, c.maxclients - 1));
  l.bots_due = 0;
  // The window starts them as sebot children, unless classic remix's `cr_bots` names another
  // game's own bots: the server seats those as guests (bots/bot_guest.hpp).
  if (c.bots > 0 && l.opt.guest_bots.empty()) {
    l.bots_due = c.bots;
    c.bots = 0;
  }
  c.lobby = lobby ? 1 : 0;
  c.port = l.opt.port;
  // A hub on this machine asks the hosted match by hand (engine/hub/config.hpp's `hub_servers
  // local`): the match server is let go before its socket (close_match).
  c.answer_status = l.opt.port > 0 && l.opt.transport == nullptr;
  if (l.opt.voice) c.rules.emplace("sv_voip", "1");
  c.host = h.get();
  auto port = std::make_unique<ge::net::Transport>();
  if (l.opt.port > 0 && l.opt.transport == nullptr) {
    const auto at = static_cast<uint16_t>(l.opt.port);
    if (!ge::net::open_udp_transport(*port, ge::net::ipv4(0, 0, 0, 0, at), &error)) {
      error = "the match's port " + std::to_string(l.opt.port) + " did not open: " + error +
              ". Pick another port, or 0 to play alone.";
      return false;
    }
  }
  // A match the window plays alone with bots of its own: their loopback port again (none opened:
  // they wait in vain and leave with the window, `listen_bot_port` opens one at the next addbot).
  if (l.opt.port <= 0 && l.opt.transport == nullptr && l.bot_port > 0 &&
      !ge::net::open_udp_transport(
          *port, ge::net::ipv4(127, 0, 0, 1, static_cast<uint16_t>(l.bot_port)), nullptr))
    l.bot_port = 0;
  if ((l.opt.port > 0 || l.opt.transport != nullptr) && !open_logins(l, c, error)) {
    if (l.opt.transport == nullptr) ge::net::close_transport(*port);
    return false;
  }
  auto server = std::make_unique<ge::server::Server>();
  l.host = std::move(h);
  l.port = std::move(port);
  ge::net::Transport* socket = l.opt.transport != nullptr ? l.opt.transport : l.port.get();
  if (!ge::server::server_open(*server, *l.opt.game, c, socket, nullptr, error)) {
    error = "the map " + l.map->name + " did not load: " + error;
    close_match(l);
    return false;
  }
  l.match = std::move(server);
  l.changes = l.host->changes;
  catch_up(l);
  entered(l);
  return true;
}

bool campaign_read_ahead(void* ctx, const std::string& name, std::string& error) {
  Listen& l = *static_cast<Listen*>(ctx);
  if (l.next && l.next->name == name) return true;  // read already, or handed over
  // Through classic remix (its monsters `cr_monsters`'s) as the console's `map` reads it, the
  // cr_ settings changed during the last map taken first.
  if (l.opt.before_map) l.opt.before_map();
  if (l.opt.files == nullptr) {
    error = "the game is built wrong: it has no files to read maps/" + name + ".bsp from";
    return false;
  }
  std::string said;
  l.next = load_remixed_map(*l.opt.files, name, l.opt.remix, error, &said);
  if (!l.next) return false;
  l.next_files = l.opt.files;  // its models are sized from the files it is read from
  if (!said.empty()) say(l, said);
  return true;
}

void campaign_leaving(void* ctx) {
  Listen& l = *static_cast<Listen*>(ctx);
  l.remix_moves = listen_remix_moves(l);
}

bool campaign_map(void* ctx, const std::string& name, sv::MapSpec& out, std::string& error) {
  Listen& l = *static_cast<Listen*>(ctx);
  if (!campaign_read_ahead(ctx, name, error)) return false;
  std::unique_ptr<LoadedMap> m = std::move(l.next);
  // Null keeps the campaign's: a map handed over read (`listen_start`) is of the same files.
  const SearchPath* files = std::exchange(l.next_files, nullptr);
  // The program the window has for the campaign now (classic remix's `remix_campaign`): the next
  // map's server runs it, the players' parms carried into it as into any map.
  const pg::Progs* program = campaign_program(l.opt);
  if (l.campaign_host && program != nullptr && program != l.campaign_host->program())
    l.progs = program;
  else
    program = nullptr;
  // The weapon and armour rows as the window has them now (`cr_items` may have changed during the
  // last map): the next map's rules fire what its hand shows. Its server starts with the last
  // one's settings, so what is worn no more (another game's health and ammunition) is put back.
  if (l.campaign_host) {
    std::vector<std::string> every = std::exchange(l.remix_moves, {});
    every.insert(every.end(), l.opt.arsenal.begin(), l.opt.arsenal.end());
    every.insert(every.end(), l.opt.remix_info.begin(), l.opt.remix_info.end());
    l.campaign_host->next_map(program, std::move(every), files);
  }
  l.map = std::move(m);
  out = l.map->spec;
  l.map_changed = true;
  return true;
}

void campaign_entered(Listen& l) {
  l.rules = &l.campaign_host->rules();
  l.server = l.rules->common;
  l.maps_started = l.campaign_host->maps_started();
  if (l.map->from_file) sv::use_map_sets(*l.server, l.map->bsp);
  entered(l);
  // The console's banner for the level: a rule and its title (the window keeps a line that starts
  // with a blank one out of the HUD's feed).
  say(l, "\n" + std::string(38, '-') + "\n\n" + map_title(l) + "\n");
}

bool coop_on(const Listen& l) {
  const ge::console::Cvar* v = l.server ? l.server->cvars.find("coop") : nullptr;
  return v != nullptr && v->on();
}

void close_door(Listen& l) {
  if (l.door == nullptr) return;
  l.door_calls->close(l.door);
  l.door = nullptr;
  if (l.accounts) ge::server::server_accounts_close(*l.accounts);
  l.accounts.reset();
}

const sv::RunnerCalls* runner_calls(const Listen& l) {
  return l.rules != nullptr ? l.rules->calls : nullptr;
}

}  // namespace detail::listen

std::string listen_stuffed(Listen& l) {
  std::string text;
  for (const std::string& piece : std::exchange(l.stuffed, {})) text += piece;
  return text;
}

}  // namespace shooters_edge::client
