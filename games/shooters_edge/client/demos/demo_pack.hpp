// RECORDINGS PACKED AND ARCHIVED: a file's recording taken out of what it is packed in, the plain
// formats' names, and the pick that keeps the notes shipped beside a recording in an archive from
// counting as a second file.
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
// recording's extension (`.qwdz`, `.qwdvz`, `.mvdvz`, `.demz`). The recorders write them as they
// record (games/q1/net/qw_record.hpp), and stock `zstd -d` unpacks them. A file cut short (a
// recorder stopped by a crash) plays to its last flush, `Demo::truncated` set. A `.mvdz` is
// QuakeWorld's own packing (demo_archive.hpp); one written as zstd frames is told by its first
// bytes and still reads.
//
// ge:summary A recording taken out of its packings, plain names, the pick of one in an archive
// ge:keywords packed-demo qwdz mvdz qwdvz mvdvz demz zstd archive zip 7z tar-gz readme
// ge:keywords unwrap_recording demo_name pick plain_extension packed_demos
// ge:skill shooter vfs
// ge:test tests/shooters_edge_qw_record_test.cpp tests/shooters_edge_demo_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/client/demos/demo.hpp"
#include "vfs/browse.hpp"
#include "vfs/search.hpp"

namespace shooters_edge::client {

// `bytes` taken out of what they are packed in: the engine's wrappings (one recording inside, by
// `demo_name`), then a game's own packing. Bytes in none are left as they are; false with the
// reason.
bool unwrap_recording(std::vector<uint8_t>& bytes, std::string& error);
// The plain recording's extension of `base`: `.dem`, `.mvd`, and the client recording's (its
// voice form's without the `v`).
std::string plain_extension(DemoFormat base);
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

}  // namespace shooters_edge::client
