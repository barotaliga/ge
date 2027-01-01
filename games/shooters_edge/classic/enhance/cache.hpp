// THE LOCAL CACHE everything the pipeline makes goes into, on the player's machine and nowhere
// else. Its root is `GE_CLASSIC_CACHE` when set, otherwise the platform's per-user cache folder
// (`$XDG_CACHE_HOME` or `~/.cache` on Linux, `~/Library/Caches` on macOS, `%LOCALAPPDATA%` on
// Windows) under `ge/classicenhance`. Inside it each verified pack has a folder named by the
// first 16 hex digits of its SHA-256:
//
//   <root>/<pack id>/
//     NOTICE.txt              what this folder is and that it is not to be passed on
//     source.txt              the route, the path and both digests the pack was verified by
//     pack/pak0.pak           the pack, unchanged (so a rerun needs no source)
//     upscaled/, relief/      the enhanced files, and where each lies: layout.hpp
//     layout.txt              which layout that is
//     textures/index.txt      one line a texture: name, file, size, material, glows
//     lightmaps/<map>.gerb    each map's light rebaked (lightmaps.hpp)
//     second/                 a game of two programs: what its second one holds under a name the
//                             first has too, and differs in, laid out as the folders above
//     stages.txt              one line a stage that finished: its name and its key
//
// A stage's key digests its version and its options: a rerun skips a stage whose recorded key
// is the one it would write, and `--force` reruns it. Files are written whole (to a temporary
// name, then renamed), so an interrupted run never leaves half a file behind.
//
// ge:summary The local cache's root, its per-pack folder layout, stage records and whole writes
// ge:keywords cache local folder root xdg localappdata stage record key rerun atomic write
// ge:skill classic enhance
// ge:test tests/shooters_edge_enhance_pipeline_test.cpp
#pragma once

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace ge::classic {

// The cache every game on this machine shares (see above); an empty path when no home folder is
// known. In a program started in a game folder that carries its own (classic/content/
// game_homes.hpp), that folder's: no other is read or written.
std::filesystem::path shared_cache_root();
// The cache of the game being played: in its install's own `se/` folder when it has one
// (game_homes.hpp), else the shared one. GE_CLASSIC_CACHE names it over both.
std::filesystem::path default_cache_root();
// The cache what is made from `file`, a game's pack or its install, goes in: the same rule for that
// install, whichever is played. An empty `file`: the played game's.
std::filesystem::path cache_root_for(const std::filesystem::path& file);
inline constexpr const char* kHomeCache = "enhanced";  // the cache's folder in an `se/`
// The folder for the pack with digest `pack_sha256` under `root`.
std::filesystem::path pack_dir(const std::filesystem::path& root, const std::string& pack_sha256);
// The folder below it that a game's second program reads first (`program_dir`).
inline constexpr const char* kSecondProgram = "second";
// The folder of the pack's cache `dir` one of a game's programs keeps its own copies in: `dir`
// itself for the first, `dir`/second for the second.
std::filesystem::path program_dir(const std::filesystem::path& dir, bool second);
// Where a reader handed `dir` looks, first to last: a second program's folder, then the pack's.
std::vector<std::filesystem::path> program_dirs(const std::filesystem::path& dir);
// The cache's key for a set of packs by their digests, first to last: the first's digest alone,
// or, with later packs, the SHA-256 of every digest joined by spaces (`Source::set_sha256`).
std::string set_key(std::span<const std::string> digests);

struct StageRecord {
  std::string stage, key;
};
std::vector<StageRecord> read_records(const std::filesystem::path& dir);
// Records `stage` as finished with `key`, replacing its earlier line.
bool write_record(const std::filesystem::path& dir, const std::string& stage,
                  const std::string& key);
// Forgets a stage that is no more; true when nothing is recorded for it now.
bool drop_record(const std::filesystem::path& dir, const std::string& stage);
// The key recorded for `stage`, or ""; `dir` a second program's folder reads the pack's record.
std::string recorded_key(const std::filesystem::path& dir, const std::string& stage);

// `bytes` to `path` whole: written beside it under a temporary name, then renamed over it.
bool write_whole(const std::filesystem::path& path, std::span<const uint8_t> bytes);
bool write_text(const std::filesystem::path& path, const std::string& text);

// A texture's or map's name as a folder name: lower case, '*' as "liq_", '+' as "anim_", and
// anything but letters, digits, '_' and '-' as '_'.
std::string safe_name(const std::string& name);

}  // namespace ge::classic
