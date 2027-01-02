// The window joined to a server, its console commands (remote.hpp): the skins, the joins and
// leaves, the ranked queue, rcon, the voice and the other commands a joined window adds.
//
// ge:summary The window joined to a server: the console commands it adds (skins, rcon, queue,
// ge:summary voice)
// ge:keywords add_remote_commands remote-commands skins rcon ranked-queue
// ge:skill net shooter
#include "shooters_edge/net/remote_internal.hpp"

#include <chrono>

#include "net/local_pipe.hpp"

namespace shooters_edge::net {

using namespace detail::remote;

namespace detail::remote {

void add_skins_command(ge::console::Console& con, Remote& r) {
  // Every game's (QuakeWorld's and a module's word alike; a module's players by their looks): the
  // level read again, so every figure and skin fetched since is drawn; each player's look listed as
  // it is now.
  con.add_command("skins", "skins: Reads every player's model and skin again.",
                  [&r](ge::console::Console& c, const ge::console::Args&) {
                    const client::DemoState& st = r.demo.state;
                    // In one's own game the figures are read off the disk with the level's.
                    if (const auto again = c.commands().find("r_reload");
                        !r.active && r.own_level && r.own_level() && again != c.commands().end()) {
                      again->second.fn(c, {});
                      return;
                    }
                    if (!r.active || r.watch || st.map.empty()) {
                      c.print("Must be in a level to load skins.");
                      return;
                    }
                    r.kept = true;  // the level read again: every figure and skin drawn anew
                    const bool by_look = r.joined == nullptr || r.joined->quirks.skins_by_look;
                    for (size_t i = 0; i < st.names.size(); i++) {
                      const std::string& look = by_look ? st.looks[i] : st.skins[i];
                      if (st.names[i].empty() && look.empty()) continue;
                      if (by_look && look.empty()) continue;
                      c.print("client " + std::to_string(i) + ": " + st.names[i] + "\\" +
                              (look.empty() ? std::string("base") : look) + " --> " +
                              (look.empty() ? std::string("base") : look));
                    }
                  });
  con.set_command_related("skins", "serverskins");
}

}  // namespace detail::remote

void add_remote_commands(ge::console::Console& con, Remote& r) {
  using Con = ge::console::Console;
  using Args = ge::console::Args;
  client::add_qw_ignore(con, r.ignore, r.demo.state);
  add_remote_macros(con, r);    // $cl_server, $cl_ping, $cl_lag and the rates
  add_remote_rulesets(con, r);  // ruleset, rulesets, f_ruleset (remote_rulesets.hpp)
  add_serverstatus_command(con, r);
  add_skins_command(con, r);                                            // skins: every game's
  for (const NetModule* m : net_modules()) m->remote_commands(con, r);  // Quake II's download ...
  gn::add_net_commands(con, [&r]() -> const gn::Transport* { return r.transport; });  // dns
  gn::add_client_showip(con, [&r]() -> const gn::Transport* { return r.transport; });
  r.setting = [&con](const std::string& name) {
    if (const ge::console::Cvar* v = con.cvars().find(name)) return v->value;
    if (const ge::console::Synonym* s = con.cvars().synonym(name))
      return con.cvars().synonym_value(*s);
    return std::string();
  };
  r.made_user_info = [&con] {
    std::vector<std::pair<std::string, std::string>> out;
    for (const ge::console::Cvar* v : con.cvars().sorted())
      if ((v->flags & ge::console::kCreated) != 0 && (v->flags & ge::console::kUserInfo) != 0)
        out.emplace_back(v->name, v->value);
    return out;
  };
  r.told = [&con](const std::string& name, const std::string& value) {
    if (con.cvars().find(name)) con.cvars().set(name, value, ge::console::Source::code);
  };
  // The player's own `record` of the server joined ends when the window leaves it (a disconnect,
  // a reconnect to watch instead, another server): closed here with its line, never silently.
  const auto own_recording_ends = [&r](Con& c) {
    if (r.file.path.empty() || r.match.recording) return;
    c.print(remote_record_close(r, c, static_cast<double>(r.now_us) * 1e-6 + r.owed_s));
  };
  // `r.observed` says whether this join is to watch whatever `spectator` says.
  const auto join = [&r, own_recording_ends](Con& c, const std::string& address) {
    own_recording_ends(c);
    JoinConfig cfg;
    const auto cvar = [&c](const char* name, const std::string& fallback) {
      const ge::console::Cvar* v = c.cvars().find(name);
      return v != nullptr && !v->value.empty() ? v->value : fallback;
    };
    cfg.name = cvar("name", "player");
    cfg.skin = cvar("skin", "base");
    cfg.model = cvar("model", "");
    cfg.fetch_looks = cvar("noskins", "0") == "0";  // 1: none drawn; 2: none fetched
    cfg.fetch_lit = cvar("r_loadlit", "1") != "0";
    cfg.fetch_locs = cvar("tp_loadlocs", "1") != "0";
    cfg.keep_file = [&r](const std::string& gamedir, const std::string& path,
                         const std::vector<uint8_t>& bytes, const ge::vfs::ArchiveOrigin* origin) {
      if (r.keep_file) r.keep_file(gamedir, path, bytes, origin);
      r.kept = true;
    };
    cfg.topcolor = std::atoi(cvar("topcolor", "0").c_str());
    cfg.bottomcolor = std::atoi(cvar("bottomcolor", "0").c_str());
    cfg.speedjump = cvar("cl_speedjump", "0") == "1";
    // Each module's join settings, registered while it is the game (Quake II's q2_session.cpp).
    for (const NetModule* m : net_modules())
      m->remote_settings(
          r, [&cvar](const char* name, const char* fallback) { return cvar(name, fallback); });
    // Quake II's downloads over HTTP (shooters_edge/classic/content/web_downloads.hpp), registered
    // while it is the game.
    cfg.fetch_map_repo = cvar("cl_map_repo", "1") != "0";
    if (const ge::console::Cvar* v = c.cvars().find("cl_map_sources"); v != nullptr)
      cfg.map_sources = v->value;
    cfg.web.downloads = cvar("cl_http", "1") != "0";
    cfg.web.filelists = cvar("cl_http_filelists", "1") != "0";
    cfg.web.proxy = cvar("cl_http_proxy", "");
    cfg.web.default_url = cvar("cl_http_url", "");
    cfg.web.max_rate_kb = std::atoll(cvar("cl_http_maxrate", "0").c_str());
    cfg.web.max_size_mb = std::atoll(cvar("cl_http_maxsize", "512").c_str());
    cfg.rate = std::atoi(cvar("rate", "25000").c_str());  // the loaded game's default (classic)
    cfg.msg = std::atoi(cvar("msg", "1").c_str());
    cfg.noaim = cvar("noaim", "0") == "1";
    cfg.extra_info = r.extra_info;
    for (size_t i = 0; i < std::size(kGameInfoSettings); ++i) {
      const std::string now = cvar(kGameInfoSettings[i], "");
      r.seen_game_info[i] = now;
      if (now.empty()) continue;  // not a setting of the game loaded
      std::erase_if(cfg.extra_info,
                    [i](const auto& kv) { return kv.first == kGameInfoSettings[i]; });
      cfg.extra_info.emplace_back(kGameInfoSettings[i], now);
    }
    cfg.ruleset = cvar("ruleset", "default");  // the competition ruleset (remote_rulesets.hpp)
    cfg.password = cvar("password", "");       // a closed server's password
    // `spectator 1` joins to watch; any other word but 0 is a spectators' password as well.
    const std::string watch = cvar("spectator", "");
    const bool set_to_watch = !watch.empty() && watch != "0";
    if (r.observed && *r.observed != watch) r.observed.reset();
    cfg.spectator = set_to_watch || r.observed.has_value();
    cfg.spectator_password = set_to_watch && watch != "1" ? watch : "";
    cfg.w_switch = cvar("w_switch", "");  // Quake's switch rules on a pickup
    cfg.b_switch = cvar("b_switch", "");
    cfg.vweps = cvar("cl_novweps", "0") == "0";  // 1: the visible weapons not asked for
    cfg.weapon_state = cvar("cl_pext_weaponprediction", "1") != "0";  // remote_weapon.hpp
    // cl_pext_lagteleport 0: the moves in flight left as made over a teleport.
    cfg.lag_turn = cvar("cl_pext_lagteleport", "1") != "0";
    cfg.predict_teleport = cvar("cl_predict_teleport", "1") != "0";
    // The lens Quake II's user info carries (`fov`): fov rounded, 0 (the rig's own) its 90.
    const double fov = std::atof(cvar("fov", "0").c_str());
    cfg.fov = fov > 0 ? static_cast<int>(std::lround(fov)) : 90;
    // Quake II's hand and gender (its layer's; gender_auto picks it from the skin's figure).
    cfg.hand = std::atoi(cvar("hand", "0").c_str());
    cfg.gender = c.cvars().find("gender") != nullptr ? cvar("gender", "male") : "";
    cfg.gender_auto = !cfg.gender.empty() && cvar("gender_auto", "0") == "1";
    cfg.native = cvar("cl_native", "1") != "0";  // through our server's node when it offers
    // cl_reach "<session>[/<host>/<tag>]@<address>" (JOIN A GAME's, for a match the rendezvous
    // lists that never answered it): this address joined through sb_rendezvous by the session's
    // id; a sealed one's token first bought for the host from the master the tag names.
    const std::string reach = cvar("cl_reach", "");
    if (const size_t at = reach.find('@');
        at != std::string::npos && reach.substr(at + 1) == address) {
      std::string why;
      const std::string rv = cvar("sb_rendezvous", "");
      if (!rv.empty() && (gn::parse_address(rv, cfg.rendezvous) ||
                          gn::resolve_ipv4(rv, gn::kRendezvousPort, cfg.rendezvous, &why))) {
        char* end = nullptr;
        cfg.reach_session = std::strtoull(reach.c_str(), &end, 10);
        if (*end == '/') cfg.reach_host = std::strtoull(end + 1, &end, 10);
        if (*end == '/') cfg.reach_tag = std::strtoull(end + 1, &end, 10);
      }
    }
    cfg.voice = r.voip;
    cfg.live_mic = true;  // the window's microphone (remote_mic), while a voice key is held
    // qport: the number the server knows this client by when a NAT moves its port; 0 this
    // start's own, so two players behind one router are never taken for one who came back.
    static const uint16_t kStarted = start_qport(
        ge::net::local_process_id(), std::chrono::system_clock::now().time_since_epoch().count());
    const int qport = std::atoi(cvar("qport", "0").c_str());
    cfg.qport = qport > 0 ? static_cast<uint16_t>(qport) : kStarted;
    cfg.timeout = std::atof(cvar("cl_timeout", "60").c_str());  // 0: never
    cfg.trace = &r.trace;                                       // showpackets, showdrop
    // Read at call time: a `+connect` on the command line joins before the window wires the files.
    cfg.read_file = [&r](const std::string& gamedir, const std::string& path) {
      return r.read_file ? r.read_file(gamedir, path) : std::vector<uint8_t>{};
    };
    cfg.map_versions = [&r](const std::string& map) {
      return r.map_versions ? r.map_versions(map)
                            : std::vector<std::pair<std::string, std::vector<uint8_t>>>{};
    };
    cfg.keep_version = [&r](const std::string& map, uint32_t sum,
                            const std::vector<uint8_t>& bytes) {
      return r.keep_version ? r.keep_version(map, sum, bytes) : std::string();
    };
    cfg.use_map = [&r](const std::string& map, const std::string& version) {
      if (r.use_map) r.use_map(map, version);
    };
    cfg.map_begins = [&r](const std::string& map_file) {
      if (r.map_begins) r.map_begins(map_file);
    };
    cfg.remembered = [&r](const std::string& map) {
      return r.remembered ? r.remembered(r.server_name, map) : std::optional<uint32_t>();
    };
    cfg.keep_choice = [&r](const std::string& server, const std::string& map, uint32_t sum) {
      if (r.keep_choice) r.keep_choice(server, map, sum);
    };
    // Through forwarders (cl_proxyaddr, "fwd1:port@fwd2:port"): the packets to the first, the
    // rest and the server in `prx`, each hop taking its own off the front.
    const std::string chain = cvar("cl_proxyaddr", "");
    std::string first = address;
    if (const NetModule* m = window_module(r); !chain.empty() && (m == nullptr || m->proxy_chain)) {
      const size_t at = chain.find('@');
      first = chain.substr(0, at);
      cfg.prx = (at == std::string::npos ? std::string() : chain.substr(at + 1) + "@") + address;
    }
    std::string error;
    if (!remote_connect(r, first, cfg, error)) {
      c.print("connect: " + error);
      return;
    }
    r.asked = (r.observed ? "observe " : "connect ") + address;
    r.asked_at_s = steady_s();
    // Which game it plays, asked beside the join: another than the loaded one is opened for it
    // (join_game.hpp). A chain of forwarders carries no question.
    const bool port_named = with_port(address, 1) == with_port(address, 2);
    if (cfg.prx.empty())
      join_game_ask(r.join_game, net_modules(), r.server, port_named, r.asked_at_s);
    if (!r.port_note.empty()) c.print(r.port_note);
    if (!cfg.prx.empty()) r.server_name = address;  // reconnect: the server, through the chain
    c.print(remote_status(r));
  };
  // A join asked for before the game's files are all there waits for them (`files_coming`); the
  // last one asked for is the one that is joined.
  const auto waits = [&r](Con& c, const std::string& address, std::string line) {
    if (!r.files_coming) return false;
    r.ask_again = std::move(line);
    c.print("Joining " + address + " as soon as your game is ready.");
    return true;
  };
  con.add_command(
      "connect",
      "connect <host>[:port]: Joins a server. The port is 27500 when none is given, 27910 in Quake "
      "II; port 26000 is a server of Quake's own protocol.",
      [join, waits, &r](Con& c, const Args& a) {
        if (a.size() < 2) {
          c.print("connect: name a server (connect 192.168.1.20)");
          return;
        }
        if (const NetModule* m = window_module(r); a.size() > 2 && m != nullptr)
          c.print(m->connect_second);
        else if (a.size() > 2)
          c.print("Second argument to connect is ignored.");
        if (waits(c, a[1], "connect " + a[1])) return;
        r.observed.reset();
        join(c, a[1]);
      });
  con.set_command_related("connect", "observe reconnect disconnect passive");
  // The partner of `connect`: watches this one time, the player's own `spectator` left as it is.
  con.add_command(
      "observe",
      "observe <host>[:port]: Joins a server as a spectator, to watch. Alone, while you are on a "
      "server, it asks that server to let you watch.",
      [join, waits, &r](Con& c, const Args& a) {
        if (a.size() < 2) {  // the server's own word: a TV's viewer, a player who steps aside
          if (c.unknown() && c.unknown()(a)) return;
          if (r.active && !r.watch) return remote_command(r, a.raw);
          c.print("observe: name a server (observe 192.168.1.20)");
          return;
        }
        if (waits(c, a[1], "observe " + a[1])) return;
        // A plain 0 is unset here, so that a 0 set later is seen as the player's new choice.
        const ge::console::Cvar* v = c.cvars().find("spectator");
        if (v != nullptr && v->value == "0")
          c.cvars().set("spectator", "", ge::console::Source::code);
        r.observed = v != nullptr ? v->value : std::string();
        join(c, a[1]);
      });
  con.set_command_related("observe", "connect spectator reconnect watch");
  con.add_command(
      "watch",
      "watch <host>:<port> [password]: Watches a broadcast: a server's stream port or a TV relay.",
      [waits, &r](Con& c, const Args& a) {
        if (a.size() < 2) {
          c.print("watch: name a broadcast (watch 192.168.1.20:28000)");
          return;
        }
        if (waits(c, a[1], "watch " + a.rest(0))) return;
        const ge::console::Cvar* v = c.cvars().find("name");
        const std::string name = v != nullptr && !v->value.empty() ? v->value : "viewer";
        std::string error;
        if (!remote_watch(r, a[1], name, a.size() >= 3 ? a[2] : std::string(), error))
          c.print("watch: " + error);
        else {
          r.asked = "watch " + a.rest(0);
          r.asked_at_s = steady_s();
          c.print(r.active ? remote_status(r) : "asking to watch " + a[1]);
        }
      });
  con.set_command_related("watch", "tv_streamport");
  con.add_command(
      "ranked",
      "ranked <mode> [duo]: Finds a ranked game by your rating, alone or with your duo's name for "
      "2on2. ranked leave stops looking.",
      [&r](Con& c, const Args& a) {
        if (a.size() < 2) {
          c.print("ranked: name a mode (ranked 1on1, or ranked 2on2 <your duo's name>)");
          return;
        }
        if (a[1] == "leave") {
          c.print(remote_ranked_leave(r) ? "You stopped looking for a ranked game."
                                         : "You aren't looking for a ranked game.");
          return;
        }
        const NetModule* game = window_module(r);
        if (game == nullptr || game->ladder == nullptr) {
          c.print("This game has no ranked games.");
          return;
        }
        std::string said;
        remote_ranked(r, game->ladder, a[1], a.size() > 2 ? a[2] : "", said);
        c.print(said);
      });
  con.set_command_related("ranked", "lobby");
  // `fullinfo <info string>`: every key and value of it made the player's own (a setting's key sets
  // the setting; any other kept for the next join). Nothing is sent now; star keys are refused.
  con.add_command("fullinfo", "fullinfo <\\key\\value...>: Sets your whole user info at once.",
                  [&r](Con& c, const Args& a) {
                    if (a.size() != 2) {
                      c.print("fullinfo <complete info string>");
                      return;
                    }
                    std::string_view s = a[1];
                    if (!s.empty() && s.front() == '\\') s.remove_prefix(1);
                    while (!s.empty()) {
                      const size_t k_end = s.find('\\');
                      const std::string key(s.substr(0, k_end));
                      if (k_end == std::string_view::npos) {
                        c.print("MISSING VALUE");
                        return;
                      }
                      s.remove_prefix(k_end + 1);
                      const size_t v_end = s.find('\\');
                      const std::string value(s.substr(0, v_end));
                      s.remove_prefix(v_end == std::string_view::npos ? s.size() : v_end + 1);
                      std::string low = key;
                      for (char& ch : low)
                        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
                      if (low == "pmodel" || low == "emodel") continue;  // the client's own checks
                      if (!key.empty() && key.front() == '*') {
                        c.print("Can't set * keys");
                        continue;
                      }
                      const ge::console::Cvar* v = c.cvars().find(key);
                      if (v != nullptr && (v->flags & ge::console::kUserInfo) != 0) {
                        c.cvars().set(key, value, ge::console::Source::local);
                        continue;
                      }
                      std::erase_if(r.extra_info,
                                    [&key](const auto& kv) { return kv.first == key; });
                      if (!value.empty()) r.extra_info.emplace_back(key, value);
                    }
                  });
  con.set_command_related("fullinfo", "setinfo userinfo");
  // `version`: the build's own, printed in the window; never asked of a server.
  con.add_command("version", "version: Prints the game's version.",
                  [](Con& c, const Args&) { c.print(std::string("Version ") + kProgramVersion); });
  con.add_command("reconnect", "reconnect: Joins the last server again.",
                  [&r, join, waits](Con& c, const Args&) {
                    if (r.server_name.empty())
                      c.print("reconnect: you haven't joined a server yet (use connect <host>)");
                    else if (!waits(c, r.server_name, "reconnect"))
                      join(c, r.server_name);
                  });
  con.set_command_related("reconnect", "connect disconnect rerecord");
  con.add_command("disconnect", "disconnect: Leaves the server and goes back to your own game.",
                  [&r, own_recording_ends](Con& c, const Args&) {
                    if (!r.active && !r.ask_again.empty()) {  // a join still waiting (`waits`)
                      r.ask_again.clear();
                      c.print("Not joining any more.");
                      return;
                    }
                    if (!r.active) {
                      c.print("disconnect: not connected");
                      return;
                    }
                    own_recording_ends(c);
                    remote_disconnect(r);
                    r.asked.clear();
                    join_game_stop(r.join_game);
                    c.print("disconnected from " + r.server_name);
                  });
  con.set_command_related("disconnect", "connect reconnect");
  r.trace.print = [&con](const std::string& line) { con.print(line); };
  add_match_record_commands(con, r);  // match_*, match_save; record while joined
  add_remote_predict_cvars(con, r);   // cl_predict and its kin, cl_lerp (remote_predict.hpp)
  {  // Quake's move rate, its servers' `maxfps` lowered (qw_client.hpp)
    const ge::console::CvarLayer qw(con.cvars(), "classic");
    con.cvars().add({.name = "cl_timeout",
                     .fallback = "60",
                     .flags = ge::console::kArchive,
                     .help = "How long a joined server may send nothing before you leave it, in "
                             "seconds.",
                     .min = 0,
                     .max = 86400,
                     .values = "0: never; 1..86400: that many seconds (60 the default)",
                     .related = "connect"});
    add_download_cvars(con);  // cl_http and its kin, cl_map_pack (net/download_cvars.hpp)
    con.cvars().add({.name = "qport",
                     .fallback = "0",
                     .help = "The number the server you join knows you by when your router moves "
                             "your port; it applies from the next connect.",
                     .kind = ge::console::CvarKind::integer,
                     .min = 0,
                     .max = 65535,
                     .values = "0: one picked each time the game starts (the default); "
                               "1..65535: that number",
                     .related = "net_clientport"});
    con.cvars().add({.name = "rcon_password",
                     .flags = ge::console::kArchive,
                     .help = "The password rcon sends the server joined.",
                     .kind = ge::console::CvarKind::text,
                     .values = "\"\": none, rcon takes it first on its line; TEXT: the password"});
    con.cvars().bind({.name = "scr_allowsnap",
                      .fallback = "1",
                      .flags = ge::console::kArchive,
                      .help = "Whether a server that asks for a picture of your screen gets one.",
                      .kind = ge::console::CvarKind::boolean,
                      .values = "0: it is told no; 1: yes (the default)",
                      .related = "snap"},
                     &r.allow_snap);
    con.cvars().add({.name = "cl_proxyaddr",
                     .flags = ge::console::kArchive,
                     .help = "The forwarders connect goes through on the way to a server, the "
                             "nearest first.",
                     .kind = ge::console::CvarKind::text,
                     .values =
                         "\"\": straight to the server (the default); HOST:PORT[@HOST:PORT...]: "
                         "through those forwarders",
                     .related = "connect sb_findroutes"});
    con.cvars().add({.name = "cl_reach",
                     .help = "The match behind a home router that JOIN A GAME joins through the "
                             "rendezvous (sb_rendezvous), set by the browser as you join it.",
                     .kind = ge::console::CvarKind::text,
                     .values =
                         "\"\": none (the default); SESSION[/HOST/TAG]@HOST:PORT: connecting to "
                         "that address goes through the rendezvous by that session, with a "
                         "token for that host from your account first when one is named",
                     .related = "connect sb_rendezvous"});
    con.cvars().add({.name = "rcon_address",
                     .flags = ge::console::kArchive,
                     .help = "The server rcon goes to while you are not joined to one.",
                     .kind = ge::console::CvarKind::text,
                     .values = "\"\": none, rcon needs a server joined; HOST[:PORT]: that server "
                               "(the game's server port when none is given)"});
    con.cvars().bind({.name = "showpackets",
                      .fallback = "0",
                      .help = "Whether each packet to and from the server joined is shown on the "
                              "console.",
                      .kind = ge::console::CvarKind::integer,
                      .min = 0,
                      .max = 3,
                      .values = "0: none (the default); 1: both ways; 2: those sent; 3: those "
                                "received",
                      .related = "showdrop"},
                     &r.trace.packets);
    con.cvars().bind({.name = "showdrop",
                      .fallback = "0",
                      .help = "Whether packets from the server you joined that were lost or came "
                              "out of order are shown on the console.",
                      .kind = ge::console::CvarKind::boolean,
                      .values = "0: not shown (the default); 1: shown",
                      .related = "showpackets"},
                     &r.trace.drop);
    con.cvars().bind(
        {.name = "cl_predict_solid",
         .fallback = "1",
         .flags = ge::console::kArchive,
         .help = "Whether the other players block your predicted moves on a QuakeWorld server.",
         .kind = ge::console::CvarKind::boolean,
         .values = "0: you pass through them until the server says otherwise; 1: they block you "
                   "(the default)"},
        &r.solid_players);
    con.cvars().bind({.name = "localid",
                      .fallback = "",
                      .help = "The id a server browser on this computer puts on the commands it "
                              "sends the game; one with another id is refused.",
                      .kind = ge::console::CvarKind::text,
                      .values = "\"\": none, every command taken (the default); TEXT: that id",
                      .related = "sb_lan"},
                     &r.localid);
    con.cvars().bind({.name = "cl_physfps",
                      .fallback = "0",
                      .flags = ge::console::kArchive,
                      .help = "How many moves a second you send a QuakeWorld server; it may allow "
                              "fewer.",
                      .kind = ge::console::CvarKind::integer,
                      .min = 0,
                      .max = 1000,
                      .values = "0: as many as the server allows (the default); 10..: that many, "
                                "never more than the server allows"},
                     &r.physfps);
    con.cvars().bind({.name = "cl_physfps_spectator",
                      .fallback = "77",
                      .flags = ge::console::kArchive,
                      .help = "How many moves a second you send a QuakeWorld server while you "
                              "watch.",
                      .kind = ge::console::CvarKind::integer,
                      .min = 0,
                      .max = 1000,
                      .values = "77: the default; 0: as many as the server allows; 10..: that "
                                "many, never more than the server allows"},
                     &r.physfps_spectator);
    con.cvars().bind({.name = "cl_c2spps",
                      .fallback = "0",
                      .flags = ge::console::kArchive,
                      .help = "How many packets a second you send a QuakeWorld server; the moves "
                              "between ride in the next one.",
                      .kind = ge::console::CvarKind::integer,
                      .min = 0,
                      .max = 1000,
                      .values = "0: one with every move (the default); 10..72: that many (more is "
                                "72, fewer 10)",
                      .related = "rate"},
                     &r.c2spps);
  }
  con.cvars().bind(
      {.name = "cl_voip",
       .fallback = "1",
       .flags = ge::console::kArchive,
       .help = "Whether you ask a server you join for voice, to hear the players it routes to you "
               "and talk while +voip is held. It takes effect with the next connect.",
       .kind = ge::console::CvarKind::boolean,
       .values = "0: no voice; 1: voice (the default)"},
      &r.voip);
  r.voip_key = &con.add_button("voip",
                               "+voip: Talks over voice chat while held, to whoever the server "
                               "sends your voice to, usually your team.");
  con.add_command("serverskins",
                  "serverskins: Lists the skins and player models the server you joined offers, "
                  "and whether you may download them.",
                  [&r](Con& c, const Args&) {
                    if (!r.active) {
                      c.print("serverskins: not connected");
                      return;
                    }
                    remote_command(r, "listskins");
                  });
  con.set_command_related("serverskins", "skins download");
  con.add_command(
      "netstatus",
      "netstatus: Prints the server you joined, how far the join has got and the traffic.",
      [&r](Con& c, const Args&) {
        c.print(remote_status(r));
        if (!r.active) return;
        if (r.joined == nullptr) return;
        std::vector<std::string> lines;
        r.joined->remote_status(r, lines);
        for (const std::string& line : lines) c.print(line);
      });
  con.set_command_related("netstatus", "net_stats");
}

}  // namespace shooters_edge::net
