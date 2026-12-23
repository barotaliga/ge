// The settings a served match's owner keeps (server_settings.hpp): each one's words and bounds,
// the end's own part copied to it, and the console line that names one.
//
// ge:summary A served match's settings bound on its console, copied to the end, set by a line
// ge:keywords server-settings bind-settings setting-line sv_pure sv_maxrate sv_master1
// ge:skill gen3 net console
// ge:test tests/gen3_server_settings_test.cpp
#include "gen3/server_settings.hpp"

#include <algorithm>
#include <limits>

#include "gen3/oob.hpp"

namespace ge::gen3 {

namespace con = ge::console;

void bind_server_settings(con::Cvars& cvars, ServerSettings& s, const ServerDefaults& from) {
  const auto has = [&from](std::string_view name) {
    return std::find(from.without.begin(), from.without.end(), name) == from.without.end();
  };
  const auto bind = [&](const con::CvarSpec& spec, auto* to) {
    if (has(spec.name)) cvars.bind(spec, to);
  };
  const auto add = [&](const con::CvarSpec& spec) {
    if (has(spec.name)) cvars.add(spec);
  };
  // What a setting left out stands at is the game's default all the same.
  s.fps = from.fps;
  s.pure = from.pure;
  s.sends = from.sends;
  s.timeout_s = from.timeout_s;
  s.download_rate = from.download_rate;
  for (size_t i = 0; i < kServerMasters; i++) s.masters[i] = from.masters[i];
  // Each default is said in the setting's own words, so they are made here for this game's.
  const std::string fps = std::to_string(from.fps), fps_values = fps + " by default";
  const std::string timeout = std::to_string(from.timeout_s);
  const std::string timeout_values = "seconds; " + timeout + " by default";
  const std::string download_rate = std::to_string(from.download_rate);
  const std::string download_values =
      from.download_rate == 0
          ? std::string("0: sv_maxrate holds then too (the default); else a ceiling, 1000 at least")
          : download_rate + " by default, 1000 at least; 0: sv_maxrate holds then too";
  const std::string master_values =
      std::string(from.masters_note) +
      "; else a host name or an address, with a port when it is not " +
      std::to_string(from.master_port);
  bind({.name = "sv_fps",
        .fallback = fps,
        .flags = con::kServer | con::kLatch,
        .help = "The rules' frames a second, from the next map on.",
        .min = 10,
        .max = 125,
        .values = fps_values,
        .related = "sv_maxclients"},
       &s.fps);
  bind({.name = "sv_pure",
        .fallback = from.pure ? "1" : "0",
        .flags = con::kServer | con::kLatch,
        .help = "Whether clients must prove they play out of the server's own pk3 "
                "files, from the next map on.",
        .values = from.pure ? "1: checked (the default); 0: any files"
                            : "0: any files (the default); 1: checked",
        .related = "sv_allowdownload"},
       &s.pure);
  bind({.name = "sv_allowdownload",
        .fallback = from.sends ? "1" : "0",
        .flags = con::kServer,
        .help = "Whether a client is sent a pk3 the level needs and it lacks. The "
                "game's own pk3 files are never sent.",
        .values = from.sends ? "1: sent (the default); 0: not sent"
                             : "0: not sent (the default); 1: sent",
        .related = "sv_pure"},
       &s.sends);
  bind({.name = "sv_maxrate",
        .fallback = "0",
        .flags = con::kServer,
        .help = "The most bytes a second any client is sent, whatever rate it asks for.",
        .min = 0,
        .max = 100000,
        .values = "0: each client's own rate (the default); else a ceiling, 1000 at "
                  "least",
        .related = "sv_fps"},
       &s.max_rate);
  bind({.name = "sv_download_maxrate",
        .fallback = download_rate,
        .flags = con::kServer,
        .help = "The most bytes a second a player is sent while the server sends them a file, "
                "in place of sv_maxrate.",
        .min = 0,
        .max = 1000000,
        .values = download_values,
        .related = "sv_allowdownload sv_maxrate"},
       &s.download_rate);
  if (has("sv_download_maxrate")) cvars.add_synonym("sv_dl_maxrate", "sv_download_maxrate");
  bind({.name = "sv_lanforcerate",
        .fallback = "1",
        .flags = con::kServer,
        .help = "Sends players on the server's own network every frame, whatever rate "
                "and snaps they ask for.",
        .kind = con::CvarKind::boolean,
        .values = "1: every frame (the default); 0: paced like any other player",
        .related = "sv_maxrate sv_fps"},
       &s.lan_unpaced);
  bind({.name = "sv_minping",
        .fallback = "0",
        .flags = con::kServer,
        .help = "The least ping a player may join with, by the time the join's first answer took.",
        .min = 0,
        .max = 999,
        .values = "0: no limit (the default); else milliseconds",
        .related = "sv_maxping"},
       &s.min_ping);
  bind({.name = "sv_maxping",
        .fallback = "0",
        .flags = con::kServer,
        .help = "The most ping a player may join with, by the time the join's first answer took.",
        .min = 0,
        .max = 999,
        .values = "0: no limit (the default); else milliseconds",
        .related = "sv_minping"},
       &s.max_ping);
  // The same limits as the engine's for a server of any game (server/join_ping.hpp).
  if (has("sv_minping")) cvars.add_synonym("sv_join_minping", "sv_minping");
  if (has("sv_maxping")) cvars.add_synonym("sv_join_maxping", "sv_maxping");
  bind({.name = "sv_timeout",
        .fallback = timeout,
        .flags = con::kServer,
        .help = "How long a player may send nothing before the server lets go of them.",
        .min = 1,
        .max = 3600,
        .values = timeout_values,
        .related = "sv_zombietime"},
       &s.timeout_s);
  bind({.name = "sv_zombietime",
        .fallback = "2",
        .flags = con::kServer,
        .help =
            "How long a slot is kept after its player was dropped, so the last word reaches them.",
        .min = 1,
        .max = 60,
        .values = "seconds; 2 by default",
        .related = "sv_timeout"},
       &s.zombie_s);
  bind({.name = "sv_reconnectlimit",
        .fallback = "3",
        .flags = con::kServer,
        .help = "The least time before the same player may connect again.",
        .min = 0,
        .max = 60,
        .values = "seconds; 3 by default",
        .related = "sv_timeout"},
       &s.reconnect_s);
  bind({.name = "sv_floodprotect",
        .fallback = "1",
        .flags = con::kServer,
        .help = "Holds a player in the match to one command for the game a second.",
        .kind = con::CvarKind::boolean,
        .values = "1: held (the default); 0: every command taken at once",
        .related = "sv_maxrate"},
       &s.flood_protect);
  bind({.name = "sv_privateclients",
        .fallback = "0",
        .flags = con::kServer,
        .help = "How many of the slots are kept for players who join with "
                "sv_privatepassword as their password.",
        .min = 0,
        .max = 64,
        .values = "0: none (the default)",
        .related = "sv_privatepassword sv_maxclients"},
       &s.reserved);
  bind({.name = "sv_privatepassword",
        .fallback = "",
        .flags = con::kServer,
        .help = "The password that seats a player in a slot kept by sv_privateclients.",
        .kind = con::CvarKind::text,
        .values = "\"\": nobody is seated there (the default)",
        .related = "sv_privateclients"},
       &s.reserved_password);
  bind({.name = "sv_keywords",
        .fallback = "",
        .flags = con::kServer,
        .help = "Free words about this server, told to server lists that filter on them.",
        .kind = con::CvarKind::text,
        .values = "\"\": none (the default)",
        .related = "sv_hostname"},
       &s.keywords);
  bind({.name = "sv_killserver",
        .fallback = "0",
        .flags = con::kServer,
        .help = "Set to 1, every player is let go; it then reads 0.",
        .kind = con::CvarKind::boolean,
        .values = "0: nothing (the default); 1: empty the server now",
        .related = "sv_timeout"},
       &s.kill);
  bind({.name = "sv_mapstart",
        .fallback = "",
        .help = "Lines run once a match the map command started is up, as typed at the "
                "console: the bots a hosting page seats by name, their skill and team.",
        .kind = con::CvarKind::text,
        .values = "\"\": nothing (the default); else lines apart by ;",
        .related = "map addbot"},
       &s.map_start);
  bind({.name = "sv_padpackets",
        .fallback = "0",
        .flags = con::kServer,
        .help = "Adds this many operations that do nothing to every snapshot, to test "
                "how players' rates hold.",
        .min = 0,
        .max = 1000,
        .values = "0: none (the default)",
        .related = "sv_maxrate showpackets"},
       &s.pad_packets);
  add({.name = "sv_mapchecksum",
       .fallback = "",
       .flags = con::kServer | con::kReadOnly,
       .help = "The checksum of the map file being served.",
       .kind = con::CvarKind::text,
       .values = "written by the server",
       .related = "sv_pure"});
  add({.name = "sv_running",
       .fallback = "0",
       .flags = con::kServer | con::kReadOnly,
       .help = "1 while a match runs on this server.",
       .kind = con::CvarKind::boolean,
       .values = "written by the server",
       .related = "sv_paused"});
  add({.name = "sv_paused",
       .fallback = "0",
       .flags = con::kServer | con::kReadOnly,
       .help = "1 while the match stands under the menu of the one person in, who plays on "
               "this machine.",
       .kind = con::CvarKind::boolean,
       .values = "written by the server",
       .related = "sv_running"});
  add({.name = "com_errormessage",
       .fallback = "",
       .flags = con::kServer | con::kReadOnly,
       .help = "The last error that dropped the match's players.",
       .kind = con::CvarKind::text,
       .values = "written by the server",
       .related = "lasterror"});
  bind({.name = "showpackets",
        .fallback = "0",
        .flags = con::kServer,
        .help = "Prints every datagram of a player's channel, in and out, on the console.",
        .kind = con::CvarKind::boolean,
        .values = "0: quiet (the default); 1: a line a datagram",
        .related = "showdrop"},
       &s.show_packets);
  bind({.name = "showdrop",
        .fallback = "0",
        .flags = con::kServer,
        .help = "Prints every datagram a player's channel lost or got out of its order.",
        .kind = con::CvarKind::boolean,
        .values = "0: quiet (the default); 1: a line a loss",
        .related = "showpackets"},
       &s.show_drop);
  bind({.name = "sv_public",
        .fallback = "1",
        .flags = con::kServer,
        .help = "Whether the server tells the masters it is up, so the internet's server "
                "lists show it; else only this network's lists find it.",
        .kind = con::CvarKind::boolean,
        .values = "1: told (the default); 0: this network only",
        .related = "sv_master1"},
       &s.listed);
  for (size_t i = 0; i < kServerMasters; i++) {
    static constexpr const char* kNames[kServerMasters] = {"sv_master1", "sv_master2", "sv_master3",
                                                           "sv_master4", "sv_master5"};
    bind({.name = kNames[i],
          .fallback = from.masters[i],
          .flags = con::kServer,
          .help = "A master server this server tells it is up, so server lists find it.",
          .kind = con::CvarKind::text,
          .values = master_values,
          .related = "sv_hostname"},
         &s.masters[i]);
  }
}

void server_settings_apply(const ServerSettings& s, bool standing, ServerConfig& config) {
  config.max_rate = s.max_rate;
  config.download_rate = s.download_rate;
  config.lan_force_rate = s.lan_unpaced;
  config.flood_protect = s.flood_protect;
  config.min_ping = s.min_ping;
  config.max_ping = s.max_ping;
  config.timeout_ms = standing ? std::numeric_limits<int32_t>::max() : s.timeout_s * 1000;
  config.zombie_ms = s.zombie_s * 1000;
  config.reconnect_ms = s.reconnect_s * 1000;
  config.private_clients = std::min(s.reserved, config.max_clients);
  config.private_password = s.reserved_password;
  config.show_packets = s.show_packets;
  config.show_drop = s.show_drop;
  config.pad_packets = s.pad_packets;
}

void server_state_told(con::Cvars& cvars, bool running, std::string_view map_checksum) {
  cvars.set("sv_mapchecksum", map_checksum, con::Source::code);
  cvars.set("sv_running", running ? "1" : "0", con::Source::code);
}

bool setting_line(con::Cvars& cvars, const std::vector<std::string>& words,
                  std::vector<std::string>& said) {
  if (words.empty()) return false;
  const bool sets =
      same_word(words[0], "set") || same_word(words[0], "seta") || same_word(words[0], "sets");
  const size_t name_at = sets ? 1 : 0, value_at = name_at + 1;
  if (words.size() <= name_at) return false;
  const con::Cvar* held = cvars.find(words[name_at]);
  if (sets && words.size() > value_at && (held == nullptr || words.size() > value_at + 1)) {
    std::string value = words[value_at];
    for (size_t i = value_at + 1; i < words.size(); i++) value += " " + words[i];
    cvars.set(words[name_at], value, con::Source::local, true);
    return true;
  }
  if (held == nullptr) return false;
  const std::string name = held->name;
  if (words.size() <= value_at) {
    said.push_back(name + " is \"" + held->value + "\"");
    return true;
  }
  cvars.set(name, words[value_at], con::Source::local);
  if (const con::Cvar* now = cvars.find(name); now != nullptr && now->has_latched)
    said.push_back(name + " will be \"" + now->latched + "\" from the next map on.");
  return true;
}

bool waits_for_map(const con::Cvars& cvars, std::initializer_list<std::string_view> names) {
  for (const std::string_view name : names)
    if (const con::Cvar* held = cvars.find(name); held != nullptr && held->has_latched) return true;
  return false;
}

}  // namespace ge::gen3
