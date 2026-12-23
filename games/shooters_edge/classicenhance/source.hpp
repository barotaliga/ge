// WHERE THE CLASSIC CONTENT COMES FROM, AND WHICH RELEASE IT IS. The pipeline reads the player's
// own classic packs: the shareware pack (`pak0.pak`), which its licence lets anyone keep and pass
// on unchanged, or the full game the player owns. Everything the pipeline derives from them stays
// in the player's local cache (cache.hpp); nothing read or derived is committed or shipped.
//
// `open_source` takes a path the player gives and finds the pack in it:
//
// - **a release zip** (the shareware distribution as published): the zip holds the installer's
//   self-extracting LHA archive (`resource.1`), and the archive holds `id1\pak0.pak`. Both are
//   unpacked in memory; nothing is installed or run. A zip whose entries hold the pack directly
//   is read the same way.
// - **the installer's archive** taken out of the zip by hand (`resource.1`), read the same way.
// - **a pack file**: a `pak0.pak` from an installed game.
// - **a content zip**: a `pak0.pk3` standing in for the first pack, its files at the top (it
//   holds the profile's palette). Its files are read into a pack (`Source::pack`); a path too long
//   for a pack's entry, or a folder's own entry, is left out. Its own digest keys the cache, so a
//   game finds the cache from the zip it mounts.
// - **a folder**: an installed game's folder (its `id1/pak0.pak`, else its `id1/pak0.pk3`, names
//   matched in any case), or a folder holding a release zip or the pack itself.
//
// **The full game.** An installed folder may hold later packs beside the first (`pak1.pak`,
// `pak2.pak` ... in any case, read in order until one is missing), as the registered game's does.
// Each must read as a pack; a later pack's file of the same path is the one the game uses, so the
// pipeline reads them merged (`Source::content`): every file of every pack, the latest copy of a
// path winning. A later pack whose digest is in `kKnownPacks` is reported as that release; any
// other is accepted as the player's own copy and reported unverified. Assets are found by their
// path and kind (maps, sounds, models), never by a list of one release's files, so whatever the
// packs hold is enhanced.
//
// **A mission pack.** A mission pack's first pack (its digest one of the profile's `packs`,
// profile.hpp) is laid over its base game, found beside the pack's folder in any case
// (`hipnotic/` next to `id1/`): the base game's packs first, then the mission pack's, read merged
// like the full game's, and keyed by every pack's digest in that order (`Source::mission`). That
// is the key a game reads with the mission pack mounted over the base
// (cached.hpp's `content_cache`). A mission pack with no base game beside it is
// refused: its textures need the base game's palette.
//
// **A release by its files.** Whatever packs hold them, the packs' files read merged are matched
// against the known sets (known_sets.hpp: the full game's files, the remaster's), each file by
// path, size and digest, files the set does not list ignored: the full game repackaged into one
// `pak0.pak` or `pak0.pk3`, with or without files of the player's own added, is reported as the
// full game (`Source::set`). With no set whole, `Source::set_note` names the nearest and what of
// it is missing or changed.
//
// Whichever route, the first pack must read as a pack, or it is refused with its digest and
// nothing is written. Its SHA-256 is looked up in `kKnownPacks`: a known release is reported as
// that release, any other (the full game, another release, the player's own copy) is accepted and
// reported unverified. A release zip whose own digest is in `kKnownZips` is reported as such;
// another zip holding a pack is accepted for the pack.
//
// ge:summary Finds the classic packs in a zip, LHA archive, file or folder, verified by SHA-256
// ge:keywords source pack pak0 pak1 shareware registered release zip lha folder installed
// ge:keywords verify sha256 known unchanged licence refuse identity merge layered later-pack
// ge:keywords pk3 content-zip repack single-pack known-set remaster lay-out setup basedir
// ge:keywords game-folder download url mission-pack laid-over-base hipnotic rogue xatrix
// ge:skill classicenhance
// ge:test tests/shooters_edge_classicenhance_source_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classicenhance/known_sets.hpp"

namespace ge::classicenhance {

struct KnownFile {
  const char* sha256;  // lower-case hex
  uint32_t size;
  const char* what;
};

// The unchanged packs the pipeline reads.
inline constexpr KnownFile kKnownPacks[] = {
    {"35a9c55e5e5a284a159ad2a62e0e8def23d829561fe2f54eb402dbc0a9a946af", 18689235,
     "the shareware pack of release 1.06 (the full release 1.06 installs the same pack)"},
};
// The release zips that carry one of them, as published.
inline constexpr KnownFile kKnownZips[] = {
    {"ec6c9d34b1ae0252ac0066045b6611a7919c2a0d78a3a66d9387a8f597553239", 9094045,
     "the shareware release 1.06 zip"},
};

enum class Route : uint8_t { release_zip, installer, pack_file, folder };
const char* route_name(Route r);

// A pack after the first in an installed folder (`pak1.pak` ...).
struct LaterPack {
  std::string name;  // as the folder spells it
  std::string path;
  std::string sha256;
  const KnownFile* known = nullptr;  // a known release's pack, or nullptr: the player's own copy
  std::vector<uint8_t> bytes;
};

struct Source {
  // Quake the packs are (profile.hpp): found by the base folder an install keeps them
  // in, the path an archive stores the first pack under, or the files the pack holds.
  const classic::content::Profile* profile = &classic::content::q1_profile();
  Route route = Route::pack_file;
  std::string path;                // the file the pack was read from (a zip or the pack itself)
  std::string zip_sha256;          // the zip's digest, when the route went through one
  const KnownFile* zip = nullptr;  // the zip as a known release, or nullptr
  std::vector<uint8_t> pack;       // the pack's bytes, unchanged
  std::string pack_sha256;
  const KnownFile* known = nullptr;  // the known pack it is
  std::vector<LaterPack> later;      // the later packs beside it, in order
  std::vector<uint8_t> merged;       // every pack's files, a later copy winning; empty with none
  std::string set_sha256;            // the cache's key: the pack's digest, or every pack's hashed
  bool content_zip = false;       // the first pack was read out of a content zip (its digest keys)
  const KnownSet* set = nullptr;  // the release every file of which the packs hold, or nullptr
  std::string set_note;           // with no set: the nearest and what of it is missing or changed
  // A mission pack's folder was given: its packs follow the base game's in `later` (the base game
  // found beside its folder), so the cache is the pack laid over the base game.
  const classic::content::MissionPack* mission = nullptr;
  // A full-colour game (no palette: Quake III Arena) is read through its install's search path,
  // every pack mounted as the game mounts them, never copied or merged: `files` is set, `pack` and
  // `merged` stay empty, `pack_sha256` is the first pack's digest and `set_sha256` every pack's.
  std::shared_ptr<classic::content::SearchPath> files;
  // The packs as the game's second program mounts them, of a game with two (single player and
  // multiplayer, load_order.hpp's `two_programs`), else null. What only it holds is enhanced too,
  // and what both hold under one name and differ in twice (cache.hpp's `program_dir`).
  std::shared_ptr<classic::content::SearchPath> second_files;
  bool full_colour() const { return files != nullptr; }
  // What the pipeline reads: the first pack alone, or every pack merged.
  const std::vector<uint8_t>& content() const { return merged.empty() ? pack : merged; }
};

// The pack at `path` (a zip, a pack, or a folder holding either), verified against `packs` and
// its files matched against `sets`; false with the reason, and the next step for the player, in
// `*error`. (Tests pass their own fixture's digest as `packs` and their own sets; everything else
// keeps the defaults.)
bool open_source(const std::string& path, Source* out, std::string* error,
                 std::span<const KnownFile> packs = kKnownPacks,
                 std::span<const KnownSet> sets = kKnownSets);
// The pack inside a release zip's bytes (through its LHA archive when it has one; a content
// zip's own files when it holds a profile's palette), verified.
bool pack_from_zip(std::span<const uint8_t> zip, Source* out, std::string* error,
                   std::span<const KnownFile> packs = kKnownPacks);
// `out->set` and `out->set_note` from the packs' files (`out->content()`) against `sets`.
void match_known_set(Source* out, std::span<const KnownSet> sets = kKnownSets);
// The later packs in `dir` (the profile's numbered packs from 1: pak1.pak, pak2.pak ... in any
// case) read into `out->later`, and `out->merged` and `out->set_sha256` set; false when one does
// not read as a pack.
bool add_later_packs(const std::string& dir, Source* out, std::string* error,
                     std::span<const KnownFile> packs = kKnownPacks);
// `out->merged` and `out->set_sha256` from the first pack and every one of `out->later`.
bool merge_later(Source* out, std::string* error);

// Whether `out->pack` reads as a pack; sets `out->pack_sha256`, `out->profile` (the first row
// whose palette the pack holds; the first row when none does) and `out->known` when it is one of
// `packs` (nullptr: the player's own copy, unverified).
bool verify_pack(Source* out, std::string* error, std::span<const KnownFile> packs = kKnownPacks);

// The game folder a client's or a lab's --game takes, laid out from `src`: its packs written
// unchanged into `<basedir>/<the profile's base folder>/` under the profile's names (the first
// pack, or the content zip that stood in for it, then the later packs as the source spelled them),
// each through a `.part` file so a reader never sees half of one. The paths written in `*written`;
// false with what failed and what to do in `*error`.
bool lay_out_game(const Source& src, const std::string& basedir, std::vector<std::string>* written,
                  std::string* error);
// The file name a download from `url` is kept under (its last path segment, the query dropped);
// "" when it names no file, or the name is one a shell or a path would read as more than a name.
std::string url_file_name(std::string_view url);

}  // namespace ge::classicenhance
