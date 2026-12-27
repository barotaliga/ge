// THE SHARED SERVERS FOLDER (docs/networking.md § Masters every program shares): where to look for
// servers, kept once in the player's data folder and read by every program of a game when it
// starts: the game's own browser, its CLI, a server, the hub, the TV, forward and proxy. One small
// file a master, so adding one is dropping a file in, and turning one off is taking it out.
//
//   <data folder>/servers/masters/<name>.cfg      a master
//   <data folder>/servers/hubs/<name>.cfg         a hub's web address
//   <data folder>/servers/rendezvous/<name>.cfg   a rendezvous
//
// A file is `name value` lines with `//` comments:
//
//   address master.example.org:27000   // host:port; a hub's web address
//   game q2         // the game it lists ("" or no line: any game)
//   type game       // game: a master on the game's own protocol; community: the engine's master
//                   // (net/master.hpp), which our own servers can be announced to
//   ask 1           // 0: switched off, a master the game ships included
//   announce 0      // 1: programs that are listed (servers, TV, forward, proxy) report to it
//
// MASTERS THE GAME SHIPS (`ShippedServer`) are asked beside the folder's, so a new player finds
// servers at once. They are the program's, never written into the folder: an update brings its new
// ones to everybody and drops a dead one. A file in the folder with the same name or address, for
// the same game, stands in place of the shipped one: `ask 0` switches it off, another address
// moves it. A shipped master is never announced to.
//
// ASKING IS THE DEFAULT. Nothing is announced to a master whose file does not say `announce 1`, so
// a server started to try something never turns up in public by accident.
//
// THE WORD `shared`: a program's own setting of masters (`sv_master`, `hub_master`, --master) is a
// list of host:port words, and `shared` among them stands for the folder's. Left at its default the
// setting is `shared` alone; a list without the word is the program's own answer and the folder is
// not used; "" is none. `master_addresses` reads such a list.
//
// A file that does not read is passed by and said (`problems`), never a refusal to start.
//
// ge:summary The servers folder every program shares: a file a master, read, written and expanded
// ge:keywords net master masters shared-servers servers-folder data-folder masters-folder hub
// ge:keywords rendezvous announce community-master shared one-file-per-master sv_master
// ge:keywords shipped-masters default-masters
// ge:skill net
// ge:test tests/net_shared_servers_test.cpp
#pragma once

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "net/address.hpp"

namespace ge::net {

enum class SharedKind : uint8_t { master, hub, rendezvous };

struct SharedServer {
  SharedKind kind = SharedKind::master;
  std::string name;     // the file's, without its ending
  std::string address;  // as written: host:port, a hub's web address
  std::string game;     // the game it lists, "" any
  bool community = false;
  bool announce = false;
  bool ask = true;             // false: switched off
  bool shipped = false;        // the game's own, with no file
  std::filesystem::path file;  // empty for a shipped one
};

// One of the masters a game ships. `game` as the folder's files name it; `address` with its port.
struct ShippedServer {
  const char* name = "";
  const char* address = "";
  const char* game = "";
  SharedKind kind = SharedKind::master;
  bool community = false;
};

// What a program serving a game asks: the masters shipped with it (of every game it serves), and
// the game whose masters it wants, as the folder's files name it ("": any).
struct GameMasters {
  std::span<const ShippedServer> shipped;
  const char* game = "";
};

struct SharedServers {
  std::vector<SharedServer> all;      // masters, hubs, rendezvous; each kind by file name
  std::vector<std::string> problems;  // a file passed by, and why
};

// `<data folder>/servers`, "" for "".
std::filesystem::path shared_servers_folder(std::string_view data_folder);

// Every file of the servers folder `folder` ("" or missing: none), then those of `shipped` that no
// file stands in place of.
SharedServers read_shared_servers(const std::filesystem::path& folder,
                                  std::span<const ShippedServer> shipped = {});

// One file's text; false with `error` when it names no address or a line does not read.
bool read_shared_server(std::string_view text, SharedServer& out, std::string& error);
std::string shared_server_text(const SharedServer& s);

// `s` written under its name, or one made from its address when it has none; a file that already
// names the address is left as it is (and `s.file` says which). False with `error`.
bool write_shared_server(const std::filesystem::path& folder, SharedServer& s, std::string& error);

// Which of them a program wants; one switched off is never among them. `game` "" takes every
// game's; a file that names no game is everyone's.
struct SharedWant {
  SharedKind kind = SharedKind::master;
  std::string game;
  bool community = false;  // of the masters: the engine's, else the game's own protocol's
  bool announce = false;   // only those to report to
};
std::vector<std::string> shared_addresses(const SharedServers& s, const SharedWant& want);

constexpr std::string_view kSharedWord = "shared";

// The masters a setting names (host:port words between spaces or commas), `shared` standing for
// `folder_words`. A word of the setting's own that does not resolve is refused with `error`, as
// `master_list` does; one of the folder's is left out with a line in `said`, so a program starts
// offline with a master it cannot reach. Each address once.
bool master_addresses(std::string_view setting, const std::vector<std::string>& folder_words,
                      std::vector<Address>& out, std::vector<std::string>& said,
                      std::string& error);

// The setting's words with `shared` replaced by `folder_words`, a space between.
std::string expand_shared(std::string_view setting, const std::vector<std::string>& folder_words);

// Whether `shared` is one of the setting's words.
bool names_shared(std::string_view setting);

}  // namespace ge::net
