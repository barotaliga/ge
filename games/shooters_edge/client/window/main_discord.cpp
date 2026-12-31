// DISCORD IN THE WINDOW: what is being played gathered once a second and handed to
// discord_presence.hpp, what it says printed, and a friend's game chosen in Discord joined, in the
// game it is of: that game opened first when the window plays another.
//
// ge:summary The window's side of Discord: what is played gathered, a friend's game joined
// ge:keywords discord rich-presence wire_discord discord_frame playing_now game-switch main-stages
// ge:skill services shooter
#include <chrono>
#include <cstdint>
#include <string>
#include <utility>

#include "net/portmap.hpp"
#include "server/server.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/window/discord_presence.hpp"
#include "shooters_edge/client/window/main_internal.hpp"

namespace shooters_edge::client::detail::main_window {
namespace {

namespace cl = shooters_edge::client;

cl::Playing playing_now(const MainRun& r) {
  using Doing = cl::Playing::Doing;
  cl::Playing p;
  const ge::classic::content::Profile* game =
      r.menu_host.game_open ? ge::classic::content::find_profile(r.args.profile) : nullptr;
  if (game == nullptr) return p;
  p.id = game->id;
  p.game = game->what;
  const cl::Listen& l = r.early.listen;
  const auto& remote = r.early.remote;
  const cl::Timedemo& watched = r.early.bench;
  // Where the internet reaches a match this computer hosts: the port its router forwards.
  const ge::net::Portmap& pm = r.router.r.pm;
  const bool forwarded = pm.state == ge::net::PortmapState::mapped;
  if (watched.active) {
    if (r.on_title) return p;  // the title's own, behind the menu
    p.doing = r.tv_watch.on ? Doing::broadcast : Doing::demo;
    p.map = watched.demo.state.map;
  } else if (remote.active) {
    if (remote.demo.state.map.empty()) return p;  // still on the way in
    cl::playing_told(p, remote.demo.state);
    p.doing = remote.watch != nullptr ? Doing::broadcast
              : p.mode == "coop"      ? Doing::coop
                                      : Doing::match;
    const bool own = ge::net::private_host(remote.server);
    p.server = !own ? remote.server : remote.own_server && forwarded ? pm.external : p.server;
  } else if (l.match != nullptr && l.map) {
    cl::playing_told(p, ge::server::server_public_status(*l.match), l.opt.player);
    p.doing = Doing::match;
    p.locked = p.locked || !l.opt.password.empty();
    if (forwarded) p.server = pm.external;
  } else if (l.map && l.server != nullptr) {
    const ge::console::Cvar* coop = l.server->cvars.find("coop");
    p.doing = coop != nullptr && coop->on() ? Doing::coop : Doing::single;
    p.map = l.map->name;
    p.title = cl::map_title(l);
    if (l.door != nullptr) {
      p.most = l.opt.maxclients;
      p.players = 1 + (l.door_calls->joined != nullptr ? l.door_calls->joined(l.door) : 0);
      p.locked = !l.opt.password.empty();
      if (forwarded) p.server = pm.external;
    }
  }
  return p;
}

}  // namespace

void wire_discord(MainEarly& early) { early.discord.add_settings(early.console); }

void discord_frame(MainRun& r, int64_t now_us) {
  if (r.measured) return;
  cl::DiscordPresence& discord = r.early.discord;
  if (discord.due(now_us))
    discord.set_playing(playing_now(r), now_us,
                        std::chrono::duration_cast<std::chrono::milliseconds>(
                            std::chrono::system_clock::now().time_since_epoch())
                            .count());
  cl::DiscordPresence::Told told = discord.frame(now_us);
  for (const std::string& line : told.said) r.early.console.print(line);
  // A friend's game: joined at once in the game it is of, else after that game is opened.
  if (told.join)
    join_in_game(r, told.join->game, "connect " + ge::net::to_string(told.join->server));
}

}  // namespace shooters_edge::client::detail::main_window
