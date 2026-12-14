// RECORDINGS PACKED AND ARCHIVED: the names of our own packed formats, and the pick that keeps
// the notes shipped beside a recording in an archive from counting as a second file.
//
// `open_demo` (demo.hpp) first peels the file with the engine's `vfs::unpack_one`
// (engine/vfs/unpack.hpp): gzip, zstd, xz and bzip2, and a tar, zip, 7z or LHA archive holding one
// recording (with `demo_name` as its pick), stacked up to four deep (`.tar.gz`); then a game's own
// archive (demo_archive.hpp: Quake's Dzip), on its own or inside one of those, has its demo
// written back.
// `Demo::layers` says what was peeled, `Demo::inner_name` the name an archive gave the recording.
//
// THE PACKED FORMATS are a plain recording (any format demo.hpp reads, voice or not) as zstd
// frames at the engine's chosen setting (engine/vfs/zstd.hpp), named by adding `z` to the
// recording's extension (`packed_extension`: `.qwdz`, `.mvdz`, `.qwdvz`, `.mvdvz`, `.demz`). The
// recorders write them as they record (q1/net/qw_record.hpp), and stock `zstd -d` unpacks them.
// A file cut short (a recorder stopped by a crash) plays to its last flush, `Demo::truncated` set.
//
// ge:summary Our packed recording formats' names, and the pick that finds a recording in an archive
// ge:keywords packed-demo qwdz mvdz qwdvz mvdvz demz zstd archive zip 7z tar-gz readme
// ge:keywords packed_extension demo_name pick plain_extension listed_extensions packed_demos
// ge:skill shooter vfs
// ge:test tests/shooters_edge_qw_record_test.cpp tests/shooters_edge_demo_test.cpp
#pragma once

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/client/demo.hpp"
#include "vfs/browse.hpp"
#include "vfs/search.hpp"

namespace shooters_edge::menu {
class DemosPage;
}

namespace shooters_edge::client {

// The packed form's extension for a recording of `base` (voice or not): the plain one and `z`.
std::string packed_extension(DemoFormat base, bool voice);
// The plain recording's extension of `base`: `.dem`, `.mvd`, and the client recording's (its
// voice form's without the `v`).
std::string plain_extension(DemoFormat base);
// The extensions the main menu's DEMOS lists: the game's (its profile's `demo_extensions`) and
// each format's plain one, once each.
std::vector<std::string> listed_extensions(std::span<const std::string_view> game);
// The recordings a game ships inside its packs and zips, for DEMOS to list under a place of
// their own: every file there ending in one of `extensions`, in name order, `path` its name in
// the packs (what `playdemo` takes) and `name` that without its folders. Loose files are left to
// the folders they lie in.
std::vector<ge::vfs::FolderEntry> packed_demos(const ge::vfs::SearchPath& files,
                                               std::span<const std::string> extensions);
// Whether an archive's file `name` may be the recording, by its name alone (any case): anything
// but the documents shipped beside one (a readme, a licence, `.txt`, `.nfo`, `.diz`, a web page, a
// picture, a checksum or signature, a config). A recording is told by its bytes, so its own name
// may be anything; this only keeps the notes beside it from counting as a second file.
bool demo_name(std::string_view name);

// DEMOS told what the game's recordings are: `game`'s extensions and ours listed
// (`listed_extensions`), the recordings inside `files`' packs under their own place, and the
// game's own folder `folder` as its first place, GAME.
void list_demos(menu::DemosPage& page, const ge::vfs::SearchPath& files,
                std::span<const std::string_view> game, const std::string& folder);

}  // namespace shooters_edge::client
