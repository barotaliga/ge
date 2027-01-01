// DEMOS WITHOUT A WINDOW: the recordings of each game a player has, and those of his sites, found
// by what they are, as the DEMOS page finds them (replay/library_search.hpp,
// replay/net_recordings.hpp, told of a game by client/demos/demo_library.hpp: one search, one list
// of sources for both).
//
//   secli demos find 9 vs dr            every game he has, his folders first, then his sites
//   secli demos find --map=dm3 --player=ann --game=quake
//   secli demos fetch 1                 the first of the last search, brought to his folder
//   secli demos play 1                  the same, then watched in the window
//   secli demos sources add archive:<item>
//
// THE NUMBERS are the last search's, kept in `demos-found.json` in the CLI's own folder, so a
// recording is named in few letters and asked for again at the one site it is at.
//
// BEFORE ONE PLAYS it is read, and its map looked for in the player's files: one that cannot be
// shown is refused with what is missing (`--anyway` starts it all the same).
//
// ge:summary secli's demos find, fetch, play and sources: the DEMOS page's search and sites
// ge:keywords secli demos demos-find demos-fetch demos-play demos-sources demo-finder versus
// ge:keywords demo_sources demos-found known-sources
// ge:skill replay agent-interface
// ge:test tests/shooters_edge_cli_demos_find_test.cpp
#pragma once

#include "cli/game/gamecli.hpp"

namespace shooters_edge::cli {

void add_demo_finder(ge::gamecli::Spec& spec);

}  // namespace shooters_edge::cli
