// THE MASTERS THE GAME'S PROGRAMS SHARE (engine/net/shared_servers.hpp; docs/networking.md §
// Masters every program shares), as the game's own code reads them.
//
// THE FOLDER: the player's data folder (client/content/data_folders.hpp), told once by a program as
// it starts and again when the player moves it (`set_shared_data`). A program that tells none (a
// test, a lab) reads no folder and asks no shipped master, so nothing it opens reaches a real one.
//
// WHAT THE GAMES SHIP: each game's row names its own masters (`ServerAsks::shipped`), and
// `shipped_masters` joins the rows of the games built in, for the window's JOIN A GAME, `secli`
// and the hub. They are asked, never told of a server.
//
// ge:summary The masters the programs share: the data folder told, what the games ship, joined
// ge:keywords shared-masters shipped_masters set_shared_data shared_data announce_masters
// ge:keywords asked_masters program_masters servers_trace servers-masters default-masters sv_master
// ge:skill net shooter
// ge:test tests/shooters_edge_shared_masters_test.cpp
#pragma once

#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "net/address.hpp"
#include "net/shared_servers.hpp"

namespace shooters_edge::net {

struct NetModule;

// The data folder whose `servers/` this program reads ("": it has none, and asks what is shipped).
void set_shared_data(std::string folder);
std::string shared_data();  // `ServerGame::data_folder`

// Every built game's `ServerAsks::shipped`, in SE_GAMES's order.
std::span<const ge::net::ShippedServer> shipped_masters();
// The same once a program told its data folder; none before.
std::span<const ge::net::ShippedServer> asked_shipped();

// The classic masters of `game` its server reports itself to beside those its own settings name:
// the folder's files for it that say `announce 1`, when `sv_master` (`setting`) names `shared`.
std::vector<std::string> announce_masters(std::string_view game, std::string_view setting);

// The classic masters asked for `game`'s servers, in order: `setting`'s words (`sb_masters`), then
// the folder's and the shipped ones that are not switched off, each once.
std::vector<std::string> asked_masters(std::string_view game, std::string_view setting);

// A program's `--master` (sefwd, setv) as the addresses it is listed at: `setting`'s words,
// `shared` the ones in the servers folder at `folder` that say `announce 1`. With `own` they are
// that game's masters, told in its own words (`NetModule::tv_own_masters`); null: the engine's.
// False with `error` for a word that is no address; a line in `said` for each of the folder's
// left out.
bool program_masters(const NetModule* own, std::string_view setting,
                     const std::filesystem::path& folder, std::vector<ge::net::Address>& out,
                     std::vector<std::string>& said, std::string& error);
// `--cfg-trace` of the same programs: the servers folder, each file and what it is for, a line
// each.
std::vector<std::string> servers_trace(const std::filesystem::path& folder);

}  // namespace shooters_edge::net
