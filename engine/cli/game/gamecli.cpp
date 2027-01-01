// The game CLI's frame (gamecli.hpp): the command line read, the table, the answer, help, the
// catalog, the skill and the places.
//
// ge:summary The game CLI's frame: parsing, the engine's table, answers, help, catalog and skill
// ge:keywords gamecli run main parse help_text catalog_json skill_text answer refuse need_places
// ge:keywords prefs_dir common_flags command_flags
// ge:skill agent-interface
// ge:test tests/gamecli_cli_test.cpp
#include "cli/game/gamecli.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>

#include "cli/game/commands.hpp"
#include "cli/game/sides.hpp"
#include "core/json_write.hpp"
#include "core/output.hpp"
#include "server/process.hpp"

namespace ge::gamecli {
using server::self_dir;

namespace fs = std::filesystem;
using core::json_arr;
using core::json_bool;
using core::json_obj;
using core::json_str;

namespace {

constexpr Command kEngine[] = {
    {"help", "[<command>]", "the commands, or one command's words and flags (--json: the catalog)",
     "help servers", "engine", nullptr},
    {"skill", "", "print a SKILL.md an agent installs to drive this game through this CLI",
     "skill > ~/.claude/skills/game/SKILL.md", "engine", nullptr},
    {"install-skills", "",
     "the skill that teaches an agent this game, with a file for each topic, put where agents "
     "look: in this folder, in --path=<dir>, or with --global for every folder; run it again "
     "after an update",
     "install-skills --global", "engine", cmd_install_skills},
    {"path", "[<game>] [<name>]",
     "the game's folders and files (install, settings, screenshots, recordings, saves, caches, "
     "logs, programs) and which exist; a name prints that one and lists its files, a game's name "
     "first scopes to that game",
     "path quake3 screenshots", "engine", cmd_path},
    {"settings list", "[<prefix>]",
     "every setting with its value, default, kind, range and help (--changed: only those moved)",
     "settings list sensitivity --json", "engine", cmd_settings_list},
    {"settings get", "<name>", "one setting: its value, default, range, tier and help",
     "settings get sensitivity", "engine", cmd_settings_get},
    {"settings set", "<name> <value>...",
     "a player's setting, or several, changed in the config the game reads at its next start, "
     "which "
     "this finds itself (config set --path=<file> changes any file)",
     "settings set sensitivity 4.5", "engine", cmd_settings_set},
    {"settings reset", "<name>", "a player's setting back to its default",
     "settings reset sensitivity", "engine", cmd_settings_reset},
    {"settings search", "<words>",
     "settings found by what they do: every word in the name, the help, the values or a "
     "classic's name for it",
     "settings search field of view", "engine", cmd_settings_search},
    {"settings trace", "<name>...",
     "why a setting is what it is, asked of the game: its value, every line that set it in order, "
     "which one decides, and why it has no effect when it has none (--with=<config>: as if that "
     "one were loaded)",
     "settings trace fov", "engine", cmd_settings_trace},
    {"config list", "",
     "the configs: those the game reads at its start, in order, and the player's others",
     "config list", "engine", cmd_config_list},
    {"config show", "[<name>]",
     "the active config as the game ends up with it: settings off their defaults and what set "
     "them, keys, aliases; with a name, that file",
     "config show --json", "engine", cmd_config_show},
    {"config try", "<name>",
     "what would change if this config were loaded in the game, and what it asks for in vain; "
     "nothing is saved",
     "config try duel", "engine", cmd_config_try},
    {"config save", "<name>", "the active config saved under a name, by the game itself",
     "config save duel", "engine", cmd_config_save},
    {"config use", "<name>", "a config loaded and made the one every start has (backups kept)",
     "config use duel", "engine", cmd_config_use},
    {"config bind", "<key> [<command>]",
     "a key bound in the config, the rest of it as it was (\"\": to nothing; --remove: the "
     "game's default again); without a command, what it runs; the config is found by itself "
     "(config "
     "set --path=<file> changes any file)",
     "config bind mouse2 \"+jump\"", "engine", cmd_config_bind},
    {"config alias", "<name> [<body>]", "an alias made in the config (--remove: taken out)",
     "config alias zoom \"fov 30\"", "engine", cmd_config_alias},
    {"config get", "[<name>...]",
     "what any config file says itself, a player's or a server's, at --path=<file>: each name's "
     "value and line, or everything in its order",
     "config get --path=server.cfg timelimit fraglimit", "engine", cmd_config_get},
    {"config set", "[<name> <value>...]",
     "values changed in any config file, at --path=<file>, each where it stands and the rest as it "
     "was; many at once with --from=<file>, or --from=- for the standard input; all or none "
     "(settings set finds the player's own config itself)",
     "config set --path=server.cfg timelimit 10 --dry-run", "engine", cmd_config_set},
    {"config remove", "[<name>...]",
     "the lines that set these taken out of any config file, at --path=<file>",
     "config remove --path=server.cfg fraglimit", "engine", cmd_config_remove},
    {"config backups", "", "the configs as they were before each change made here, newest first",
     "config backups", "engine", cmd_config_backups},
    {"config restore", "<id>", "a config put back as a backup has it",
     "config restore 20270101-120000", "engine", cmd_config_restore},
    {"settings check", "[<file>]",
     "a config's mistakes: settings this game lacks, values none of its own fit, a setting set "
     "twice (the player's config.cfg when no file is named)",
     "settings check autoexec.cfg", "engine", cmd_settings_check},
    {"settings format", "[<file>]",
     "a config written back tidy (--comments: each setting's help above it; --pretty: sections, "
     "a fixed order, values aligned; --defaults: with --pretty, every other setting at its "
     "default; "
     "--write: in place)",
     "settings format --pretty --write", "engine", cmd_settings_format},
    {"settings import", "<file>",
     "a classic config written in this game's own names: each game's spelling of a setting by "
     "the setting's name and value, the rest as written (--fs_basegame=<game>: whose spellings; "
     "--write=<file>: the result saved there)",
     "settings import autoexec.cfg --fs_basegame=q2 --write=imported.cfg", "engine",
     cmd_settings_import},
    {"script help", "[<topic>]",
     "how the console language configs are written in works: the guide, then the live lists "
     "(topics: language, commands, values, functions, rulesets; --json: every topic's rows)",
     "script help functions --json", "engine", cmd_script_help},
    {"server check", "[<file>]",
     "a server cfg's mistakes, as settings check finds them (server.cfg when no file is named)",
     "server check", "engine", cmd_server_check},
    {"server format", "[<file>]",
     "a server cfg written back tidy, as settings format writes it (server.cfg when no file is "
     "named)",
     "server format --pretty", "engine", cmd_server_format},
    {"server settings", "[<prefix>]",
     "the dedicated server's settings: each value, where it was set (server.cfg's layers) and its "
     "default",
     "server settings sv_", "engine", cmd_server_settings},
    {"server set", "<name> <value>...",
     "a dedicated server's setting, or several, written to its server.cfg",
     "server set sv_hostname \"Friday frags\"", "engine", cmd_server_set},
    {"servers", "",
     "one game's servers, as servers find shows them (this CLI's own game, or --game=<word>)",
     "servers --has=dm --sort=players --json", "engine", cmd_servers},
    {"servers find", "[<words>]",
     "servers to play on, in every game the player has: by words (a map, a mode, a name), people "
     "on, free slots, ping and everything else the in-game browser filters by",
     "servers find duel --ping=60 --people=1 --free=1 --json", "engine", cmd_servers_find},
    {"servers filters", "",
     "all a search can be narrowed by: the search words, each game's own filters, the player's "
     "saved searches",
     "servers filters --game=all", "engine", cmd_servers_filters},
    {"servers join", "<host[:port]>",
     "the game started on a server the player chose, after asking it: a password, no free slot, a "
     "missing map or game is said first",
     "servers join 203.0.113.7:27500 --when-free=10", "engine", cmd_servers_join},
    {"masters", "",
     "the masters, hubs and rendezvous the game, its servers and the hub all ask: those the game "
     "ships, and one file each in the servers folder",
     "masters --json", "engine", cmd_masters},
    {"masters add", "<host:port>",
     "a master kept for every program: asked for its servers, and told of yours with --announce",
     "masters add master.example.org:27000 --name=example", "engine", cmd_masters_add},
    {"masters remove", "<name|host:port>",
     "a master taken out for every program; one the game "
     "ships is switched off",
     "masters remove example", "engine", cmd_masters_remove},
    {"route", "<host[:port]>",
     "the lowest-ping way to a server: straight, or through the forwarders the browser finds",
     "route 203.0.113.7:27500 --wait=4", "engine", cmd_route},
    {"server info", "<host[:port]>", "one server: its info, its rules and every player",
     "server info 192.168.1.20:27500", "engine", cmd_server_info},
    {"players", "<host[:port]>", "the players on one server: name, frags, team, ping",
     "players 192.168.1.20", "engine", cmd_players},
    {"rcon", "<host[:port]> <command...>",
     "a command run on a server's console by its remote console password",
     "rcon 192.168.1.20 --password-file=rcon.txt -- status", "engine", cmd_rcon},
    {"host", "", "host a game: in the window (a listen server) or, --dedicated, a server process",
     "host --dedicated --map=dm4 --name=\"Friday frags\" --maxclients=8", "engine", cmd_host},
    {"host list", "", "the servers this CLI started, and whether each still runs",
     "host list --json", "engine", cmd_host_list},
    {"host stop", "<port>|--all", "a server this CLI started, stopped", "host stop 27500", "engine",
     cmd_host_stop},
    {"host send", "<port> <line...>",
     "a console line sent to a server or a hosting window this CLI started, run as typed on its "
     "console (mod arena switches a server's mods; a window's setting changes live)",
     "host send 27500 mod arena", "engine", cmd_host_send},
    {"service add", "<name> -- <program> [<its arguments>...]",
     "one of the game's programs (a server, a TV, a proxy, a forwarder, a hub) kept running by the "
     "system, started again after a crash and a reboot; --dry-run shows every file and command",
     "service add friday --dry-run -- <program> --port=27500", "engine", cmd_service_add},
    {"service list", "", "the services added here, and whether each runs", "service list --json",
     "engine", cmd_service_list},
    {"service show", "<name>", "one service: what it runs, its process, its log and its file",
     "service show friday", "engine", cmd_service_show},
    {"service start", "<name>", "a stopped service started", "service start friday", "engine",
     cmd_service_start},
    {"service stop", "<name>", "a service stopped until it is started, or the machine is",
     "service stop friday", "engine", cmd_service_stop},
    {"service restart", "<name>", "a service stopped and started (a changed cfg read again)",
     "service restart friday", "engine", cmd_service_restart},
    {"service remove", "<name>", "a service stopped and taken out of the system for good",
     "service remove friday", "engine", cmd_service_remove},
    {"service run", "<name>",
     "a service's program run here and started again when it fails: what the task on Windows runs",
     "service run friday", "engine", cmd_service_run},
    {"join", "<host[:port]>", "start the game on a server (a friend's game)",
     "join 192.168.1.20:27500", "engine", cmd_join},
    {"link open", "<link>",
     "a hub's Join, Spectate, Watch or Play link opened in the game (a demo fetched first)",
     "link open shooters-edge://join/192.168.1.20:27500", "engine", cmd_link_open},
    {"link register", "",
     "this game's links made to open in it: a hub's buttons then start the game",
     "link register --dry-run", "engine", cmd_link_register},
    {"account signup", "<name>",
     "an account made at a master's account service: one name on every server, any game",
     "account signup Ranger --master=hub.example.org --password=<it>", "engine",
     cmd_account_signup},
    {"account signin", "<name>", "signed in: a ticket kept for 24 hours that servers check",
     "account signin Ranger --password=<it>", "engine", cmd_account_signin},
    {"account code", "[<name>]",
     "a one-time login code for a classic client's console (login <name> <code>), bought with "
     "the ticket kept by account signin, else with the password",
     "account code Ranger --password=<it>", "engine", cmd_account_code},
    {"account recover", "<name> <recovery code>",
     "a new password set with the recovery code shown at sign-up",
     "account recover Ranger K7QF-29MD-AB12-CD34 --password=<new>", "engine", cmd_account_recover},
    {"account show", "", "the account service used last, its key, and whose ticket is kept",
     "account show --json", "engine", cmd_account_show},
    {"friends list", "", "your friends, where each plays now, and the requests waiting",
     "friends list", "engine", cmd_friends_list},
    {"friends add", "<name>",
     "a friend request sent, or one you got accepted: friends once both have asked",
     "friends add Ranger", "engine", cmd_friends_add},
    {"friends remove", "<name>", "a friend, or a request, removed", "friends remove Ranger",
     "engine", cmd_friends_remove},
    {"friends block", "<name>",
     "a player blocked: they can no longer ask you, invite you or see where you play",
     "friends block Ranger", "engine", cmd_friends_block},
    {"friends unblock", "<name>", "a block lifted", "friends unblock Ranger", "engine",
     cmd_friends_unblock},
    {"friends invite", "<name>", "a friend invited to a server (--where=<host:port>, --note=)",
     "friends invite Ranger --where=192.168.1.20:27500 --note=2on2?", "engine", cmd_friends_invite},
    {"friends invites", "", "the invites friends sent you, read once", "friends invites", "engine",
     cmd_friends_invites},
    {"friends status", "<offline|online|lobby|playing>",
     "what your friends see of you (--where=<host:port>, --words=<map and mode>); the game sets it "
     "itself while it runs",
     "friends status playing --where=192.168.1.20:27500 --words=dm4", "engine", cmd_friends_status},
    {"ranked find", "<mode>",
     "a ranked game found by your ladder rating on a server that offered seats (--duo=<name> for "
     "2on2, --for=<s> to keep looking)",
     "ranked find 1on1 --for=120", "engine", cmd_ranked_find},
    {"ranked status", "", "whether you are waiting for a ranked game, or where it is",
     "ranked status", "engine", cmd_ranked_status},
    {"ranked leave", "", "stop looking for a ranked game", "ranked leave", "engine",
     cmd_ranked_leave},
    {"logs", "[<name>]", "the logs of what this CLI started, or the end of one",
     "logs dedicated-27500 --lines=40", "engine", cmd_logs},
};

constexpr Flag kCommon[] = {
    {"json", "", "answer with one JSON object"},
    {"settings", "<dir>", "the folder of the player's config.cfg (default: the game's own)"},
    {"logs", "<dir>", "where started programs' logs go (default: the game's)"},
    {"state", "<dir>", "where the hosted servers are recorded (default: the game's)"},
    {"bin", "<dir>", "where the game's programs are (default: beside this CLI)"},
};

const std::vector<Flag> kAccountFlags = {
    {"master", "<host[:port]>",
     "the account service (a hub run with --accounts, or a server that is its own master); kept "
     "for the next time"},
    {"key", "<hex>", "the service's key, when known (otherwise learned at the first contact)"},
    {"password", "<text>", "the password (otherwise one line of standard input)"},
    {"wait", "<s>", "the most seconds to wait for the service (default 4)"}};

// The friends' commands ask with the kept ticket: the service and the wait, no password.
const std::vector<Flag> kFriendsFlags = {kAccountFlags[0], kAccountFlags[3]};

std::vector<Flag> with(std::vector<Flag> a, const std::vector<Flag>& b) {
  a.insert(a.end(), b.begin(), b.end());
  return a;
}

// A change to a config: which one, and past the running game.
const std::vector<Flag> kChangeFlags = {
    {"file", "<config>",
     "this config instead: a named one, autoexec, or a path (made when it is not there)"},
    {"while-running", "", "also while the game runs, which may write over it when it quits"}};
const Flag kFile = {"path", "<file>",
                    "the config file, wherever it is, from the folder you are in"};
const Flag kOneGame = {"one-game", "",
                       "for the game picked only (every game reads the player's config otherwise)"};
// Whose settings (sides.hpp): every `settings` and `config` command takes these.
const std::vector<Flag> kScopeFlags = {
    {"side", "<client|server|tv|proxy|hub|forward>",
     "whose settings (default client, the player's own; all: to find one wherever it is)"},
    {"game", "<name>", "the game meant (all, with settings search: every game)"},
    {"port", "<n>", "with --side=server: that port's own config, over server.cfg"}};
// A question the game answers by starting.
const std::vector<Flag> kFindFlags = {
    {"game", "<word|all>", "one game, or all (servers find: every game the player has)"},
    {"has", "<text>", "only servers with this in their name, map, mode, mod, players or address"},
    {"map", "<name>", "only on this map"},
    {"player", "<name>", "only with this player on"},
    {"country", "<xx>", "only servers in this country (its two letters)"},
    {"people", "<n>", "only with at least this many people on (bots not counted)"},
    {"free", "<n>", "only with at least this many free slots"},
    {"ping", "<ms>", "only as near as this"},
    {"mode", "<mode>", "only this mode (ffa, team, duel, coop, a mod's word)"},
    {"mod", "<folder>", "only this game or mod folder"},
    {"not-empty", "", "only servers with somebody on"},
    {"not-full", "", "only servers with a free slot"},
    {"only-empty", "", "only servers with nobody on"},
    {"no-bots-only", "", "none with bots and no people"},
    {"no-password", "", "none that take a password"},
    {"silent", "", "those that didn't answer too"},
    {"info", "<words>",
     "+key=pattern shows and -key=pattern hides by the servers' own settings (the pattern a "
     "regular expression)"},
    {"filter", "<NAME=CHOICE,...>", "a game's own filters (servers filters lists them)"},
    {"saved", "<name|number,...>", "the player's saved searches (sb_filter1 to sb_filter9)"},
    {"my-filters", "", "with what the player's own browser hides and sorts by now"},
    {"sort", "<column>",
     "ping (the default), players, name, map, mode, game, address, fraglimit, timelimit or skill; "
     "a - before it turns it round"},
    {"limit", "<n>", "at most this many (default 20; 0: all)"},
    {"routes", "", "look for nearer ways through forwarders too"},
    {"lan", "<0|1>", "look on the LAN (default: the player's sb_lan)"},
    {"master", "<host:port,...>", "masters to ask, beside the player's"},
    {"server", "<host:port,...>", "servers to ask, beside the player's favourites"},
    {"rendezvous", "<host:port>",
     "the rendezvous whose listed games are shown too (default: the player's sb_rendezvous)"},
    {"shared-servers", "<dir>", "the servers folder whose masters are asked too"},
    {"wait", "<s>", "the most seconds to wait for replies (default 10)"}};

const Flag kArgs = {"args", "<words>",
                    "the command line the player starts the game with (\"+set fov 110\")"};

const std::vector<CommandFlags>& flag_table() {
  static const std::vector<CommandFlags> table = {
      {"settings list",
       {
           {"changed", "", "only the settings off their default"},
       }},
      {"settings set", with(kChangeFlags, {kOneGame})},
      {"settings reset", with(kChangeFlags, {kOneGame})},
      {"settings search", {{"most", "<n>", "at most this many (default 25)"}}},
      {"settings trace",
       {{"with", "<config>", "as if this config had been loaded after the start"}, kArgs}},
      {"config list", {kArgs}},
      {"config show", {{"all", "", "every setting and key, also those at their defaults"}, kArgs}},
      {"config try", {kArgs}},
      {"config save", {{"force", "", "also over a config of that name (a backup is kept)"}}},
      {"config use", {kChangeFlags[1]}},
      {"config bind",
       with(kChangeFlags,
            {{"remove", "", "the config's line for it taken out: the game's default again"},
             {"mode", "<mode>", "where the key works: game (the default), menu, console or demo"},
             kOneGame,
             kArgs})},
      {"config alias", with(kChangeFlags, {{"remove", "", "the alias taken out"}, kOneGame})},
      {"config restore", {kChangeFlags[1]}},
      {"config get", {kFile, kOneGame}},
      {"config set",
       {kFile,
        {"from", "<file|->",
         "config lines to take in: a name and a value, set, seta, bind, alias; - reads them from "
         "the standard input (names on the command line go over them)"},
        {"dry-run", "", "say each value as it is and as it would be, write nothing"},
        {"create", "", "make the file when it is not there"},
        {"force", "", "also a value the setting does not take"},
        kOneGame,
        kChangeFlags[1]}},
      {"config remove",
       {kFile,
        {"from", "<file|->", "the names, one a line; - reads them from the standard input"},
        {"dry-run", "", "say what would go, write nothing"},
        kOneGame,
        kChangeFlags[1]}},
      {"settings format",
       {{"comments", "", "each setting's one sentence of help above it"},
        {"pretty", "", "sections in a fixed order, values aligned, and the comments"},
        {"defaults", "", "with --pretty: every setting the file leaves alone too, at its default"},
        {"write", "", "rewrite the file in place (default: print it)"}}},
      {"settings import",
       {{"write", "<file>", "save the result to this new file (default: print it)"}}},
      {"server format",
       {{"comments", "", "each setting's one sentence of help above it"},
        {"pretty", "", "sections in a fixed order, values aligned, and the comments"},
        {"defaults", "", "with --pretty: every setting the file leaves alone too, at its default"},
        {"write", "", "rewrite the file in place (default: print it)"}}},
      {"install-skills",
       {{"global", "", "for every folder: in the home folder"},
        {"path", "<dir>", "in this folder (default: the one you are in)"},
        {"force", "", "also over a skill of the same name that is yours, or that you changed"},
        {"dry-run", "", "say what would be written, write nothing"}}},
      {"masters",
       {{"game", "<id>", "only this game's, and those of every game"},
        {"shared-servers", "<dir>", "the servers folder (default: the player's own)"}}},
      {"masters add",
       {{"name", "<name>", "the file's name (default: the address's host)"},
        {"game", "<id>", "the game it lists (default: any)"},
        {"type", "<game|community|hub|rendezvous>",
         "game: the game's own kind of master (the default); community: one this game's servers "
         "report to; hub: a hub's web address"},
        {"announce", "", "the servers you run are announced to it (default: it is only asked)"},
        {"dry-run", "", "say what would be kept, write nothing"},
        {"shared-servers", "<dir>", "the servers folder (default: the player's own)"}}},
      {"masters remove",
       {{"game", "<id>", "only as this game's (default: wherever it is named)"},
        {"shared-servers", "<dir>", "the servers folder (default: the player's own)"}}},
      {"servers", kFindFlags},
      {"servers find", kFindFlags},
      {"servers filters",
       {{"game", "<word|all>", "whose (default: every game the player has)"},
        {"shared-servers", "<dir>", "the servers folder (default: the player's own)"}}},
      {"servers join",
       {{"game", "<word>", "the game it runs (default: asked of the server)"},
        {"password", "<text>", "the server's password, as its owner gave it to the player"},
        {"spectate", "", "watch in place of playing"},
        {"when-free", "<minutes>",
         "wait for a free slot on a full server (default 10, at most 30)"},
        {"anyway", "", "start the game whatever the server said, or when it said nothing"},
        {"reach", "<session[/host/tag]>",
         "join a listed game through its rendezvous (the `reach` a servers row gives)"},
        {"rendezvous", "<host:port>",
         "the rendezvous --reach goes through (default: sb_rendezvous)"},
        {"wait", "<s>", "the most seconds to wait for its answer (default 3)"},
        {"shared-servers", "<dir>", "the servers folder (default: the player's own)"},
        {"dry-run", "", "say what would be started, start nothing"}}},
      {"route",
       {{"lan", "<0|1>", "look on the LAN (default: the player's sb_lan)"},
        {"master", "<host:port,...>", "masters to ask, beside the player's sb_masters"},
        {"server", "<host:port,...>", "servers and forwarders to ask, beside sb_servers"},
        {"wait", "<s>", "the most seconds to wait for each step's replies (default 3)"}}},
      {"server info",
       {{"game", "<word>", "the game it runs (default: asked of the server)"},
        {"wait", "<s>", "the most seconds to wait for the reply (default 2)"}}},
      {"players",
       {{"game", "<word>", "the game it runs (default: asked of the server)"},
        {"wait", "<s>", "the most seconds to wait for the reply (default 2)"}}},
      {"rcon",
       {{"password-file", "<path>",
         "a file whose first line is the server's remote console password"},
        {"password", "<text>", "the password itself (default: the setting rcon_password)"},
        {"wait", "<s>", "the most seconds to wait for the reply (default 2)"}}},
      {"host",
       {{"dedicated", "", "a server process of its own, kept running after the CLI and the window"},
        {"map", "<name>", "the first map"},
        {"name", "<text>", "the server's name in the browser"},
        {"port", "<n>", "the port (default the game's)"},
        {"maxclients", "<n>", "the most players"},
        {"password", "<text>", "the password joining takes"},
        {"cfg", "<file>", "cfg lines handed to the server, run after its own (dedicated)"},
        {"open-port", "", "ask the home router to forward the port, and say the public address"},
        {"gateway", "<address>", "the router --open-port asks (default: the default route's)"},
        {"listed", "<host:port>", "list the game at this rendezvous, found even behind a router"},
        {"dry-run", "", "say what would be started, start nothing"}}},
      {"host stop", {{"all", "", "every server this CLI started"}}},
      {"service add",
       {{"dry-run", "", "show the file, where it goes and the commands; write and run nothing"},
        {"system", "",
         "started with the machine, before anyone logs in, for all its users: the commands that "
         "need an administrator are given to run by hand"},
        {"folder", "<dir>", "the folder it runs in (default: one of its own in the CLI's state)"}}},
      {"join",
       {{"reach", "<session[/host/tag]>",
         "join a listed game through its rendezvous (the `reach` a servers row gives)"},
        {"rendezvous", "<host:port>",
         "the rendezvous --reach goes through (default: sb_rendezvous)"},
        {"dry-run", "", "say what would be started, start nothing"}}},
      {"link open", {{"dry-run", "", "say what would be fetched and started, do neither"}}},
      {"link register", {{"dry-run", "", "say which files and commands it takes, do nothing"}}},
      {"logs", {{"lines", "<n>", "the last this many lines (default 30)"}}},
      {"path",
       {{"path-only", "",
         "only the path, for a script: with a name, that place's; with --files, its files' paths "
         "one a line"},
        {"files", "", "with --path-only and a name: the files' paths, newest first"}}},
      {"account signup", kAccountFlags},
      {"account signin", kAccountFlags},
      {"account code", kAccountFlags},
      {"account recover", kAccountFlags},
      {"friends list", kFriendsFlags},
      {"friends add", kFriendsFlags},
      {"friends remove", kFriendsFlags},
      {"friends block", kFriendsFlags},
      {"friends unblock", kFriendsFlags},
      {"friends invites", kFriendsFlags},
      {"friends invite", with(kFriendsFlags, {{"where", "<host:port>", "the server to meet on"},
                                              {"note", "<text>", "a few words to the friend"}})},
      {"friends status",
       with(kFriendsFlags, {{"where", "<host:port>", "the server you are on"},
                            {"words", "<text>", "the map and mode, as friends read them"}})},
      {"ranked find", with(kFriendsFlags, {{"duo", "<name>", "your duo, for a 2on2"},
                                           {"for", "<s>", "keep looking this long"}})},
      {"ranked status", kFriendsFlags},
      {"ranked leave", kFriendsFlags},
  };
  return table;
}

const Command* find_command(const Spec& spec, std::string_view name) {
  for (const Command& c : kEngine)
    if (name == c.name) return &c;
  for (const Command& c : toolkit_commands())
    if (name == c.name && toolkit_offers(spec, c.name)) return &c;
  for (const Command& c : spec.commands)
    if (name == c.name) return &c;
  return nullptr;
}

std::vector<const Command*> all_commands(const Spec& spec) {
  std::vector<const Command*> out;
  for (const Command& c : kEngine) out.push_back(&c);
  for (const Command& c : toolkit_commands())
    if (toolkit_offers(spec, c.name)) out.push_back(&c);
  for (const Command& c : spec.commands) out.push_back(&c);
  return out;
}

std::string flags_line(const Flag& f) {
  return std::string("--") + f.name + (f.value[0] != '\0' ? std::string("=") + f.value : "");
}

std::string kebab(std::string_view s) {
  std::string out(s);
  for (char& c : out)
    if (c == '_') c = '-';
  return out;
}

int run_help(Ctx& ctx) {
  const std::string which =
      ctx.words.empty() ? "" : ctx.words[0] + (ctx.words.size() > 1 ? " " + ctx.words[1] : "");
  // A group's first word ("controls") names all its commands.
  const auto group = [&](const Command* c) {
    return ctx.words.size() == 1 && std::string_view(c->name).starts_with(which + " ");
  };
  if (!which.empty() && find_command(ctx.spec, which) == nullptr &&
      find_command(ctx.spec, ctx.words[0]) == nullptr &&
      std::ranges::none_of(all_commands(ctx.spec), group))
    return refuse(ctx, 2, "no command is called '" + which + "'",
                  std::string(ctx.spec.cli) + " help");
  if (ctx.json) {
    ctx.out += catalog_json(ctx.spec) + "\n";
    return 0;
  }
  ctx.out += help_text(
      ctx.spec, find_command(ctx.spec, which) ? which : (ctx.words.empty() ? "" : ctx.words[0]));
  return 0;
}

}  // namespace

std::string Ctx::flag(std::string_view name, std::string_view fallback) const {
  const auto it = flags.find(name);
  return it == flags.end() ? std::string(fallback) : it->second;
}

namespace {

bool of_a_server(std::string_view command) {
  return command == "server settings" || command == "server set" || command == "server check" ||
         command == "server format";
}

// Whether `--side` and `--game` go with a command; the `server` ones are on the server's side.
bool scoped(std::string_view command) {
  return command.starts_with("settings ") || command.starts_with("config ") || of_a_server(command);
}

// `--path x` read as `--path=x`: a flag that takes a value and was given none has the word after
// it, which was read as one of the command's own.
void take_next_words(Ctx& ctx, const std::vector<std::string>& args) {
  std::vector<Flag> flags = flags_of(ctx.spec, ctx.command);
  flags.insert(flags.end(), std::begin(kCommon), std::end(kCommon));
  flags.insert(flags.end(), ctx.spec.flags.begin(), ctx.spec.flags.end());
  for (size_t k = 0; k + 1 < args.size() && args[k] != "--"; ++k) {
    const std::string &a = args[k], &word = args[k + 1];
    if (a.size() < 3 || !a.starts_with("--") || a.find('=') != a.npos || word.starts_with("--"))
      continue;
    const std::string name = a.substr(2);
    const bool takes = std::any_of(flags.begin(), flags.end(), [&](const Flag& f) {
      return name == f.name && f.value[0] != '\0';
    });
    if (!takes) continue;
    // The word is the command's own by its place: as many of them come after it here as there.
    size_t after = 0;
    bool rest = false;
    for (size_t j = k + 2; j < args.size(); ++j) {
      if (!rest && args[j] == "--")
        rest = true;
      else if (rest || args[j].size() <= 2 || !args[j].starts_with("--"))
        ++after;
    }
    if (after >= ctx.words.size()) continue;  // one of the command's name, or taken already
    const size_t at = ctx.words.size() - 1 - after;
    if (ctx.words[at] != word) continue;
    ctx.words.erase(ctx.words.begin() + static_cast<long>(at));
    ctx.flags[name] = word;
  }
}

}  // namespace

std::span<const Command> engine_commands() { return kEngine; }
std::span<const Flag> common_flags() { return kCommon; }
std::span<const Flag> command_flags(std::string_view command) {
  for (const CommandFlags& c : flag_table())
    if (command == c.command) return c.flags;
  return toolkit_flags(command);
}
std::vector<Flag> flags_of(const Spec& spec, std::string_view command) {
  const std::span<const Flag> own = command_flags(command);
  std::vector<Flag> out(own.begin(), own.end());
  if (scoped(command)) out.insert(out.end(), kScopeFlags.begin(), kScopeFlags.end());
  for (const CommandFlags& c : spec.command_flags)
    if (command == c.command) out.insert(out.end(), c.flags.begin(), c.flags.end());
  return out;
}

bool try_places(Ctx& ctx) {
  if (ctx.located) return true;
  if (!ctx.locate_error.empty()) return false;
  Places p;
  std::string error;
  const bool found = ctx.spec.locate == nullptr || ctx.spec.locate(ctx, p, error);
  const std::string prefs = prefs_dir(ctx.spec.prefs_org, ctx.spec.prefs_app);
  if (p.state.empty()) p.state = prefs.empty() ? "cli" : (fs::path(prefs) / "cli").string();
  if (!found) {
    // The CLI's own notes and backups have their place with no game there too.
    ctx.places.state = ctx.has("state") ? ctx.flag("state") : p.state;
    ctx.locate_error = error;
    return false;
  }
  if (p.logs.empty()) p.logs = prefs.empty() ? "logs" : (fs::path(prefs) / "logs").string();
  if (p.settings.empty()) p.settings = prefs.empty() ? "." : prefs;
  if (ctx.has("settings")) p.settings = ctx.flag("settings");
  if (ctx.has("logs")) p.logs = ctx.flag("logs");
  if (ctx.has("state")) p.state = ctx.flag("state");
  ctx.places = p;
  ctx.located = true;
  return true;
}

bool need_places(Ctx& ctx) {
  if (try_places(ctx)) return true;
  refuse(ctx, 1, ctx.locate_error,
         "pass --settings=<dir>, or the game's own flags (" + std::string(ctx.spec.cli) + " help)");
  return false;
}

int answer(Ctx& ctx, const std::string& result, const std::string& text, const std::string& summary,
           const std::string& next) {
  if (ctx.json) {
    ctx.out += json_obj({{"command", json_str(ctx.command)},
                         {"ok", json_bool(true)},
                         {"result", result.empty() ? "{}" : result},
                         {"summary", json_str(summary)},
                         {"next", json_str(next)}}) +
               "\n";
    return 0;
  }
  ctx.out += text;
  if (!text.empty() && text.back() != '\n') ctx.out += '\n';
  if (!summary.empty()) ctx.out += summary + "\n";
  if (!next.empty()) ctx.out += "next: " + next + "\n";
  return 0;
}

int refuse(Ctx& ctx, int exit, const std::string& error, const std::string& next) {
  if (ctx.json) {
    ctx.out += json_obj({{"command", json_str(ctx.command)},
                         {"ok", json_bool(false)},
                         {"exit", std::to_string(exit)},
                         {"error", json_str(error)},
                         {"next", json_str(next)}}) +
               "\n";
  } else {
    ctx.out += std::string(ctx.spec.cli) + ": " + error + "\nnext: " + next + "\n";
  }
  return exit;
}

std::string help_text(const Spec& spec, std::string_view command) {
  std::string out;
  if (!command.empty()) {
    for (const Command* c : all_commands(spec)) {
      const std::string_view n = c->name;
      if (n != command &&
          !(n.starts_with(command) && n.size() > command.size() && n[command.size()] == ' '))
        continue;
      out += std::string(spec.cli) + " " + c->name +
             (c->args[0] ? std::string(" ") + c->args : "") + "\n  " + c->summary + "\n  e.g. " +
             spec.cli + " " + c->example + "\n";
      for (const Flag& f : flags_of(spec, c->name))
        out += "  " + flags_line(f) + "  " + f.help + "\n";
    }
    out += "every command: --json (one JSON object), --settings=<dir>, --bin=<dir>";
    for (const Flag& f : spec.flags) out += ", " + flags_line(f);
    return out + "\n";
  }
  out += std::string(spec.cli) + ": " + spec.title +
         " for agents and players: everything but the playing. Answers are text, or one JSON "
         "object with --json.\n";
  std::string group;
  for (const Command* c : all_commands(spec)) {
    if (group != c->group) {
      group = c->group;
      out += group == "engine" ? std::string("\n") : "\n" + group + ":\n";
    }
    std::string head = std::string("  ") + c->name + (c->args[0] ? std::string(" ") + c->args : "");
    if (head.size() < 34) head.append(34 - head.size(), ' ');
    out += head + " " + c->summary + "\n";
  }
  out += "\nevery command: --json, --settings=<dir>, --logs=<dir>, --state=<dir>, --bin=<dir>";
  for (const Flag& f : spec.flags) out += ", " + flags_line(f);
  out += "\n`" + std::string(spec.cli) + " help <command>` names its flags and an example.\n";
  return out;
}

std::string catalog_json(const Spec& spec) {
  const auto flags_json = [](std::span<const Flag> flags) {
    std::vector<std::string> out;
    for (const Flag& f : flags)
      out.push_back(json_obj(
          {{"name", json_str(f.name)}, {"value", json_str(f.value)}, {"help", json_str(f.help)}}));
    return json_arr(out);
  };
  std::vector<std::string> commands;
  for (const Command* c : all_commands(spec))
    commands.push_back(json_obj({{"name", json_str(c->name)},
                                 {"args", json_str(c->args)},
                                 {"summary", json_str(c->summary)},
                                 {"example", json_str(std::string(spec.cli) + " " + c->example)},
                                 {"group", json_str(c->group)},
                                 {"flags", flags_json(flags_of(spec, c->name))}}));
  std::vector<Flag> every(kCommon, kCommon + std::size(kCommon));
  every.insert(every.end(), spec.flags.begin(), spec.flags.end());
  return json_obj({{"command", json_str("help")},
                   {"ok", json_bool(true)},
                   {"result", json_obj({{"cli", json_str(spec.cli)},
                                        {"game", json_str(spec.game)},
                                        {"title", json_str(spec.title)},
                                        {"commands", json_arr(commands)},
                                        {"flags", flags_json(every)}})},
                   {"summary", json_str(std::to_string(commands.size()) + " commands")},
                   {"next", json_str("")}});
}

std::string skill_text(const Spec& spec) {
  const std::string cli = spec.cli;
  std::string out = "---\nname: " + kebab(spec.game) + "\ndescription: \"Use to do anything with " +
                    spec.title +
                    " but play it, for its player: change a setting, find a server "
                    "and who is on it, host a game or join a friend's, run a command on a server, "
                    "read what went wrong. Drive it with `" +
                    cli +
                    "`; every answer is JSON with "
                    "--json.\"\n---\n\n";
  out += "# " + std::string(spec.title) + " through `" + cli + "`\n\n";
  out += "`" + cli + "` sits beside the game's programs (`" + spec.window + "`" +
         (spec.server[0] ? std::string(", `") + spec.server + "`" : "") +
         "). It does everything a player does outside a match. Run it with `--json` and read the "
         "one object it prints: `ok`, `result`, `summary` and `next` (on a refusal `error` and "
         "`next`, the exact next step; exit 1 refused, 2 a usage error). `" +
         cli + " help <command>` names a command's flags.\n\n";
  out +=
      "## The loop\n\n"
      "1. `" +
      cli +
      " path --json`: the install, the settings folder, the player's files and which programs "
      "are there (`path <name>` lists one folder's files). A refusal here says which folder to "
      "pass.\n"
      "2. Run the command the person asked for, with `--json`; follow `next` when `ok` is false.\n"
      "3. Tell the person what changed in their words (the setting's help, the server's name), "
      "never the JSON.\n\n";
  out += "## Commands\n\n| Command | What |\n| --- | --- |\n";
  for (const Command* c : all_commands(spec))
    out += "| `" + cli + " " + c->name + (c->args[0] ? std::string(" ") + c->args : "") + "` | " +
           c->summary + " |\n";
  out +=
      "\n## Rules\n\n"
      "- Settings: find the name first (`settings search <words> --json`), then `settings set`. "
      "`settings trace <name>` says what the game ends up with and why. The game writes its config "
      "when it quits, so a change is refused while it runs: have the player quit it, or type the "
      "same `<name> <value>` in its console. A whole config looked at, tried, saved or changed: "
      "the "
      "`config` commands; every change keeps a backup.\n"
      "- A server's settings (`sv_` names, the rules) are the server's: `server set` writes "
      "them to the dedicated server's server.cfg; `server settings` says where each value came "
      "from.\n"
      "- Hosting: `host --dedicated` keeps the server running after the CLI exits; `host list` "
      "shows it, `host send <port> mod <name>` switches its mods and `host stop <port>` ends it. "
      "`host send` reaches a window that `host` started too: a setting changed live, its answer "
      "read with `logs listen-<port>`. "
      "Tell the person the address friends join: this "
      "machine's LAN address and the port, and that a game over the internet needs the port "
      "forwarded on their router.\n"
      "- A server that must be there after a reboot is a service: `service add <name> --dry-run "
      "-- <program> <its arguments>` shows what it puts where; show the person that before you run "
      "it without `--dry-run`. `service list`, `service stop <name>` and `service remove <name>` "
      "look after it.\n"
      "- Joining: `servers --has=<friend's server name>` finds it, `players <address>` says "
      "who is on it, `join <address>` starts the game there.\n"
      "- Something went wrong: `logs` lists the logs of what the CLI started; `logs <name>` "
      "prints the end of one.\n"
      "- Never start or stop a server, or join one, that the person did not ask for.\n";
  if (!spec.notes.empty()) out += "\n## " + std::string(spec.title) + "\n\n" + spec.notes + "\n";
  return out;
}

std::string prefs_dir(std::string_view org, std::string_view app) {
  fs::path base;
#ifdef _WIN32
  if (const char* a = std::getenv("APPDATA"); a != nullptr && *a) base = a;
#elif defined(__APPLE__)
  if (const char* h = std::getenv("HOME"); h != nullptr && *h)
    base = fs::path(h) / "Library" / "Application Support";
#else
  if (const char* x = std::getenv("XDG_DATA_HOME"); x != nullptr && *x)
    base = x;
  else if (const char* h = std::getenv("HOME"); h != nullptr && *h)
    base = fs::path(h) / ".local" / "share";
#endif
  if (base.empty()) return {};
  if (!org.empty()) base /= std::string(org);
  base /= std::string(app);
  std::string s = base.string();
  s += static_cast<char>(fs::path::preferred_separator);
  return s;
}

int run(const Spec& spec, const std::vector<std::string>& args, std::string& out,
        const std::string& self_dir) {
  Ctx ctx(spec);
  ctx.self_dir = self_dir;
  std::vector<std::string> words;
  bool rest = false;
  for (const std::string& a : args) {
    if (!rest && a == "--") {
      rest = true;
    } else if (!rest && a.size() > 2 && a.starts_with("--")) {
      const size_t eq = a.find('=');
      ctx.flags[a.substr(2, eq == std::string::npos ? std::string::npos : eq - 2)] =
          eq == std::string::npos ? "" : a.substr(eq + 1);
    } else {
      words.push_back(a);
    }
  }
  ctx.json = ctx.has("json");
  // `<command> --help` asks as `help <command>` does.
  if (ctx.flags.erase("help") > 0) words.insert(words.begin(), "help");
  if (words.empty()) words.push_back("help");
  const Command* c = nullptr;
  size_t used = 0;
  if (words.size() >= 2) c = find_command(spec, words[0] + " " + words[1]), used = 2;
  if (c == nullptr) c = find_command(spec, words[0]), used = 1;
  if (c == nullptr) {
    ctx.command = words[0];
    const int rc =
        refuse(ctx, 2, "no command is called '" + words[0] + "'", std::string(spec.cli) + " help");
    out = ctx.out;
    return rc;
  }
  ctx.command = c->name;
  ctx.words.assign(words.begin() + static_cast<long>(used), words.end());
  take_next_words(ctx, args);
  // Every flag must be one this command or every command takes: a typo is said, not ignored.
  for (const auto& [name, value] : ctx.flags) {
    bool known = false;
    for (const Flag& f : kCommon) known = known || name == f.name;
    for (const Flag& f : spec.flags) known = known || name == f.name;
    for (const Flag& f : flags_of(spec, c->name)) known = known || name == f.name;
    if (!known) {
      const int rc = refuse(ctx, 2, "--" + name + " is no flag of '" + c->name + "'",
                            std::string(spec.cli) + " help " + c->name);
      out = ctx.out;
      return rc;
    }
  }
  int rc = 0;
  if (std::string_view(c->name) == "help") {
    rc = run_help(ctx);
  } else if (std::string_view(c->name) == "skill") {
    ctx.out += skill_text(spec);
  } else {
    if (of_a_server(c->name)) ctx.side = Side::server;
    if (scoped(c->name)) rc = take_scope(ctx);
    if (rc == 0) rc = c->run(ctx);
  }
  out = ctx.out;
  return rc;
}

int main(int argc, char** argv, const Spec& spec) {
  // What the engine's libraries print on the way (a status line, a warning) goes to the errors,
  // so the answer on the output stays one text or one JSON object.
  core::output::set_output_sink([](const core::output::LogLine& line, void*) {
    if (line.level == core::output::Level::status) return;
    std::fprintf(stderr, "%.*s\n", static_cast<int>(line.message.size()), line.message.data());
  });
  std::vector<std::string> args(argv + 1, argv + argc);
  std::string out;
  const int rc = run(spec, args, out, self_dir(argc > 0 ? argv[0] : nullptr));
  std::fwrite(out.data(), 1, out.size(), stdout);
  return rc;
}

}  // namespace ge::gamecli
