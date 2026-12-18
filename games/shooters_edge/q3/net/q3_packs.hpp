// The packs a Quake III Arena server holds, as its clients are told them: each pack's id (a
// digest of its files' checksums), the proof a client gives that it plays out of the same packs
// (a pure server), and a pack sent down the game's own connection in blocks to a client that
// lacks it. Texts and numbers only: the server end (q3_net_server.hpp) carries them, the
// dedicated server fills the list from its search path.
//
// The ids' and proofs' forms and the blocks' layout are the protocol's, fixed by the game's
// clients: Copyright (C) 1999-2005 Id Software, Inc.
//
// ge:summary Quake III Arena's packs told to clients: ids, the pure proof, a pack sent in blocks
// ge:keywords q3 packs pure sv_paks pack-id proof cp download upload blocks window referenced
// ge:keywords map-pack sv_mappack alias maps-
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_packs_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/q3/server/q3_bits.hpp"
#include "vfs/search.hpp"

namespace shooters_edge::net {

struct Q3Pack {
  std::string name;            // its folder and file without the ending: "baseq3/pak0"
  std::vector<uint32_t> sums;  // the CRC-32 of each file that has bytes, in the directory's order
  uint32_t id = 0;             // q3_pack_id(sums)
  bool client_game = false;    // holds the client's game program
  bool menus = false;          // holds the menus' program
  bool wanted = false;         // a client must have it to play this level
  bool stock = false;          // the game's own: never sent
};

// A pack's id: the same for the same files anywhere.
uint32_t q3_pack_id(std::span<const uint32_t> sums);
// A pack's proof under `feed`, a number the server picks for a level: only who holds the
// pack's directory can say it.
uint32_t q3_pack_proof(std::span<const uint32_t> sums, int32_t feed);
// Whether `name` ("baseq3/pak3") is one of the game's own packs.
bool q3_stock_pack(std::string_view name);

struct Q3PackList {
  std::vector<Q3Pack> packs;  // the first is searched first
  bool pure = false;          // clients must prove they read these packs alone
  bool sends = true;          // a client may be sent a pack it lacks
  // The level's map played out of its MAP PACK (engine/vfs/map_pack.hpp): the pack's own path in
  // the game ("maps/q3ctfx.pk3"), told in the system info as `sv_mapPack`; "" none.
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
std::string q3_map_pack_alias(std::string_view folder, std::string_view map);
// The map's name an alias stands for ("baseq3/maps-q3ctfx" or its file gives "q3ctfx"), "" when
// `name` is no alias.
std::string_view q3_map_pack_of_alias(std::string_view name);
// The pack the zip `bytes` makes, named `name` ("baseq3/maps-q3ctfx"); false when they are no zip.
bool q3_pack_of_zip(std::string name, std::span<const uint8_t> bytes, Q3Pack& out);

// The zips mounted in `files` as packs, the last mounted first; none wanted yet.
std::vector<Q3Pack> q3_packs_mounted(const ge::vfs::SearchPath& files);
// Marks what a client needs for the level on `map`: the pack its map file comes out of, the
// two programs' packs, and every pack that is not the game's own.
void q3_packs_want(std::vector<Q3Pack>& packs, const ge::vfs::SearchPath& files,
                   std::string_view map);
// The SERVER'S list (a level's referenced packs): every pack outside the base folder `base`
// ("baseq3"), and in it the packs the level used: its map's, the game, client game and menu
// programs' (the first that holds each), and that of each file in `read` that counts.
void q3_packs_want_read(std::vector<Q3Pack>& packs, const ge::vfs::SearchPath& files,
                        std::string_view map, std::span<const std::string> read,
                        std::string_view base);
// Whether reading `name` makes its pack used: not a shader script, a text, a config, a bot or
// arena file, a menu or a level picture, which every pack's are read from alike.
bool q3_pack_read_counts(std::string_view name);
// Whether a pure server can be held on `packs`: both programs must come out of one.
bool q3_packs_checkable(std::span<const Q3Pack> packs);
// The bytes of the mounted zip a client calls `name` ("baseq3/arena.pk3"), or none.
std::span<const uint8_t> q3_pack_file(const ge::vfs::SearchPath& files, std::string_view name);

// The system info's pairs about `list`, appended to `info`: sv_pure, the ids and names of all
// packs on a pure server, and of the wanted ones always; `sv_mapPack` when the level's map is
// played out of its pack.
void q3_packs_tell(const Q3PackList& list, std::string& info);

// The packs a level needs (its system info) that are not among `mine`, each as a client asks
// for it ("baseq3/arena.pk3"); the game's own packs are never asked for.
std::vector<std::string> q3_packs_missing(std::string_view system_info,
                                          std::span<const Q3Pack> mine);

// The proof a client sends for `level_id`: "cp", the id, the proofs of the packs its game
// program and menus came from, "@", each pack it read from, and their fold.
std::string q3_pure_claim(const Q3PackList& list, int32_t feed, int32_t level_id);

enum class Q3Purity : uint8_t { stale, pure, unpure };
// A client's claim (`words[0]` is "cp") against the server's packs: `stale` is one written for
// a level before `level_id`, to be passed over.
Q3Purity q3_pure_judge(const Q3PackList& list, int32_t feed, int32_t level_id,
                       std::span<const std::string> words);

// A file going down to one client. Blocks are numbered from 0; the block after the last bytes
// is empty and ends the file. At most `kQ3SendAhead` blocks are out past the client's last
// acknowledgement.
constexpr size_t kQ3SendBlock = 2048;
constexpr int32_t kQ3SendAhead = 8, kQ3SendAgainMs = 1000;

struct Q3Sending {
  std::string name;               // as the client asked; empty: nothing going
  std::span<const uint8_t> file;  // the pack's bytes (the owner keeps them)
  std::string refusal;            // set: the next write says it instead, and the sending ends
  int32_t confirmed = 0;          // blocks the client has acknowledged
  int32_t next = 0;               // the next block to write
  int32_t wrote_ms = 0;
  uint64_t blocks_out = 0, blocks_again = 0;
};

// How many blocks `bytes` take, the empty last one counted.
int32_t q3_send_blocks(size_t bytes);
// Up to `most` blocks of `s` appended to a message. A full window waits `kQ3SendAgainMs`,
// then goes out again from the first block not acknowledged.
void q3_send_write(Q3BitWriter& w, Q3Sending& s, int most, int32_t now_ms);
enum class Q3SendAck : uint8_t { more, done, broken };
// The client acknowledged `block`: it must be the one awaited.
Q3SendAck q3_send_ack(Q3Sending& s, int32_t block, int32_t now_ms);
// Blocks a snapshot may carry for a client of `rate` bytes a second with `snapshot_ms` between
// its snapshots: 1 to 4, so a message with its snapshot always holds them.
int q3_send_budget(int32_t rate, int32_t snapshot_ms);

}  // namespace shooters_edge::net
