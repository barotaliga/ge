// A `.ged`'S OWN DESCRIPTION: a demo's metadata (metadata.hpp) kept inside the recording, so a
// list, a hub or a search has it with no file beside the demo and without playing it.
//
// WHERE. The final meta's word `metadata`, in the trailer at the file's end; the file's last 12
// bytes say where the trailer begins, so one read of the last 64 KiB has it (in a longer trailer
// the word is picked out with the pictures before it stepped over, closing_words.hpp). The value is
// the standard's JSON packed as one zstd frame; plain JSON is read too. The JSON names the
// standard's version before anything else, so a later reader knows how to read it
// (tests/golden/demo_metadata keeps a file of every version). What the file cannot know of itself
// (its name, size, hash and time) is not in it.
//
// A recording CUT SHORT or still being written has no trailer and so none: its header still says
// the map, the server and the start (`demo_of_stream`), and `write_own` closes such a file.
//
// ge:summary A .ged's own metadata: packed into its trailer, read off its end, kept through a trim
// ge:keywords demo-metadata embedded own-description trailer tail-read zstd sidecar embed
// ge:keywords put_own own_of_file write_own cut_to trim cut-short repair metadata-word
// ge:skill replay
// ge:test tests/replay_metadata_own_test.cpp
#pragma once

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "replay/metadata.hpp"
#include "replay/stream.hpp"

namespace ge::replay::metadata {

// The final meta's word whose value is the recording's own description.
inline constexpr std::string_view kMetadataWord = "metadata";

// The description as a file holds it (the standard's JSON, packed), and back. False: `why`.
std::vector<uint8_t> pack_own(const Demo& demo);
bool unpack_own(std::span<const uint8_t> packed, Demo& out, std::string& why);

// The description put into a final meta, in place of one that is there.
void put_own(Meta& final_meta, const Demo& demo);
// The description in a final meta; false when there is none that can be read.
bool take_own(const Meta& final_meta, Demo& out);
// `why`: what is wrong with the one there; empty when there is none.
bool take_own(const Meta& final_meta, Demo& out, std::string& why);

// The description of the file at `path`, off its end alone: a `.ged`'s, or the
// metadata block (metadata_block.hpp) of a demo of any other format. False: it has none.
// `filename`, `size` and `modified` are the file's.
//
// Also false for one that `says_too_little`: reading the recording says more.
bool own_of_file(const std::filesystem::path& path, Demo& out);

// Whether a description is a server's own (whole, and no program is named as its writer) and says
// of no match who played it: the server was stopped before one ended. What a game reads off the
// recording's frames is worth more, so a game's reader asks this before it believes one.
bool says_too_little(const Demo& demo);

// `demo` written into the recording `file`, in place of the one it had; everything else stays. A
// recording cut short is closed after its last whole block. False with a line when it is no
// `.ged`, or has a description of a version this program does not know; `file` is then as it was.
bool write_own(std::vector<uint8_t>& file, const Demo& demo, std::string& error);

// The description of what is left when a demo is trimmed to [from_ms, to_ms): times counted from
// the new start, matches outside gone, one the trim cuts marked so. Where a match loses its end,
// its closing scores and statistics go too: nobody knows them at that moment without a new count.
// `places`: where each match the demo had now stands in its list, -1 for one that is gone.
void cut_to(Demo& demo, int64_t from_ms, int64_t to_ms, std::vector<int>* places = nullptr);

}  // namespace ge::replay::metadata
