// THE DEDICATED SERVER'S OWN CONSOLE WORDS, per game: the words QuakeWorld's and Quake II's server
// take through `ServerGame::console` (qw_game.cpp's and q2_game.cpp's `console_line`: the
// masters, the admin's lists, the relay, the files, the rules' `map`), declared so the server's
// console registers them (engine/server/server.hpp's GameWord): Tab completes them, `cmdlist` and
// the reference manual list them. A word added to a `console_line` path is added here too, or it
// runs but no list shows it; `tests/shooters_edge_server_words_test.cpp` holds the tables (one
// row a word, its help in a player's words, no word the console's own).
//
// ge:summary The dedicated server's own console words per game, for Tab and the manual
// ge:keywords server-words game-words console-words dedicated-server manual tab-completion
// ge:keywords kick status map changelevel setmaster heartbeat addip mvdrecord
// ge:skill console net
// ge:test tests/shooters_edge_server_words_test.cpp
#pragma once

#include "server/server.hpp"

namespace shooters_edge::net {

// QuakeWorld's: the masters, then the rules' own (server/commands.cpp's console lines).
inline constexpr ge::server::GameWord kQwServerWords[] = {
    {"map", "map <name>: start a new match on that map"},
    {"changelevel", "changelevel <name>: Goes on to that map, keeping the players."},
    {"restart", "restart: Plays the map again from its start."},
    {"say", "say <text>: a chat line to every player, from the console"},
    {"localinfo",
     "localinfo <key> <value>: Sets a value the server's rules read and players never see."},
    {"floodprot",
     "floodprot <lines> <seconds> <wait>: Sets how fast a player may chat: that many lines in that "
     "many seconds, or they wait."},
    {"setmaster", "setmaster <address>...: Sets the master servers the server is listed on."},
    {"heartbeat", "heartbeat: Tells the master servers about the server now."},
};

// Quake II's: the relay, the admin's words and lists, the files, saves, the masters, the map's
// words, then the rules' own. Our spelling first; `also` the game's own spelling of it.
inline constexpr ge::server::GameWord kQ2ServerWords[] = {
    // The rules.
    {"map", "map <name>: start a new game on that map"},
    {"gamemap", "gamemap <name>: Goes on to that map, keeping the game: a unit's next level."},
    {"changelevel", "changelevel <name>: Goes on to that map, keeping the players."},
    {"restart", "restart: Plays the map again from its start."},
    {"say", "say <text>: a chat line to every player, from the console"},
    {"sv", "sv <word>: the game's own server words"},
    {"gamemode",
     "gamemode <dm|coop|sp|?>: Sets the mode the next map is played in: deathmatch, coop or single "
     "player."},
    {"listmaps", "listmaps: Lists the maps the server can load."},
    {"dumpents", "dumpents: Writes the map's entities, as loaded, to entdumps/<map>.ent."},
    {"bsplist",
     "bsplist [all]: Prints the map's size; with a word, the counts of everything in it."},
    {"sv_running", "sv_running: Says whether a map is running."},
    {"sv_paused", "sv_paused: Says whether the game is paused."},
    // Players.
    {"status", "status: every player on the server: id, score, ping, name and address"},
    {"kick", "kick <userid>: remove a player from the server"},
    {"kickban", "kickban <userid>: Removes a player and bans their address."},
    {"dumpuser", "dumpuser <userid>: Prints a player's user info."},
    {"stuff", "stuff <userid> <text>: Runs a console line in one player's game."},
    {"stuffcvar",
     "stuffcvar <userid> <setting>...: Asks a player's game for the values of settings."},
    {"stuffall", "stuffall <text>: Runs a console line in every player's game."},
    {"printall", "printall <text>: Prints a line on every player's screen."},
    {"pickclient", "pickclient <address:port>: Asks a player behind a firewall to connect."},
    {"killserver", "killserver: Ends the map and drops every player."},
    // Bans and lists.
    {"addip",
     "addip <address> [ban|safe] [+seconds]: Bans an address, or keeps it safe from bans, for good "
     "or for that many seconds."},
    {"removeip", "removeip <address>: Lifts an address's ban."},
    {"listip", "listip: Lists the banned addresses."},
    {"writeip", "writeip: Saves the banned addresses to the ban file."},
    {"blackhole_addip",
     "blackhole_addip <address> [+seconds]: Ignores everything sent from an address, for good or "
     "for that many seconds.",
     "addblackhole"},
    {"blackhole_removeip", "blackhole_removeip <address>: Stops ignoring an address.",
     "delblackhole"},
    {"blackhole_listip", "blackhole_listip: Lists the addresses being ignored.", "listblackholes"},
    {"cvarban_add",
     "cvarban_add <setting> <match> [action]: Refuses players whose setting matches, or acts on "
     "them as you say.",
     "addcvarban"},
    {"cvarban_remove", "cvarban_remove <setting>: Lifts the ban on a setting.", "delcvarban"},
    {"cvarban_list", "cvarban_list: Lists the setting bans.", "listcvarbans"},
    {"cvarban_check", "cvarban_check: Checks every player against the setting bans now.",
     "checkcvarbans"},
    {"userinfoban_add",
     "userinfoban_add <key> <match> [action]: Refuses players whose user info matches, or acts on "
     "them as you say.",
     "adduserinfoban"},
    {"userinfoban_remove", "userinfoban_remove <key>: Lifts a user info ban.", "deluserinfoban"},
    {"userinfoban_list", "userinfoban_list: Lists the user info bans.", "listuserinfobans"},
    {"filtercmd_add",
     "filtercmd_add <word> [action]: Says what happens when a player sends that word.",
     "addfiltercmd"},
    {"filtercmd_remove", "filtercmd_remove <word>: Stops filtering a word.", "delfiltercmd"},
    {"filtercmd_list", "filtercmd_list: Lists the filtered words.", "listfiltercmds"},
    {"lrcon_add", "lrcon_add <word>: Lets the limited remote console run that word.",
     "addlrconcmd"},
    {"lrcon_del", "lrcon_del <word>: Takes a word from the limited remote console.", "dellrconcmd"},
    {"lrcon_list", "lrcon_list: Lists the words the limited remote console may run.",
     "listlrconcmds"},
    {"addstuffcmd",
     "addstuffcmd <connect|begin> <text>: Adds a line run in each player's game when they connect "
     "or when they enter the map."},
    {"delstuffcmd",
     "delstuffcmd <connect|begin> <number|line|all>: Takes away a line run in each player's game."},
    {"liststuffcmds",
     "liststuffcmds <connect|begin>: Lists the lines run in each player's game when they connect "
     "or enter the map."},
    // Recording and the relay.
    {"mvdrecord", "mvdrecord [-z] <file>: Records every player's view of the match."},
    {"mvdstop", "mvdstop: Stops the recording."},
    {"mvdstuff", "mvdstuff <text>: Puts a console line into the recording."},
    {"addgtvhost",
     "addgtvhost <address>: Lets a TV relay from that address connect without the password."},
    {"delgtvhost",
     "delgtvhost <address>: Takes away a TV relay's right to connect without the password."},
    {"listgtvhosts", "listgtvhosts: Lists the TV relays let in without the password."},
    {"addgtvban", "addgtvban <address>: Refuses a TV relay from that address."},
    {"delgtvban", "delgtvban <address>: Lifts the ban on a TV relay."},
    {"listgtvbans", "listgtvbans: Lists the refused TV relays."},
    {"mvdconnect", "mvdconnect <address[:port]>: Relays another server's match to the viewers."},
    {"mvdplay", "mvdplay <file>...: Plays recordings to the viewers as a channel."},
    {"mvdspawn", "mvdspawn: Opens the relay's waiting room."},
    {"mvdisconnect", "mvdisconnect [connection]: Stops relaying a server."},
    {"mvdkill", "mvdkill [channel]: Closes a channel."},
    {"mvdchannels", "mvdchannels: Lists the relay's channels and how many watch each."},
    {"mvdservers", "mvdservers: Lists the servers the relay is connected to."},
    {"mvdcontrol",
     "mvdcontrol [-l count] [-n name] [channel]: Sets a channel's name and how often it loops."},
    {"mvdpause", "mvdpause [channel]: Pauses or resumes a channel."},
    {"mvdskip", "mvdskip [channel] [count]: Skips a played recording on to a later map."},
    {"mvdseek",
     "mvdseek [+-]<time|percent> [channel]: Moves a played recording to a time or a share of its "
     "length."},
    // The game's files and saves.
    {"path", "path: the folders and packs the game's files come from, in order"},
    {"fs_restart", "fs_restart: open the game's files again"},
    {"dir", "dir <folder> [extension]: the files in a folder"},
    {"fdir", "fdir <filter>: every file whose path matches the filter"},
    {"whereis", "whereis <path> [all]: which pack or folder holds a file"},
    {"link", "link <name> <target>: read a path from another (none: the list)"},
    {"unlink", "unlink <name>: take a link away"},
    {"softlink", "softlink <name> <target>: a link used only when the file is missing"},
    {"softunlink", "softunlink <name>: take a soft link away"},
    {"save", "save <slot> [comment]: save the game"},
    {"load", "load <slot>: load a saved game"},
    {"autosave", "autosave: Saves the game to the autosave slot."},
    // The masters.
    {"setmaster", "setmaster <address>...: Sets the master servers the server is listed on."},
    {"heartbeat", "heartbeat: Tells the master servers about the server now."},
    {"listmasters",
     "listmasters: Lists the master servers and when each last heard from the server."},
};

}  // namespace shooters_edge::net
