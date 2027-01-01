// WHAT A GAME'S PICTURE IS READ FROM, for a page that fetches only the files a match needs
// (client/demos/demo_content.hpp, client/content/play_content.hpp): the game's row of its adapter
// (`GameAdapter::page_files`), filled in by its own `client/<id>_page_files.cpp`.
//
// - **basics**: what any picture of the game reads whatever is shown: its palette or its scripts,
//   its status bar, its effects, what a player may hold; and the sounds the client itself starts,
//   which no server's list names (a ricochet, a splash). A path, or a folder ending in `/`.
// - **model_folders**: a model brings the whole folder it lies in, where its skins and its coarser
//   levels are (Quake II, Quake III Arena); else its file alone.
// - **recorded**: what else the lists of a recording's level name, beside its models and its sounds
//   (`sound/<name>`): the players' figures, the pictures of a status bar. Asked at each level's
//   start and whenever its lists grow.
// - **figures**, **match**: what a match on any map draws beyond that, before anyone has said who
//   plays or what lies on its floors (`watch_files`): a page may have only the files to go by.
//
// - **heard**: the folders of the sounds a live match may start once it is under way. A recording's
//   lists name all it plays; a match still to come is asked of its map alone, before a server has
//   named the pickups, the weapons and the pains of its players.
//
// The map itself, and what the map names in turn (`content_needs`), is the caller's. Names are
// compared in lower case; one the packs lack is passed over.
//
// ge:summary The files any picture of a game reads and how its recordings name theirs, for a page
// ge:keywords page_files sounds heard content-pack basics recorded demo_files hub web-viewer
// ge:keywords per-game
// ge:skill shooter net
// ge:test tests/shooters_edge_demo_content_test.cpp
#pragma once

#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace shooters_edge::client {

struct DemoState;
struct GameAdapter;

struct PageFiles {
  std::span<const std::string_view> basics;
  bool model_folders = false;
  void (*recorded)(const DemoState& s, std::vector<std::string>& out) = nullptr;
  // The folders of every figure a player may wear, for a live match, whose players are not known
  // when its files are named.
  std::span<const std::string_view> figures = {};
  // And of every sound its players and their things make, for the same match. All a match played in
  // the page asks beyond its server's own lists.
  std::span<const std::string_view> heard = {};
  // The folders of the items and weapons a map lays out by their class and of what they sound like,
  // where the basics hold less.
  std::span<const std::string_view> match = {};
};

// What any picture of `game` needs whatever is shown (its row's basics and every weapon a player
// may hold), appended to `out` (demo_content.cpp).
void game_basics(const GameAdapter& game, std::vector<std::string>& out);

}  // namespace shooters_edge::client
