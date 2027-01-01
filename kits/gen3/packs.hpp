// PACKS TOLD TO CLIENTS: the zips a server plays out of, as its clients are told them: each
// pack's id (a digest of its files' checksums), the proof a client gives that it plays out of the
// same packs (a pure server), and a pack sent down the game's own connection in blocks to a client
// that lacks it. Texts and numbers only: a game's server end carries them, its dedicated server
// fills the list from its search path.
//
// THE GAME'S PART (`PackGame`): which packs are its own (never sent, never asked for), the files
// of its three programs (a pack holding the client's or the menus' program is one a pure server
// checks), and which files a level's read makes a pack needed by.
//
// The ids' and proofs' forms and the blocks' layout are the protocol's, fixed by the games'
// clients: Copyright (C) 1999-2005 Id Software, Inc.
//
// ge:summary Packs told to clients: ids, the pure proof, map pack aliases, a pack sent in blocks
// ge:keywords packs pure sv_paks pack-id proof cp download upload blocks window referenced
// ge:keywords packs_listed packs_unlisted packs_referenced spare-pack own-pack
// ge:keywords map-pack sv_mappack alias maps- packgame pk3
// ge:skill gen3 net
// ge:test tests/gen3_packs_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "gen3/bits.hpp"
#include "vfs/search.hpp"

namespace ge::gen3 {

struct Pack {
  std::string name;            // its folder and file without the ending: "<folder>/pak0"
  std::vector<uint32_t> sums;  // the CRC-32 of each file that has bytes, in the directory's order
  uint32_t id = 0;             // pack_id(sums)
  bool client_game = false;    // holds the client's game program
  bool menus = false;          // holds the menus' program
  bool wanted = false;         // a client must have it to play this level
  bool stock = false;          // the game's own: never sent
};

// A pack's id: the same for the same files anywhere.
uint32_t pack_id(std::span<const uint32_t> sums);
// A pack's proof under `feed`, a number the server picks for a level: only who holds the
// pack's directory can say it.
uint32_t pack_proof(std::span<const uint32_t> sums, int32_t feed);
// What a game tells the packs (§ THE GAME'S PART).
struct PackGame {
  std::string_view server_program;  // "vm/<name>.qvm" in a pack
  std::string_view client_program;
  std::string_view menus_program;
  // Whether `name` ("<folder>/pak3") is one of the game's own packs.
  bool (*stock)(std::string_view name) = nullptr;
  // Whether reading the file `name` makes its pack used by a level (scripts, texts and pictures
  // every pack's are read from alike do not).
  bool (*read_counts)(std::string_view name) = nullptr;
  // Where a player gets one of the game's own packs he lacks, in his words ("the last update").
  std::string_view own_packs_from = {};
};

constexpr std::string_view kPackEnding = ".pk3";

struct PackList {
  std::vector<Pack> packs;  // the first is searched first
  bool pure = false;        // clients must prove they read these packs alone
  bool sends = true;        // a client may be sent a pack it lacks
  // The level's map played out of its MAP PACK (engine/vfs/map_pack.hpp): the pack's own path in
  // the game ("maps/ctfx.pk3"), told in the system info as `sv_mapPack`; "" none.
  std::string map_pack;
  // The server's MAP REPOSITORIES (genres/shooter/map_repo.hpp `map_repo_told`: the folder, then
  // each repository), told in the system info as `sv_mapRepo`, so our client fetches a map it
  // lacks from there itself; "" none.
  std::string map_repo;
};

// A MAP PACK (`maps/<name>.pk3` beside where the map would be, M76) a server plays its level out
// of is listed among its packs under an ALIAS in the game folder's top, "<folder>/maps-<name>",
// so every client that fetches it mounts it as one of its own packs; "maps-" sorts before the
// game's "pak", so the game's own files win over the pack's. Our client, told the pack's path
// (`sv_mapPack`), keeps it beside its map instead, where it is opened only with that map.
std::string map_pack_alias(std::string_view folder, std::string_view map);
// The map's name an alias stands for ("<folder>/maps-ctfx" or its file gives "ctfx"), "" when
// `name` is no alias.
std::string_view map_pack_of_alias(std::string_view name);
// The pack the zip `bytes` makes, named `name` ("<folder>/maps-ctfx"); false when they are no zip.
bool pack_of_zip(const PackGame& game, std::string name, std::span<const uint8_t> bytes, Pack& out);

// The zips mounted in `files` as packs, the last mounted first; none wanted yet.
std::vector<Pack> packs_mounted(const PackGame& game, const ge::vfs::SearchPath& files);
// Marks what a client needs for the level on `map`: the pack its map file comes out of, the
// two programs' packs, and every pack that is not the game's own.
void packs_want(std::vector<Pack>& packs, const ge::vfs::SearchPath& files, std::string_view map);
// The SERVER'S list (a level's referenced packs): every pack outside the base folder `base`
// ("<folder>"), and in it the packs the level used: its map's, the game, client game and menu
// programs' (the first that holds each), and that of each file in `read` that counts.
void packs_want_read(const PackGame& game, std::vector<Pack>& packs,
                     const ge::vfs::SearchPath& files, std::string_view map,
                     std::span<const std::string> read, std::string_view base);
// Whether a pure server can be held on `packs`: both programs must come out of one.
bool packs_checkable(std::span<const Pack> packs);
// The bytes of the mounted zip a client calls `name` ("<folder>/arena.pk3"), or none.
std::span<const uint8_t> pack_file(const ge::vfs::SearchPath& files, std::string_view name);

// The system info's pairs about `list`, appended to `info`: sv_pure, the ids and names of all
// packs on a pure server, and of the wanted ones always; `sv_mapPack` when the level's map is
// played out of its pack.
void packs_tell(const PackList& list, std::string& info);

// The packs a level uses as its system info names them: each one's id and name ("<folder>/arena").
struct NamedPack {
  uint32_t id = 0;
  std::string name;
};
std::vector<NamedPack> packs_referenced(std::string_view system_info);

// The packs a level needs (its system info) that are not among `mine`, each as a client asks
// for it ("<folder>/arena.pk3"); the game's own packs are never asked for.
std::vector<std::string> packs_missing(const PackGame& game, std::string_view system_info,
                                       std::span<const Pack> mine);

// WHAT A SERVER THAT CHECKS PACKS LEAVES A CLIENT. It names the packs it plays with (`sv_paks`),
// and a client holds itself to those: a pack of the player's own that the server does not name is
// neither read nor proved, so it puts nobody out. A server that checks none, or names none, leaves
// them all.
//
// `mine` cut to the packs named, in the server's order, each once, wanted as `packs_want` with no
// map marks them: what `pure_claim` is made of.
PackList packs_listed(const PackList& mine, std::string_view system_info);
// The packs a server reads the level from that are not among `mine`, in its order.
std::vector<NamedPack> packs_unheld(std::string_view system_info, std::span<const Pack> mine);
// A flag a source of `files`: a zip the server does not name, to be passed over while its level is
// played (vfs `shut_sources`). Empty when all are left.
std::vector<bool> packs_unlisted(const ge::vfs::SearchPath& files, std::string_view system_info);

// The proof a client sends for `level_id`: "cp", the id, the proofs of the packs its game
// program and menus came from, "@", each pack it read from, and their fold.
std::string pure_claim(const PackList& list, int32_t feed, int32_t level_id);

enum class Purity : uint8_t { stale, pure, unpure };
// A client's claim (`words[0]` is "cp") against the server's packs: `stale` is one written for
// a level before `level_id`, to be passed over.
Purity pure_judge(const PackList& list, int32_t feed, int32_t level_id,
                  std::span<const std::string> words);

// A file going down to one client. Blocks are numbered from 0; the block after the last bytes
// is empty and ends the file. At most `kSendAhead` blocks are out past the client's last
// acknowledgement.
constexpr size_t kSendBlock = 2048;
constexpr int32_t kSendAhead = 8, kSendAgainMs = 1000;

struct Sending {
  std::string name;               // as the client asked; empty: nothing going
  std::span<const uint8_t> file;  // the pack's bytes (the owner keeps them)
  std::string refusal;            // set: the next write says it instead, and the sending ends
  int32_t confirmed = 0;          // blocks the client has acknowledged
  int32_t next = 0;               // the next block to write
  int32_t wrote_ms = 0;
  uint64_t blocks_out = 0, blocks_again = 0;
};

// How many blocks `bytes` take, the empty last one counted.
int32_t send_blocks(size_t bytes);
// Up to `most` blocks of `s` appended to a message. A full window waits `kSendAgainMs`,
// then goes out again from the first block not acknowledged.
void send_write(BitWriter& w, Sending& s, int most, int32_t now_ms);
enum class SendAck : uint8_t { more, done, broken };
// The client acknowledged `block`: it must be the one awaited.
SendAck send_ack(Sending& s, int32_t block, int32_t now_ms);
// Blocks a snapshot may carry for a client of `rate` bytes a second with `snapshot_ms` between
// its snapshots: 1 to 4, so a message with its snapshot always holds them.
int send_budget(int32_t rate, int32_t snapshot_ms);

}  // namespace ge::gen3
