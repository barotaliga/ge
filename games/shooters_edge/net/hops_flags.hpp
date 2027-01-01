// THE HOPS' FLAGS AS A TABLE: each word `sefwd`, `seproxy` and `setv` (net/hops_main.cpp) take, its
// value and what it does, for a program that lists them: `secli settings search` and `settings list
// --side=forward|proxy|tv`. The hops keep no config file, so these are their settings. The test
// holds the table to the words hops_main.cpp reads, both ways.
//
// ge:summary The flags of sefwd, seproxy and setv as rows: name, value, help and which take them
// ge:keywords hops-flags sefwd seproxy setv side-program forward proxy tv-node settings-list
// ge:skill net agent-interface
// ge:test tests/shooters_edge_settings_report_test.cpp
#pragma once

#include <cstdint>

namespace shooters_edge::net {

enum HopBits : uint8_t { kOnForward = 1, kOnProxy = 2, kOnTv = 4 };

struct HopFlag {
  uint8_t on;  // HopBits: whose word it is
  const char* name;
  const char* value;  // "" for a switch
  const char* help;
};

inline constexpr uint8_t kOnAll = kOnForward | kOnProxy | kOnTv;

inline constexpr HopFlag kHopFlags[] = {
    {kOnForward, "port", "<port>", "the port players connect to (default 30000)"},
    {kOnProxy | kOnTv, "port", "<port>", "the port players connect to"},
    {kOnAll, "bind", "<ip>", "the address it listens on (default: every one)"},
    {kOnAll, "name", "<name>", "the name it goes by"},
    {kOnAll, "seconds", "<n>", "stop after that long (default 0: until stopped)"},
    {kOnAll, "status", "<seconds>", "how often it prints how it is doing (default 10)"},
    {kOnForward | kOnProxy, "allow", "<host[:port],...>", "the only servers it takes players to"},
    {kOnForward | kOnProxy, "open", "", "take players to any server"},
    {kOnForward, "server", "<host:port>", "take every player to that one server"},
    {kOnProxy, "server", "<host:port>", "the game server behind it"},
    {kOnForward, "webtransport", "<udp port>", "let players in from a web browser, on that port"},
    {kOnForward, "websocket", "<tcp port>",
     "let players in from browsers that lack WebTransport, on that port"},
    {kOnForward | kOnTv, "master", "<host[:port],...>",
     "the masters it is listed at (default: shared, those of the servers folder that announce)"},
    {kOnForward | kOnTv, "shared-servers", "<folder>",
     "the servers folder every program shares (default: the player's own)"},
    {kOnForward | kOnTv, "cfg-trace", "", "say what the servers folder holds, and stop"},
    {kOnProxy, "far", "<host:port>", "where its other end runs (with seproxy near)"},
    {kOnProxy, "copies", "<n>", "how many times each packet is sent between the two (default 3)"},
    {kOnProxy, "link-loss", "<0..1>", "how much of the link between the two is lost, for a trial"},
    {kOnTv, "server", "<host:port>", "the server's TV port, or a relay, it broadcasts"},
    {kOnTv, "watch", "<host:port>", "any server, watched as a spectator and broadcast live"},
    {kOnTv, "server-password", "<password>", "the password that server or relay asks for"},
    {kOnTv, "password", "<password>", "the password viewers must give"},
    {kOnTv, "server-password-file", "<file>", "that password, read from a file's first line"},
    {kOnTv, "password-file", "<file>", "the viewers' password, read from a file's first line"},
    {kOnTv, "delay", "<seconds>",
     "how far behind viewers are (default 45 for a live server, 0 where it is held back already)"},
    {kOnTv, "web", "<tcp port>", "show it in web browsers and our own windows, on that port"},
    {kOnTv, "wire", "<udp port>", "our own windows too, each choosing whom to watch"},
    {kOnTv, "stream", "<id>", "one stream of a relay that has several"},
    {kOnTv, "match-of", "<host:port>", "the server whose match this is, for a hub's Watch"},
    {kOnTv, "demo", "<file>", "a recording played round and round"},
    {kOnTv, "autotrack", "0|1", "0: the first player is followed; 1: the one doing best"},
    {kOnTv, "netgame-port", "<port>",
     "the recording to single-player Quake too, on that port (default 26000; 0: no)"},
    {kOnTv, "playlist", "<file>", "a list of recordings broadcast one after another"},
    {kOnTv, "playlists", "<folder>", "playlists viewers browse and pick from"},
    {kOnTv, "source", "<archive:item|github:owner/repo|hub:address>",
     "a collection of recordings on the web, as playlists to browse"},
    {kOnTv, "source-refresh", "<seconds>", "how often a source is listed again (10 to 86400)"},
    {kOnTv, "cache", "<folder>", "where recordings fetched from a source are kept"},
    {kOnTv, "maps", "<folder>", "a folder a watched server's map is looked for in"},
    {kOnTv, "map-sources", "<address,...>", "web folders asked for a map found nowhere else"},
    {kOnTv, "content", "<folder>", "your install of the game, shown to a server that checks it"},
};

}  // namespace shooters_edge::net
