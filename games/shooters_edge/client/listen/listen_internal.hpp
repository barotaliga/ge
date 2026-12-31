// What the listen server's files share (listen.cpp and its siblings): the small helpers more than
// one of them calls. Not part of the API: listen.hpp is.
//
// ge:summary The listen server's internal helpers shared by its files
// ge:keywords listen-server internal helpers
// ge:skill shooter quakec
// ge:test tests/shooters_edge_listen_test.cpp
#pragma once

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
#include "shooters_edge/client/listen/host_dedicated.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/server/announce.hpp"
#include "shooters_edge/server/baseline_mod.hpp"
#include "shooters_edge/server/game_module.hpp"

namespace sb = ge::shooterbots;

namespace shooters_edge::client {

namespace pg = ge::quakec;

namespace detail::listen {

// The campaigns the listen plays: the options' own, else the first built game's.
inline const CampaignRow* campaign_row(const ListenOptions& o) {
  return o.campaign != nullptr ? o.campaign : home_campaign();
}

// A line of the window's own (an answer to the player's words): ended, so the next line printed
// (a server's "bot1 entered the game") is not joined onto it.
void say(Listen& l, std::string text);
// `l.opt.port` moved to the first free port from it when another program holds it (said), or 0
// (said: the game is the window's alone) when none of the next ones is free; `what` names the
// game in the line ("host", "coop").
void pick_port(Listen& l, std::string_view what);

// The message bytes of the baseline mod's temporary entities (rules/common_decl.hpp's
// SVC_TEMPENTITY and its TE_ kinds, the multiplayer protocol's layout: a gunshot and blood carry a
// count).
constexpr uint8_t kTempEntity = 23, kExplosion = 3;

// The player's own server lets the easy jump (pm_speedjump) take 0.8 of the best strafe's gain; it
// acts only once he asks for it (cl_speedjump 1). A server.cfg or the console may change it.
constexpr float kListenSpeedJump = 0.8f;

// A match's temporary entity (one multicast's bytes) as an effect the window draws: false for a
// kind it does not draw or bytes cut short. The explosion is Listen::explosions' already.
bool arena_effect(std::span<const uint8_t> b, Effect& e);

// A blast of Quake's kind `code` heard of at `at`: into Listen::explosions, a spawn's burst with
// its kind beside it.
void take_blast(Listen& l, const ge::shooter::Vec3f& at, int code);

// A mod's named effect for the player (pointparticles, trailparticles; the events' `to` holds
// slot 0): a classic name as the classic effect (its temporary entity's bytes read as a match's
// are; an explosion into `explosions`), any other by its name, for the files' effect of it.
void take_named(Listen& l, const sv::NetEvent& ev, bool quake_look = false);

// A sound name's place on the server's sound list (0: not on it).
int sound_index(const sv::RulesCommon& s, const std::string& name);

// A sound the rules started (sound, ambientsound) as the player's client would read it.
void take_sound(Listen& l, const sv::RulesCommon& s, const sv::NetEvent& ev);

// What the client keeps of a map is new: the commands, the counts, the view the server set.
void entered(Listen& l);

// What the rules set off for the player in a frame (slot 0's prints and centre prints, the
// explosions and the match's effects, the blow he took), read before anything routes it. A
// match's prints come routed to him like any client's (ListenHost::print), so `prints` is false.
void take_events(Listen& l, const sv::RulesCommon& s, bool prints = true);

// A voice the match relayed to the player (ListenHost::heard), kept for the window to play.
void host_heard(void* ctx, int talker, int gen, int seq, const std::vector<uint8_t>& data);

// The match server's calls back into the listen (ListenHost::tap, ::print).
void host_tap(void* ctx, const sv::RulesCommon& s);

void host_print(void* ctx, int level, const std::string& text);

// The match server let go (its rules' views into the maps go before the maps do); a campaign's
// door closed.
void close_match(Listen& l);

// The listen caught up with the match server: its rules, room and map now, and a map change it
// made (a lobby's restart into the match, the same map: `restarted`, and true).
bool catch_up(Listen& l);

// A match: the engine's server opened on `opt.game` with the window's program and map, the player
// slot 0, on `opt.port` for others to join (none: a socket that is never read).
int64_t wall_unix_us();

// The logins on a game others join (`opt.login`): `c` takes the accounts they ask, the window's
// own (opened into `l.accounts`, its count printed) or a master's socket. False with `error`.
bool open_logins(Listen& l, ge::server::ServerConfig& c, std::string& error);

bool start_map(Listen& l, std::string& error);

// The campaign host's map loader: the map read ahead when it is the one asked for, else read from
// the search path. The listen keeps it (the spec's models point into it) until the next call.
bool campaign_map(void* ctx, const std::string& name, sv::MapSpec& out, std::string& error);
// The map `name` read into `Listen::next` (`ctx` the Listen), for `campaign_map` to hand over.
bool campaign_read_ahead(void* ctx, const std::string& name, std::string& error);
// The level left while its server still stands (`ctx` the Listen): the lines that put back what the
// options' remix wears no more, for the next map's server, which starts with this one's settings.
void campaign_leaving(void* ctx);

// The campaign's map now playing, as the listen's: the server, its sets, the player's arrival.
void campaign_entered(Listen& l);

bool coop_on(const Listen& l);

// A companion seated now (in a campaign; a single-player one turns cooperative for it); false with
// the line printed when it cannot be.

void close_door(Listen& l);

// The table of the rules running, or nullptr.
const sv::RunnerCalls* runner_calls(const Listen& l);

}  // namespace detail::listen

}  // namespace shooters_edge::client
