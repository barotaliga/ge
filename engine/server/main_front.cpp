// A server behind a front (`--scale`, scale_run.hpp): one of its game's range of public
// ports. It is a server like any other; what differs is here: its socket is the front link
// (net/front_link.hpp), its number is in its name, what two servers of one machine cannot share is
// moved apart, and it says once a second who is on it.
//
// WHAT IS MOVED APART, for the second server and on: its TV's port and its web files' port go up
// by one a server, its logs' names end in its number, and what only one of them can do stays with
// the first: the LAN's discovery port, an account service of its own. None asks a router for a
// forward: that is the front's (scale_router.hpp).
//
// ge:summary A server behind a front: its number, what is moved apart, its reports
// ge:keywords server front-link scaling behind-front slot report sv_tvport sv_http_port hostname
// ge:skill net
// ge:test tests/server_scale_run_test.cpp
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>

#include "net/front_link.hpp"
#include "server/main_internal.hpp"

namespace ge::server::main_detail {

void ServerRun::front_settings() {
  const char* told = std::getenv(gn::kFrontEnv);
  if (told == nullptr || *told == '\0' || c.offline || hosted || g_host != nullptr) return;
  auto link = std::make_unique<gn::FrontLink>();
  if (!gn::front_place_read(told, link->place)) {
    say(stderr, "%s: %s in the environment is not a front's address: unset it\n", game.binary,
        gn::kFrontEnv);
    return;
  }
  front = std::move(link);
  const auto set = [this](const char* name, const std::string& value) {
    if (con.cvars().find(name) != nullptr) con.cvars().set(name, value, console::Source::code);
  };
  set("sv_open_port", "0");
  const int slot = front->place.slot;
  if (slot == 1) return;
  const std::string number = std::to_string(slot);
  set("sv_hostname", c.hostname + " #" + number);
  set("con_logfile_name", c.con_logfile_name + "-" + number);
  set("net_log_name", c.net_log_name + "-" + number);
  if (c.tv_port != 0) set("sv_tvport", std::to_string(c.tv_port + slot - 1));
  if (const console::Cvar* web = con.cvars().find("sv_http_port")) {
    const int port = std::atoi(web->value.c_str());
    if (port > 0) set("sv_http_port", std::to_string(port + slot - 1));
  }
  if (c.login.login != 0 && c.login.master.empty()) {
    say(stdout,
        "%s: logins are off on server %d: the accounts are kept by the first one. Set "
        "sv_accountmaster for logins on all of them.\n",
        game.binary, slot);
    set("sv_login", "0");
  }
}

void ServerRun::front_frame() {
  s.node.secret = gn::front_secret(front->place.key);  // the front's challenges are ours
  gn::FrontReport r;
  r.slot = front->place.slot;
  const auto count = [](int64_t of) {
    return static_cast<uint16_t>(std::clamp<int64_t>(of, 0, 0xffff));
  };
  if (s.state != nullptr) {
    r.people =
        count(game.people != nullptr ? game.people(s.state) : gn::node_connected_count(s.node));
    r.bots = game.people != nullptr && game.joined_bots != nullptr
                 ? std::min(count(game.joined_bots(s.state)), r.people)
                 : uint16_t{0};
    r.people = static_cast<uint16_t>(r.people - r.bots);
    r.seated = count(game.seated != nullptr ? game.seated(s.state) : 0);
    r.map = server_map(s);
  }
  r.seats = count(s.config.maxclients);
  // A lobby's match: whoever comes now watches it.
  r.match = s.config.lobby != 0 && r.people > 0 &&
            (s.phase == LobbyPhase::countdown || s.phase == LobbyPhase::match);
  r.watchers = count(tv.on ? server_tv_watching(tv) : 0);
  r.recording = !hand.path.empty();
  const int64_t now_us = std::chrono::duration_cast<std::chrono::microseconds>(
                             std::chrono::steady_clock::now().time_since_epoch())
                             .count();
  if (!gn::front_link_update(*front, r, now_us) && !quit_asked) {
    say(stderr, "%s: the process that holds the port is gone: this server ends\n", game.binary);
    quit_asked = true;
    quit_restart = false;
  }
  for (const std::string& line : front->lines) con.execute(line);
  if (!front->lines.empty()) std::fflush(stdout);
  front->lines.clear();
}

}  // namespace ge::server::main_detail
