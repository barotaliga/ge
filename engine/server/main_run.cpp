// One dedicated server's run, defined: its sockets, accounts, match and recordings opened, the
// recordings' and the demo master's steps, and the commands its console has while it runs (`mod`,
// `serverrecord`, `serverstop`, `version`, `quit`, `recycle`, `net_restart`, `showip`, the rates).
//
// ge:summary One dedicated server's run: opening, the recordings and the run-time commands
// ge:keywords server-run open sockets autorecord demo-master serverrecord quit recycle net_restart
// ge:keywords showip mod-switch manual
// ge:skill net
// ge:test tests/server_core_test.cpp
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "console/commands_file.hpp"
#include "core/num.hpp"
#include "loop/game_speed.hpp"
#include "net/address.hpp"
#include "net/net_commands.hpp"
#include "net/packet_log.hpp"
#include "net/rates.hpp"
#include "net/udp_socket.hpp"
#include "server/accounts.hpp"
#include "server/admin.hpp"
#include "server/autorecord.hpp"
#include "server/console_log.hpp"
#include "server/demo_folder.hpp"
#include "server/demo_master.hpp"
#include "server/error_storm.hpp"
#include "server/hand_record.hpp"
#include "server/macros.hpp"
#include "server/main_internal.hpp"
#include "server/net_restart.hpp"
#include "server/pace.hpp"
#include "server/pov_record.hpp"
#include "server/record.hpp"
#include "server/router.hpp"
#include "server/spectators.hpp"
#include "server/terminal.hpp"

namespace ge::server::main_detail {

int ServerRun::open() {
  game_dir = kept_dir(c, game.base_dir);
  if (!c.keep.empty()) {  // a folder of ours, made by the first server that writes in it
    std::error_code ec;
    std::filesystem::create_directories(game_dir, ec);
    if (ec)
      say(stderr,
          "%s: cannot make %s: %s. Nothing this server writes will be kept; name a folder you can "
          "write with --keep.\n",
          game.binary, game_dir.string().c_str(), ec.message().c_str());
  }
  front_settings();
  c.answer_status = true;  // the process's socket outlives every server it opens: hubs may ask
  if (!c.offline) {
    gn::Address bind;
    const std::string where = (c.ip.empty() ? "0.0.0.0" : c.ip) + ":" + std::to_string(c.port);
    if (!gn::parse_address(where, bind)) {
      say(stderr, "%s: net_ip '%s' is not an IPv4 or IPv6 address\n", game.binary, c.ip.c_str());
      return 1;
    }
    if (front != nullptr) {
      gn::Address near;
      gn::parse_address("127.0.0.1:0", near);
      if (!gn::open_udp_transport(front->link, near, &error) ||
          !gn::open_pipe_transport(sock, gn::front_link_pipe(*front))) {
        say(stderr, "%s: cannot open a socket to the process that holds the port: %s\n",
            game.binary, error.c_str());
        return 1;
      }
      sock.local = bind;  // what the players reach it at
    } else if (!gn::open_udp_transport(sock, bind, &error)) {
      say(stderr,
          "%s: cannot listen on %s: %s. Pick another --port, or use --offline to run "
          "without a socket.\n",
          game.binary, where.c_str(), error.c_str());
      return 1;
    }
    std::string said6;
    open_ipv6(sock, c.ipv6, c.ip6, c.port, said6);
    if (!said6.empty()) say(stderr, "%s: %s", game.binary, said6.c_str());
    // One LAN discovery port for the machine: a host of several servers gives it to its first.
    if (game.discovery_port && (g_host == nullptr || g_index == 0) &&
        (front == nullptr || front->place.slot == 1)) {
      gn::Address disc = bind;
      disc.port = game.discovery_port;
      std::string why;
      have_lan = gn::open_udp_transport(lan, disc, &why);
      if (!have_lan)
        say(stderr,
            "%s: the LAN's discovery port %u is taken (%s): the LAN will not list this "
            "server (pings still answer); is another server running on this machine?\n",
            game.binary, static_cast<unsigned>(game.discovery_port), why.c_str());
    }
  }
  // The info names the map being played, wherever the rotation or a vote has taken the server.
  if (console::Cvar* map = con.cvars().find("sv_map"))
    map->info_now = [this] { return s.state != nullptr ? server_map(s) : c.map; };
  if (!c.offline) {
    std::string said;
    if (!server_accounts_open(accounts, c, game_dir.string(), wall_unix_us, said, error)) {
      say(stderr, "%s: %s\n", game.binary, error.c_str());
      close_all();
      return 1;
    }
    if (!said.empty()) say(stdout, "%s: %s\n", game.binary, said.c_str());
  }
  s.features = &features;
  sync_created(con, c, game, nullptr);
  c.admin_info = [&settings = con] {
    std::string out;
    const std::string all = settings.cvars().info_string(console::kServerInfo);
    size_t at = 0;
    while (at < all.size()) {  // each pair kept when `sets` made it
      const size_t k = all.find('\\', at + 1), v = all.find('\\', k + 1);
      const std::string key = all.substr(at + 1, k - at - 1);
      const console::Cvar* cv = settings.cvars().find(key);
      if (cv != nullptr && (cv->flags & console::kCreated) != 0)
        out += all.substr(at, (v == std::string::npos ? all.size() : v) - at);
      at = v == std::string::npos ? all.size() : v;
    }
    return out;
  };
  if (!server_open(s, game, c, c.offline ? nullptr : &sock, have_lan ? &lan : nullptr, error)) {
    say(stderr, "%s: %s\n", game.binary, error.c_str());
    // The manual needs the console, not a match: a machine with no game's files still writes it,
    // less what the game registers only once its map is up.
    if (c.manual.empty()) {
      close_all();
      return 1;
    }
  }
  // A console line the server does not know goes to the game (its rules' own `map`, a mod's
  // words), while there is one; the words it declares are registered (add_game_words).
  if (game.console != nullptr) {
    con.set_unknown([this](const console::Args& a) {
      return s.state != nullptr && game.console(s.state, a.raw);
    });
    add_game_words(con, game, [this](const std::string& line) {
      return s.state == nullptr            ? GameWordRun::no_game
             : game.console(s.state, line) ? GameWordRun::taken
                                           : GameWordRun::refused;
    });
  }
  if (game.rule_now != nullptr)
    con.set_answer_note([this](const console::Cvar& v) { return rule_note(game, s.state, v); });
  add_command_names(con, game);  // the game's spellings of the core's commands (cvar_restart)
  want_tv = c.tv_port != 0 && !c.offline;
  if (!c.record.empty()) {
    rec_out.open(c.record, std::ios::binary);
    if (!rec_out) {
      say(stderr, "%s: cannot record to %s: the file cannot be made; check the directory\n",
          game.binary, c.record.c_str());
      server_close(s);
      close_all();
      return 1;
    }
  }
  if (want_tv) {
    gn::Address at;
    const std::string where = (c.ip.empty() ? "0.0.0.0" : c.ip) + ":" + std::to_string(c.tv_port);
    if (!gn::parse_address(where, at) || !gn::open_udp_transport(tv_sock, at, &error)) {
      say(stderr, "%s: the TV cannot listen on %s: %s. Pick another sv_tvport, or 0 for no TV.\n",
          game.binary, where.c_str(), error.c_str());
      server_close(s);
      close_all();
      return 1;
    }
  }
  if (!c.record.empty() || want_tv) {
    if (!record_begin(rec, s, error)) {
      say(stderr, "%s: cannot %s: %s\n", game.binary,
          c.record.empty() ? "serve the TV" : ("record to " + c.record).c_str(), error.c_str());
      tv_off();
      server_close(s);
      close_all();
      return 1;
    }
    if (want_tv) {
      tv_open();
      say(stdout, "tv: spectators on %s, %g s behind the match\n",
          gn::to_string(tv_sock.local).c_str(), c.tv_delay_s);
    }
    rec_write();
  }
  // SENT TO A DEMO MASTER (demo_master.hpp): with sv_demo_master, each finished recording goes to
  return -1;
}

void ServerRun::close_all() {
  router_keep_end(router, router_now);  // the forward taken down, a second at most
  server_accounts_close(accounts);
  if (have_lan) gn::close_transport(lan);
  if (!c.offline) gn::close_transport(sock);
  if (front != nullptr) gn::close_transport(front->link);
}

void ServerRun::rec_write() {
  const std::span<const uint8_t> fresh = record_fresh(rec);
  if (rec_out.is_open())
    rec_out.write(reinterpret_cast<const char*>(fresh.data()),
                  static_cast<std::streamsize>(fresh.size()));
  if (tv.on && !server_tv_frame(tv, fresh, s.now_us) && !tv.error.empty()) {
    say(stderr, "%s: the TV stopped: %s\n", game.binary, tv.error.c_str());
    tv.error = "said";  // once
  }
}

void ServerRun::tv_open() {
  server_tv_open(tv, s, tv_sock);
  std::string why;
  if (!server_tv_browsers(tv, tv_sock.local, why))
    say(stderr,
        "%s: the TV takes no browsers: %s. Free that TCP port, or pick another sv_tvport.\n",
        game.binary, why.c_str());
}

void ServerRun::tv_off() {
  if (!want_tv) return;
  server_tv_close(tv, s.now_us);
  gn::close_transport(tv_sock);
}

void ServerRun::master_say() {
  for (const std::string& line : master_lines) say(stdout, "%s\n", line.c_str());
  if (!master_lines.empty()) std::fflush(stdout);
  master_lines.clear();
}

void ServerRun::master_keep(const std::string& path) {
  demo_master_set(demo_master, c.demo_master, game_dir, master_lines);
  demo_master_add(demo_master, path, master_lines);
  master_say();
}

void ServerRun::match_write() {
  const std::span<const uint8_t> fresh = record_fresh(matches.rec);
  match_out.write(reinterpret_cast<const char*>(fresh.data()),
                  static_cast<std::streamsize>(fresh.size()));
}

void ServerRun::match_done() {
  match_write();
  match_out.close();
  if (!match_out)
    say(stderr, "%s: the match's recording %s was cut short: check the disk\n", game.binary,
        match_path.c_str());
  else
    say(stdout, "autorecord: %s (%zu bytes, %.0f s)\n", match_path.c_str(),
        matches.rec.bytes.size(), static_cast<double>(s.now_us - matches.started_us) / 1e6);
  if (match_out && game.recorded != nullptr && s.state != nullptr)
    if (const std::string line = game.recorded(s.state, c, match_path); !line.empty())
      say(stdout, "%s\n", line.c_str());
  if (match_out) master_keep(match_path);
  if (!match_out || c.autorecord != 1) return;
  // A clan fight kept together: the same line-up as the last match joins its series.
  const net::MatchReport* r = matches.rec.summarised ? &s.reports.back() : nullptr;
  std::string said, why;
  if (!series_keep(lineups, match_path, r ? match_lineup(*r) : "", r ? match_lineup_title(*r) : "",
                   wall_unix_us(), said, why))
    say(stderr, "%s: sv_autorecord: %s; the match stays in its own file\n", game.binary,
        why.c_str());
  else if (!said.empty())
    say(stdout, "%s\n", said.c_str());
}

void ServerRun::match_frame() {
  if (c.autorecord == 0) return;
  std::string why;
  switch (match_record_frame(matches, s, why)) {
    case MatchRecord::started: {
      // The recordings' folder, its cap and the name's prefix and suffix (demo_folder.hpp).
      const DemoFolder folder = demo_folder(s.config);
      std::filesystem::path dir;
      std::string room;
      if (!demo_dir(game_dir, folder, dir, room)) {
        say(stderr, "%s: sv_autorecord: %s\n", game.binary, room.c_str());
        match_record_stop(matches, s);
        return;
      }
      std::error_code ec;
      std::filesystem::create_directories(dir, ec);
      if (!demo_room(dir, folder, room)) {
        say(stderr, "%s: sv_autorecord: %s\n", game.binary, room.c_str());
        match_record_stop(matches, s);
        return;
      }
      if (!room.empty()) say(stdout, "autorecord: %s\n", room.c_str());
      const std::string map = server_map(s);  // the map played now, not the one started on
      // demo_name_multiview filled from the match, told in the server's local time, the first
      // free name (a series made of it later takes .geds).
      const int64_t now_s = wall_unix_us() / 1000000;
      const std::string stem =
          demo_name(folder, match_record_stem(s, now_s, replay::local_utc_offset(now_s)));
      match_path = (dir / (replay::free_demo_name(dir, stem, {".ged", ".geds"}) + ".ged")).string();
      match_out.open(match_path, std::ios::binary);
      if (!match_out) {
        say(stderr, "%s: cannot record the match to %s: check the directory\n", game.binary,
            match_path.c_str());
        match_record_stop(matches, s);
        return;
      }
      match_write();
      say(stdout, "autorecord: the match on %s, recording to %s\n", map.c_str(),
          match_path.c_str());
      return;
    }
    case MatchRecord::recording:
      match_write();
      if (demo_full(demo_folder(s.config), matches.rec.bytes.size())) {  // sv_demo_maxsize
        say(stdout, "autorecord: %s passed sv_demo_maxsize; the recording ends here\n",
            match_path.c_str());
        if (match_record_stop(matches, s)) match_done();
      }
      return;
    case MatchRecord::finished:
      match_done();
      return;
    case MatchRecord::failed:
      say(stderr, "%s: sv_autorecord: %s\n", game.binary, why.c_str());
      return;
    case MatchRecord::none:
      return;
  }
}

void ServerRun::match_stop() {
  if (match_record_stop(matches, s) && match_out.is_open()) match_done();
}

bool ServerRun::hand_end(std::string& said) {
  const std::string path = hand.path;
  const bool ended = hand_record_stop(hand, s, said);
  if (ended && said.find(" kept (") != std::string::npos) master_keep(path);
  return ended;
}

void ServerRun::ask_quit(const console::Args& a, bool restart) {
  quit_asked = true;
  quit_restart = restart;
  quit_reason.clear();
  for (size_t i = 1; i < a.size(); i++) quit_reason += (i > 1 ? " " : "") + a.words[i];
}

void ServerRun::hand_stop() {
  std::string said;
  if (hand_end(said)) say(stdout, "%s\n", said.c_str());
}

void ServerRun::close_recordings() {
  match_stop();
  hand_stop();
  if (rec.open) record_finish(rec, s);
  rec_write();
}

void ServerRun::add_commands() {
  // THE CONSOLE AT RUN TIME: `mod` asks for a switch, made between frames (the layers are read
  // again outside the console's own run).
  con.add_command(
      "mod",
      "mod NAME[,NAME]: Switches the mods, the lowest first; mod - plays the base game alone. The "
      "match restarts under their settings.",
      [&](console::Console& cn, const console::Args& a) {
        if (a.size() < 2) {
          cn.print(cfg.mods.empty() ? "mods: none, the base game alone"
                                    : "mods: " + joined(cfg.mods));
          return;
        }
        std::vector<std::string> want;
        for (size_t i = 1; i < a.size(); i++)
          if (a[i] != "-")
            for (std::string& m : split_commas(a[i])) want.push_back(std::move(m));
        for (const std::string& m : want) {
          if (m.find("..") != std::string::npos || m.find_first_of("/\\:") != std::string::npos) {
            cn.print("mod: '" + m + "' is not a mod's folder name; give the folder's name alone");
            return;
          }
        }
        asked = std::move(want);
        switch_asked = true;
      });
  con.set_command_related("mod", "mods fs_restart");
  // `serverrecord <name>` and `serverstop` (hand_record.hpp): the operator's own recording.
  // The operator's recording ended; a kept one goes to the demo master too.
  con.add_command(
      "serverrecord",
      "serverrecord NAME: Records the match from now, every player's part, to a file in the "
      "recordings folder. serverstop ends it.",
      [&](console::Console& cn, const console::Args& a) {
        std::string said;
        const DemoFolder folder = demo_folder(s.config);
        std::filesystem::path dir;
        if (a.size() < 2) {
          said = "serverrecord: name the file (serverrecord NAME)";
        } else if (demo_dir(game_dir, folder, dir, said)) {
          std::error_code ec;
          std::filesystem::create_directories(dir, ec);
          std::string room;
          if (!demo_room(dir, folder, room)) {
            said = "serverrecord: " + room;
          } else {
            if (!room.empty()) cn.print("serverrecord: " + room);
            hand_record_start(hand, s, dir, demo_name(folder, a[1]), said);
          }
        } else {
          said = "serverrecord: " + said;
        }
        cn.print(said);
      });
  con.set_command_related("serverrecord", "serverstop");
  con.add_command("serverstop", "serverstop: Ends the recording serverrecord began.",
                  [&](console::Console& cn, const console::Args&) {
                    std::string said;
                    hand_end(said);
                    cn.print(said);
                  });
  con.set_command_related("serverstop", "serverrecord");
  // `version`: the game's own build version.
  con.add_command(
      "version", "version: the server's version",
      [this](console::Console& cn, const console::Args&) {
        cn.print(std::string("Version ") + (*game.version_text ? game.version_text : "unknown"));
      });
  // `quit [reason]`: the server ends after this frame, as at the end of its time: every player
  // told by the game as it closes (a classic server's "server shutdown"), the masters too.
  // `recycle [reason]` ends it the same way but tells the players to come back: whatever keeps
  // the process running (a script, a service) starts it again. Both exit with success.
  con.add_command("quit", "quit [reason]: end the server; every player is told and dropped",
                  [&](console::Console&, const console::Args& a) { ask_quit(a, false); });
  con.set_command_related("quit", "recycle");
  // `dns` and `net_stats` over the server's socket; `$net_uprate` and `$net_dnrate`, the bytes a
  // second it sent and received over the last three seconds.
  gn::add_net_commands(con, [&]() -> const gn::Transport* { return c.offline ? nullptr : &sock; });
  con.add_macro(
      "net_uprate", [&] { return std::to_string(static_cast<int64_t>(rates.sent_bytes)); },
      console::MacroKind::plain, "The bytes the server sent in the last second.");
  con.add_macro(
      "net_dnrate", [&] { return std::to_string(static_cast<int64_t>(rates.received_bytes)); },
      console::MacroKind::plain, "The bytes the server received in the last second.");
  // `$com_maplist`: the maps the game finds, by name ignoring case, each once, by single spaces.
  con.add_macro(
      "com_maplist",
      [&] {
        std::vector<std::string> maps;
        if (game.maps != nullptr && s.state != nullptr) game.maps(s.state, maps);
        return server_map_list(maps);
      },
      console::MacroKind::plain, "Every map the server's files hold, by name, a space between.");
  // `net_restart`: the server's socket closed and opened again on net_ip and net_port, a value
  // waiting on either (latched) taken now; when that cannot be had, the last port that opened.
  con.add_command("net_restart",
                  "net_restart: open the server's socket again on net_ip and net_port",
                  [&](console::Console& cn, const console::Args&) {
                    if (c.offline) return;
                    if (front != nullptr) {
                      cn.print(
                          "net_restart: this server shares its port; change the port in "
                          "scaling.cfg");
                      return;
                    }
                    for (const char* name : {"net_ip", "net_port", "net_ip6", "net_ipv6"}) {
                      console::Cvar* v = con.cvars().find(name);
                      if (v == nullptr || !v->has_latched) continue;
                      const std::string to = v->latched;
                      con.cvars().set(*v, to, console::Source::code);
                      v->has_latched = false;
                      v->latched.clear();
                    }
                    int port = c.port;
                    std::string said;
                    const bool open = net_restart(sock, c.ip, port, good_ip, good_port, said);
                    if (open) open_ipv6(sock, c.ipv6, c.ip6, port, said);
                    if (port != c.port)
                      if (console::Cvar* v = con.cvars().find("net_port"))
                        con.cvars().set(*v, std::to_string(port), console::Source::code);
                    c.port = port;
                    if (!said.empty()) cn.print(said.substr(0, said.size() - 1));
                    if (!open) return;
                    good_ip = c.ip;
                    good_port = c.port;
                    if (game.reopened != nullptr && s.state != nullptr)
                      game.reopened(s.state, sock);
                  });
  // `showip`: this machine's name and addresses, then the sockets the server listens on.
  con.add_command(
      "showip", "showip: this machine's addresses and the sockets the server listens on",
      [&](console::Console& cn, const console::Args&) {
        std::string name, canonical, why;
        std::vector<gn::HostAddress> addresses;
        if (!gn::host_addresses(name, canonical, addresses, true, &why)) {
          cn.print(why);
          return;
        }
        std::vector<std::pair<std::string, gn::Address>> sockets;
        const auto udp = [](const gn::Address& a) {
          return std::string(a.family == gn::Family::ipv6 ? "Server UDP6" : "Server UDP");
        };
        if (!c.offline) sockets.emplace_back(udp(sock.local), sock.local);
        if (!c.offline && sock.udp6.handle != -1)
          sockets.emplace_back("Server UDP6", sock.udp6.local);
        if (tv_sock.kind != gn::TransportKind::none) sockets.emplace_back("TV UDP", tv_sock.local);
        if (game.sockets != nullptr && s.state != nullptr) game.sockets(s.state, sockets);
        std::string text = gn::showip_text(canonical, addresses, sockets);
        if (!text.empty() && text.back() == '\n') text.pop_back();
        cn.print(text);
      });
  con.set_command_related("showip", "net_port dns");
  con.add_command("recycle",
                  "recycle [reason]: end the server and tell every player to reconnect; whatever "
                  "keeps it running starts it again",
                  [&](console::Console&, const console::Args& a) { ask_quit(a, true); });
  con.set_command_related("recycle", "quit");
}

int ServerRun::write_manual() {
  const bool wrote = console::write_manual(c.manual, console::manual_of(con), error);
  if (wrote)
    say(stdout, "the reference manual's source written to %s\n", c.manual.c_str());
  else
    say(stderr, "%s: %s Name a file in a folder you can write.\n", game.binary, error.c_str());
  server_close(s);
  close_all();
  return wrote ? 0 : 1;
}

int run(const ServerGame& game, console::Console& con, ServerConfig& c, ServerCfg& cfg,
        Features& features) {
  ServerRun r(game, con, c, cfg, features);
  if (const int code = r.open(); code >= 0) return code;
  r.add_commands();
  if (!c.manual.empty()) return r.write_manual();
  return r.loop();
}

}  // namespace ge::server::main_detail
